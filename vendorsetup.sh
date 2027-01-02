#
# OrangeFox 12.1 lunch-time setup for the ZTE 7552N (P720S20).
#
# build/envsetup.sh sources this file. It exports the FOX_* build variables
# that OrangeFox reads from the environment (they must not go into
# BoardConfig.mk) and patches the OrangeFox sources this device depends on.
# Every patch and installer below is idempotent, so sourcing the environment
# again on an already patched tree is safe.
FDEVICE="P720S20"

fox_get_target_device() {
  if echo "$BASH_SOURCE" | grep -q "/$FDEVICE/"; then
      FOX_BUILD_DEVICE="$FDEVICE";
  elif set | grep BASH_ARGV | grep -w "\"$FDEVICE\""; then
      FOX_BUILD_DEVICE="$FDEVICE";
  elif echo "${BASH_SOURCE[0]}" | grep -q "/$FDEVICE/"; then
      FOX_BUILD_DEVICE="$FDEVICE";
  elif echo "$0" | grep -q "$FDEVICE"; then
      FOX_BUILD_DEVICE="$FDEVICE";
  fi
}

if [ -z "$1" -a -z "$FOX_BUILD_DEVICE" ]; then
   fox_get_target_device
fi

if [ "$1" = "$FDEVICE" -o "$FOX_BUILD_DEVICE" = "$FDEVICE" ]; then
   export FOX_BUILD_DEVICE="$FDEVICE"
   export FOX_BUILD_TYPE="Unofficial"
   # Compressed Virtual A/B. OrangeFox derives the A/B and vanilla flags and
   # drops the init.d addon from this.
   export FOX_VIRTUAL_AB_DEVICE=1
   # OrangeFox packages the recovery image from vendor_boot.img. The hook on
   # the recoveryimage target does not pass the vendor_boot make variables for
   # a build without AVB, so name the layout explicitly; otherwise the hook
   # tries to copy an empty image path and produces nothing.
   export FOX_VENDOR_BOOT_RECOVERY=1
   # There is no recovery partition: OrangeFox lives in vendor_boot. The zip
   # installer expects a RECOVERY vendor-ramdisk fragment, which the stock
   # single PLATFORM fragment layout does not have, so only the image ships.
   export FOX_DISABLE_UPDATEZIP=1
   # Device-encrypted directory, so settings survive without a user unlock.
   export FOX_SETTINGS_ROOT_DIRECTORY=/data/recovery
   # MiSans renders the default zh_CN interface.
   export FOX_USE_MISANS_FONTS=1
fi

_p720s20_tree_dir="$(
    cd "$(dirname "${BASH_SOURCE[0]}")" >/dev/null 2>&1 && pwd
)"
_p720s20_android_top="${ANDROID_BUILD_TOP:-}"
if [[ -z "${_p720s20_android_top}" ]] && declare -F gettop >/dev/null 2>&1; then
    _p720s20_android_top="$(gettop)"
fi
if [[ -z "${_p720s20_android_top}" ]]; then
    echo "P720S20: unable to locate Android build root" >&2
    return 1
fi
_p720s20_recovery="${_p720s20_android_top}/bootable/recovery"
_p720s20_vold="${_p720s20_android_top}/system/vold"

# Apply a unified diff once: apply it when pending, skip it when already
# applied, and fail loudly on anything else.
p720s20_patch() {
    local dir="$1" file="$2" log
    log="$(mktemp)"
    if patch -p1 -N -d "${dir}" --dry-run < "${file}" > "${log}" 2>&1; then
        if ! patch -p1 -N -d "${dir}" < "${file}" >> "${log}" 2>&1; then
            cat "${log}" >&2
            rm -f "${log}"
            echo "P720S20: patch failed to apply: ${file}" >&2
            return 1
        fi
    elif patch -R -p1 -d "${dir}" --dry-run < "${file}" > /dev/null 2>&1; then
        rm -f "${log}"
        return 0
    else
        cat "${log}" >&2
        rm -f "${log}"
        echo "P720S20: patch does not apply: ${file}" >&2
        return 1
    fi
    rm -f "${log}"
}

p720s20_patch "${_p720s20_recovery}" "${_p720s20_tree_dir}/patches/load_default_language_before_decrypt.patch" || return 1
p720s20_patch "${_p720s20_recovery}" "${_p720s20_tree_dir}/patches/unisoc_fastboot_bootmode.patch" || return 1
p720s20_patch "${_p720s20_recovery}" "${_p720s20_tree_dir}/patches/preserve_boot_fastboot_bcb.patch" || return 1
p720s20_patch "${_p720s20_recovery}" "${_p720s20_tree_dir}/patches/unisoc_mtp_ffs_v1.patch" || return 1

# OrangeFox's minuitwrp DRM backend still assumes the Qualcomm SDE atomic
# topology. P720S20 uses Unisoc sprd-drm with no fbdev fallback, so install the
# generic KMS backend before Soong compiles libminuitwrp.
python3 "${_p720s20_tree_dir}/tools/install_generic_drm_backend.py" \
    "${_p720s20_tree_dir}/patches/graphics_drm.cpp" \
    "${_p720s20_recovery}/minuitwrp/graphics_drm.cpp" || return 1
python3 "${_p720s20_tree_dir}/tools/install_p720s20_reboot_bcb.py" \
    "${_p720s20_recovery}/twrp-functions.cpp" || return 1
python3 "${_p720s20_tree_dir}/tools/install_p720s20_usb_otg_ui.py" \
    "${_p720s20_recovery}/partition.cpp" \
    "${_p720s20_recovery}/partitionmanager.cpp" || return 1
python3 "${_p720s20_tree_dir}/tools/install_p720s20_fastbootd_storage_ui.py" \
    "${_p720s20_recovery}/partitionmanager.cpp" || return 1
python3 "${_p720s20_tree_dir}/tools/install_p720s20_battery_status.py" \
    "${_p720s20_recovery}/twrp.cpp" || return 1
python3 "${_p720s20_tree_dir}/tools/install_p720s20_screen_timeout.py" \
    "${_p720s20_recovery}/data.cpp" || return 1
python3 "${_p720s20_tree_dir}/tools/install_p720s20_keystore2_fix.py" \
    "${_p720s20_vold}/Keymaster.cpp" \
    "${_p720s20_vold}/Keymaster.h" \
    "${_p720s20_vold}/KeyStorage.cpp" \
    "${_p720s20_vold}/MetadataCrypt.cpp" \
    "${_p720s20_vold}/KeyUtil.cpp" || return 1
python3 "${_p720s20_tree_dir}/tools/install_p720s20_metadata_fbe_remount.py" \
    "${_p720s20_recovery}/partitionmanager.cpp" || return 1
python3 "${_p720s20_tree_dir}/tools/install_p720s20_gatekeeper_token_guard.py" \
    "${_p720s20_vold}/Decrypt.cpp" || return 1
python3 "${_p720s20_tree_dir}/tools/install_p720s20_fbe_compat.py" \
    "${_p720s20_vold}/FsCrypt.cpp" \
    "${_p720s20_vold}/Decrypt.cpp" || return 1
python3 "${_p720s20_tree_dir}/tools/install_p720s20_adb_reboot.py" \
    "${_p720s20_android_top}/system/core/reboot/reboot.c" || return 1
# Small 480x854 panel: the theme is scaled 0.444x from 1080x1920. Fix the
# gesture center comparison, extend the swipe-up hit area to the bottom edge,
# and keep the additions list above the floating navigation panel.
python3 "${_p720s20_tree_dir}/tools/install_p720s20_small_screen_ui.py" \
    "${_p720s20_recovery}/gui/gesture.cpp" \
    "${_p720s20_recovery}/gui/theme/portrait_hdpi/pages/templates/navbar.xml" \
    "${_p720s20_recovery}/gui/theme/portrait_hdpi/resources/vars.xml" || return 1
python3 "${_p720s20_tree_dir}/tools/install_p720s20_flashlight.py" \
    "${_p720s20_recovery}/gui/action.cpp" || return 1
# The UMP9620 vibrator is an FF_RUMBLE evdev device, not a timed_output
# node; drive it from OrangeFox's vibrate() through /dev/input.
python3 "${_p720s20_tree_dir}/tools/install_p720s20_vibration.py" \
    "${_p720s20_recovery}/minuitwrp/events.cpp" || return 1
unset _p720s20_tree_dir _p720s20_android_top _p720s20_recovery _p720s20_vold
