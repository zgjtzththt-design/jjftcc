#pragma once

#include <stdint.h>
#include <stddef.h>

class IAML {
public:
    virtual ~IAML() = default;

    // Library & Symbol Resolution
    virtual const char* GetCurrentGame() = 0;
    virtual const char* GetConfigPath() = 0;
    virtual const char* GetDataPath() = 0;
    virtual void* GetLib(const char* szLib) = 0;
    virtual uintptr_t GetLibLength(const char* szLib) = 0;
    virtual uintptr_t GetSym(void* handle, const char* sym) = 0;
    virtual uintptr_t GetSym(uintptr_t libAddr, const char* sym) = 0;

    // Hooking & Patching
    virtual void Hook(void* handle, void* fnAddress, void** orgFnAddress = nullptr) = 0;
    virtual void HookPLT(void* handle, void* fnAddress, void** orgFnAddress = nullptr) = 0;
    virtual int Unprotect(uintptr_t addr, size_t len = 4) = 0;
    virtual void Write(uintptr_t dest, uintptr_t src, size_t size) = 0;
    virtual void Read(uintptr_t src, uintptr_t dest, size_t size) = 0;
    virtual void PlaceNOP(uintptr_t addr, size_t count = 1) = 0;
    virtual void PlaceJMP(uintptr_t addr, uintptr_t dest) = 0;
    virtual void PlaceRET(uintptr_t addr) = 0;

    // Mod Management
    virtual bool HasMod(const char* szGUID) = 0;
    virtual bool HasModOfVersion(const char* szGUID, const char* szVersion) = 0;
};

extern "C" __attribute__((visibility("default"))) IAML* aml;

// AML injects IAML* via dlsym("aml") before OnModLoad
#define GET_INTERFACE_NAME "GetInterface"
