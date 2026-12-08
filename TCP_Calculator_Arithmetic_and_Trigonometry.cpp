#include <iostream>
#include <string>
#include <sstream>
#include <cmath>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
using namespace std;

#define PORT 5000
const double PI = 3.14159265358979;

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
    cout << "Calculator server waiting on port " << PORT << "...\n";

    int c = accept(s, nullptr, nullptr);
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
        else if (op == "sin") res << sin(rad);
        else if (op == "cos") res << cos(rad);
        else if (op == "tan") {
            if (fabs(cos(rad)) < 1e-10) res << "undefined";
            else                        res << tan(rad);
        }
        else res << "Unknown operation";

        string reply = res.str();
        cout << "Reply   : " << reply << endl;
        send(c, reply.c_str(), reply.size(), 0);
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
        cin >> ch;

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

        send(s, req.c_str(), req.size(), 0);        // send request

        memset(buf, 0, sizeof(buf));
        recv(s, buf, sizeof(buf) - 1, 0);           // receive result
        cout << "Result from server: " << buf << endl;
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
