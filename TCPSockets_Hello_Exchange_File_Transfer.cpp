// Assignment 10: TCP Berkeley sockets - a. Hello exchange, b. File transfer
// Code::Blocks (Windows): Settings > Compiler > Linker settings > Add "ws2_32"
// Linux/macOS: g++ tcp_hello_file.cpp -o tcp
// Run on two consoles/machines: choose 1 = Server (start first), 2 = Client.

#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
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

// TCP is a byte stream: recv may return fewer bytes than asked, so read exactly 'len' bytes
bool recvAll(SOCKET s, char* buf, int len) {
    int got = 0;
    while (got < len) {
        int n = recv(s, buf + got, len - got, 0);
        if (n <= 0) return false;
        got += n;
    }
    return true;
}

// ======================= SERVER =======================
void runServer() {
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);         // create TCP socket
    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    if (bind(s, (sockaddr*)&addr, sizeof(addr)) < 0) {  // bind to port
        cout << "bind failed (port in use?)\n";
        return;
    }
    listen(s, 1);                                       // listen for client
    cout << "Server waiting on port " << PORT << "...\n";

    SOCKET c = accept(s, nullptr, nullptr);             // accept connection
    cout << "Client connected.\n";

    char buf[1024];

    // ---- a. Hello exchange ----
    memset(buf, 0, sizeof(buf));
    recv(c, buf, sizeof(buf) - 1, 0);
    cout << "Client says: " << buf << endl;

    const char* hello = "Hello from Server";
    send(c, hello, (int)strlen(hello), 0);

    // ---- b. File transfer ----
    char fname[256] = {0};
    if (!recvAll(c, fname, 256)) {                      // file name (fixed 256 bytes)
        cout << "No file received.\n";
        CLOSESOCK(c); CLOSESOCK(s);
        return;
    }
    string outName = string("received_") + fname;
    ofstream out(outName, ios::binary);

    int n;
    long total = 0;
    while ((n = recv(c, buf, sizeof(buf), 0)) > 0) {    // read until client closes sending side
        out.write(buf, n);
        total += n;
    }
    out.close();
    cout << "File saved as " << outName << " (" << total << " bytes)\n";

    const char* ack = "File received successfully";
    send(c, ack, (int)strlen(ack), 0);

    CLOSESOCK(c);
    CLOSESOCK(s);
}

// ======================= CLIENT =======================
void runClient() {
    string ip;
    cout << "Server IP address (127.0.0.1 if same PC): ";
    cin >> ip;

    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = inet_addr(ip.c_str());

    if (connect(s, (sockaddr*)&addr, sizeof(addr)) < 0) {   // connect to server
        cout << "Connection failed.\n";
        return;
    }
    cout << "Connected to server.\n";

    char buf[1024];

    // ---- a. Hello exchange ----
    const char* hello = "Hello from Client";
    send(s, hello, (int)strlen(hello), 0);

    memset(buf, 0, sizeof(buf));
    recv(s, buf, sizeof(buf) - 1, 0);
    cout << "Server says: " << buf << endl;

    // ---- b. File transfer ----
    string path;
    cout << "Enter file name to send (full path if not in same folder): ";
    cin.ignore();
    getline(cin, path);

    ifstream in(path, ios::binary);
    if (!in) {
        cout << "File not found.\n";
        CLOSESOCK(s);
        return;
    }

    // send only the file name (without folder path), in a fixed 256-byte field
    size_t slash = path.find_last_of("/\\");
    string name = (slash == string::npos) ? path : path.substr(slash + 1);
    char fname[256] = {0};
    strncpy(fname, name.c_str(), 255);
    send(s, fname, 256, 0);

    // send file contents
    while (in) {
        in.read(buf, sizeof(buf));
        int n = (int)in.gcount();
        if (n > 0) send(s, buf, n, 0);
    }
    in.close();
    shutdown(s, SHUT_WR);                               // tell server: no more data

    memset(buf, 0, sizeof(buf));
    recv(s, buf, sizeof(buf) - 1, 0);                   // wait for server's reply
    cout << "Server says: " << buf << endl;

    CLOSESOCK(s);
}

// ======================= MAIN =======================
int main() {
#ifdef _WIN32
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);                     // required on Windows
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
