LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

LOCAL_MODULE    := RealisticSun
LOCAL_CPP_EXTENSION := .cpp

LOCAL_C_INCLUDES := $(LOCAL_PATH) $(LOCAL_PATH)/mod

LOCAL_SRC_FILES := \
    main.cpp \
    RealisticSun.cpp

LOCAL_CPPFLAGS := \
    -std=c++17 \
    -O3 \
    -ffast-math \
    -funroll-loops \
    -fvisibility=hidden \
    -fomit-frame-pointer \
    -Wall \
    -Wextra \
    -Wno-unused-parameter \
    -Wno-missing-field-initializers

LOCAL_LDFLAGS := \
    -Wl,--gc-sections \
    -Wl,--strip-all

LOCAL_LDLIBS := -llog -lGLESv2 -ldl

include $(BUILD_SHARED_LIBRARY)
