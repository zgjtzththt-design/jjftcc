#include "mod/amlmod.h"
#include "mod/iaml.h"
#include "mod/logger.h"
#include "mod/config.h"

#include "GTASATypes.h"
#include "SunConfig.h"
#include "RealisticSun.h"

#include <string>

MYMODCFG(
    "net.realistic.sun.aml",
    "Realistic Sun & Atmosphere",
    "1.2.0",
    "RealisticSunAML"
)
NEEDGAME("com.rockstargames.gtasa")

AML_EXPORT IAML* aml = nullptr;

// Original function trampolines
static void (*Orig_DoSunAndMoon)() = nullptr;
static void (*Orig_RenderSunReflection)() = nullptr;
static void (*Orig_TimeCycleUpdate)() = nullptr;

static GTASABindings g_Bindings{};
static SunModConfig  g_Config{};

// Hooked CCoronas::DoSunAndMoon()
static void Hook_DoSunAndMoon() {
    if (Orig_DoSunAndMoon && !g_Config.replaceVanillaSun) {
        Orig_DoSunAndMoon();
    } else if (Orig_DoSunAndMoon && g_Config.replaceVanillaSun) {
        // Still allow vanilla moon / base corona update at night when sun is below horizon
        if (g_Bindings.gameClockHours) {
            const uint8_t hr = *g_Bindings.gameClockHours;
            if (hr >= 21 || hr <= 4) {
                Orig_DoSunAndMoon();
            }
        }
    }

    g_RealisticSun.RenderRealisticSun();
}

// Hooked CCoronas::RenderSunReflection()
static void Hook_RenderSunReflection() {
    if (Orig_RenderSunReflection) {
        Orig_RenderSunReflection();
        // Subtle second pass when sun is bright and unobstructed for richer water/road specular shimmer
        if (g_RealisticSun.ShouldBoostReflection() && g_RealisticSun.GetVisibilityFactor() > 0.35f) {
            Orig_RenderSunReflection();
        }
    }
}

// Hooked CTimeCycle::Update()
static void Hook_TimeCycleUpdate() {
    if (Orig_TimeCycleUpdate) {
        Orig_TimeCycleUpdate();
    }
    g_RealisticSun.OnTimeCycleUpdate();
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
    ResolveSym(hGTASA, "gpCoronaTexture", g_Bindings.gpCoronaTexture, true);

    ResolveSym(hGTASA, "_ZN8CCoronas10SunScreenXE", g_Bindings.sunScreenX, true);
    ResolveSym(hGTASA, "_ZN8CCoronas10SunScreenYE", g_Bindings.sunScreenY, true);
    ResolveSym(hGTASA, "_ZN8CCoronas18SunBlockedByCloudsE", g_Bindings.sunBlockedByClouds, false);

    ResolveSym(hGTASA, "_ZN10CTimeCycle13m_VectorToSunE", g_Bindings.vectorToSun, false);
    ResolveSym(hGTASA, "_ZN10CTimeCycle20m_CurrentStoredValueE", g_Bindings.currentStoredValue, false);
    ResolveSym(hGTASA, "_ZN10CTimeCycle16m_CurrentColoursE", g_Bindings.currentColours, false);

    ResolveSym(hGTASA, "_ZN6CClock19ms_nGameClockHoursE", g_Bindings.gameClockHours, false);
    ResolveSym(hGTASA, "_ZN6CClock21ms_nGameClockMinutesE", g_Bindings.gameClockMinutes, false);

    ResolveSym(hGTASA, "_ZN8CWeather13CloudCoverageE", g_Bindings.cloudCoverage, false);
    ResolveSym(hGTASA, "_ZN8CWeather9FoggynessE", g_Bindings.foggyness, false);
    ResolveSym(hGTASA, "_ZN8CWeather4RainE", g_Bindings.rain, false);

    ResolveSym(hGTASA, "_ZN6CTimer11ms_fTimeStepE", g_Bindings.timeStep, false);
    ResolveSym(hGTASA, "_ZN6CTimer22m_snTimeInMillisecondsE", g_Bindings.timeInMs, false);

    ResolveSym(hGTASA, "_Z16RwRenderStateSet13RwRenderStatePv", g_Bindings.RwRenderStateSet, true);
    ResolveSym(hGTASA, "_Z16RwRenderStateGet13RwRenderStatePv", g_Bindings.RwRenderStateGet, false);
    ResolveSym(hGTASA, "_ZN9CSprite2d4DrawEffffffffRK5CRGBA", g_Bindings.CSprite2d_DrawQuad, false);
    ResolveSym(hGTASA, "_ZN9CSprite2d4DrawERK5CRectRK5CRGBA", g_Bindings.CSprite2d_Draw, false);
    ResolveSym(hGTASA, "_ZN7CSprite18RenderOneXLUSpriteEfffffhhhhsfhh", g_Bindings.CSprite_RenderOneXLUSprite, false);

    if (!g_Bindings.rsGlobal || !g_Bindings.gpCoronaTexture ||
        !g_Bindings.sunScreenX || !g_Bindings.sunScreenY ||
        !g_Bindings.RwRenderStateSet ||
        (!g_Bindings.CSprite2d_DrawQuad && !g_Bindings.CSprite2d_Draw)) {
        Logger::Error("Core GTA SA symbols missing; aborting RealisticSun hooks.");
        return false;
    }

    return true;
}

extern "C" __attribute__((visibility("default"))) void OnModPreLoad() {
    // Reserved for early AML loader compatibility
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

    // Load or generate RealisticSun.ini in AML config directory
    std::string cfgPath = std::string(aml->GetConfigPath()) + "/RealisticSun.ini";
    Config ini(cfgPath.c_str());
    g_Config.LoadFromConfig(ini);
    if (!ini.IsLoaded()) {
        ini.Save();
        Logger::Info("Created default config at %s", cfgPath.c_str());
    }

    if (!g_Config.enabled) {
        Logger::Info("RealisticSun is disabled via RealisticSun.ini.");
        return;
    }

    if (!InitGTASABindings(hGTASA)) {
        return;
    }

    g_RealisticSun.Initialize(g_Bindings, g_Config);

    // Install hooks safely via symbol lookup
    uintptr_t symDoSunAndMoon = aml->GetSym(hGTASA, "_ZN8CCoronas12DoSunAndMoonEv");
    if (symDoSunAndMoon) {
        aml->Hook(reinterpret_cast<void*>(symDoSunAndMoon),
                  reinterpret_cast<void*>(Hook_DoSunAndMoon),
                  reinterpret_cast<void**>(&Orig_DoSunAndMoon));
        Logger::Info("Hooked CCoronas::DoSunAndMoon");
    } else {
        Logger::Error("Could not find CCoronas::DoSunAndMoon symbol!");
    }

    uintptr_t symSunRefl = aml->GetSym(hGTASA, "_ZN8CCoronas19RenderSunReflectionEv");
    if (symSunRefl) {
        aml->Hook(reinterpret_cast<void*>(symSunRefl),
                  reinterpret_cast<void*>(Hook_RenderSunReflection),
                  reinterpret_cast<void**>(&Orig_RenderSunReflection));
        Logger::Info("Hooked CCoronas::RenderSunReflection");
    }

    uintptr_t symTimeCycle = aml->GetSym(hGTASA, "_ZN10CTimeCycle6UpdateEv");
    if (symTimeCycle) {
        aml->Hook(reinterpret_cast<void*>(symTimeCycle),
                  reinterpret_cast<void*>(Hook_TimeCycleUpdate),
                  reinterpret_cast<void**>(&Orig_TimeCycleUpdate));
        Logger::Info("Hooked CTimeCycle::Update");
    }
}

ON_MOD_UNLOAD() {
    Logger::Info("RealisticSun unloaded.");
}
