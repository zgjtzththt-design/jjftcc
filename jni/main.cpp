#include "mod/amlmod.h"
#include "mod/iaml.h"
#include "mod/logger.h"
#include "mod/config.h"

#include "GTASATypes.h"
#include "PoliceConfig.h"
#include "GTA6Police.h"

#include <string>

MYMODCFG(
    "net.gta6.police.aml",
    "GTA 6 Realistic Police System",
    "1.0.0",
    "GTA6PoliceAML"
)
NEEDGAME("com.rockstargames.gtasa")

AML_EXPORT IAML* aml = nullptr;

// Original trampolines
static void (*Orig_RegisterCrime_Immed)(void*, int32_t, const CVector&, uint32_t, bool) = nullptr;
static void (*Orig_WantedUpdate)(void*) = nullptr;
static void (*Orig_HudDraw)() = nullptr;

static GTASABindings   g_Bindings{};
static PoliceModConfig g_Config{};

// Hook: CWanted::RegisterCrime(eCrimeType, CVector const&, unsigned int, bool)
static void Hook_RegisterCrime(void* self, int32_t crimeType, const CVector& pos,
                               uint32_t crimeId, bool policeDontCare) {
    if (g_GTA6Police.OnRegisterCrime(reinterpret_cast<CWantedHeader*>(self),
                                     crimeType, pos, crimeId, policeDontCare)) {
        if (Orig_RegisterCrime) {
            Orig_RegisterCrime(self, crimeType, pos, crimeId, policeDontCare);
        }
    }
}

// Hook: CWanted::RegisterCrime_Immediately(eCrimeType, CVector const&, unsigned int, bool)
static void Hook_RegisterCrime_Immed(void* self, int32_t crimeType, const CVector& pos,
                                     uint32_t crimeId, bool policeDontCare) {
    if (g_GTA6Police.OnRegisterCrime(reinterpret_cast<CWantedHeader*>(self),
                                     crimeType, pos, crimeId, policeDontCare)) {
        if (Orig_RegisterCrime_Immed) {
            Orig_RegisterCrime_Immed(self, crimeType, pos, crimeId, policeDontCare);
        }
    }
}

// Hook: CWanted::Update()
static void Hook_WantedUpdate(void* self) {
    if (Orig_WantedUpdate) {
        Orig_WantedUpdate(self);
    }
    g_GTA6Police.OnWantedUpdate(reinterpret_cast<CWantedHeader*>(self));
}

// Hook: CHud::Draw()
static void Hook_HudDraw() {
    if (Orig_HudDraw) {
        Orig_HudDraw();
    }
    g_GTA6Police.OnHudDraw();
}

template <typename T>
static void ResolveSym(void* hLib, const char* symName, T& outPtr, bool required = false) {
    uintptr_t addr = aml->GetSym(hLib, symName);
    outPtr = reinterpret_cast<T>(addr);
    if (!addr) {
        if (required) {
            Logger::Error("Missing required symbol: %s", symName);
        } else {
            Logger::Warn("Optional symbol not found: %s", symName);
        }
    }
}

static bool InitGTASABindings(void* hGTASA) {
    ResolveSym(hGTASA, "RsGlobal", g_Bindings.rsGlobal, true);

    ResolveSym(hGTASA, "_ZN6CTimer11ms_fTimeStepE", g_Bindings.timeStep, false);
    ResolveSym(hGTASA, "_ZN6CTimer22m_snTimeInMillisecondsE", g_Bindings.timeInMs, false);
    ResolveSym(hGTASA, "_ZN8CWeather4RainE", g_Bindings.rain, false);
    ResolveSym(hGTASA, "_ZN8CWeather9FoggynessE", g_Bindings.foggyness, false);

    ResolveSym(hGTASA, "_Z16RwRenderStateSet13RwRenderStatePv", g_Bindings.RwRenderStateSet, false);
    ResolveSym(hGTASA, "_Z16RwRenderStateGet13RwRenderStatePv", g_Bindings.RwRenderStateGet, false);
    ResolveSym(hGTASA, "_ZN9CSprite2d8DrawRectERK5CRectRK5CRGBA", g_Bindings.CSprite2d_DrawRect, false);

    ResolveSym(hGTASA, "_ZN5CFont8SetScaleEff", g_Bindings.CFont_SetScale, false);
    ResolveSym(hGTASA, "_ZN5CFont8SetColorE5CRGBA", g_Bindings.CFont_SetColor, false);
    ResolveSym(hGTASA, "_ZN5CFont21SetDropShadowPositionEa", g_Bindings.CFont_SetDropShadowPosition, false);
    ResolveSym(hGTASA, "_ZN5CFont10SetDropColorE5CRGBA", g_Bindings.CFont_SetDropColor, false);
    ResolveSym(hGTASA, "_ZN5CFont10SetFontStyleEh", g_Bindings.CFont_SetFontStyle, false);
    ResolveSym(hGTASA, "_ZN5CFont14SetOrientationEh", g_Bindings.CFont_SetOrientation, false);
    ResolveSym(hGTASA, "_ZN5CFont15SetProportionalEh", g_Bindings.CFont_SetProportional, false);
    ResolveSym(hGTASA, "_ZN5CFont13SetBackgroundEhh", g_Bindings.CFont_SetBackground, false);
    ResolveSym(hGTASA, "_ZN5CFont11PrintStringEffPt", g_Bindings.CFont_PrintString, false);
    ResolveSym(hGTASA, "_ZN5CFont16RenderFontBufferEv", g_Bindings.CFont_RenderFontBuffer, false);

    ResolveSym(hGTASA, "_ZN7CWanted14SetWantedLevelEi", g_Bindings.CWanted_SetWantedLevel, false);
    ResolveSym(hGTASA, "_ZN7CWanted20SetWantedLevelNoDropEi", g_Bindings.CWanted_SetWantedLevelNoDrop, false);
    ResolveSym(hGTASA, "_Z13FindPlayerPedi", g_Bindings.FindPlayerPed, false);
    ResolveSym(hGTASA, "_Z23FindPlayerCentreOfWorldi", g_Bindings.FindPlayerCentreOfWorld, false);

    if (!g_Bindings.rsGlobal) {
        Logger::Error("Core GTA SA symbols missing; aborting GTA6Police hooks.");
        return false;
    }

    return true;
}

extern "C" __attribute__((visibility("default"))) void OnModPreLoad() {
    // Reserved for AML loader compatibility
}

ON_MOD_LOAD() {
    if (!aml) {
        Logger::Error("AML interface pointer is null!");
        return;
    }

    void* hGTASA = aml->GetLib("libGTASA.so");
    if (!hGTASA) {
        Logger::Error("Failed to get handle for libGTASA.so");
        return;
    }

    std::string cfgPath = std::string(aml->GetConfigPath()) + "/GTA6Police.ini";
    Config ini(cfgPath.c_str());
    g_Config.LoadFromConfig(ini);
    if (!ini.IsLoaded()) {
        ini.Save();
        Logger::Info("Created default config at %s", cfgPath.c_str());
    }

    if (!g_Config.enabled) {
        Logger::Info("GTA6Police is disabled via GTA6Police.ini.");
        return;
    }

    if (!InitGTASABindings(hGTASA)) {
        return;
    }

    g_GTA6Police.Initialize(g_Bindings, g_Config);

    uintptr_t symRegCrime = aml->GetSym(hGTASA, "_ZN7CWanted13RegisterCrimeE10eCrimeTypeRK7CVectorjb");
    if (symRegCrime) {
        aml->Hook(reinterpret_cast<void*>(symRegCrime),
                  reinterpret_cast<void*>(Hook_RegisterCrime),
                  reinterpret_cast<void**>(&Orig_RegisterCrime));
        Logger::Info("Hooked CWanted::RegisterCrime");
    }

    uintptr_t symRegImmed = aml->GetSym(hGTASA, "_ZN7CWanted25RegisterCrime_ImmediatelyE10eCrimeTypeRK7CVectorjb");
    if (symRegImmed) {
        aml->Hook(reinterpret_cast<void*>(symRegImmed),
                  reinterpret_cast<void*>(Hook_RegisterCrime_Immed),
                  reinterpret_cast<void**>(&Orig_RegisterCrime_Immed));
        Logger::Info("Hooked CWanted::RegisterCrime_Immediately");
    }

    uintptr_t symWantedUpdate = aml->GetSym(hGTASA, "_ZN7CWanted6UpdateEv");
    if (symWantedUpdate) {
        aml->Hook(reinterpret_cast<void*>(symWantedUpdate),
                  reinterpret_cast<void*>(Hook_WantedUpdate),
                  reinterpret_cast<void**>(&Orig_WantedUpdate));
        Logger::Info("Hooked CWanted::Update");
    } else {
        Logger::Error("Could not find CWanted::Update symbol!");
    }

    uintptr_t symHudDraw = aml->GetSym(hGTASA, "_ZN4CHud4DrawEv");
    if (symHudDraw) {
        aml->Hook(reinterpret_cast<void*>(symHudDraw),
                  reinterpret_cast<void*>(Hook_HudDraw),
                  reinterpret_cast<void**>(&Orig_HudDraw));
        Logger::Info("Hooked CHud::Draw");
    }
}

ON_MOD_UNLOAD() {
    Logger::Info("GTA6Police unloaded.");
}
