// Assignment 11: TCP Berkeley sockets - a. Calculator (Arithmetic), b. Calculator (Trigonometry)
// Code::Blocks (Windows): Settings > Compiler > Linker settings > Add "ws2_32"
// Linux/macOS: g++ tcp_calculator.cpp -o calc
// Run on two consoles/machines: choose 1 = Server (start first), 2 = Client.

#include <iostream>
#include <string>
#include <sstream>
#include <cmath>
#include <cstring>
using namespace std;

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #define CLOSESOCK closesocket
#else
  #include <unistd.h>
  #include <arpa/inet.h>
  #include <sys/socket.h>
  typedef int SOCKET;
  #define CLOSESOCK close
#endif

#define PORT 5000
const double PI = 3.14159265358979;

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
    cout << "Calculator server waiting on port " << PORT << "...\n";

    SOCKET c = accept(s, nullptr, nullptr);
    cout << "Client connected.\n";

    char buf[1024];
    while (true) {
        memset(buf, 0, sizeof(buf));
        int n = recv(c, buf, sizeof(buf) - 1, 0);
        if (n <= 0) break;                         // client closed

        cout << "Request : " << buf << endl;

        istringstream ss(buf);
        string op;
        double a = 0, b = 0;
        ss >> op;
        if (op == "exit") break;
        ss >> a;

        ostringstream res;
        double rad = a * PI / 180.0;               // degrees -> radians

        // sin(180) etc. give tiny values like 1.2e-16; show them as 0
        auto clean = [](double v) { return fabs(v) < 1e-10 ? 0.0 : v; };

        // ---- a. Arithmetic ----
        if (op == "add")      { ss >> b; res << a + b; }
        else if (op == "sub") { ss >> b; res << a - b; }
        else if (op == "mul") { ss >> b; res << a * b; }
        else if (op == "div") {
            ss >> b;
            if (b == 0) res << "Error: divide by zero";
            else        res << a / b;
        }
        // ---- b. Trigonometry ----
        else if (op == "sin") res << clean(sin(rad));
        else if (op == "cos") res << clean(cos(rad));
        else if (op == "tan") {
            if (fabs(cos(rad)) < 1e-10) res << "undefined";
            else                        res << clean(tan(rad));
        }
        else res << "Unknown operation";

        string reply = res.str();
        cout << "Reply   : " << reply << endl;
        send(c, reply.c_str(), (int)reply.size(), 0);
    }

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

    if (connect(s, (sockaddr*)&addr, sizeof(addr)) < 0) {
        cout << "Connection failed.\n";
        return;
    }
    cout << "Connected to calculator server.\n";

    string ops[] = {"", "add", "sub", "mul", "div", "sin", "cos", "tan"};
    char buf[1024];

    while (true) {
        cout << "\n--- MENU ---\n"
             << "1. Add      2. Subtract   3. Multiply   4. Divide\n"
             << "5. Sin      6. Cos        7. Tan\n"
             << "0. Exit\n"
             << "Enter choice: ";
        int ch;
        if (!(cin >> ch)) {                         // non-numeric input: stop cleanly
            cin.clear();
            cin.ignore(1000, '\n');
            cout << "Invalid input.\n";
            continue;
        }

        if (ch == 0) {
            send(s, "exit", 4, 0);
            break;
        }
        if (ch < 1 || ch > 7) {
            cout << "Invalid choice.\n";
            continue;
        }

        string req = ops[ch];
        double a, b;
        if (ch <= 4) {                              // arithmetic needs 2 numbers
            cout << "Enter two numbers: ";
            cin >> a >> b;
            req += " " + to_string(a) + " " + to_string(b);
        } else {                                    // trigonometry needs 1 angle
            cout << "Enter angle in degrees: ";
            cin >> a;
            req += " " + to_string(a);
        }

        send(s, req.c_str(), (int)req.size(), 0);   // send request

        memset(buf, 0, sizeof(buf));
        int n = recv(s, buf, sizeof(buf) - 1, 0);   // receive result
        if (n <= 0) {
            cout << "Server closed the connection.\n";
            break;
        }
        cout << "Result from server: " << buf << endl;
    }

    CLOSESOCK(s);
}

// ======================= MAIN =======================
int main() {
#ifdef _WIN32
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);                 // required on Windows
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
