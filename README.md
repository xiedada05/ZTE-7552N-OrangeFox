# OrangeFox 12.1 for ZTE 7552N / P720S20

OrangeFox Recovery (`fox_12.1`) device tree for the ZTE 7552N (`P720S20`,
`ums9620_2h10`), derived from the TeamWin 12.1 tree at
[byf3332/ZTE-7552N-P720S20-devicetree](https://github.com/byf3332/ZTE-7552N-P720S20-devicetree)
(commit `2508fc0`). The recovery is built into `vendor_boot` with the stock
boot-chain layout and decrypts both the stock MyOS 13 ROM and a LineageOS 22.1
GSI (Android 15).

## Device information

| Item | Value |
| --- | --- |
| Device | ZTE 7552N |
| Product | P720S20 |
| Platform | Unisoc UMS9620 |
| Board | ums9620_2h10 |
| Stock Android version | Android 13 (MyOS) |
| Architecture | arm64 |
| Partition scheme | A/B with compressed Virtual A/B |
| Recovery image | `vendor_boot` |
| Vendor boot header | Version 4 |
| Vendor boot partition size | 104857600 bytes |
| Vendor ramdisk compression | Legacy LZ4 |

## Building

The tree is built on GitHub Actions: run the **Build OrangeFox** workflow from
the Actions tab. It installs the OrangeFox build environment, syncs the
`12.1` branch with the official `orangefox_sync.sh`, places this tree at
`device/zte/P720S20`, and builds `vendor_boot.img`, which OrangeFox's
post-processing copies to `OrangeFox-<version>-Unofficial-P720S20.img`. The
workflow verifies the vendor_boot header against the stock layout with
`tools/check_vendor_boot.py` and uploads the image as `.img.xz`.

Manual build, equivalent to the workflow:

```sh
git clone https://gitlab.com/OrangeFox/sync.git && ./sync/orangefox_sync.sh --branch 12.1 --path ~/OrangeFox
cp -a <this tree> ~/OrangeFox/device/zte/P720S20
cd ~/OrangeFox
source build/envsetup.sh        # applies the source patches from vendorsetup.sh
lunch twrp_P720S20-eng
mka adbd vendorbootimage
mka adbd recoveryimage          # triggers OrangeFox's image packaging
```

## Flashing

The device has no recovery partition. Decompress the artifact and flash the
whole image to `vendor_boot`; `boot` and `dtbo` stay stock:

```sh
fastboot flash vendor_boot OrangeFox-P720S20-*.img
```

There is no zip installer: OrangeFox's installer expects a RECOVERY
vendor-ramdisk fragment, which the stock single-fragment layout does not have,
so the workflow disables it (`FOX_DISABLE_UPDATEZIP`). The in-recovery
"reflash current OrangeFox" action is enabled: on this A/B vendor_boot device
OrangeFox copies the active slot's `vendor_boot` partition to the other slot,
so both slots end up with the same OrangeFox image (no ramdisk repacking).

## Verified functionality

The OrangeFox build itself is flashed and running on the device. Verified on
hardware with the TeamWin tree this port is derived from; the OrangeFox build
carries the same vendor ramdisk, kernel modules, fstab and patches. See
[BRINGUP_NOTES.md](BRINGUP_NOTES.md) for the on-device checklist.

- Recovery startup (generic KMS backend over sprd-drm; there is no fbdev),
  touch input, and the 0.444x theme scaling of the 480x854 panel
- The small-screen fixes: bottom-edge swipe-up gesture and the additions
  list scrolling above the floating navigation panel
- The torch button driving the Unisoc UMP9620 flashlight
- Vibration through the `sc27xx:vibrator` FF device, with the settings
  slider acting as a duration control
- User 0 FBE password decryption and internal storage access
- ADB

Everything below was verified on hardware with the TeamWin tree and carries
over; parts of it are confirmed on the OrangeFox build as well:

- Normal Android boot
- ADB and MTP, USB OTG storage, EROFS logical partitions
- Reboot to Android, recovery, and bootloader; fastbootd
- CPU temperature, battery level, and charging-state reporting

Installation, wipe, and backup are available but untested.

## Decryption across ROMs

Metadata-encryption key blobs are bound to the OS patch level, and the Trusty
KeyMint TA rejects keys that are newer than the patch level the recovery
reports (`Key blob invalid! key patchlevel`). Before KeyMint starts, recovery
therefore mounts the active slot's `system` partition read-only, reads the ROM's
Android release, SDK, and security patch from `build.prop`, and updates its own
properties (`recovery/root/system/bin/p720s20-sync-rom-properties`). This is
what lets one image decrypt both MyOS 13 and a LineageOS 22.1 GSI without baking
a patch level into the build. If the system partition cannot be read, the
script falls back to the stock MyOS values so the stock ROM keeps decrypting,
and logs the failure.

## Source patch chain

`vendorsetup.sh` exports the `FOX_*` variables OrangeFox expects and patches the
OrangeFox sources at lunch time. All of it is idempotent. Anchors were verified
against `bootable/recovery` `fox_12.1` (`f90ffc2`) and `system/vold` `fox_12.1`
(`6ac1b01`).

| File | Change |
| --- | --- |
| `patches/load_default_language_before_decrypt.patch` | Load the default language before the password prompt |
| `patches/unisoc_fastboot_bootmode.patch` | Enter fastbootd from the Unisoc boot mode / BCB request |
| `patches/preserve_boot_fastboot_bcb.patch` | Keep the fastboot BCB command until init consumes it |
| `patches/unisoc_mtp_ffs_v1.patch` | FunctionFS v1 descriptors for the stock Unisoc gadget |
| `patches/graphics_drm.cpp` + `tools/install_generic_drm_backend.py` | Replace the SDE atomic backend with a generic KMS backend |
| `tools/install_p720s20_reboot_bcb.py` | Direct BCB writes and `RESTART2` for recovery/bootloader/fastbootd reboots |
| `tools/install_p720s20_usb_otg_ui.py` | Mount discovered OTG volumes at `/usb-otg`, `/usb-otg-1`, ... |
| `tools/install_p720s20_fastbootd_storage_ui.py` | Skip the storage UI setup while in fastbootd |
| `tools/install_p720s20_battery_status.py` | Charging state from the `usb`/`ac` supplies |
| `tools/install_p720s20_screen_timeout.py` | Five-minute screen-off default |
| `tools/install_p720s20_keystore2_fix.py` | KeyMint operation lifecycle, blob upgrade guard, keyring creation |
| `tools/install_p720s20_metadata_fbe_remount.py` | Restore the metadata mapping and DE keys, restart keystore2 |
| `tools/install_p720s20_gatekeeper_token_guard.py` | Reject empty Gatekeeper auth tokens |
| `tools/install_p720s20_fbe_compat.py` | Use `p720s20.crypto.fstab`; Unisoc KeyMint update/finish output |
| `tools/install_p720s20_adb_reboot.py` | Argument-less `adb reboot` reboots to Android |
| `tools/install_p720s20_small_screen_ui.py` | Scale the gesture-navigation center, extend the swipe-up hit area to the bottom edge, size the additions list above the floating nav panel |
| `tools/install_p720s20_flashlight.py` | Drive the Unisoc UMP9620 torch through the `sprd_flash` sysfs test attribute |
| `tools/install_p720s20_vibration.py` | Drive the `sc27xx:vibrator` FF_RUMBLE evdev device from `vibrate()`; the duration becomes the effect length |

Three TeamWin-tree patches are not needed here: OrangeFox already clears the
user list when parsing users, its advanced menu has no ramdisk/app install
entries, and the timezone is set through `OF_DEFAULT_TIMEZONE`.
