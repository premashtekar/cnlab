// Packet format analyzer: reads a .pcap file saved from Wireshark and prints
// the Ethernet, IP, TCP and UDP header fields of each packet.
// Works on Windows and Linux (no sockets, no admin rights, no OS-specific headers).
//
// In Wireshark: File > Save As > choose "Wireshark/tcpdump/... - pcap" (NOT pcapng), e.g. capture.pcap

#include <iostream>
#include <fstream>
#include <iomanip>
#include <vector>
#include <string>
using namespace std;

bool littleEndian = true;                    // byte order of the .pcap file itself

// numbers inside the pcap file's own headers (depends on the file)
unsigned int rd32(const unsigned char* p) {
    if (littleEndian) return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24);
    return ((unsigned)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}
// numbers inside network packets are always big-endian
unsigned int be16(const unsigned char* p) { return (p[0] << 8) | p[1]; }
unsigned int be32(const unsigned char* p) {
    return ((unsigned)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}

void printMac(const unsigned char* m) {
    for (int i = 0; i < 6; i++) {
        cout << hex << setw(2) << setfill('0') << (int)m[i] << (i < 5 ? ":" : "");
    }
    cout << dec << setfill(' ');
}

string ipStr(const unsigned char* p) {
    return to_string(p[0]) + "." + to_string(p[1]) + "." + to_string(p[2]) + "." + to_string(p[3]);
}

int main() {
    string file;
    int count;
    cout << "pcap file name (e.g. capture.pcap): ";
    getline(cin, file);
    cout << "How many packets to show (0 = all): ";
    cin >> count;

    ifstream f(file, ios::binary);
    if (!f) { cout << "Cannot open file.\n"; return 1; }

    // ---- pcap global header (24 bytes) ----
    unsigned char gh[24];
    if (!f.read((char*)gh, 24)) { cout << "File too short.\n"; return 1; }

    if (gh[0] == 0x0a && gh[1] == 0x0d) {
        cout << "This is a pcapng file. In Wireshark use File > Save As and pick the 'pcap' format.\n";
        return 1;
    }
    if (gh[0] == 0xd4 && gh[1] == 0xc3) littleEndian = true;        // usual case
    else if (gh[0] == 0x4d && gh[1] == 0x3c) littleEndian = true;   // pcap with nanosecond times
    else if (gh[0] == 0xa1 && gh[1] == 0xb2) littleEndian = false;
    else { cout << "Not a pcap file.\n"; return 1; }

    if (rd32(gh + 20) != 1) cout << "Warning: link type is not Ethernet, output may be wrong.\n";

    // ---- go through the packets ----
    int number = 0;
    unsigned char rh[16];                                  // per-packet record header
    while ((count == 0 || number < count) && f.read((char*)rh, 16)) {
        unsigned int len = rd32(rh + 8);                   // bytes saved for this packet
        vector<unsigned char> v(len);
        if (!f.read((char*)v.data(), len)) break;
        const unsigned char* pk = v.data();
        number++;

        cout << "\n================ Packet " << number << " (" << len << " bytes) ================\n";
        if (len < 14) { cout << "Too short for Ethernet.\n"; continue; }

        // ---------- Ethernet (14 bytes) ----------
        unsigned int type = be16(pk + 12);
        cout << "[Ethernet]\n  Destination MAC : "; printMac(pk);
        cout << "\n  Source MAC      : ";           printMac(pk + 6);
        cout << "\n  Type            : 0x" << hex << type << dec;
        if (type == 0x0800) cout << " (IPv4)\n";
        else if (type == 0x0806) { cout << " (ARP)\n"; continue; }
        else if (type == 0x86DD) { cout << " (IPv6)\n"; continue; }
        else { cout << " (other)\n"; continue; }

        // ---------- IP (20+ bytes, starts at byte 14) ----------
        if (len < 34) continue;
        int ihl = (pk[14] & 0x0F) * 4;                     // header length in bytes
        int proto = pk[23];
        cout << "[IP]\n  Version         : " << (pk[14] >> 4)
             << "\n  Header length   : " << ihl << " bytes"
             << "\n  TOS             : " << (int)pk[15]
             << "\n  Total length    : " << be16(pk + 16)
             << "\n  Identification  : " << be16(pk + 18)
             << "\n  Flags           : " << ((pk[20] & 0x40) ? "DF " : "") << ((pk[20] & 0x20) ? "MF" : "")
             << "\n  Fragment offset : " << (be16(pk + 20) & 0x1FFF)
             << "\n  TTL             : " << (int)pk[22]
             << "\n  Protocol        : " << proto
             << (proto == 6 ? " (TCP)" : proto == 17 ? " (UDP)" : proto == 1 ? " (ICMP)" : "")
             << "\n  Header checksum : 0x" << hex << be16(pk + 24) << dec
             << "\n  Source IP       : " << ipStr(pk + 26)
             << "\n  Destination IP  : " << ipStr(pk + 30) << "\n";

        const unsigned char* l4 = pk + 14 + ihl;           // start of TCP/UDP header
        unsigned int left = len - 14 - ihl;                // bytes remaining

        // ---------- TCP (20+ bytes) ----------
        if (proto == 6 && left >= 20) {
            int fl = l4[13];
            cout << "[TCP]\n  Source port     : " << be16(l4)
                 << "\n  Dest port       : " << be16(l4 + 2)
                 << "\n  Sequence number : " << be32(l4 + 4)
                 << "\n  Ack number      : " << be32(l4 + 8)
                 << "\n  Header length   : " << (l4[12] >> 4) * 4 << " bytes"
                 << "\n  Flags           : "
                 << ((fl & 0x02) ? "SYN " : "") << ((fl & 0x10) ? "ACK " : "")
                 << ((fl & 0x01) ? "FIN " : "") << ((fl & 0x04) ? "RST " : "")
                 << ((fl & 0x08) ? "PSH " : "") << ((fl & 0x20) ? "URG " : "")
                 << "\n  Window size     : " << be16(l4 + 14)
                 << "\n  Checksum        : 0x" << hex << be16(l4 + 16) << dec << "\n";
        }
        // ---------- UDP (8 bytes) ----------
        else if (proto == 17 && left >= 8) {
            cout << "[UDP]\n  Source port     : " << be16(l4)
                 << "\n  Dest port       : " << be16(l4 + 2)
                 << "\n  Length          : " << be16(l4 + 4)
                 << "\n  Checksum        : 0x" << hex << be16(l4 + 6) << dec << "\n";
        }
        else if (proto == 1 && left >= 2) {
            cout << "[ICMP]\n  Type            : " << (int)l4[0]
                 << "\n  Code            : " << (int)l4[1] << "\n";
        }
    }

    cout << "\nDone. " << number << " packets read.\n";
    return 0;
}
