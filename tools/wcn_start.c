/*
 * wcn_start.c - P720S20 prototype: power on/off the Unisoc SC2355 WCN combo
 * (WiFi/BT/FM) through /dev/wcn_op. The kernel wcn_bsp driver downloads the
 * CP2 firmware from /odm/etc/firmware/wcnmodem.bin and registers wlan0 when
 * the WiFi subsystem comes up.
 *
 * usage: wcn_start <start|stop> [subsys]
 *   subsys: 0 = MARLIN (WiFi+BT+FM combo, default), 1 = GNSS, ...
 */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define WCN_IOC_START 0xff01
#define WCN_IOC_STOP  0xff02

int main(int argc, char **argv)
{
    int fd, cmd, subsys = 0, ret;

    if (argc < 2) {
        printf("usage: %s <start|stop> [subsys]\n", argv[0]);
        return 2;
    }
    if (strcmp(argv[1], "start") == 0)
        cmd = WCN_IOC_START;
    else if (strcmp(argv[1], "stop") == 0)
        cmd = WCN_IOC_STOP;
    else {
        printf("unknown op %s\n", argv[1]);
        return 2;
    }
    if (argc >= 3)
        subsys = atoi(argv[2]);

    fd = open("/dev/wcn_op", O_RDWR);
    if (fd < 0) {
        perror("open /dev/wcn_op");
        return 1;
    }
    ret = ioctl(fd, cmd, &subsys);
    printf("ioctl(%s, subsys=%d) = %d (%s)\n",
           argv[1], subsys, ret, ret ? strerror(ret) : "ok");
    close(fd);
    return ret == 0 ? 0 : 1;
}
