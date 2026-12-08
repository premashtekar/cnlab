#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
using namespace std;

#define PORT 5000

vector<int> clients;     // sockets of all connected clients
mutex mtx;               // protects the clients list

// send a message to every client except the sender
void broadcast(const string& msg, int sender) {
    lock_guard<mutex> lock(mtx);
    for (int c : clients)
        if (c != sender) send(c, msg.c_str(), msg.size(), 0);
}

// ======================= SERVER: one thread per client =======================
void handleClient(int c) {
    char buf[1024];

    // first message from client is its name
    memset(buf, 0, sizeof(buf));
    int n = recv(c, buf, sizeof(buf) - 1, 0);
    if (n <= 0) { close(c); return; }
    string name(buf, n);

    { lock_guard<mutex> lock(mtx); clients.push_back(c); }

    string joined = ">> " + name + " joined the chat\n";
    cout << joined;
    broadcast(joined, c);

    // receive messages and forward them to everybody else
    while (true) {
        memset(buf, 0, sizeof(buf));
        n = recv(c, buf, sizeof(buf) - 1, 0);
        if (n <= 0) break;                       // client disconnected
        string msg = name + ": " + string(buf, n) + "\n";
        cout << msg;
        broadcast(msg, c);
    }

    { lock_guard<mutex> lock(mtx);
      clients.erase(remove(clients.begin(), clients.end(), c), clients.end()); }
    close(c);

    string left = ">> " + name + " left the chat\n";
    cout << left;
    broadcast(left, c);
}

void runServer() {
    int s = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    bind(s, (sockaddr*)&addr, sizeof(addr));
    listen(s, 5);
    cout << "Chat server started on port " << PORT << "\n";

    while (true) {
        int c = accept(s, nullptr, nullptr);     // wait for a new client
        thread t(handleClient, c);               // new thread for this client
        t.detach();
    }
}

// ======================= CLIENT: one thread to receive =======================
void receiver(int s) {
    char buf[1024];
    while (true) {
        memset(buf, 0, sizeof(buf));
        int n = recv(s, buf, sizeof(buf) - 1, 0);
        if (n <= 0) {
            cout << "Disconnected from server.\n";
            exit(0);
        }
        cout << buf << flush;
    }
}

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

    string name;
    cout << "Enter your name: ";
    cin >> name;
    cin.ignore();
    send(s, name.c_str(), name.size(), 0);
    cout << "Connected. Type messages (type exit to quit).\n";

    thread t(receiver, s);                       // thread for incoming messages
    t.detach();

    string line;
    while (getline(cin, line)) {                 // main thread sends messages
        if (line == "exit") break;
        if (line.empty()) continue;
        send(s, line.c_str(), line.size(), 0);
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
