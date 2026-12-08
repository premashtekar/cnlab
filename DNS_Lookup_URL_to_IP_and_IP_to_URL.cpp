#include <iostream>
#include <string>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/socket.h>
using namespace std;

// URL (host name) -> IP address(es)
void urlToIp(const string& host) {
    addrinfo hints{}, *res;
    hints.ai_family = AF_INET;            // IPv4 only
    hints.ai_socktype = SOCK_STREAM;      // avoids duplicate entries

    int r = getaddrinfo(host.c_str(), nullptr, &hints, &res);
    if (r != 0) {
        cout << "Lookup failed: " << gai_strerror(r) << endl;
        return;
    }

    cout << "IP address(es) of " << host << ":\n";
    for (addrinfo* p = res; p != nullptr; p = p->ai_next) {
        char ip[INET_ADDRSTRLEN];
        sockaddr_in* a = (sockaddr_in*)p->ai_addr;
        inet_ntop(AF_INET, &a->sin_addr, ip, sizeof(ip));
        cout << "  " << ip << endl;
    }
    freeaddrinfo(res);
}

// IP address -> URL (host name)
void ipToUrl(const string& ip) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    if (inet_pton(AF_INET, ip.c_str(), &a.sin_addr) != 1) {
        cout << "Invalid IP address.\n";
        return;
    }

    char host[NI_MAXHOST];
    int r = getnameinfo((sockaddr*)&a, sizeof(a), host, sizeof(host),
                        nullptr, 0, NI_NAMEREQD);
    if (r != 0) {
        cout << "No host name found: " << gai_strerror(r) << endl;
        return;
    }
    cout << "Host name of " << ip << " : " << host << endl;
}

int main() {
    while (true) {
        cout << "\n1. URL -> IP address\n2. IP address -> URL\n0. Exit\nEnter choice: ";
        int ch;
        cin >> ch;
        if (ch == 0) break;

        string s;
        if (ch == 1) {
            cout << "Enter URL (e.g. www.google.com): ";
            cin >> s;
            urlToIp(s);
        } else if (ch == 2) {
            cout << "Enter IP address: ";
            cin >> s;
            ipToUrl(s);
        } else {
            cout << "Invalid choice.\n";
        }
    }
    return 0;
}
