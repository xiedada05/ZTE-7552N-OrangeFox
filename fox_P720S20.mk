#
# OrangeFox-specific configuration for the ZTE 7552N (P720S20).
#
# These variables are read by bootable/recovery/orangefox.mk. The FOX_* shell
# variables that OrangeFox expects in the environment live in vendorsetup.sh.
#

# Match the TeamWin tree's default clock (UTC+8, no DST).
OF_DEFAULT_TIMEZONE := TAIST-8

# OrangeFox lives in vendor_boot on this device, but OrangeFox's "reflash
# current OrangeFox" path repacks the boot ramdisk of A/B devices, which does
# not apply to the stock single-fragment vendor_boot layout here.
OF_NO_REFLASH_CURRENT_ORANGEFOX := 1
