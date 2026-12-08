// Assignment 12: TCP Berkeley sockets - a. Audio file transfer, b. Video file transfer
// Code::Blocks (Windows): Settings > Compiler > Linker settings > Add "ws2_32"
// Linux/macOS: g++ tcp_media_transfer.cpp -o media
// Run on two consoles/machines: choose 1 = Server (start first), 2 = Client.
// One connection carries any number of files: send the audio file, then the video file, then type "done".
//
// Protocol per file:  [256 bytes file name][8 bytes file size, big-endian][file bytes]
// Server replies "OK" (or "FAIL") after each file. A name of 256 zero bytes means "no more files".

#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <chrono>
using namespace std;

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #define CLOSESOCK closesocket
  #define SHUT_WR SD_SEND
#else
  #include <unistd.h>
  #include <arpa/inet.h>
  #include <sys/socket.h>
  typedef int SOCKET;
  #define CLOSESOCK close
#endif

#define PORT 5000
const int CHUNK = 8192;

// TCP is a byte stream: send/recv may move fewer bytes than asked, so loop until all are done
bool recvAll(SOCKET s, char* buf, int len) {
    int got = 0;
    while (got < len) {
        int n = recv(s, buf + got, len - got, 0);
        if (n <= 0) return false;
        got += n;
    }
    return true;
}

bool sendAll(SOCKET s, const char* buf, int len) {
    int sent = 0;
    while (sent < len) {
        int n = send(s, buf + sent, len - sent, 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

double secondsSince(chrono::steady_clock::time_point t) {
    return chrono::duration<double>(chrono::steady_clock::now() - t).count();
}

// ======================= SERVER =======================
void runServer() {
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    if (bind(s, (sockaddr*)&addr, sizeof(addr)) < 0) {
        cout << "bind failed (port in use?)\n";
        return;
    }
    listen(s, 1);
    cout << "Media server waiting on port " << PORT << "...\n";

    SOCKET c = accept(s, nullptr, nullptr);
    cout << "Client connected.\n";

    char buf[CHUNK];
    while (true) {
        char fname[256] = {0};
        if (!recvAll(c, fname, 256) || fname[0] == '\0') break;   // end of session

        unsigned char sz[8];
        if (!recvAll(c, (char*)sz, 8)) break;
        unsigned long long size = 0;
        for (int i = 0; i < 8; i++) size = (size << 8) | sz[i];

        string name(fname);                                       // keep only the file name, no folders
        size_t slash = name.find_last_of("/\\");
        if (slash != string::npos) name = name.substr(slash + 1);
        string outName = "received_" + name;

        cout << "\nReceiving " << name << " (" << size << " bytes)\n";
        ofstream out(outName, ios::binary);

        auto t0 = chrono::steady_clock::now();
        unsigned long long remaining = size;
        int lastPct = -1;
        while (remaining > 0) {
            int want = remaining < (unsigned long long)CHUNK ? (int)remaining : CHUNK;
            int n = recv(c, buf, want, 0);
            if (n <= 0) break;
            out.write(buf, n);
            remaining -= n;
            int pct = (int)((size - remaining) * 100 / size);
            if (pct / 10 != lastPct / 10) { cout << "  " << pct << "%\n"; lastPct = pct; }
        }
        out.close();

        bool ok = (remaining == 0);
        double sec = secondsSince(t0);
        cout << (ok ? "Saved as " : "INCOMPLETE, saved partial file as ") << outName
             << " in " << sec << " s\n";

        const char* reply = ok ? "OK" : "FAIL";
        sendAll(c, reply, (int)strlen(reply));
        if (!ok) break;
    }
    cout << "\nSession finished.\n";

    CLOSESOCK(c);
    CLOSESOCK(s);
}

// ======================= CLIENT =======================
void runClient() {
    string ip;
    cout << "Server IP address (127.0.0.1 if same PC): ";
    cin >> ip;
    cin.ignore(1000, '\n');

    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = inet_addr(ip.c_str());

    if (connect(s, (sockaddr*)&addr, sizeof(addr)) < 0) {
        cout << "Connection failed.\n";
        return;
    }
    cout << "Connected to server.\n";

    char buf[CHUNK];
    while (true) {
        string path;
        cout << "\nFile to send (audio/video, full path if needed) or 'done': ";
        getline(cin, path);
        if (path == "done") break;

        ifstream in(path, ios::binary | ios::ate);               // open at end to read the size
        if (!in) {
            cout << "File not found.\n";
            continue;
        }
        unsigned long long size = (unsigned long long)in.tellg();
        in.seekg(0);

        size_t slash = path.find_last_of("/\\");
        string name = (slash == string::npos) ? path : path.substr(slash + 1);

        char fname[256] = {0};
        strncpy(fname, name.c_str(), 255);
        unsigned char sz[8];
        for (int i = 0; i < 8; i++) sz[i] = (unsigned char)(size >> (8 * (7 - i)));

        cout << "Sending " << name << " (" << size << " bytes)...\n";
        auto t0 = chrono::steady_clock::now();
        sendAll(s, fname, 256);
        sendAll(s, (const char*)sz, 8);

        while (in) {
            in.read(buf, sizeof(buf));
            int n = (int)in.gcount();
            if (n > 0 && !sendAll(s, buf, n)) { cout << "Send failed.\n"; break; }
        }
        in.close();

        char reply[16] = {0};
        int n = recv(s, reply, sizeof(reply) - 1, 0);            // wait for server's OK
        if (n <= 0) { cout << "Server closed the connection.\n"; break; }
        double sec = secondsSince(t0);
        cout << "Server says: " << reply << "  (" << sec << " s, "
             << (sec > 0 ? size / 1024.0 / 1024.0 / sec : 0) << " MB/s)\n";
    }

    char zero[256] = {0};                                         // tell server: no more files
    sendAll(s, zero, 256);
    shutdown(s, SHUT_WR);
    CLOSESOCK(s);
}

// ======================= MAIN =======================
int main() {
#ifdef _WIN32
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);                               // required on Windows
#endif
    int mode;
    cout << "1 = Server, 2 = Client : ";
    cin >> mode;
    if (mode == 1) runServer(); else runClient();
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
