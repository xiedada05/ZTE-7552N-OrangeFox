/*
 * wpa_ctl.c - minimal wpa_ctrl client for the P720S20 recovery prototype.
 * Talks the wpa_supplicant UNIX-socket control protocol directly, so no
 * wpa_cli binary is needed in the recovery ramdisk.
 *
 * usage:
 *   wpa_ctl <status|scan|results|networks|select <id>|reattach|ping>
 * control socket dir defaults to /tmp/wpa_sockets, interface wlan0.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define CTRL_DIR "/tmp/wpa_sockets"
#define IFNAME   "wlan0"

static int ctrl_open(void)
{
    struct sockaddr_un addr, from;
    socklen_t fromlen = sizeof(from);
    int sock, ret;
    char path[128], reply[16];

    sock = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (sock < 0) { perror("socket"); return -1; }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s/%s", CTRL_DIR, IFNAME);
    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect ctrl");
        close(sock);
        return -1;
    }
    /* bind a unique client socket so replies can come back */
    memset(&from, 0, sizeof(from));
    from.sun_family = AF_UNIX;
    for (int i = 0; i < 64; i++) {
        snprintf(path, sizeof(path), "%s/client%d", CTRL_DIR, getpid() ^ i);
        unlink(path);
        strcpy(from.sun_path, path);
        if (bind(sock, (struct sockaddr *)&from, sizeof(from)) == 0)
            break;
    }
    /* wpa_ctrl needs a per-connection identity: use ATTACH-less request mode */
    ret = send(sock, "PING", 4, 0);
    ret = recvfrom(sock, reply, sizeof(reply) - 1, 0,
                   (struct sockaddr *)&from, &fromlen);
    if (ret <= 0 || strncmp(reply, "PONG", 4) != 0) {
        fprintf(stderr, "ctrl handshake failed (%d)\n", ret);
        close(sock);
        return -1;
    }
    return sock;
}

static int ctrl_cmd(int sock, const char *cmd, char *buf, int buflen)
{
    struct sockaddr_un from;
    socklen_t fromlen = sizeof(from);
    int ret = send(sock, cmd, strlen(cmd), 0);
    if (ret < 0) { perror("send"); return -1; }
    ret = recvfrom(sock, buf, buflen - 1, 0,
                   (struct sockaddr *)&from, &fromlen);
    if (ret < 0) { perror("recv"); return -1; }
    buf[ret] = '\0';
    return ret;
}

int main(int argc, char **argv)
{
    char buf[16384];
    int sock;

    if (argc < 2) {
        printf("usage: %s <status|scan|results|networks|select <id>|reassoc>\n", argv[0]);
        return 2;
    }
    sock = ctrl_open();
    if (sock < 0) return 1;

    if (strcmp(argv[1], "status") == 0)
        ctrl_cmd(sock, "STATUS", buf, sizeof(buf));
    else if (strcmp(argv[1], "scan") == 0)
        ctrl_cmd(sock, "SCAN", buf, sizeof(buf));
    else if (strcmp(argv[1], "results") == 0)
        ctrl_cmd(sock, "SCAN_RESULTS", buf, sizeof(buf));
    else if (strcmp(argv[1], "networks") == 0)
        ctrl_cmd(sock, "LIST_NETWORKS", buf, sizeof(buf));
    else if (strcmp(argv[1], "select") == 0 && argc >= 3) {
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "SELECT_NETWORK %s", argv[2]);
        ctrl_cmd(sock, cmd, buf, sizeof(buf));
        ctrl_cmd(sock, "REASSOCIATE", buf, sizeof(buf));
    } else if (strcmp(argv[1], "reassoc") == 0)
        ctrl_cmd(sock, "REASSOCIATE", buf, sizeof(buf));
    else {
        fprintf(stderr, "unknown op %s\n", argv[1]);
        close(sock);
        return 2;
    }
    printf("%s\n", buf);
    close(sock);
    return 0;
}
