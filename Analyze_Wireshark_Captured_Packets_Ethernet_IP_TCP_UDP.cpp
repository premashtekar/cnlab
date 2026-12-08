// Packet format analyzer (Windows + Linux): reads a .pcap file saved from Wireshark and prints
// the Ethernet, IP, TCP and UDP header fields of the first packets, then a summary of all packets.
// No sockets, no admin rights and no OS-specific headers are needed.
//
// In Wireshark: File > Save As > choose "Wireshark/tcpdump/... - pcap" (NOT pcapng), e.g. capture.pcap
// Usage:  pcap_analyzer_summary.exe capture.pcap [packets_to_show]      (or just run it and answer the prompts)

#include <iostream>
#include <fstream>
#include <iomanip>
#include <vector>
#include <string>
#include <cstdlib>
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
        cout << hex << setw(2) << setfill('0') << (int)m[i];
        if (i < 5) cout << ":";
    }
    cout << dec << setfill(' ');
}

string ipStr(const unsigned char* p) {
    return to_string(p[0]) + "." + to_string(p[1]) + "." + to_string(p[2]) + "." + to_string(p[3]);
}

int main(int argc, char* argv[]) {
    string file;
    int limit = 5;                           // how many packets to show in detail (0 = all)
    if (argc >= 2) {
        file = argv[1];
        if (argc >= 3) limit = atoi(argv[2]);
    } else {
        cout << "pcap file name (e.g. capture.pcap): ";
        getline(cin, file);
        cout << "How many packets to show in detail (0 = all): ";
        cin >> limit;
    }

    ifstream f(file, ios::binary);
    if (!f) { cout << "Cannot open file.\n"; return 1; }

    // ---- pcap global header (24 bytes) ----
    unsigned char gh[24];
    if (!f.read((char*)gh, 24)) { cout << "File too short.\n"; return 1; }

    if (gh[0] == 0x0a && gh[1] == 0x0d) {
        cout << "This is a .pcapng file. In Wireshark use File > Save As and choose\n"
                "\"Wireshark/tcpdump/... - pcap\" as the file type.\n";
        return 1;
    }
    if (gh[0] == 0xd4 && gh[1] == 0xc3) littleEndian = true;        // usual case
    else if (gh[0] == 0x4d && gh[1] == 0x3c) littleEndian = true;   // pcap with nanosecond times
    else if (gh[0] == 0xa1 && gh[1] == 0xb2) littleEndian = false;
    else { cout << "Not a supported pcap file.\n"; return 1; }

    if (rd32(gh + 20) != 1) {
        cout << "Not an Ethernet capture (loopback captures have no Ethernet header).\n"
                "Capture on your Wi-Fi or Ethernet adapter between two machines instead.\n";
        return 1;
    }

    int total = 0, nIP = 0, nARP = 0, nOther = 0;
    int nTCP = 0, nUDP = 0, nICMP = 0;

    unsigned char rh[16];                                  // per-packet record header
    while (f.read((char*)rh, 16)) {
        unsigned int caplen = rd32(rh + 8);                // bytes saved for this packet
        unsigned int origlen = rd32(rh + 12);              // bytes on the wire
        if (caplen > (1u << 24)) break;                    // corrupt file
        vector<unsigned char> v(caplen);
        if (!f.read((char*)v.data(), caplen)) break;
        const unsigned char* pk = v.data();
        total++;
        bool show = (limit == 0 || total <= limit);

        if (caplen < 14) { nOther++; continue; }

        // ---------- Ethernet (14 bytes) ----------
        unsigned int type = be16(pk + 12);
        if (show) {
            cout << "\n=============== Packet " << total << " (" << origlen << " bytes) ===============\n";
            cout << "[Ethernet]\n  Destination MAC : "; printMac(pk);
            cout << "\n  Source MAC      : ";           printMac(pk + 6);
            cout << "\n  Type            : 0x" << hex << type << dec
                 << (type == 0x0800 ? " (IPv4)" : type == 0x0806 ? " (ARP)" :
                     type == 0x86DD ? " (IPv6)" : "") << "\n";
        }

        if (type == 0x0806) { nARP++; continue; }
        if (type != 0x0800) { nOther++; continue; }
        nIP++;

        // ---------- IP (20+ bytes, starts at byte 14) ----------
        if (caplen < 34) continue;
        int ihl = (pk[14] & 0x0F) * 4;                     // header length in bytes
        if (ihl < 20 || caplen < 14 + (unsigned)ihl) continue;
        int proto = pk[23];

        if (show) {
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
        }

        const unsigned char* l4 = pk + 14 + ihl;           // start of TCP/UDP header
        unsigned int left = caplen - 14 - ihl;             // bytes remaining

        // ---------- TCP (20+ bytes) ----------
        if (proto == 6) {
            nTCP++;
            if (show && left >= 20) {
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
        }
        // ---------- UDP (8 bytes) ----------
        else if (proto == 17) {
            nUDP++;
            if (show && left >= 8) {
                cout << "[UDP]\n  Source port     : " << be16(l4)
                     << "\n  Dest port       : " << be16(l4 + 2)
                     << "\n  Length          : " << be16(l4 + 4)
                     << "\n  Checksum        : 0x" << hex << be16(l4 + 6) << dec << "\n";
            }
        }
        else if (proto == 1) {
            nICMP++;
            if (show && left >= 2)
                cout << "[ICMP]\n  Type            : " << (int)l4[0]
                     << "\n  Code            : " << (int)l4[1] << "\n";
        }
    }

    cout << "\n=============== SUMMARY ===============\n"
         << "Total packets : " << total << "\n"
         << "IPv4          : " << nIP << "\n"
         << "  TCP         : " << nTCP << "\n"
         << "  UDP         : " << nUDP << "\n"
         << "  ICMP        : " << nICMP << "\n"
         << "ARP           : " << nARP << "\n"
         << "Other         : " << nOther << "\n";
    return 0;
}
