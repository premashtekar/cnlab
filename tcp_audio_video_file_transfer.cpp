#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
using namespace std;

#define PORT 5000

// ======================= SERVER =======================
void runServer() {
    int s = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    bind(s, (sockaddr*)&addr, sizeof(addr));
    listen(s, 1);
    cout << "Server waiting on port " << PORT << "...\n";

    int c = accept(s, nullptr, nullptr);
    cout << "Client connected.\n";

    char buf[4096];

    while (true) {
        // ---- receive header: type, file name, file size ----
        char type[16] = {0}, fname[256] = {0}, fsize[32] = {0};

        if (recv(c, type, 16, MSG_WAITALL) <= 0) break;     // client gone
        if (strcmp(type, "EXIT") == 0) break;               // client finished

        recv(c, fname, 256, MSG_WAITALL);
        recv(c, fsize, 32, MSG_WAITALL);
        long long size = atoll(fsize);

        cout << "\nReceiving " << type << " file: " << fname
             << " (" << size << " bytes)\n";

        // ---- receive file bytes ----
        string outName = string("received_") + fname;
        ofstream out(outName, ios::binary);

        long long got = 0;
        while (got < size) {
            long long left = size - got;
            int want = (left < (long long)sizeof(buf)) ? (int)left : (int)sizeof(buf);
            int n = recv(c, buf, want, 0);
            if (n <= 0) break;
            out.write(buf, n);
            got += n;
        }
        out.close();
        cout << type << " file saved as " << outName
             << " (" << got << " bytes)\n";

        // ---- acknowledge ----
        const char* ack = "File received successfully";
        send(c, ack, strlen(ack), 0);
    }

    close(c);
    close(s);
}

// ======================= CLIENT =======================
void runClient(const char* ip) {
    int s = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    inet_pton(AF_INET, ip, &addr.sin_addr);

    if (connect(s, (sockaddr*)&addr, sizeof(addr)) < 0) {
        cout << "Connection failed.\n";
        return;
    }
    cout << "Connected to server.\n";

    char buf[4096];

    while (true) {
        cout << "\n1. Send audio file\n2. Send video file\n0. Exit\nEnter choice: ";
        int ch;
        cin >> ch;

        char type[16] = {0};

        if (ch == 0) {                                  // tell server we are done
            strcpy(type, "EXIT");
            send(s, type, 16, 0);
            break;
        }
        if (ch == 1) strcpy(type, "AUDIO");
        else if (ch == 2) strcpy(type, "VIDEO");
        else { cout << "Invalid choice.\n"; continue; }

        string path;
        cout << "Enter file name: ";
        cin >> path;

        ifstream in(path, ios::binary);
        if (!in) {
            cout << "File not found.\n";
            continue;
        }

        // find file size
        in.seekg(0, ios::end);
        long long size = in.tellg();
        in.seekg(0, ios::beg);

        // file name without folder path
        size_t slash = path.find_last_of("/\\");
        string name = (slash == string::npos) ? path : path.substr(slash + 1);

        char fname[256] = {0}, fsize[32] = {0};
        strncpy(fname, name.c_str(), 255);
        strncpy(fsize, to_string(size).c_str(), 31);

        // ---- send header ----
        send(s, type, 16, 0);
        send(s, fname, 256, 0);
        send(s, fsize, 32, 0);

        // ---- send file bytes ----
        long long sent = 0;
        while (in) {
            in.read(buf, sizeof(buf));
            int n = in.gcount();
            if (n > 0) {
                send(s, buf, n, 0);
                sent += n;
            }
        }
        in.close();
        cout << type << " file sent (" << sent << " bytes)\n";

        // ---- wait for server's reply ----
        memset(buf, 0, sizeof(buf));
        recv(s, buf, sizeof(buf) - 1, 0);
        cout << "Server says: " << buf << endl;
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
