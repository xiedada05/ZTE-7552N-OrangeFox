/*
 * pktsniff.c - ultra-minimal AF_PACKET sniffer for the recovery prototype:
 * prints a line per IPv4/UDP/ARP frame seen on the interface, highlighting
 * DHCP (UDP 67<->68) traffic with its BOOTP op/xid.
 *
 * usage: pktsniff <interface> <seconds>
 */
#include <arpa/inet.h>
#include <linux/if.h>
#include <linux/if_ether.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    const char *ifname = argc > 1 ? argv[1] : "wlan0";
    int seconds = argc > 2 ? atoi(argv[2]) : 15;
    struct sockaddr_ll sll = {0};
    unsigned char buf[2048];
    int sock = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (sock < 0) { perror("AF_PACKET"); return 1; }

    sll.sll_family = AF_PACKET;
    sll.sll_protocol = htons(ETH_P_ALL);
    sll.sll_ifindex = if_nametoindex(ifname);
    if (!sll.sll_ifindex) { perror("if_nametoindex"); return 1; }
    if (bind(sock, (struct sockaddr *)&sll, sizeof(sll)) < 0) {
        perror("bind");
        return 1;
    }
    struct timeval tv = { seconds, 0 };
    if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0)
        perror("SO_RCVTIMEO");
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("sniffing %s for %ds\n", ifname, seconds);

    int n;
    while ((n = recv(sock, buf, sizeof(buf), 0)) > 0) {
        if (n < 34) continue;
        unsigned short etype = (buf[12] << 8) | buf[13];
        if (etype == 0x0806 && n >= 42) {
            printf("ARP op=%u spa=%u.%u.%u.%u tpa=%u.%u.%u.%u\n",
                   (buf[21] << 8) | buf[22],
                   buf[28], buf[29], buf[30], buf[31],
                   buf[38], buf[39], buf[40], buf[41]);
            continue;
        }
        if (etype != 0x0800) { printf("etype=0x%04x len=%d\n", etype, n); continue; }
        if ((buf[23] & 0x1f) != 17) { /* not UDP */
            printf("IP proto=%u len=%d\n", buf[23], n);
            continue;
        }
        int ihl = (buf[14] & 0xf) * 4;
        unsigned char *udp = buf + 14 + ihl;
        int sp = (udp[0] << 8) | udp[1], dp = (udp[2] << 8) | udp[3];
        if ((sp == 67 || sp == 68 || dp == 67 || dp == 68) && n >= 14 + ihl + 8 + 240) {
            unsigned char *b = udp + 8;
            printf("DHCP op=%u xid=%08x chaddr=%02x%02x%02x%02x%02x%02x opt53=%u len=%d\n",
                   b[0], (b[4] << 24) | (b[5] << 16) | (b[6] << 8) | b[7],
                   b[28], b[29], b[30], b[31], b[32], b[33],
                   b[240] == 53 && b[241] == 1 ? b[242] : 0, n);
            printf("   yiaddr=%u.%u.%u.%u siaddr=%u.%u.%u.%u\n",
                   b[16], b[17], b[18], b[19], b[20], b[21], b[22], b[23]);
        } else {
            printf("UDP %d->%d len=%d\n", sp, dp, n);
        }
    }
    printf("sniff done\n");
    return 0;
}
