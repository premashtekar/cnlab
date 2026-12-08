// TCP Berkeley sockets - Multithreaded chat (one server, many clients)
// Code::Blocks (Windows): Settings > Compiler > Linker settings > Add "ws2_32"
// Linux/macOS: g++ tcp_chat.cpp -o chat -pthread
// Run: choose 1 = Server (start first), 2 = Client (run on each chat machine).
//
// Threads: Windows uses CreateThread (works with every MinGW), Linux uses std::thread.

#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <cstring>
#include <cstdlib>
using namespace std;

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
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
#endif

#define PORT 5000

vector<SOCKET> clients;                                  // sockets of all connected clients
bool quitting = false;                                   // client: set when the user types exit

// send a message to every client except the sender
void broadcast(const string& msg, SOCKET sender) {
    lockList();
    for (SOCKET c : clients)
        if (c != sender) send(c, msg.c_str(), (int)msg.size(), 0);
    unlockList();
}

// ======================= SERVER: one thread per client =======================
void handleClient(SOCKET c) {
    char buf[1024];

    // first message from the client is its name
    memset(buf, 0, sizeof(buf));
    int n = recv(c, buf, sizeof(buf) - 1, 0);
    if (n <= 0) { CLOSESOCK(c); return; }
    string name(buf, n);

    lockList(); clients.push_back(c); unlockList();

    string joined = ">> " + name + " joined the chat\n";
    cout << joined;
    broadcast(joined, c);

    // receive messages and forward them to everybody else
    while (true) {
        memset(buf, 0, sizeof(buf));
        n = recv(c, buf, sizeof(buf) - 1, 0);
        if (n <= 0) break;                               // client disconnected
        string msg = name + ": " + string(buf, n) + "\n";
        cout << msg;
        broadcast(msg, c);
    }

    lockList();
    clients.erase(remove(clients.begin(), clients.end(), c), clients.end());
    unlockList();
    CLOSESOCK(c);

    string left = ">> " + name + " left the chat\n";
    cout << left;
    broadcast(left, c);
}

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
    listen(s, 5);
    cout << "Chat server started on port " << PORT << " (press Ctrl+C to stop)\n";

    while (true) {
        SOCKET c = accept(s, nullptr, nullptr);          // wait for a new client
        startThread(handleClient, c);                    // new thread for this client
    }
}

// ======================= CLIENT: one thread to receive =======================
void receiver(SOCKET s) {
    char buf[1024];
    while (true) {
        memset(buf, 0, sizeof(buf));
        int n = recv(s, buf, sizeof(buf) - 1, 0);
        if (n <= 0) {
            if (!quitting) cout << "Disconnected from server.\n";
            exit(0);
        }
        cout << buf << flush;
    }
}

void runClient() {
    string ip;
    cout << "Server IP address (127.0.0.1 if same PC): ";
    cin >> ip;

    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = inet_addr(ip.c_str());

    if (connect(s, (sockaddr*)&addr, sizeof(addr)) < 0) {
        cout << "Connection failed.\n";
        return;
    }

    string name;
    cout << "Enter your name: ";
    cin >> name;
    cin.ignore(1000, '\n');
    send(s, name.c_str(), (int)name.size(), 0);
    cout << "Connected. Type messages (type exit to quit).\n";

    startThread(receiver, s);                            // thread for incoming messages

    string line;
    while (getline(cin, line)) {                         // main thread sends messages
        if (line == "exit") break;
        if (line.empty()) continue;
        send(s, line.c_str(), (int)line.size(), 0);
    }
    quitting = true;
    CLOSESOCK(s);
}

// ======================= MAIN =======================
int main() {
#ifdef _WIN32
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);                      // required on Windows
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
