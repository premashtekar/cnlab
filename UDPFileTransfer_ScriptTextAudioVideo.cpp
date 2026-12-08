// Assignment 13 (easy version): UDP file transfer - Script, Text, Audio, Video
// Code::Blocks (Windows): Settings > Compiler > Linker settings > Add "ws2_32"
// Run on two machines: choose 1 = Receiver (start first), 2 = Sender.
//
// Packet = [type][0 or 1][data...]      type: N = file name, D = data, E = end of file, Q = quit
// Receiver replies with a 2-byte ACK:   ['A'][same 0 or 1]
// If no ACK comes within 0.5 s the sender sends the packet again.

#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
using namespace std;

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  typedef int socklen_t;
  #define CLOSESOCK closesocket
#else
  #include <unistd.h>
  #include <arpa/inet.h>
  #include <sys/socket.h>
  typedef int SOCKET;
  #define CLOSESOCK close
#endif

#define PORT 5000
const int CHUNK = 1400;                       // data bytes per packet

SOCKET sock;
sockaddr_in peer;
char bitToSend = 0;                           // 0/1 number that flips after every packet

// ---------------- RECEIVER ----------------
void receiver() {
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in me{};
    me.sin_family = AF_INET;
    me.sin_addr.s_addr = INADDR_ANY;
    me.sin_port = htons(PORT);
    if (bind(sock, (sockaddr*)&me, sizeof(me)) < 0) { cout << "bind failed\n"; return; }
    cout << "Receiver waiting on UDP port " << PORT << "...\n";

    ofstream out;
    char expected = 0;                        // the 0/1 number we expect next
    char buf[CHUNK + 10];

    while (true) {
        sockaddr_in from{};
        socklen_t fl = sizeof(from);
        int n = recvfrom(sock, buf, sizeof(buf), 0, (sockaddr*)&from, &fl);
        if (n < 2) continue;
        char type = buf[0], bit = buf[1];

        if (bit == expected) {                // new packet (not a repeat)
            if (type == 'N') {
                string name(buf + 2, n - 2);
                out.open("received_" + name, ios::binary);
                cout << "Receiving " << name << "\n";
            }
            else if (type == 'D') out.write(buf + 2, n - 2);
            else if (type == 'E') { out.close(); cout << "File saved.\n"; }
            expected = 1 - expected;
        }
        // always send an ACK (even for a repeat, because our earlier ACK may have been lost)
        char ack[2] = {'A', bit};
        sendto(sock, ack, 2, 0, (sockaddr*)&from, fl);

        if (type == 'Q') { cout << "All files received.\n"; break; }
    }
    CLOSESOCK(sock);
}

// ---------------- SENDER ----------------
// Send one packet and wait for its ACK. Returns false if the receiver never answers.
bool sendPacket(char type, const char* data, int len) {
    char pkt[CHUNK + 10];
    pkt[0] = type;
    pkt[1] = bitToSend;
    memcpy(pkt + 2, data, len);

    for (int tries = 0; tries < 10; tries++) {
        sendto(sock, pkt, len + 2, 0, (sockaddr*)&peer, sizeof(peer));
        char ack[10];
        int n = recvfrom(sock, ack, sizeof(ack), 0, nullptr, nullptr);   // waits up to 0.5 s
        if (n >= 2 && ack[0] == 'A' && ack[1] == bitToSend) {
            bitToSend = 1 - bitToSend;
            return true;
        }
        // timeout or wrong ACK: loop and send again
    }
    return false;
}

bool sendFile(const string& path) {
    ifstream in(path, ios::binary);
    if (!in) { cout << "File not found: " << path << "\n"; return true; }

    size_t slash = path.find_last_of("/\\");
    string name = (slash == string::npos) ? path : path.substr(slash + 1);
    cout << "Sending " << name << "...\n";

    if (!sendPacket('N', name.c_str(), (int)name.size())) return false;

    char buf[CHUNK];
    while (in) {
        in.read(buf, CHUNK);
        int n = (int)in.gcount();
        if (n > 0 && !sendPacket('D', buf, n)) return false;
    }
    if (!sendPacket('E', "", 0)) return false;
    cout << "Sent.\n";
    return true;
}

void sender() {
    string ip;
    cout << "Receiver IP (127.0.0.1 if same PC): ";
    cin >> ip;
    cin.ignore(1000, '\n');

    string files[4];
    const char* label[4] = {"Script file", "Text file", "Audio file", "Video file"};
    for (int i = 0; i < 4; i++) {
        cout << label[i] << " path (or 'skip'): ";
        getline(cin, files[i]);
    }

    sock = socket(AF_INET, SOCK_DGRAM, 0);
    peer.sin_family = AF_INET;
    peer.sin_port = htons(PORT);
    peer.sin_addr.s_addr = inet_addr(ip.c_str());

#ifdef _WIN32
    DWORD t = 500;                            // receive timeout in milliseconds
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&t, sizeof(t));
#else
    timeval tv = {0, 500000};
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
#endif

    for (int i = 0; i < 4; i++) {
        if (files[i] == "skip" || files[i].empty()) continue;
        if (!sendFile(files[i])) {
            cout << "Receiver not responding. Is it running? Check the firewall.\n";
            CLOSESOCK(sock);
            return;
        }
    }
    sendPacket('Q', "", 0);                   // tell the receiver we are done
    cout << "All files sent.\n";
    CLOSESOCK(sock);
}

// ---------------- MAIN ----------------
int main() {
#ifdef _WIN32
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
#endif
    int mode;
    cout << "1 = Receiver, 2 = Sender : ";
    cin >> mode;
    if (mode == 1) receiver(); else sender();
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
