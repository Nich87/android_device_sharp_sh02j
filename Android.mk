LOCAL_PATH := $(call my-dir)


ifneq ($(filter sh02j,$(TARGET_DEVICE)),)
include $(call all-makefiles-under,$(LOCAL_PATH))
endif
