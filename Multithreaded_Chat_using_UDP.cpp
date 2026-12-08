#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
using namespace std;

#define PORT 5000

struct Client {
    sockaddr_in addr;      // client's IP + port (UDP has no connection, so we remember this)
    string name;
};

vector<Client> clients;
mutex mtx;
int sock;                  // server socket

bool sameAddr(const sockaddr_in& a, const sockaddr_in& b) {
    return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port;
}

// send a message to every client except the one at index 'except' (-1 = everyone)
void broadcast(const string& msg, int except) {
    lock_guard<mutex> lock(mtx);
    for (int i = 0; i < (int)clients.size(); i++)
        if (i != except)
            sendto(sock, msg.c_str(), msg.size(), 0,
                   (sockaddr*)&clients[i].addr, sizeof(clients[i].addr));
}

// ======================= SERVER thread 1: receive and forward =======================
void serverReceiver() {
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
        {
            lock_guard<mutex> lock(mtx);
            for (int i = 0; i < (int)clients.size(); i++)
                if (sameAddr(clients[i].addr, from)) idx = i;
        }

        if (m.rfind("JOIN:", 0) == 0) {                       // new client
            if (idx < 0) {
                string name = m.substr(5);
                { lock_guard<mutex> lock(mtx); clients.push_back({from, name}); }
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
            { lock_guard<mutex> lock(mtx); clients.erase(clients.begin() + idx); }
            string s = ">> " + name + " left the chat\n";
            cout << s;
            broadcast(s, -1);
        }
    }
}

// ======================= SERVER main thread: server can also type =======================
void runServer() {
    sock = socket(AF_INET, SOCK_DGRAM, 0);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);
    bind(sock, (sockaddr*)&addr, sizeof(addr));
    cout << "UDP chat server started on port " << PORT
         << " (type here to message everyone)\n";

    thread t(serverReceiver);
    t.detach();

    string line;
    while (getline(cin, line)) {
        if (line.empty()) continue;
        broadcast("Server: " + line + "\n", -1);
    }
}

// ======================= CLIENT =======================
void receiver(int s) {
    char buf[1024];
    while (true) {
        memset(buf, 0, sizeof(buf));
        int n = recvfrom(s, buf, sizeof(buf) - 1, 0, nullptr, nullptr);
        if (n > 0) cout << buf << flush;
    }
}

void runClient(const char* ip) {
    int s = socket(AF_INET, SOCK_DGRAM, 0);

    sockaddr_in srv{};
    srv.sin_family = AF_INET;
    srv.sin_port = htons(PORT);
    inet_pton(AF_INET, ip, &srv.sin_addr);

    string name;
    cout << "Enter your name: ";
    cin >> name;
    cin.ignore();

    string join = "JOIN:" + name;                               // register with server
    sendto(s, join.c_str(), join.size(), 0, (sockaddr*)&srv, sizeof(srv));
    cout << "Joined. Type messages (type exit to quit).\n";

    thread t(receiver, s);                                      // thread for incoming messages
    t.detach();

    string line;
    while (getline(cin, line)) {                                // main thread sends
        if (line == "exit") {
            sendto(s, "QUIT", 4, 0, (sockaddr*)&srv, sizeof(srv));
            break;
        }
        if (line.empty()) continue;
        string m = "MSG:" + line;
        sendto(s, m.c_str(), m.size(), 0, (sockaddr*)&srv, sizeof(srv));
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
