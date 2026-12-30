# SPDX-License-Identifier: Apache-2.0

# The stock SH-02J reports a non-Treble product, but this Android 11 port
# needs an isolated vendor linker namespace for the stock Android 8 HALs.
# The compatibility closure is kept in /vendor/lib so the legacy HALs do not
# resolve Android 11's incompatible system copies by SONAME.
PRODUCT_FULL_TREBLE_OVERRIDE := true

$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)
$(call inherit-product, vendor/lineage/config/common_full_phone.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/product_launched_with_m.mk)

# This profile matches the six Dalvik heap properties on the working SH-02J
# (96 MiB growth limit, 256 MiB large heap), despite the profile's name.
$(call inherit-product, frameworks/native/build/phone-xhdpi-1024-dalvik-heap.mk)

$(call inherit-product, device/sharp/sh02j/device.mk)

TARGET_SCREEN_WIDTH := 720
TARGET_SCREEN_HEIGHT := 1280
TARGET_BOOTANIMATION_HALF_RES := true

PRODUCT_DEVICE := sh02j
PRODUCT_NAME := lineage_sh02j
PRODUCT_BRAND := SHARP
PRODUCT_MODEL := SH-02J
PRODUCT_MANUFACTURER := SHARP

PRODUCT_BUILD_PROP_OVERRIDES += \
    PRIVATE_BUILD_DESC="SH-02J-user 8.0.0 S7120 03.00.08 release-keys"

# Retaining the stock fingerprint is useful while the old vendor stack is
# being brought up.  It is not a statement that the resulting ROM is stock.
BUILD_FINGERPRINT := DOCOMO/SH-02J/SH-02J:8.0.0/S7120/03.00.08:user/release-keys
