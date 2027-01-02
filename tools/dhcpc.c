/*
 * dhcpc.c - minimal DHCP client for the P720S20 recovery prototype.
 *
 * Discovers a DHCP server on the given interface, requests a lease, configures
 * the interface address/netmask, installs a default route and prints the
 * result as shell-exportable KEY=VALUE lines.
 *
 * usage: dhcpc <interface> [timeout_seconds]
 * output: IP=x.x.x.x MASK=x.x.x.x GW=x.x.x.x DNS1=x.x.x.x DNS=x.x.x.x,...
 */
#include <arpa/inet.h>
#include <linux/if.h>
#include <linux/route.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#define DHCP_SERVER_PORT 67
#define DHCP_CLIENT_PORT 68
#define DHCP_MAGIC 0x63825363

/* DHCP packet: fixed 236-byte head + up to 312 bytes of options */
struct dhcp_pkt {
    unsigned char op, htype, hlen, hops;
    unsigned int xid;
    unsigned short secs, flags;
    unsigned char ciaddr[4], yiaddr[4], siaddr[4], giaddr[4];
    unsigned char chaddr[16], sname[64], file[128];
    unsigned int magic;
    unsigned char options[312];
};

struct lease {
    unsigned char ip[4], mask[4], gw[4];
    unsigned char dns[8][4];
    int dns_cnt;
};

static const unsigned char bcast[4] = {255, 255, 255, 255};
static const unsigned char any[4] = {0, 0, 0, 0};

static void put32(unsigned char *p, unsigned int v) { memcpy(p, &v, 4); }

static int get_mac(int sock, const char *ifname, unsigned char *mac)
{
    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname, IFNAMSIZ - 1);
    if (ioctl(sock, SIOCGIFHWADDR, &ifr) < 0)
        return -1;
    memcpy(mac, ifr.ifr_hwaddr.sa_data, 6);
    return 0;
}

/* options: msg_type(53) [+ requested ip(50) + server id(54)] + host name + end */
static int build_pkt(struct dhcp_pkt *p, unsigned char *mac, unsigned int xid,
                     unsigned char msg, const unsigned char *req_ip,
                     const unsigned char *srv_id)
{
    unsigned char *o;
    memset(p, 0, sizeof(*p));
    p->op = 1;
    p->htype = 1;
    p->hlen = 6;
    p->xid = xid;
    p->flags = htons(0x8000);           /* broadcast flag */
    memcpy(p->chaddr, mac, 6);
    p->magic = htonl(DHCP_MAGIC);
    o = p->options;
    *o++ = 53; *o++ = 1; *o++ = msg;
    if (req_ip) { *o++ = 50; *o++ = 4; memcpy(o, req_ip, 4); o += 4; }
    if (srv_id) { *o++ = 54; *o++ = 4; memcpy(o, srv_id, 4); o += 4; }
    *o++ = 12; *o++ = 8; memcpy(o, "recovery", 8); o += 8;
    *o++ = 55; *o++ = 4; *o++ = 1; *o++ = 3; *o++ = 6; *o++ = 51;
    *o++ = 255;
    return (int)(o - p->options);
}

/* returns option length, fills value into out (max 64), NULL if absent */
static const unsigned char *get_opt(struct dhcp_pkt *p, int len, unsigned char code)
{
    const unsigned char *o = p->options, *end = p->options + len;
    while (o < end && *o != 255) {
        if (*o == 0) { o++; continue; }
        if (o + 1 >= end) break;
        if (*o == code && o + 1 + o[1] <= end)
            return o + 2;
        o += 2 + o[1];
    }
    return NULL;
}

static int recv_reply(int sock, unsigned int xid, unsigned char want,
                      struct dhcp_pkt *p, int timeout_ms)
{
    struct timeval tv = { timeout_ms / 1000, (timeout_ms % 1000) * 1000 };
    int n;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    while ((n = recv(sock, p, sizeof(*p), 0)) > (int)(236 + 4)) {
        unsigned int rxid;
        memcpy(&rxid, &p->xid, 4);
        if (rxid != xid || p->op != 2)
            continue;
        if (p->options[0] == 53 && p->options[2] == want)
            return n;
    }
    return -1;
}

static int ifconf(const char *ifname, struct lease *l)
{
    struct ifreq ifr;
    struct sockaddr_in *sin;
    struct rtentry rt;
    int sock = socket(AF_INET, SOCK_DGRAM, 0), ret = 0;
    char ip[16], mask[16], gw[16];

    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname, IFNAMSIZ - 1);
    sin = (struct sockaddr_in *)&ifr.ifr_addr;
    sin->sin_family = AF_INET;
    memcpy(&sin->sin_addr.s_addr, l->ip, 4);
    if (ioctl(sock, SIOCSIFADDR, &ifr) < 0) ret = -1;
    memcpy(&sin->sin_addr.s_addr, l->mask, 4);
    if (ioctl(sock, SIOCSIFNETMASK, &ifr) < 0) ret = -1;

    memset(&rt, 0, sizeof(rt));
    sin = (struct sockaddr_in *)&rt.rt_dst;
    sin->sin_family = AF_INET;
    sin = (struct sockaddr_in *)&rt.rt_genmask;
    sin->sin_family = AF_INET;
    sin = (struct sockaddr_in *)&rt.rt_gateway;
    sin->sin_family = AF_INET;
    memcpy(&sin->sin_addr.s_addr, l->gw, 4);
    rt.rt_flags = RTF_UP | RTF_GATEWAY;
    if (ioctl(sock, SIOCADDRT, &rt) < 0) ret = -1;

    inet_ntop(AF_INET, l->ip, ip, sizeof(ip));
    inet_ntop(AF_INET, l->mask, mask, sizeof(mask));
    inet_ntop(AF_INET, l->gw, gw, sizeof(gw));
    printf("IP=%s\nMASK=%s\nGW=%s\n", ip, mask, gw);
    for (int i = 0; i < l->dns_cnt; i++) {
        char d[16];
        inet_ntop(AF_INET, l->dns[i], d, sizeof(d));
        printf("DNS%d=%s\n", i + 1, d);
    }
    close(sock);
    return ret;
}

int main(int argc, char **argv)
{
    const char *ifname = argc > 1 ? argv[1] : "wlan0";
    int timeout_s = argc > 2 ? atoi(argv[2]) : 15;
    int sock, n, optlen, have_offer = 0;
    unsigned int xid = 0x52300000 | (getpid() & 0xffff);
    unsigned char mac[6];
    struct dhcp_pkt pkt, rx;
    struct lease l = {{0}};
    struct sockaddr_in srv = {0};
    const unsigned char *v;

    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) { perror("socket"); return 1; }
    int on = 1;
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &on, sizeof(on));
    setsockopt(sock, SOL_SOCKET, SO_BINDTODEVICE, ifname, strlen(ifname));
    /* DHCP servers always reply to client port 68 */
    struct sockaddr_in cl = {0};
    cl.sin_family = AF_INET;
    cl.sin_port = htons(DHCP_CLIENT_PORT);
    cl.sin_addr.s_addr = INADDR_ANY;
    if (bind(sock, (struct sockaddr *)&cl, sizeof(cl)) < 0) {
        perror("bind 68");
        return 1;
    }

    if (get_mac(sock, ifname, mac) < 0) { perror("mac"); return 1; }
    printf("mac=%02x:%02x:%02x:%02x:%02x:%02x if=%s\n",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5], ifname);

    srv.sin_family = AF_INET;
    srv.sin_port = htons(DHCP_SERVER_PORT);
    srv.sin_addr.s_addr = INADDR_BROADCAST;

    memset(&l, 0, sizeof(l));
    for (int attempt = 0; attempt < 4 && !have_offer; attempt++) {
        optlen = build_pkt(&pkt, mac, xid, 1 /*DISCOVER*/, NULL, NULL);
        n = sendto(sock, &pkt, 236 + optlen, 0,
                   (struct sockaddr *)&srv, sizeof(srv));
        if (n < 0) { perror("send DISCOVER"); }
        if (recv_reply(sock, xid, 2 /*OFFER*/, &rx, timeout_s * 1000) > 0) {
            memcpy(l.ip, rx.yiaddr, 4);
            if ((v = get_opt(&rx, n, 54))) memcpy(l.gw, v, 4); /* server id */
            have_offer = 1;
        }
    }
    if (!have_offer) { printf("no OFFER\n"); return 1; }

    for (int attempt = 0; attempt < 3; attempt++) {
        optlen = build_pkt(&pkt, mac, xid, 3 /*REQUEST*/, l.ip, l.gw);
        sendto(sock, &pkt, 236 + optlen, 0,
               (struct sockaddr *)&srv, sizeof(srv));
        n = recv_reply(sock, xid, 5 /*ACK*/, &rx, timeout_s * 1000);
        if (n > 0) {
            memcpy(l.ip, rx.yiaddr, 4);
            if ((v = get_opt(&rx, n, 1)) && v[-1] == 4) memcpy(l.mask, v, 4);
            if ((v = get_opt(&rx, n, 3)) && v[-1] == 4) memcpy(l.gw, v, 4);
            for (l.dns_cnt = 0; l.dns_cnt < 8; l.dns_cnt++) {
                if (!(v = get_opt(&rx, n, 6)) || v[-1] < 4 * (l.dns_cnt + 1))
                    break;
                memcpy(l.dns[l.dns_cnt], v + 4 * l.dns_cnt, 4);
            }
            if (ifconf(ifname, &l) == 0)
                return 0;
            return 1;
        }
    }
    printf("no ACK\n");
    return 1;
}
