#!/system/bin/sh
#
# sprd_flash_torch.sh - prototype torch control for ZTE 7552N (P720S20)
#
# The stock UMP9620 flash LED driver has no LED-class sysfs node. The only
# userspace interface is the misc device's "test" attribute, which takes one
# hexadecimal command word:
#
#   bits  3..0  command
#   bits  7..4  flash argument (UMP9620 uses bit 0)
#   bits 12..8  element.index (UMP9620 only logs it)
#   bit      15 IC slot (0 = main, 1 = second)
#
# The stock camera HAL (SprdCamera3Flash::setFlashMode) does:
#   on:  0x1017 (cmd 7, cfg_value_torch) then 0x2 (cmd 2, open_torch)
#   off: 0x3    (cmd 3, close_torch)
# Slot 1 sets bit 15 on all three (0x9017, 0x8002, 0x8003).
#
# Brightness is fixed at 0xf8 (max current) in flash_ic_ump9620.ko; no level
# argument reaches the hardware.
#
# Usage: sprd_flash_torch.sh {on|off|status} [slot 0|1]

NODE=/sys/devices/virtual/misc/sprd_flash/test

die() { echo "sprd_flash_torch: $*" >&2; exit 1; }

[ -e "$NODE" ] || die "$NODE not found (is sprd_flash_drv loaded?)"
[ -w "$NODE" ] || die "$NODE not writable (run as root)"

case "${1:-}" in
    on|off|status) ;;
    *) echo "usage: $0 {on|off|status} [slot 0|1]" >&2; exit 2 ;;
esac

case "${2:-0}" in
    0) cfg=0x1017; open_cmd=0x2; close_cmd=0x3 ;;
    1) cfg=0x9017; open_cmd=0x8002; close_cmd=0x8003 ;;
    *) echo "slot must be 0 or 1" >&2; exit 2 ;;
esac

write_cmd() {
    echo "$1" > "$NODE" || die "write $1 failed"
    echo "> $1 (readback 0x$(cat "$NODE"))"
}

case "$1" in
    on)
        write_cmd "$cfg"
        write_cmd "$open_cmd"
        ;;
    off)
        write_cmd "$close_cmd"
        ;;
    status)
        echo "0x$(cat "$NODE")"
        ;;
esac
