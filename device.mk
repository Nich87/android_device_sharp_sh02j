# SPDX-License-Identifier: Apache-2.0

LOCAL_PATH := device/sharp/sh02j
VENDOR_PATH := vendor/sharp/sh02j

PRODUCT_SOONG_NAMESPACES += \
    $(LOCAL_PATH) \
    $(VENDOR_PATH) \
    hardware/google/pixel

DEVICE_PACKAGE_OVERLAYS += $(LOCAL_PATH)/overlay

# The Android 11 base product still supplies the generic framework and
# telephony pieces; this file contains only SH-02J-specific integration.

PRODUCT_COPY_FILES += $(foreach config,wpa_supplicant.conf p2p_supplicant.conf,\
    $(LOCAL_PATH)/configs/wifi/$(config):$(TARGET_COPY_OUT_VENDOR)/etc/wifi/$(config))

# Hardware feature declarations.  The stock NFC/Felica feature XML is kept in
# the proprietary file list instead of being replaced by a generic copy.
PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.bluetooth.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.bluetooth.xml \
    frameworks/native/data/etc/android.hardware.bluetooth_le.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.bluetooth_le.xml \
    frameworks/native/data/etc/android.hardware.camera.flash-autofocus.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.flash-autofocus.xml \
    frameworks/native/data/etc/android.hardware.camera.front.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.front.xml \
    frameworks/native/data/etc/android.hardware.fingerprint.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.fingerprint.xml \
    frameworks/native/data/etc/android.hardware.opengles.aep.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.opengles.aep.xml \
    frameworks/native/data/etc/android.hardware.vulkan.compute-0.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.vulkan.compute-0.xml \
    frameworks/native/data/etc/android.hardware.vulkan.level-0.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.vulkan.level-0.xml \
    frameworks/native/data/etc/android.hardware.vulkan.version-1_0_3.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.vulkan.version-1_0_3.xml \
    frameworks/native/data/etc/android.hardware.wifi.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.xml \
    frameworks/native/data/etc/android.hardware.wifi.direct.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.direct.xml \
    frameworks/native/data/etc/android.hardware.sensor.accelerometer.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.accelerometer.xml \
    frameworks/native/data/etc/android.hardware.sensor.compass.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.compass.xml \
    frameworks/native/data/etc/android.hardware.sensor.light.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.light.xml \
    frameworks/native/data/etc/android.hardware.sensor.proximity.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.proximity.xml \
    $(LOCAL_PATH)/configs/permissions/privapp-permissions-sh02j.xml:$(TARGET_COPY_OUT_SYSTEM)/etc/permissions/privapp-permissions-sh02j.xml \
    $(LOCAL_PATH)/configs/sysconfig/sh02j-felica.xml:$(TARGET_COPY_OUT_SYSTEM)/etc/sysconfig/sh02j-felica.xml \
    $(LOCAL_PATH)/configs/media_codecs_performance_sh02j.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_performance_sh02j.xml \
    $(VENDOR_PATH)/proprietary/vendor/lib/modules/pronto/pronto_wlan.ko:$(TARGET_COPY_OUT_SYSTEM)/lib/modules/pronto/pronto_wlan.ko

PRODUCT_PACKAGES += \
    android.hardware.lights-service.sh02j \
    android.hardware.vibrator-service.sh02j \
    android.hardware.power-service.sh02j \
    libandroid_sh02j \
    libeffects \
    libwifi-hal-qcom \
    android.hardware.configstore@1.1-service \
    android.hardware.thermal@2.0-service.qti \
    android.hardware.memtrack@1.0-service \
    android.hardware.memtrack@1.0-impl \
    memtrack.msm8937 \
    libperipheral_client \
    pm-service \
    pm-proxy \
    audio.primary.msm8937 \
    audio.r_submix.default \
    android.hardware.audio.service \
    android.hardware.audio@6.0-impl \
    android.hardware.audio.effect@6.0-impl \
    android.hardware.soundtrigger@2.2-impl \
    android.hardware.wifi@1.0-service \
    init.sh02j.rc \
    init.sh02j.power.rc \
    init.sh02j.system.rc \
    sh02j-felica-init \
    fstab.qcom.sh02j \
    ueventd.qcom.sh02j \
    android.hardware.health@2.1-impl \
    android.hardware.health@2.1-service \
    android.hardware.media.omx@1.0-service \
    android.hardware.drm@1.3-service.sh02j \
    hwcomposer.msm8937 \
    libkeystore-wifi-hidl \
    libkeystore-engine-wifi-hidl

PRODUCT_COPY_FILES += $(LOCAL_PATH)/power/powerhint.json:$(TARGET_COPY_OUT_VENDOR)/etc/powerhint.json

# The service definitions are versioned together with the device policy.
# rootdir/Android.mk owns the three SH-02J rc modules above.
PRODUCT_COPY_FILES += $(foreach rc,$(filter-out $(LOCAL_PATH)/rootdir/etc/init/init.sh02j%.rc,\
    $(wildcard $(LOCAL_PATH)/rootdir/etc/init/*.rc $(LOCAL_PATH)/rootdir/etc/init/hw/*.rc)),\
    $(rc):$(TARGET_COPY_OUT_VENDOR)/$(patsubst $(LOCAL_PATH)/rootdir/%,%,$(rc)))

# The first-stage init in the Android 11 base runs before /vendor is mounted.
# Keep the normal fstab in the root ramdisk as well as /vendor/etc so it can
# mount /system and /vendor, and provide the SH-02J uevent rules at the path
# that ueventd reads during coldboot.
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/rootdir/etc/fstab.qcom:$(TARGET_COPY_OUT_ROOT)/fstab.qcom \
    system/core/rootdir/ueventd.rc:$(TARGET_COPY_OUT_ROOT)/ueventd.rc \
    $(LOCAL_PATH)/rootdir/etc/ueventd.rc:$(TARGET_COPY_OUT_ROOT)/ueventd.qcom.rc \
    $(LOCAL_PATH)/rootdir/etc/fstab.qcom:$(TARGET_COPY_OUT_RAMDISK)/fstab.qcom \
    system/core/rootdir/ueventd.rc:$(TARGET_COPY_OUT_RAMDISK)/ueventd.rc \
    $(LOCAL_PATH)/rootdir/etc/ueventd.rc:$(TARGET_COPY_OUT_RAMDISK)/ueventd.qcom.rc \
    $(LOCAL_PATH)/rootdir/ramdisk/.keep:$(TARGET_COPY_OUT_RAMDISK)/firmware/.keep \
    $(LOCAL_PATH)/rootdir/ramdisk/.keep:$(TARGET_COPY_OUT_RAMDISK)/persist/.keep \
    $(LOCAL_PATH)/rootdir/ramdisk/.keep:$(TARGET_COPY_OUT_RAMDISK)/tombstones/.keep \
    $(LOCAL_PATH)/rootdir/ramdisk/.keep:$(TARGET_COPY_OUT_RAMDISK)/durable/.keep \
    $(LOCAL_PATH)/rootdir/ramdisk/.keep:$(TARGET_COPY_OUT_RAMDISK)/diagapp/.keep \
    $(LOCAL_PATH)/rootdir/ramdisk/.keep:$(TARGET_COPY_OUT_RAMDISK)/dmac/.keep \
    $(LOCAL_PATH)/rootdir/ramdisk/.keep:$(TARGET_COPY_OUT_RAMDISK)/fota/.keep

# NfcFn provides com.android.nfc.
PRODUCT_PACKAGES := $(filter-out NfcNci,$(PRODUCT_PACKAGES))
PRODUCT_PACKAGES += android.hardware.nfc@1.0

$(call inherit-product, $(VENDOR_PATH)/sh02j-vendor.mk)
$(call inherit-product, $(LOCAL_PATH)/system_prop.mk)
