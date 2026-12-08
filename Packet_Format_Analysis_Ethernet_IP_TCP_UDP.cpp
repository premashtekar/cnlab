#include <iostream>
#include <iomanip>
#include <cstdlib>
#include <cstdio>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <linux/if_ether.h>
#include <netinet/ip.h>
#include <netinet/tcp.h>
#include <netinet/udp.h>
using namespace std;

void printMac(const unsigned char* m) {
    for (int i = 0; i < 6; i++) {
        cout << hex << setw(2) << setfill('0') << (int)m[i];
        if (i < 5) cout << ":";
    }
    cout << dec << setfill(' ');
}

int main(int argc, char* argv[]) {
    int count = (argc >= 2) ? atoi(argv[1]) : 10;     // how many packets to show

    int s = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (s < 0) {
        perror("socket (run with sudo)");
        return 1;
    }

    unsigned char buf[65536];
    int shown = 0;

    while (shown < count) {
        int n = recv(s, buf, sizeof(buf), 0);
        if (n <= 0) continue;

        ethhdr* eth = (ethhdr*)buf;
        if (ntohs(eth->h_proto) != ETH_P_IP) continue;   // only IPv4 packets

        shown++;
        cout << "\n================ Packet " << shown << " (" << n << " bytes) ================\n";

        // ---------- Ethernet ----------
        cout << "[Ethernet]\n  Destination MAC : "; printMac(eth->h_dest);
        cout << "\n  Source MAC      : ";           printMac(eth->h_source);
        cout << "\n  Type            : 0x" << hex << ntohs(eth->h_proto) << dec << " (IPv4)\n";

        // ---------- IP ----------
        iphdr* ip = (iphdr*)(buf + sizeof(ethhdr));
        int ipLen = ip->ihl * 4;
        char src[INET_ADDRSTRLEN], dst[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &ip->saddr, src, sizeof(src));
        inet_ntop(AF_INET, &ip->daddr, dst, sizeof(dst));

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

        unsigned char* l4 = buf + sizeof(ethhdr) + ipLen;

        // ---------- TCP ----------
        if (ip->protocol == IPPROTO_TCP) {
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
        // ---------- UDP ----------
        else if (ip->protocol == IPPROTO_UDP) {
            udphdr* u = (udphdr*)l4;
            cout << "[UDP]\n  Source port     : " << ntohs(u->source)
                 << "\n  Dest port       : " << ntohs(u->dest)
                 << "\n  Length          : " << ntohs(u->len)
                 << "\n  Checksum        : 0x" << hex << ntohs(u->check) << dec << "\n";
        }
        else {
            cout << "[Other protocol " << (int)ip->protocol << " (1 = ICMP)]\n";
        }
    }

    close(s);
    return 0;
}
