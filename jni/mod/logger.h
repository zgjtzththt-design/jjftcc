#pragma once

#include <android/log.h>
#include <stdarg.h>

#ifndef LOG_TAG
#define LOG_TAG "RealisticSunAML"
#endif

class Logger {
public:
    static void Info(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        __android_log_vprint(ANDROID_LOG_INFO, LOG_TAG, fmt, args);
        va_end(args);
    }

    static void Warn(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        __android_log_vprint(ANDROID_LOG_WARN, LOG_TAG, fmt, args);
        va_end(args);
    }

    static void Error(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        __android_log_vprint(ANDROID_LOG_ERROR, LOG_TAG, fmt, args);
        va_end(args);
    }

    static void Debug(const char* fmt, ...) {
#ifdef _DEBUG
        va_list args;
        va_start(args, fmt);
        __android_log_vprint(ANDROID_LOG_DEBUG, LOG_TAG, fmt, args);
        va_end(args);
#else
        (void)fmt;
#endif
    }
};
