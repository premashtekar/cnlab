// UDP Berkeley sockets - Multithreaded chat (one server, many clients)
// Code::Blocks (Windows): Settings > Compiler > Linker settings > Add "ws2_32"
// Linux/macOS: g++ udp_chat.cpp -o udpchat -pthread
// Run: choose 1 = Server (start first), 2 = Client (run on each chat machine).
//
// Packets:  JOIN:<name>   client registers with the server
//           MSG:<text>    chat message
//           QUIT          client leaves
// Threads: Windows uses CreateThread (works with every MinGW), Linux uses std::thread.

#include <iostream>
#include <string>
#include <vector>
#include <cstring>
using namespace std;

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  typedef int socklen_t;
  #define CLOSESOCK closesocket

  CRITICAL_SECTION cs;                                   // protects the clients list
  void initLock()   { InitializeCriticalSection(&cs); }
  void lockList()   { EnterCriticalSection(&cs); }
  void unlockList() { LeaveCriticalSection(&cs); }

  struct ThreadArg { void (*fn)(SOCKET); SOCKET s; };
  DWORD WINAPI threadMain(LPVOID p) {
      ThreadArg a = *(ThreadArg*)p;
      delete (ThreadArg*)p;
      a.fn(a.s);
      return 0;
  }
  void startThread(void (*fn)(SOCKET), SOCKET s) {
      CloseHandle(CreateThread(NULL, 0, threadMain, new ThreadArg{fn, s}, 0, NULL));
  }
  // Windows reports ICMP "port unreachable" as a recvfrom error on UDP sockets; turn that off
  void disableConnReset(SOCKET s) {
      DWORD bytes = 0; BOOL off = FALSE;
      WSAIoctl(s, 0x9800000C /* SIO_UDP_CONNRESET */, &off, sizeof(off), NULL, 0, &bytes, NULL, NULL);
  }
#else
  #include <unistd.h>
  #include <arpa/inet.h>
  #include <sys/socket.h>
  #include <thread>
  #include <mutex>
  typedef int SOCKET;
  #define CLOSESOCK close

  mutex mtx;
  void initLock()   {}
  void lockList()   { mtx.lock(); }
  void unlockList() { mtx.unlock(); }
  void startThread(void (*fn)(SOCKET), SOCKET s) { thread(fn, s).detach(); }
  void disableConnReset(SOCKET) {}
#endif

#define PORT 5000

struct Client {
    sockaddr_in addr;      // client's IP + port (UDP has no connection, so the server remembers this)
    string name;
};

vector<Client> clients;
SOCKET sock;               // server socket
bool quitting = false;     // client: set when the user types exit

bool sameAddr(const sockaddr_in& a, const sockaddr_in& b) {
    return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port;
}

// send a message to every client except the one at index 'except' (-1 = everyone)
void broadcast(const string& msg, int except) {
    lockList();
    for (int i = 0; i < (int)clients.size(); i++)
        if (i != except)
            sendto(sock, msg.c_str(), (int)msg.size(), 0,
                   (sockaddr*)&clients[i].addr, sizeof(clients[i].addr));
    unlockList();
}

// ======================= SERVER thread: receive and forward =======================
void serverReceiver(SOCKET) {
    char buf[1024];
    while (true) {
        sockaddr_in from{};
        socklen_t fl = sizeof(from);
        memset(buf, 0, sizeof(buf));
        int n = recvfrom(sock, buf, sizeof(buf) - 1, 0, (sockaddr*)&from, &fl);
        if (n <= 0) continue;
        string m(buf, n);

        // find which client sent this
        int idx = -1;
        lockList();
        for (int i = 0; i < (int)clients.size(); i++)
            if (sameAddr(clients[i].addr, from)) idx = i;
        unlockList();

        if (m.rfind("JOIN:", 0) == 0) {                       // new client
            if (idx < 0) {
                string name = m.substr(5);
                lockList(); clients.push_back({from, name}); unlockList();
                idx = (int)clients.size() - 1;
                string s = ">> " + name + " joined the chat\n";
                cout << s;
                broadcast(s, idx);
            }
        }
        else if (idx >= 0 && m.rfind("MSG:", 0) == 0) {       // chat message
            string s = clients[idx].name + ": " + m.substr(4) + "\n";
            cout << s;
            broadcast(s, idx);
        }
        else if (idx >= 0 && m == "QUIT") {                   // client leaves
            string name = clients[idx].name;
            lockList(); clients.erase(clients.begin() + idx); unlockList();
            string s = ">> " + name + " left the chat\n";
            cout << s;
            broadcast(s, -1);
        }
    }
}

// ======================= SERVER main thread: server can also type =======================
void runServer() {
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    disableConnReset(sock);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);
    if (bind(sock, (sockaddr*)&addr, sizeof(addr)) < 0) {
        cout << "bind failed (port in use?)\n";
        return;
    }
    cout << "UDP chat server started on port " << PORT
         << " (type here to message everyone)\n";

    startThread(serverReceiver, sock);

    string line;
    while (getline(cin, line)) {
        if (line.empty()) continue;
        broadcast("Server: " + line + "\n", -1);
    }
}

// ======================= CLIENT =======================
void receiver(SOCKET s) {
    char buf[1024];
    while (true) {
        memset(buf, 0, sizeof(buf));
        int n = recvfrom(s, buf, sizeof(buf) - 1, 0, nullptr, nullptr);
        if (n > 0) cout << buf << flush;
        else if (quitting) return;
    }
}

void runClient() {
    string ip;
    cout << "Server IP address (127.0.0.1 if same PC): ";
    cin >> ip;

    SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
    disableConnReset(s);

    sockaddr_in srv{};
    srv.sin_family = AF_INET;
    srv.sin_port = htons(PORT);
    srv.sin_addr.s_addr = inet_addr(ip.c_str());

    string name;
    cout << "Enter your name: ";
    cin >> name;
    cin.ignore(1000, '\n');

    string join = "JOIN:" + name;                               // register with server
    sendto(s, join.c_str(), (int)join.size(), 0, (sockaddr*)&srv, sizeof(srv));
    cout << "Joined. Type messages (type exit to quit).\n";

    startThread(receiver, s);                                   // thread for incoming messages

    string line;
    while (getline(cin, line)) {                                // main thread sends
        if (line == "exit") {
            sendto(s, "QUIT", 4, 0, (sockaddr*)&srv, sizeof(srv));
            break;
        }
        if (line.empty()) continue;
        string m = "MSG:" + line;
        sendto(s, m.c_str(), (int)m.size(), 0, (sockaddr*)&srv, sizeof(srv));
    }
    quitting = true;
    CLOSESOCK(s);
}

// ======================= MAIN =======================
int main() {
#ifdef _WIN32
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);                             // required on Windows
#endif
    initLock();
    int mode;
    cout << "1 = Server, 2 = Client : ";
    cin >> mode;
    if (mode == 1) runServer(); else runClient();
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
