#include <iostream>
#include <fstream>
#include <vector>
#include <iomanip>
#include <cstdint>
#include <cstdlib>
#include <arpa/inet.h>
#include <linux/if_ether.h>
#include <netinet/ip.h>
#include <netinet/tcp.h>
#include <netinet/udp.h>
using namespace std;

// classic pcap file layout (what Wireshark saves as "pcap")
struct PcapGlobal {
    uint32_t magic;
    uint16_t vmajor, vminor;
    int32_t  zone;
    uint32_t sigfigs, snaplen, network;
};
struct PcapPacket {
    uint32_t sec, usec, caplen, origlen;
};

void printMac(const unsigned char* m) {
    for (int i = 0; i < 6; i++) {
        cout << hex << setw(2) << setfill('0') << (int)m[i];
        if (i < 5) cout << ":";
    }
    cout << dec << setfill(' ');
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "Usage: " << argv[0] << " <file.pcap> [packets_to_show]\n";
        return 1;
    }
    int limit = (argc >= 3) ? atoi(argv[2]) : 5;

    ifstream f(argv[1], ios::binary);
    if (!f) { cout << "Cannot open file.\n"; return 1; }

    PcapGlobal g;
    f.read((char*)&g, sizeof(g));
    if (g.magic == 0x0A0D0D0A) {
        cout << "This is a .pcapng file. In Wireshark use File > Save As and choose\n"
                "\"Wireshark/tcpdump/... - pcap\" as the file type.\n";
        return 1;
    }
    if (g.magic != 0xa1b2c3d4 && g.magic != 0xa1b23c4d) {
        cout << "Not a supported pcap file.\n";
        return 1;
    }
    if (g.network != 1) { cout << "Not an Ethernet (wired) capture.\n"; return 1; }

    int total = 0, nIP = 0, nARP = 0, nOther = 0;
    int nTCP = 0, nUDP = 0, nICMP = 0;

    PcapPacket ph;
    while (f.read((char*)&ph, sizeof(ph))) {
        vector<unsigned char> d(ph.caplen);
        f.read((char*)d.data(), ph.caplen);
        total++;
        bool show = (total <= limit);

        if (ph.caplen < sizeof(ethhdr)) continue;
        ethhdr* eth = (ethhdr*)d.data();
        int type = ntohs(eth->h_proto);

        // ---------- Ethernet ----------
        if (show) {
            cout << "\n=============== Packet " << total << " (" << ph.origlen << " bytes) ===============\n";
            cout << "[Ethernet]\n  Destination MAC : "; printMac(eth->h_dest);
            cout << "\n  Source MAC      : ";           printMac(eth->h_source);
            cout << "\n  Type            : 0x" << hex << type << dec
                 << (type == 0x0800 ? " (IPv4)" : type == 0x0806 ? " (ARP)" :
                     type == 0x86DD ? " (IPv6)" : "") << "\n";
        }

        if (type == 0x0806) { nARP++; continue; }
        if (type != 0x0800) { nOther++; continue; }
        nIP++;

        // ---------- IP ----------
        if (ph.caplen < sizeof(ethhdr) + 20) continue;
        iphdr* ip = (iphdr*)(d.data() + sizeof(ethhdr));
        int ipLen = ip->ihl * 4;
        if (ipLen < 20 || ph.caplen < sizeof(ethhdr) + ipLen) continue;

        char src[INET_ADDRSTRLEN], dst[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &ip->saddr, src, sizeof(src));
        inet_ntop(AF_INET, &ip->daddr, dst, sizeof(dst));

        if (show) {
            cout << "[IP]\n  Version         : " << (int)ip->version
                 << "\n  Header length   : " << ipLen << " bytes"
                 << "\n  TOS             : " << (int)ip->tos
                 << "\n  Total length    : " << ntohs(ip->tot_len)
                 << "\n  Identification  : " << ntohs(ip->id)
                 << "\n  Flags+Frag off  : 0x" << hex << ntohs(ip->frag_off) << dec
                 << "\n  TTL             : " << (int)ip->ttl
                 << "\n  Protocol        : " << (int)ip->protocol
                 << "\n  Header checksum : 0x" << hex << ntohs(ip->check) << dec
                 << "\n  Source IP       : " << src
                 << "\n  Destination IP  : " << dst << "\n";
        }

        unsigned char* l4 = d.data() + sizeof(ethhdr) + ipLen;
        size_t l4room = ph.caplen - sizeof(ethhdr) - ipLen;

        // ---------- TCP ----------
        if (ip->protocol == IPPROTO_TCP) {
            nTCP++;
            if (show && l4room >= sizeof(tcphdr)) {
                tcphdr* t = (tcphdr*)l4;
                cout << "[TCP]\n  Source port     : " << ntohs(t->source)
                     << "\n  Dest port       : " << ntohs(t->dest)
                     << "\n  Sequence number : " << ntohl(t->seq)
                     << "\n  Ack number      : " << ntohl(t->ack_seq)
                     << "\n  Header length   : " << t->doff * 4 << " bytes"
                     << "\n  Flags           : "
                     << (t->syn ? "SYN " : "") << (t->ack ? "ACK " : "")
                     << (t->fin ? "FIN " : "") << (t->rst ? "RST " : "")
                     << (t->psh ? "PSH " : "") << (t->urg ? "URG " : "")
                     << "\n  Window size     : " << ntohs(t->window)
                     << "\n  Checksum        : 0x" << hex << ntohs(t->check) << dec << "\n";
            }
        }
        // ---------- UDP ----------
        else if (ip->protocol == IPPROTO_UDP) {
            nUDP++;
            if (show && l4room >= sizeof(udphdr)) {
                udphdr* u = (udphdr*)l4;
                cout << "[UDP]\n  Source port     : " << ntohs(u->source)
                     << "\n  Dest port       : " << ntohs(u->dest)
                     << "\n  Length          : " << ntohs(u->len)
                     << "\n  Checksum        : 0x" << hex << ntohs(u->check) << dec << "\n";
            }
        }
        else if (ip->protocol == IPPROTO_ICMP) {
            nICMP++;
            if (show) cout << "[ICMP packet]\n";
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
