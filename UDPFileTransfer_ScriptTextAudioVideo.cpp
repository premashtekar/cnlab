#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>
using namespace std;

#define PORT 5000
#define CHUNK 1024

// packet kinds
#define HDR  1   // file header (type + name + size)
#define DATA 2   // file data chunk
#define END  3   // end of file
#define ACK  4   // acknowledgement
#define EXIT 5   // client finished

struct Packet {
    int kind;
    int seq;            // sequence number (starts at 0 for each file)
    int len;            // number of valid bytes in data[]
    int total;          // file size (used in header only)
    char data[CHUNK];
};

// ======================= SERVER (receiver) =======================
void runServer() {
    int s = socket(AF_INET, SOCK_DGRAM, 0);              // UDP socket

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);
    bind(s, (sockaddr*)&addr, sizeof(addr));
    cout << "UDP server waiting on port " << PORT << "...\n";

    Packet p, ack;
    sockaddr_in cli{};
    socklen_t cl = sizeof(cli);

    ofstream out;
    bool receiving = false;
    int expected = 0;
    long long got = 0;
    string outName;

    while (true) {
        int n = recvfrom(s, &p, sizeof(p), 0, (sockaddr*)&cli, &cl);
        if (n <= 0) continue;

        if (p.kind == HDR) {
            if (!receiving) {                             // ignore duplicate headers
                char type[16] = {0}, name[256] = {0};
                sscanf(p.data, "%15s %255s", type, name);
                outName = string("received_") + name;
                out.open(outName, ios::binary);
                receiving = true;
                expected = 1;
                got = 0;
                cout << "\nReceiving " << type << " file: " << name
                     << " (" << p.total << " bytes)\n";
            }
        }
        else if (p.kind == DATA) {
            if (receiving && p.seq == expected) {         // accept only the next packet
                out.write(p.data, p.len);
                got += p.len;
                expected++;
            }
            // duplicates (old seq) are not written again, but are still ACKed
        }
        else if (p.kind == END) {
            if (receiving) {
                out.close();
                receiving = false;
                cout << "Saved as " << outName << " (" << got << " bytes)\n";
            }
        }
        else if (p.kind == EXIT) {
            memset(&ack, 0, sizeof(ack));
            ack.kind = ACK;
            ack.seq = p.seq;
            sendto(s, &ack, sizeof(ack), 0, (sockaddr*)&cli, cl);
            cout << "\nClient finished. Server closing.\n";
            break;
        }

        // send ACK for the sequence number we just received
        memset(&ack, 0, sizeof(ack));
        ack.kind = ACK;
        ack.seq = p.seq;
        sendto(s, &ack, sizeof(ack), 0, (sockaddr*)&cli, cl);
    }

    close(s);
}

// ======================= CLIENT (sender) =======================
// send one packet and wait for its ACK; retransmit on timeout
bool sendReliable(int s, sockaddr_in& srv, Packet& p) {
    Packet ack;
    for (int tries = 0; tries < 10; tries++) {
        sendto(s, &p, sizeof(p), 0, (sockaddr*)&srv, sizeof(srv));
        int n = recvfrom(s, &ack, sizeof(ack), 0, nullptr, nullptr);
        if (n > 0 && ack.kind == ACK && ack.seq == p.seq)
            return true;                                   // ACK received
        cout << "  Timeout, retransmitting packet " << p.seq << "\n";
    }
    return false;                                          // gave up
}

void runClient(const char* ip) {
    int s = socket(AF_INET, SOCK_DGRAM, 0);

    sockaddr_in srv{};
    srv.sin_family = AF_INET;
    srv.sin_port = htons(PORT);
    inet_pton(AF_INET, ip, &srv.sin_addr);

    timeval tv{1, 0};                                      // 1 second ACK timeout
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    while (true) {
        cout << "\n1. Script  2. Text  3. Audio  4. Video  0. Exit\nEnter choice: ";
        int ch;
        cin >> ch;

        Packet p;
        memset(&p, 0, sizeof(p));

        if (ch == 0) {
            p.kind = EXIT;
            p.seq = 0;
            sendReliable(s, srv, p);
            break;
        }

        const char* type;
        if (ch == 1) type = "SCRIPT";
        else if (ch == 2) type = "TEXT";
        else if (ch == 3) type = "AUDIO";
        else if (ch == 4) type = "VIDEO";
        else { cout << "Invalid choice.\n"; continue; }

        string path;
        cout << "Enter file name: ";
        cin >> path;

        ifstream in(path, ios::binary);
        if (!in) { cout << "File not found.\n"; continue; }

        in.seekg(0, ios::end);
        int size = in.tellg();
        in.seekg(0, ios::beg);

        size_t slash = path.find_last_of("/\\");
        string name = (slash == string::npos) ? path : path.substr(slash + 1);

        int seq = 0;

        // ---- header packet ----
        p.kind = HDR;
        p.seq = seq++;
        p.total = size;
        string h = string(type) + " " + name;
        strncpy(p.data, h.c_str(), CHUNK - 1);
        if (!sendReliable(s, srv, p)) { cout << "Server not responding.\n"; continue; }

        // ---- data packets ----
        int packets = 0;
        char buf[CHUNK];
        while (in) {
            in.read(buf, CHUNK);
            int n = in.gcount();
            if (n <= 0) break;

            memset(&p, 0, sizeof(p));
            p.kind = DATA;
            p.seq = seq++;
            p.len = n;
            memcpy(p.data, buf, n);
            if (!sendReliable(s, srv, p)) { cout << "Transfer failed.\n"; break; }
            packets++;
        }
        in.close();

        // ---- end packet ----
        memset(&p, 0, sizeof(p));
        p.kind = END;
        p.seq = seq++;
        sendReliable(s, srv, p);

        cout << type << " file sent: " << size << " bytes in "
             << packets << " packets\n";
    }

    close(s);
}

// ======================= MAIN =======================
int main(int argc, char* argv[]) {
    if (argc >= 2 && string(argv[1]) == "server") {
        runServer();
    } else if (argc >= 3 && string(argv[1]) == "client") {
        runClient(argv[2]);
    } else {
        cout << "Usage:\n  " << argv[0] << " server\n  "
             << argv[0] << " client <server_ip>\n";
    }
    return 0;
}
