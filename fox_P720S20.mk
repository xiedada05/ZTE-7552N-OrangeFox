#
# OrangeFox-specific configuration for the ZTE 7552N (P720S20).
#
# These variables are read by bootable/recovery/orangefox.mk. The FOX_* shell
# variables that OrangeFox expects in the environment live in vendorsetup.sh.
#

# Match the TeamWin tree's default clock (UTC+8, no DST).
OF_DEFAULT_TIMEZONE := TAIST-8

# OrangeFox refuses TW_FORCE_KEYMASTER_VER unless the forced version is named.
# With the flag set it reads the keymaster_ver property, exactly as the TeamWin
# tree does; the device rc already sets it to 4.x and starts the Trusty KeyMint
# services itself.
OF_DEFAULT_KEYMASTER_VERSION := 4.x

# OrangeFox lives in vendor_boot on this device, but OrangeFox's "reflash
# current OrangeFox" path repacks the boot ramdisk of A/B devices, which does
# not apply to the stock single-fragment vendor_boot layout here.
OF_NO_REFLASH_CURRENT_ORANGEFOX := 1
