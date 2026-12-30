# SPDX-License-Identifier: Apache-2.0
# Depend on individual installed files, so vendorimage can build independently.
define sh02j-copy-lib
$(call copy-one-file,$(1),$(TARGET_OUT_VENDOR)/lib/$(2))
ALL_DEFAULT_INSTALLED_MODULES += $(TARGET_OUT_VENDOR)/lib/$(2)
endef

sh02j_system_libs := capture_state_listener-aidl-V1-cpp libaudioclient \
    libaudiofoundation libaudiomanager libaudiopolicy libcamera_client libmedia \
    libmedia_codeclist libmediadrm libmediametrics libmediautils libnblog \
    libstdc++ libvibrator
$(foreach lib,$(sh02j_system_libs),\
    $(eval $(call sh02j-copy-lib,$(TARGET_OUT)/lib/$(lib).so,$(lib).so)))
$(foreach lib,libandroidicu libicui18n libicuuc,\
    $(eval $(call sh02j-copy-lib,$(TARGET_OUT)/apex/com.android.art.release/lib/$(lib).so,$(lib).so)))
$(eval $(call sh02j-copy-lib,$(TARGET_OUT)/apex/com.android.vndk.current/lib/libgui.so,oreo-compat/libgui.so))
$(foreach lib,libbinder libstagefright_foundation,\
    $(eval $(call sh02j-copy-lib,$(TARGET_OUT)/lib/$(lib).so,oreo-compat/ims/$(lib).so)))

sh02j_vndk28 := prebuilts/vndk/v28/arm/binder32/arch-arm-armv7-a-neon/shared/vndk-sp
$(foreach lib,libhidltransport libhwbinder,\
    $(eval $(call sh02j-copy-lib,$(sh02j_vndk28)/$(lib).so,$(lib).so)))
