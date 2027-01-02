#
# Copyright (C) 2026 The Android Open Source Project
# Copyright (C) 2026 SebaUbuntu's TWRP device tree generator
#
# SPDX-License-Identifier: Apache-2.0
#

PRODUCT_MAKEFILES := \
    $(LOCAL_DIR)/twrp_P720S20.mk

# AOSP 16 selects a release configuration as well (twrp_P720S20-bp2a-eng);
# leaving COMMON_LUNCH_CHOICES unset like the reference Mondrian tree.
