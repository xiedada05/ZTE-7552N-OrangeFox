# Bring-up notes

Last updated: 2027-01-02

## Current status

OrangeFox 12.1 is built into `vendor_boot` with the stock boot-chain layout.
The tree is a port of the TeamWin 12.1 tree (commit `2508fc0` of
byf3332/ZTE-7552N-P720S20-devicetree), on which the following paths were
verified on hardware. The OrangeFox build is flashed and running on the
device; recovery startup, touch, decryption into `/data`, the small-screen UI
fixes (bottom-edge swipe-up gesture, additions list scrolling above the
floating navigation panel), the torch button, and vibration with working
duration control have been verified on it.

- user 0 FBE password decryption and internal storage access (MyOS 13)
- ADB and MTP
- EROFS logical partition mounting
- USB OTG storage mounting
- reboot to Android, recovery, and bootloader
- fastbootd entry, USB enumeration, and flashing `vendor_boot`
- CPU temperature, battery level, and charging-state reporting

Installation, wipe, and backup are present but have not been exercised on the
device.

## Differences from the TeamWin tree

- Product name stays `twrp_P720S20`; OrangeFox-specific variables are in
  `fox_P720S20.mk` (`OF_DEFAULT_TIMEZONE`, `OF_DEFAULT_KEYMASTER_VERSION`,
  which OrangeFox requires alongside `TW_FORCE_KEYMASTER_VER`) and
  `vendorsetup.sh` (`FOX_VIRTUAL_AB_DEVICE`, `FOX_VENDOR_BOOT_RECOVERY`,
  `FOX_DISABLE_UPDATEZIP`, `FOX_SETTINGS_ROOT_DIRECTORY`,
  `FOX_USE_MISANS_FONTS`).
- `TW_BRIGHTNESS_PATH` points at `sprd_backlight` (0..255, from
  `drivers/gpu/drm/sprd/sprd_bl.c`) so the brightness slider and screen-off
  work over PWM in addition to the CRTC blanking of the generic DRM backend.
- Three TeamWin-tree patches are dropped (timezone default, user-list reset,
  hidden advanced-menu entries) because OrangeFox covers them natively; the
  reboot-BCB and USB-OTG installers were re-anchored on OrangeFox's
  `tw_reboot` (which has its own deactivation step) and its `/usb_otg`
  translation; `install_p720s20_screen_timeout.py` keeps the five-minute
  screen-off default.
- The zip installer is disabled: it assumes a recovery ramdisk fragment that
  this vendor_boot layout lacks. The "reflash current OrangeFox" action and
  the install-time auto-reflash option are enabled: OrangeFox copies the
  active slot's `vendor_boot` partition to the inactive slot (dd), which works
  with the single-fragment layout.
- The 480x854 panel scales the 1080x1920 theme by 0.444x. Three small-screen
  fixes are applied at lunch time: the gesture-navigation center is scaled
  before it is compared with raw touch coordinates, the swipe-up hit area is
  extended to the bottom edge, and the additions listbox is sized to end
  above the floating navigation panel so its last row scrolls into view.
- The torch button is mapped through `tools/install_p720s20_flashlight.py`:
  the Unisoc UMP9620 torch has no LED-class node, so `flashlightImpl()` drives
  `/sys/devices/virtual/misc/sprd_flash/test` (`0x1017` then `0x2` on, `0x3`
  off). `tools/sprd_flash_torch.sh` is the standalone shell prototype used to
  verify that interface.
- Vibration is mapped through `tools/install_p720s20_vibration.py`: OrangeFox's
  `vibrate()` drives the `sc27xx:vibrator` FF_RUMBLE evdev device (there is no
  `timed_output` node). The requested duration becomes the FF effect's replay
  length and ff-memless powers the LDO down when it expires - the same
  duration-as-intensity behavior the stock MyOS HAL has. The driver only
  implements on/off, so there is no amplitude control on this hardware.
  `tools/vibtest.c` is the standalone prototype used to verify the interface.

## WiFi bring-up (in progress)

The Unisoc SC2355 combo (WiFi/BT/FM) is driven by `sprd_wlan_combo.ko` +
`wcn_bsp.ko` + `pcie-sprd*.ko` from vendor_dlkm; these are NOT in the recovery
seed and must be insmodded in that order (`sipc_core` is already loaded). The
CP2 firmware does not live in a filesystem: the wcn_bsp driver reads the raw
partition `/dev/block/by-name/wcnmodem_a` directly. Power-on is automatic when
`wcn_bsp` loads (`WCN_AUTO`); after power-on the SDIO card enumerates, CP2
boots, and `wlan0` registers. Verified working in recovery on 2027-01-02: scan
found the apartment APs; wpa_supplicant (borrowed Android 13/15 AIDL build
plus its linked libs) associated and completed the WPA2 4-way handshake.

Two remaining obstacles, both documented for the next session:

- Firmware/bring-up quirks: ueventd's firmware search paths do not include
  `/odm/etc/firmware` where the odm partition keeps `wcnmodem.bin`, so the
  file must be staged into the ramdisk's `/vendor/firmware/` before the
  modules load; a missing file makes the first auto power-on fail and roll
  back (probe of sprd-marlin3:wlan returns 1). Loading the module chain
  coincides with a brief adb disconnect (USB re-negotiation, also triggered
  by mounting /data which starts MTP); long-running daemons launched from an
  adb session die with it when the session's cgroup is cleaned up - launch
  them from a session that stays open, or as an init service.
- Data path: after the 4-way handshake completes, no further frames surface
  (no DHCP OFFER; AF_PACKET on wlan0 sees nothing; netdev counters freeze),
  while EAPOL clearly flowed (control-port path). Suspected to involve the
  SIPA packet-accelerator routing or a vendor command the GSI's WiFi HAL
  issues (GSI issued only auxiliary vendor ops: get_support_feature,
  start_logging, set_sar_limits, enable_nd_offload). Next steps: strace the
  failing `defaultServiceManager()` binder transaction (AIDL
  wpa_supplicant must register ISupplicant with the recovery
  servicemanager, which also requires a framework VINTF manifest declaring
  `android.hardware.wifi.supplicant.ISupplicant/default` in
  `/system/etc/vintf/manifest.xml` plus a valid `/system/manifest.xml` -
  both ramdisk files that must ship in the tree); or build a binder-free
  wpa_supplicant.

Prototype tools (NDK-built, patterns verified on device):
`tools/wcn_start.c` (CP2 power ioctl probe), `tools/dhcpc.c` (minimal DHCP
client - must bind source port 68 or replies are missed), `tools/wpa_ctl.c`
(wpa_ctrl protocol client - status/scan/select without wpa_cli),
`tools/pktsniff.c` (AF_PACKET sniffer).

## Vendor boot integration

P720S20 has no standalone recovery partition. OrangeFox is built into
`vendor_boot` while retaining the stock boot-chain layout:

- vendor boot header version 4
- one unnamed `PLATFORM` vendor ramdisk table entry
- legacy LZ4 ramdisk compression
- stock DTB and vendor boot address fields
- stock first-stage ramdisk, fstab variants, platform services, and kernel modules
- OrangeFox recovery userspace in the same vendor ramdisk

`tools/check_vendor_boot.py` validates every header field of the built image
against the stock layout; the workflow runs it on the packaged image. The
partition size is enforced by `BOARD_VENDOR_BOOTIMAGE_PARTITION_SIZE`.

## Storage and decryption

The recovery fstab follows the device's F2FS userdata and metadata-encryption
configuration; a LineageOS GSI runs on the stock vendor and therefore uses the
same `/data` and `/metadata` layout. User 0 credential decryption uses the
device KeyMint, Gatekeeper, Trusty, and storage-proxy services. Recovery
restores the device-encrypted key state before credential decryption and
remounts `/data` for access to `/data/media/0`.

Metadata-encryption key blobs are bound to the OS patch level, and the Trusty
KeyMint TA rejects keys newer than the patch level the recovery reports
(`Key blob invalid! key patchlevel`), which is what broke decryption on a
LineageOS 22.1 GSI with a recovery that hard-coded the stock values. Before
KeyMint starts, `p720s20-sync-rom-properties` mounts the active slot's
`system` partition read-only (EROFS, or ext4 with `noload`), reads Android
release, SDK, and security patch from `build.prop`, and updates the recovery's
properties through `libresetprop`. The KeyMint libraries read exactly
`ro.build.version.release`, `ro.build.version.security_patch`, and
`ro.vendor.build.security_patch`. If the system partition cannot be read, the
script falls back to the stock MyOS values (Android 13, SDK 33, patch
`2024-08-05`) and still releases KeyMint, so the stock ROM keeps decrypting;
`p720s20.rom_props.fallback` is set to `1` in that case and the reason is
logged to the kernel log and to `/tmp/recovery.log`.

Logical EROFS partitions use the recovery fs_mgr fstab. USB OTG volumes are
created from Android vold disk events, with the first volume exposed as
`/usb-otg` and subsequent volumes as `/usb-otg-1`, `/usb-otg-2`, and so on.

## Reboot and fastbootd

Reboot handling preserves the Unisoc boot-mode request and BCB command long
enough for LK and recovery init to consume them. Normal Android reboots clear
the stale recovery request, while recovery and fastbootd requests retain their
required BCB state. OrangeFox's deactivation step before reboot is kept.

Fastbootd uses the recovery fastboot service, the recovery BootControl HAL,
the fs_mgr fstab, and the device Health HAL. Its USB gadget mode was verified
with a host fastboot connection and a successful `vendor_boot` flash on the
TeamWin build.

## USB behavior

The stock Unisoc configfs flow remains the single owner of the USB gadget.
Recovery supplies compatible FunctionFS descriptors for ADB and MTP. Fastbootd
switches the gadget to fastboot FunctionFS and enumerates as a fastboot device.

## UI behavior

The default language is loaded before the decryption prompt. CPU temperature is
read from `/sys/class/thermal/thermal_zone4/temp`. Screen blanking is enabled
with a five-minute default; the generic DRM backend blanks through the CRTC
and the brightness slider drives `sprd_backlight`.

## Stock vendor_boot reference

| Field | Value |
| --- | --- |
| Header version | 4 |
| Page size | 4096 |
| Kernel address | `0x00008000` |
| Ramdisk address | `0x05400000` |
| Tags address | `0x00000100` |
| DTB address | `0x01f00000` |
| Header size | 2128 |
| DTB size | 170052 |
| Vendor cmdline | `console=ttyS1,115200n8 buildvariant=user` |
| Ramdisk table entries | 1 |
| Ramdisk type | `PLATFORM` (1) |
| Ramdisk name | empty |
| Bootconfig size | 0 |

## First device run checklist

Back up the stock `vendor_boot` partition before flashing (for example with
`dd if=/dev/block/by-name/vendor_boot of=/sdcard/vendor_boot.stock.img` from a
rooted system, or keep the stock firmware package at hand).

1. Boot OrangeFox from `vendor_boot`; the screen lights up and touches work.
2. `adb shell getprop | grep p720s20` shows `p720s20.rom_props.ready=1` and
   no `p720s20.rom_props.fallback`; the log line
   `p720s20-rom-properties: using Android <release> / SDK <sdk> / patch <patch>`
   matches the installed ROM.
3. `adb shell getprop ro.build.version.security_patch` matches the ROM's patch
   level.
4. Entering the lockscreen credential decrypts user 0 and `/data/media/0`
   becomes browseable, on both MyOS 13 and the LineageOS 22.1 GSI. The
   recovery log shows no `Key blob invalid! key patchlevel`.
5. Internal storage, MTP, ADB, and an OTG drive (first volume at `/usb-otg`).
6. Reboot to system, recovery, and bootloader; fastbootd enumerates.
7. Screen blanks after five minutes and comes back on touch; the brightness
   slider changes the backlight.
8. Format and backup/restore were untested on the TeamWin tree as well; try
   them only after a full backup.
