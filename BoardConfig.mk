# SPDX-License-Identifier: Apache-2.0
#
# SH-02J 03.00.08: ARM32, non-Treble, non-A/B, Qualcomm MSM8937.

DEVICE_PATH := device/sharp/sh02j
VENDOR_PATH := vendor/sharp/sh02j

# Arch's host mke2fs.conf enables features unsupported by the Android 11
# prebuilt mke2fs.  Allow the build-provided config to reach ninja actions.
BUILD_BROKEN_NINJA_USES_ENV_VARS += MKE2FS_CONFIG

include $(VENDOR_PATH)/BoardConfigVendor.mk

# Architecture.  The handset has no 64-bit userspace ABI.
TARGET_ARCH := arm
# MSM8937 is an ARMv8 Cortex-A53, while this target intentionally keeps a
# 32-bit userspace.  Android 11's 32-bit ARM toolchain accepts armv8-a here.
TARGET_ARCH_VARIANT := armv8-a
TARGET_CPU_VARIANT := cortex-a53
TARGET_CPU_ABI := armeabi-v7a
TARGET_CPU_ABI2 := armeabi
TARGET_USES_64_BIT_BINDER := false

# Generate the Android 11 vendor linker namespace.  The legacy SH-02J HAL
# closure is supplied as vendor-local compatibility libraries.
BOARD_VNDK_VERSION := current

# Lineage's linker adds these exact dependencies before DT_NEEDED even on
# secure exec. Do not put private VNDK libraries on the vendor search path.
TARGET_LD_SHIM_LIBS := \
    /vendor/bin/hw/vendor.qti.hardware.qdutils_disp@1.0-service-qti|/vendor/lib/oreo-compat/libgui.so \
    /vendor/bin/hw/vendor.sharp.hardware.display@1.0-service|/vendor/lib/oreo-compat/libgui.so \
    /vendor/bin/hw/vendor.sharp.hardware.appnotifier@1.0-service|/vendor/lib/oreo-compat/libgui.so \
    /vendor/bin/shdisplayextentionmanager|/vendor/lib/oreo-compat/libgui.so \
    /vendor/bin/hw/vendor.qti.gnss@1.0-service|/vendor/lib/oreo-compat/location/android.hardware.gnss@1.0.so \
    /vendor/bin/slim_daemon|/vendor/lib/oreo-compat/location/android.frameworks.sensorservice@1.0.so \
    /vendor/bin/ims_rtp_daemon|/vendor/lib/oreo-compat/ims/libbinder.so \
    /vendor/bin/ims_rtp_daemon|/vendor/lib/oreo-compat/ims/libstagefright_foundation.so \
    /vendor/bin/ims_rtp_daemon|/vendor/lib/oreo-compat/libgui.so

# Qualcomm platform
TARGET_BOARD_PLATFORM := msm8937
TARGET_BOOTLOADER_BOARD_NAME := msm8937
TARGET_NO_BOOTLOADER := true
TARGET_NO_RADIOIMAGE := true
BOARD_USES_QCOM_HARDWARE := true
TARGET_USES_ION := true
TARGET_USES_OLD_MNC_FORMAT := true
MALLOC_SVELTE := true

# CAF msm8916 handles the MSM8937 MTP mixer and the stock XML policy.
# Leave proprietary extensions, multichannel SSR and DLKM disabled. The
# system UID proxy owns the modem vote, not the audioserver UID.
BOARD_USES_ALSA_AUDIO := true
USE_XML_AUDIO_POLICY_CONF := 1
AUDIO_FEATURE_ENABLED_EXT_AMPLIFIER := false
AUDIO_FEATURE_ENABLED_MULTI_VOICE_SESSIONS := true
AUDIO_FEATURE_ENABLED_PROXY_DEVICE := true
AUDIO_FEATURE_ENABLED_FLUENCE := true
AUDIO_FEATURE_ENABLED_SND_MONITOR := true

# Match the stock radio service and the gralloc ABI used by the HALs.
ENABLE_VENDOR_RIL_SERVICE := true
BOARD_PROVIDES_LIBRIL := true
BOARD_USES_PREBUILT_QCOM_GRALLOC := true
SOONG_CONFIG_NAMESPACES += sh02j_display
SOONG_CONFIG_sh02j_display += prebuilt_gralloc
SOONG_CONFIG_sh02j_display_prebuilt_gralloc := true

# The stock supplicant and its OpenSSL compatibility libraries are a pair.
BOARD_WLAN_DEVICE := qcwcn
WIFI_DRIVER_MODULE_PATH := /vendor/lib/modules/pronto/pronto_wlan.ko
WIFI_DRIVER_MODULE_NAME := wlan
BOARD_SH02J_KGSL_DEBUGFS := true
WPA_SUPPLICANT_VERSION := VER_0_8_X
BOARD_WPA_SUPPLICANT_DRIVER := NL80211
BOARD_WPA_SUPPLICANT_PRIVATE_LIB := lib_driver_cmd_qcwcn

# The msm8996 CAF display tree selected for this Android 11 port provides the
# gralloc1/HWC2 implementation.  The legacy HWC path references libmemalloc,
# which is not part of that tree's active gralloc target.
TARGET_USES_GRALLOC1 := true
TARGET_USES_HWC2 := true

# Android 11's cameraserver owns the framework camera services.  Do not enable
# the old Lineage legacy-camera-hal1 policy, which makes mediaserver register
# those same services and violates the platform neverallows.

# The stock kernel contains the SH-02J DTBs and the CXD224x/NQ NFC driver.
# Do not replace this with a generic MSM8937 kernel.
TARGET_KERNEL_ARCH := arm
TARGET_KERNEL_IMAGE_NAME := zImage
# The SH-02J bootloader expects the kernel with its appended DTB table.
BOARD_KERNEL_IMAGE_NAME := zImage-dtb
TARGET_KERNEL_SOURCE := kernel/sharp/msm8937
TARGET_KERNEL_CONFIG := lynx_dl96_defconfig
BOARD_KERNEL_BASE := 0x80000000
BOARD_KERNEL_PAGESIZE := 2048
BOARD_KERNEL_OFFSET := 0x00008000
BOARD_RAMDISK_OFFSET := 0x01000000
BOARD_SECOND_OFFSET := 0x00f00000
BOARD_TAGS_OFFSET := 0x00000100
BOARD_MKBOOTIMG_ARGS := \
    --kernel_offset $(BOARD_KERNEL_OFFSET) \
    --ramdisk_offset $(BOARD_RAMDISK_OFFSET) \
    --second_offset $(BOARD_SECOND_OFFSET) \
    --tags_offset $(BOARD_TAGS_OFFSET) \
    --os_version 8.0.0 \
    --os_patch_level 2019-07-01

# Keep only boot arguments measured from the stock handset.  In particular,
# do not hard-code the bootloader's locked/verified properties or recovery's
# permissive/debug marker into a normal Android boot image.
BOARD_KERNEL_CMDLINE := \
    console=ttyHSL0,115200,n8 \
    androidboot.console=ttyHSL0 \
    androidboot.hardware=qcom \
    user_debug=30 \
    msm_rtb.filter=0x237 \
    ehci-hcd.park=3 \
    androidboot.bootdevice=7824900.sdhci \
    lpm_levels.sleep_disabled=1 \
    earlycon=msm_hsl_uart,0x78B0000 \
    rcupdate.rcu_expedited=1 \
    vmalloc=400M \
    androidboot.selinux=enforcing

# Measured eMMC partitions.  p28 (recoverydup) is deliberately not a flash
# target; the phone's active recovery is p29.
BOARD_BOOTIMAGE_PARTITION_SIZE := 67108864
BOARD_RECOVERYIMAGE_PARTITION_SIZE := 67108864
BOARD_CACHEIMAGE_PARTITION_SIZE := 268435456
BOARD_SYSTEMIMAGE_PARTITION_SIZE := 4294967296
BOARD_VENDORIMAGE_PARTITION_SIZE := 1073741824
BOARD_FLASH_BLOCK_SIZE := 131072
BOARD_HAS_LARGE_FILESYSTEM := true
BOARD_SYSTEMIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_VENDORIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_CACHEIMAGE_FILE_SYSTEM_TYPE := ext4
TARGET_USERIMAGES_USE_EXT4 := true
TARGET_COPY_OUT_VENDOR := vendor
DEVICE_MANIFEST_FILE := $(DEVICE_PATH)/rootdir/manifest.xml

# The legacy fstab mounts these fixed top-level mount points before the
# read-only rootfs is remounted.  They must therefore be present in the boot
# ramdisk; vendor init cannot create them during early-init on this target.
BOARD_ROOT_EXTRA_FOLDERS += \
    firmware persist tombstones durable diagapp dmac fota dsp frp misc

# This is a legacy separate-recovery device, not recovery-as-boot.
TARGET_RECOVERY_FSTAB := $(DEVICE_PATH)/recovery.fstab
TARGET_RECOVERY_DEVICE_DIRS += $(DEVICE_PATH)
BOARD_HAS_NO_SELECT_BUTTON := true
BOARD_BUILD_SYSTEM_ROOT_IMAGE := false
BOARD_AVB_ENABLE := false

# On Android 11 BOARD_PLAT_* extensions are built into system_ext.
# Do not include the legacy CAF makefile: it disables userdebug neverallows.
BOARD_VENDOR_SEPOLICY_DIRS += $(DEVICE_PATH)/sepolicy/vendor
BOARD_PLAT_PRIVATE_SEPOLICY_DIR += $(DEVICE_PATH)/sepolicy/private
BOARD_PLAT_PUBLIC_SEPOLICY_DIR += $(DEVICE_PATH)/sepolicy/public
