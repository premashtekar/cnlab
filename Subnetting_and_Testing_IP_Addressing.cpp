#include <iostream>
#include <string>
#include <cstdint>
#include <cstdio>
using namespace std;

// "192.168.10.0" -> 32-bit number
bool parseIP(const string& s, uint32_t& ip) {
    int a, b, c, d;
    char extra;
    if (sscanf(s.c_str(), "%d.%d.%d.%d%c", &a, &b, &c, &d, &extra) != 4) return false;
    if (a < 0 || a > 255 || b < 0 || b > 255 || c < 0 || c > 255 || d < 0 || d > 255) return false;
    ip = ((uint32_t)a << 24) | (b << 16) | (c << 8) | d;
    return true;
}

// 32-bit number -> "192.168.10.0"
string toStr(uint32_t ip) {
    return to_string(ip >> 24) + "." + to_string((ip >> 16) & 255) + "." +
           to_string((ip >> 8) & 255) + "." + to_string(ip & 255);
}

uint32_t maskOf(int prefix) {
    return prefix == 0 ? 0 : (0xFFFFFFFFu << (32 - prefix));
}

char ipClass(uint32_t ip) {
    int first = ip >> 24;
    if (first < 128) return 'A';
    if (first < 192) return 'B';
    if (first < 224) return 'C';
    if (first < 240) return 'D';
    return 'E';
}

// ---------- 1. divide a network into subnets ----------
void makeSubnets() {
    string s;
    int prefix, needed;
    uint32_t ip;

    cout << "Enter network IP (e.g. 192.168.10.0): ";
    cin >> s;
    if (!parseIP(s, ip)) { cout << "Invalid IP address.\n"; return; }
    cout << "Enter prefix length (e.g. 24)       : ";
    cin >> prefix;
    cout << "Enter number of subnets needed      : ";
    cin >> needed;

    if (prefix < 1 || prefix > 30 || needed < 1) { cout << "Invalid input.\n"; return; }

    int bits = 0;                                   // bits borrowed from host part
    while ((1 << bits) < needed) bits++;
    int newPrefix = prefix + bits;
    if (newPrefix > 30) { cout << "Not enough host bits for that many subnets.\n"; return; }

    uint32_t base = ip & maskOf(prefix);
    uint32_t size = 1u << (32 - newPrefix);         // addresses per subnet
    int count = 1 << bits;                          // subnets created

    cout << "\nClass " << ipClass(ip) << " network " << toStr(base) << "/" << prefix << "\n";
    cout << "Borrowed bits       : " << bits << "\n";
    cout << "New prefix          : /" << newPrefix << "\n";
    cout << "Subnet mask         : " << toStr(maskOf(newPrefix)) << "\n";
    cout << "Number of subnets   : " << count << "\n";
    cout << "Usable hosts/subnet : " << size - 2 << "\n\n";

    cout << "Subnet\tNetwork address\tFirst host\tLast host\tBroadcast\n";
    for (int i = 0; i < count; i++) {
        uint32_t net = base + i * size;
        cout << i + 1 << "\t" << toStr(net) << "/" << newPrefix << "\t"
             << toStr(net + 1) << "\t" << toStr(net + size - 2) << "\t"
             << toStr(net + size - 1) << "\n";
    }
}

// ---------- 2. test an addressing scheme ----------
void testAddresses() {
    string s1, s2;
    int prefix;
    uint32_t a, b;

    cout << "Enter first host IP : ";  cin >> s1;
    cout << "Enter second host IP: ";  cin >> s2;
    cout << "Enter prefix length : ";  cin >> prefix;

    if (!parseIP(s1, a) || !parseIP(s2, b) || prefix < 1 || prefix > 30) {
        cout << "Invalid input.\n";
        return;
    }

    uint32_t m = maskOf(prefix);
    uint32_t netA = a & m, netB = b & m;

    cout << "\nSubnet mask      : " << toStr(m) << "\n";
    cout << s1 << " -> network " << toStr(netA) << ", broadcast " << toStr(netA | ~m) << "\n";
    cout << s2 << " -> network " << toStr(netB) << ", broadcast " << toStr(netB | ~m) << "\n";

    if (a == netA || a == (netA | ~m)) cout << s1 << " is NOT a valid host address (network/broadcast).\n";
    if (b == netB || b == (netB | ~m)) cout << s2 << " is NOT a valid host address (network/broadcast).\n";

    if (netA == netB) cout << "Result: SAME subnet, the hosts can talk directly.\n";
    else              cout << "Result: DIFFERENT subnets, a router is needed.\n";
}

int main() {
    while (true) {
        cout << "\n1. Divide a network into subnets\n2. Test two IP addresses\n0. Exit\nEnter choice: ";
        int ch;
        cin >> ch;
        if (ch == 0) break;
        if (ch == 1) makeSubnets();
        else if (ch == 2) testAddresses();
        else cout << "Invalid choice.\n";
    }
    return 0;
}
