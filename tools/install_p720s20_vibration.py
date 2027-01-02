#!/usr/bin/env python3
"""Drive the P720S20 vibrator through its FF_RUMBLE evdev device.

OrangeFox's vibrate() only knows sysfs nodes (/sys/class/timed_output/
vibrator/enable or an LED-class vibrator), none of which exist on this
device. The UMP9620 vibrator is bound to drivers/input/misc/sc27xx-vibra.c,
which exposes an FF_RUMBLE input device named "sc27xx:vibrator" - the same
interface the stock MyOS vibrator HAL drives.

The driver only implements on/off (any non-zero magnitude powers the LDO),
so the requested duration becomes the FF effect's replay length and input
ff-memless powers the motor down when it expires - which is also how the
stock ROM fakes intensity, through vibration length.

One fd and one uploaded effect id are kept for the process lifetime:
ff-core ties effect ownership to the file, so re-uploading with a stale id
on a fresh fd fails with EINVAL, and closing right after play erases the
effect before the motor has run.
"""
import sys
from pathlib import Path

OLD = """#ifndef TW_NO_HAPTICS
#ifndef TW_HAPTICS_TSPDRV
int vibrate(int timeout_ms)
{
    if (timeout_ms > 10000) timeout_ms = 1000;
    char tout[6];
    sprintf(tout, "%i", timeout_ms);

#ifdef USE_QTI_HAPTICS
"""

NEW = """#ifndef TW_NO_HAPTICS
#ifndef TW_HAPTICS_TSPDRV
/* P720S20 vibrator: the UMP9620 motor hangs off an FF_RUMBLE evdev device
 * (sc27xx:vibrator), not a timed_output node. Keep one fd and one uploaded
 * effect for the process lifetime: ff-core ties effect ownership to the
 * file, so re-uploading with a stale id on a fresh fd fails with EINVAL,
 * and closing right after play erases the effect before the motor has run.
 * With a persistent fd, input ff-memless stops the effect when
 * replay.length expires and the driver powers the LDO down. */
static const char *vibrator_event_node(void)
{
    static char node[64];
    DIR *dir;
    struct dirent *de;
    char name[128];
    int fd;

    dir = opendir("/dev/input");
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

static int vibrate_ff(int timeout_ms)
{
    static int fd = -1;
    static int effect_id = -1;
    struct ff_effect effect;
    struct input_event play;

    if (fd < 0) {
        const char *node = vibrator_event_node();
        if (!node)
            return -1;
        fd = open(node, O_RDWR);
        if (fd < 0)
            return -1;
    }

    memset(&effect, 0, sizeof(effect));
    effect.type = FF_RUMBLE;
    effect.id = effect_id;      /* reuse the slot on the persistent fd */
    effect.u.rumble.strong_magnitude = 0xffff;
    effect.u.rumble.weak_magnitude = 0xffff;
    effect.replay.length = timeout_ms;
    if (ioctl(fd, EVIOCSFF, &effect) < 0) {
        effect_id = -1;
        return -1;
    }
    effect_id = effect.id;

    memset(&play, 0, sizeof(play));
    play.type = EV_FF;
    play.code = effect.id;
    play.value = 1;
    if (write(fd, &play, sizeof(play)) != (ssize_t)sizeof(play))
        return -1;
    return 0;
}

int vibrate(int timeout_ms)
{
    if (timeout_ms > 10000) timeout_ms = 1000;
    char tout[6];
    sprintf(tout, "%i", timeout_ms);

    if (vibrate_ff(timeout_ms) == 0)
        return 0;

#ifdef USE_QTI_HAPTICS
"""

target = Path(sys.argv[1])
source = target.read_text()
if "P720S20 vibrator:" in source:
    print(f"P720S20 vibrator FF mapping already installed in {target}")
    raise SystemExit(0)

count = source.count(OLD)
if count != 1:
    raise SystemExit(
        f"unexpected OrangeFox vibrate source state: {count} matches "
        f"(expected 1) in {target}"
    )
target.write_text(source.replace(OLD, NEW, 1))
print(f"Installed P720S20 FF_RUMBLE vibration mapping in {target}")
