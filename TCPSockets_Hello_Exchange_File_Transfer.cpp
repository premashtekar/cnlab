#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
using namespace std;

#define PORT 5000

// ======================= SERVER =======================
void runServer() {
    int s = socket(AF_INET, SOCK_STREAM, 0);           // create TCP socket
    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    bind(s, (sockaddr*)&addr, sizeof(addr));           // bind to port
    listen(s, 1);                                      // listen for client
    cout << "Server waiting on port " << PORT << "...\n";

    int c = accept(s, nullptr, nullptr);               // accept connection
    cout << "Client connected.\n";

    char buf[1024];

    // ---- a. Hello exchange ----
    memset(buf, 0, sizeof(buf));
    recv(c, buf, sizeof(buf) - 1, 0);
    cout << "Client says: " << buf << endl;

    const char* hello = "Hello from Server";
    send(c, hello, strlen(hello), 0);

    // ---- b. File transfer ----
    char fname[256] = {0};
    if (recv(c, fname, 256, MSG_WAITALL) <= 0) {       // file name (fixed 256 bytes)
        cout << "No file received.\n";
        close(c); close(s);
        return;
    }
    string outName = string("received_") + fname;
    ofstream out(outName, ios::binary);

    int n;
    long total = 0;
    while ((n = recv(c, buf, sizeof(buf), 0)) > 0) {   // read until client closes sending side
        out.write(buf, n);
        total += n;
    }
    out.close();
    cout << "File saved as " << outName << " (" << total << " bytes)\n";

    const char* ack = "File received successfully";
    send(c, ack, strlen(ack), 0);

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

    if (connect(s, (sockaddr*)&addr, sizeof(addr)) < 0) {   // connect to server
        cout << "Connection failed.\n";
        return;
    }
    cout << "Connected to server.\n";

    char buf[1024];

    // ---- a. Hello exchange ----
    const char* hello = "Hello from Client";
    send(s, hello, strlen(hello), 0);

    memset(buf, 0, sizeof(buf));
    recv(s, buf, sizeof(buf) - 1, 0);
    cout << "Server says: " << buf << endl;

    // ---- b. File transfer ----
    string path;
    cout << "Enter file name to send: ";
    cin >> path;

    ifstream in(path, ios::binary);
    if (!in) {
        cout << "File not found.\n";
        close(s);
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
        int n = in.gcount();
        if (n > 0) send(s, buf, n, 0);
    }
    in.close();
    shutdown(s, SHUT_WR);                              // tell server: no more data

    memset(buf, 0, sizeof(buf));
    recv(s, buf, sizeof(buf) - 1, 0);                  // wait for server's reply
    cout << "Server says: " << buf << endl;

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
