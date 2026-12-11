#pragma once

#include <stdint.h>

#define AML_EXPORT extern "C" __attribute__((visibility("default")))

enum eGameIdent {
    GTA_SA = 0,
    GTA_VC = 1,
    GTA_III = 2,
    GTA_LCS = 3,
    BULLY = 4
};

struct ModInfo {
    const char* szGUID;
    const char* szName;
    const char* szVersion;
    const char* szAuthor;
};

#define MYMOD(guid, name, version, author) \
    static ModInfo modinfo_local = { guid, name, version, author }; \
    AML_EXPORT ModInfo* modinfo = &modinfo_local; \
    AML_EXPORT ModInfo* __GetModInfo() { return &modinfo_local; }

#define MYMODCFG(guid, name, version, author) \
    MYMOD(guid, name, version, author)

#define NEEDGAME(pkg) \
    AML_EXPORT const char* __GetTargetGame() { return pkg; }

#define BEGIN_DEPLIST() \
    AML_EXPORT const char** __GetDeps(int* count) { static const char* deps[] = {
#define ADD_DEP(guid) guid,
#define END_DEPLIST() \
    nullptr }; if(count) *count = (sizeof(deps) / sizeof(deps[0])) - 1; return deps; }

#define ON_MOD_LOAD() \
    AML_EXPORT void OnModLoad()

#define ON_MOD_UNLOAD() \
    AML_EXPORT void OnModUnload()
