# Android 11 Make registers install targets for all modules, even when
# absent from PRODUCT_PACKAGES. Keep the platform variants linkable but
# let the pinned SHARP files alone own these vendor installation paths.
# Use the base_rules.mk module hook only for the listed device variants.
SH02J_STOCK_VARIANTS := \
    ETC.wpa_supplicant.conf \
    EXECUTABLES.android.hardware.biometrics.fingerprint@2.1-service \
    EXECUTABLES.android.hardware.camera.provider@2.4-service \
    EXECUTABLES.android.hardware.gatekeeper@1.0-service \
    EXECUTABLES.android.hardware.graphics.allocator@2.0-service \
    EXECUTABLES.android.hardware.graphics.composer@2.1-service \
    EXECUTABLES.android.hardware.keymaster@3.0-service \
    EXECUTABLES.android.hardware.nfc@1.0-service \
    EXECUTABLES.android.hardware.usb@1.0-service \
    EXECUTABLES.wpa_supplicant \
    SHARED_LIBRARIES.android.hardware.broadcastradio@1.0-impl \
    SHARED_LIBRARIES.android.hardware.camera.provider@2.4-impl \
    SHARED_LIBRARIES.android.hardware.drm@1.0-impl \
    SHARED_LIBRARIES.android.hardware.gatekeeper@1.0-impl \
    SHARED_LIBRARIES.android.hardware.graphics.allocator@2.0-impl \
    SHARED_LIBRARIES.android.hardware.graphics.composer@2.1-impl \
    SHARED_LIBRARIES.android.hardware.graphics.mapper@2.0-impl \
    SHARED_LIBRARIES.android.hardware.keymaster@3.0-impl \
    SHARED_LIBRARIES.android.hardware.nfc@1.0-impl \
    SHARED_LIBRARIES.android.hardware.renderscript@1.0-impl \
    SHARED_LIBRARIES.android.hardware.sensors@1.0-impl \
    SHARED_LIBRARIES.audio.primary.default \
    SHARED_LIBRARIES.audio.usb.default \
    SHARED_LIBRARIES.camera.device@1.0-impl \
    SHARED_LIBRARIES.camera.device@3.2-impl \
    SHARED_LIBRARIES.fingerprint.default \
    SHARED_LIBRARIES.gralloc.default \
    SHARED_LIBRARIES.libOmxAacEnc \
    SHARED_LIBRARIES.libOmxAmrEnc \
    SHARED_LIBRARIES.libOmxCore \
    SHARED_LIBRARIES.libOmxEvrcEnc \
    SHARED_LIBRARIES.libOmxQcelp13Enc \
    SHARED_LIBRARIES.libOmxVdec \
    SHARED_LIBRARIES.libOmxVenc \
    SHARED_LIBRARIES.libalsautils \
    SHARED_LIBRARIES.libaudiofoundation.vendor \
    SHARED_LIBRARIES.libaudiopreprocessing \
    SHARED_LIBRARIES.libbundlewrapper \
    SHARED_LIBRARIES.libc2dcolorconvert \
    SHARED_LIBRARIES.libdownmix \
    SHARED_LIBRARIES.libdrm.vendor \
    SHARED_LIBRARIES.libdrmclearkeyplugin \
    SHARED_LIBRARIES.libeffectproxy \
    SHARED_LIBRARIES.libhidltransport.vendor \
    SHARED_LIBRARIES.libhwbinder.vendor \
    SHARED_LIBRARIES.libhwc2on1adapter \
    SHARED_LIBRARIES.libhypv_intercept \
    SHARED_LIBRARIES.libjson \
    SHARED_LIBRARIES.libkeymaster_messages.vendor \
    SHARED_LIBRARIES.libldnhncr \
    SHARED_LIBRARIES.libmm-omxcore \
    SHARED_LIBRARIES.libprotobuf-cpp-full-vendorcompat \
    SHARED_LIBRARIES.libprotobuf-cpp-lite-vendorcompat \
    SHARED_LIBRARIES.libqcompostprocbundle \
    SHARED_LIBRARIES.libqcomvisualizer \
    SHARED_LIBRARIES.libqcomvoiceprocessing \
    SHARED_LIBRARIES.libreverbwrapper \
    SHARED_LIBRARIES.librilutils \
    SHARED_LIBRARIES.librmnetctl \
    SHARED_LIBRARIES.libsoftkeymasterdevice.vendor \
    SHARED_LIBRARIES.libstagefrighthw \
    SHARED_LIBRARIES.libstdc++.vendor \
    SHARED_LIBRARIES.libtinyxml \
    SHARED_LIBRARIES.libvisualizer \
    SHARED_LIBRARIES.libwpa_client \
    SHARED_LIBRARIES.local_time.default

base-rules-hook += $(if $(LOCAL_IS_HOST_MODULE),,\
    $(if $(filter $(LOCAL_MODULE_CLASS).$(LOCAL_MODULE),$(SH02J_STOCK_VARIANTS)),\
        $(eval LOCAL_UNINSTALLABLE_MODULE := true)))
