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

# The OrangeFox "reflash current OrangeFox" action stays enabled. On this A/B
# vendor_boot device Flash_Current_Twrp() copies the active slot's vendor_boot
# partition to the inactive slot (no ramdisk repacking), so no configuration
# is needed here. Keep TW_NO_FLASH_CURRENT_TWRP unset in BoardConfig.mk, since
# OrangeFox maps it to OF_NO_REFLASH_CURRENT_ORANGEFOX.
