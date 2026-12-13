LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

LOCAL_MODULE        := GTA6Focus
LOCAL_CPP_EXTENSION := .cpp

LOCAL_C_INCLUDES := $(LOCAL_PATH) $(LOCAL_PATH)/mod

LOCAL_SRC_FILES := main.cpp

LOCAL_CPPFLAGS := \
    -std=c++17 \
    -O3 \
    -ffast-math \
    -fvisibility=hidden \
    -fomit-frame-pointer \
    -Wall \
    -Wextra \
    -Wno-unused-parameter \
    -Wno-missing-field-initializers

LOCAL_LDFLAGS := \
    -Wl,--gc-sections \
    -Wl,--strip-all

LOCAL_LDLIBS := -llog -ldl

include $(BUILD_SHARED_LIBRARY)
