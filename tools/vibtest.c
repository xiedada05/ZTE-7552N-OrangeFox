/*
 * vibtest.c - P720S20 prototype for driving the UMP9620 vibrator from
 * userspace through the sc27xx FF_RUMBLE evdev device. This mirrors exactly
 * what tools/install_p720s20_vibration.py installs into minuitwrp/events.cpp.
 *
 * The fd and the uploaded effect id are kept for the process lifetime:
 * ff-core ties effect ownership to the file, so re-uploading with a stale
 * id on a fresh fd fails with EINVAL, and closing after play would erase
 * the effect before the motor has run. With a persistent fd, input
 * ff-memless stops the effect when replay.length expires and the driver
 * powers the LDO down.
 *
 * usage: vibtest <duration_ms> [<duration_ms> ...]
 */
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static const char *find_vibrator_node(void)
{
    static char node[64];
    DIR *dir = opendir("/dev/input");
    struct dirent *de;
    char name[128];
    int fd;

    if (!dir)
        return NULL;
    while ((de = readdir(dir)) != NULL) {
        if (strncmp(de->d_name, "event", 5) != 0)
            continue;
        snprintf(node, sizeof(node), "/dev/input/%s", de->d_name);
        fd = open(node, O_RDWR);
        if (fd < 0)
            continue;
        memset(name, 0, sizeof(name));
        if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) > 0 &&
            strcmp(name, "sc27xx:vibrator") == 0) {
            close(fd);
            closedir(dir);
            return node;
        }
        close(fd);
    }
    closedir(dir);
    return NULL;
}

static int vibrate_once(int timeout_ms)
{
    static int fd = -1;
    static int effect_id = -1;
    struct ff_effect effect;
    struct input_event play;

    if (fd < 0) {
        const char *node = find_vibrator_node();
        if (!node) {
            printf("sc27xx:vibrator not found under /dev/input\n");
            return -1;
        }
        printf("found %s\n", node);
        fd = open(node, O_RDWR);
        if (fd < 0) {
            perror("open");
            return -1;
        }
    }

    memset(&effect, 0, sizeof(effect));
    effect.type = FF_RUMBLE;
    effect.id = effect_id;      /* reuse the slot on the persistent fd */
    effect.u.rumble.strong_magnitude = 0xffff;
    effect.u.rumble.weak_magnitude = 0xffff;
    effect.replay.length = timeout_ms;
    if (ioctl(fd, EVIOCSFF, &effect) < 0) {
        perror("EVIOCSFF");
        return -1;
    }
    effect_id = effect.id;

    memset(&play, 0, sizeof(play));
    play.type = EV_FF;
    play.code = effect.id;
    play.value = 1;
    if (write(fd, &play, sizeof(play)) != sizeof(play)) {
        perror("write EV_FF");
        return -1;
    }
    printf("played %d ms (effect id %d), fd stays open\n", timeout_ms, effect.id);
    return 0;
}

int main(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        if (vibrate_once(atoi(argv[i])) < 0)
            return 1;
        sleep(1);
    }
    return 0;
}
