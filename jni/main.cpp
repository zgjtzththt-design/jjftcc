#include "mod/amlmod.h"
#include "mod/iaml.h"
#include "mod/logger.h"
#include "mod/config.h"

#include <jni.h>
#include <android/keycodes.h>
#include <android/input.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

MYMODCFG(
    "net.gta6.focus.aml",
    "GTA 6 Focus (Slow-Motion)",
    "1.0.0",
    "GTA6FocusAML"
)
NEEDGAME("com.rockstargames.gtasa")

AML_EXPORT IAML* aml = nullptr;

// ============================================================================
// ABI-Safe RenderWare & GTA SA Types (ARMv7 & ARM64)
// ============================================================================
struct CRGBA {
    uint8_t r, g, b, a;
};

constexpr inline CRGBA MakeRGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return CRGBA{ r, g, b, a };
}

struct CRect {
    float left;
    float bottom;
    float right;
    float top;
};

struct RsGlobalType {
    const char* appName;
    int32_t maximumWidth;
    int32_t maximumHeight;
    int32_t maxFPS;
    int32_t quit;
};

enum RwRenderState : int32_t {
    rwRENDERSTATETEXTURERASTER     = 1,
    rwRENDERSTATEZTESTENABLE       = 6,
    rwRENDERSTATEZWRITEENABLE      = 8,
    rwRENDERSTATESRCBLEND          = 10,
    rwRENDERSTATEDESTBLEND         = 11,
    rwRENDERSTATEVERTEXALPHAENABLE = 12,
    rwRENDERSTATEFOGENABLE         = 14
};

enum RwBlendFunction : uintptr_t {
    rwBLENDSRCALPHA    = 5,
    rwBLENDINVSRCALPHA = 6
};

// ============================================================================
// Mod Configuration (loaded from GTA6Focus.ini)
// ============================================================================
struct FocusConfig {
    bool    enabled               = true;
    float   slowTimeScale         = 0.35f; // Game speed during Focus
    float   maxEnergySec          = 10.0f; // Maximum Focus duration (seconds)
    float   rechargeRatePerSec    = 1.67f; // Energy recharged per real second when OFF
    float   minActivateEnergySec  = 0.8f;  // Minimum energy required to activate Focus
    uint8_t filterR               = 128;   // Subtle pale purple tint (R)
    uint8_t filterG               = 55;    // Subtle pale purple tint (G)
    uint8_t filterB               = 205;   // Subtle pale purple tint (B)
    uint8_t filterAlpha           = 44;    // Opacity (0 - 180)
    bool    blockVolumeInPause    = false; // Allow adjusting device volume in Pause Menu
    bool    showHudEnergyBar      = true;  // Draw Focus energy bar on HUD
    float   hudBarPosY            = 0.135f;

    void Load(Config& cfg) {
        enabled              = cfg.GetBool("General", "Enabled", enabled);
        slowTimeScale        = std::clamp(cfg.GetFloat("Focus", "TimeScale", slowTimeScale), 0.10f, 0.90f);
        maxEnergySec         = std::clamp(cfg.GetFloat("Focus", "MaxEnergySec", maxEnergySec), 2.0f, 60.0f);
        rechargeRatePerSec   = std::clamp(cfg.GetFloat("Focus", "RechargeRatePerSec", rechargeRatePerSec), 0.2f, 15.0f);
        minActivateEnergySec = std::clamp(cfg.GetFloat("Focus", "MinActivateEnergySec", minActivateEnergySec), 0.1f, maxEnergySec * 0.5f);

        filterR     = static_cast<uint8_t>(std::clamp(cfg.GetInt("Visual", "FilterRed", filterR), 0, 255));
        filterG     = static_cast<uint8_t>(std::clamp(cfg.GetInt("Visual", "FilterGreen", filterG), 0, 255));
        filterB     = static_cast<uint8_t>(std::clamp(cfg.GetInt("Visual", "FilterBlue", filterB), 0, 255));
        filterAlpha = static_cast<uint8_t>(std::clamp(cfg.GetInt("Visual", "FilterAlpha", filterAlpha), 0, 180));

        blockVolumeInPause = cfg.GetBool("Input", "BlockVolumeInPauseMenu", blockVolumeInPause);
        showHudEnergyBar   = cfg.GetBool("HUD", "ShowEnergyBar", showHudEnergyBar);
        hudBarPosY         = std::clamp(cfg.GetFloat("HUD", "BarPosY", hudBarPosY), 0.04f, 0.90f);
    }
};

// ============================================================================
// Resolved GTA SA Pointers & Function Trampolines
// ============================================================================
static RsGlobalType* g_RsGlobal        = nullptr;
static float*        g_TimeScale       = nullptr; // CTimer::ms_fTimeScale
static bool*         g_UserPause       = nullptr; // CTimer::m_UserPause
static bool*         g_CodePause       = nullptr; // CTimer::m_CodePause

static int32_t (*RwRenderStateSet)(RwRenderState, void*) = nullptr;
static int32_t (*RwRenderStateGet)(RwRenderState, void*) = nullptr;
static void    (*CSprite2d_DrawRect)(const CRect&, const CRGBA&) = nullptr;

static void (*CFont_SetScale)(float, float) = nullptr;
static void (*CFont_SetColor)(CRGBA) = nullptr;
static void (*CFont_SetDropShadowPosition)(int8_t) = nullptr;
static void (*CFont_SetDropColor)(CRGBA) = nullptr;
static void (*CFont_SetFontStyle)(uint8_t) = nullptr;
static void (*CFont_SetOrientation)(uint8_t) = nullptr;
static void (*CFont_SetProportional)(uint8_t) = nullptr;
static void (*CFont_SetBackground)(uint8_t, uint8_t) = nullptr;
static void (*CFont_PrintString)(float, float, uint16_t*) = nullptr;
static void (*CFont_RenderFontBuffer)() = nullptr;

// Original hooked functions
static jboolean (*Orig_NvKeyEvent)(JNIEnv*, jobject, jint, jint, jint, jobject) = nullptr;
static void     (*Orig_AndKeyboardHandler)(int32_t, int32_t, int32_t) = nullptr;
static void     (*Orig_CTimerUpdate)() = nullptr;
static void     (*Orig_CHudDraw)() = nullptr;

// ============================================================================
// Focus Runtime State (Thread-Safe UI -> Game Thread Command Bridge)
// ============================================================================
enum class FocusCmd : uint8_t {
    None = 0,
    Activate = 1,
    Deactivate = 2
};

static FocusConfig         g_Cfg{};
static std::atomic<uint8_t> g_PendingCmd{ static_cast<uint8_t>(FocusCmd::None) };
static std::atomic<bool>    g_FocusActive{ false };

static float g_FocusEnergy = 10.0f;
static bool  g_HasClockRef = false;
static std::chrono::steady_clock::time_point g_LastTick{};

static inline bool IsGamePaused() {
    const bool userP = g_UserPause ? (*g_UserPause) : false;
    const bool codeP = g_CodePause ? (*g_CodePause) : false;
    return userP || codeP;
}

static inline void SetTimeScaleImmediate(float scale) {
    if (g_TimeScale) {
        *g_TimeScale = scale;
    }
}

static inline void ActivateFocusImmediate() {
    if (g_FocusEnergy >= g_Cfg.minActivateEnergySec) {
        g_FocusActive.store(true, std::memory_order_release);
        SetTimeScaleImmediate(g_Cfg.slowTimeScale);
    }
}

static inline void DeactivateFocusImmediate() {
    g_FocusActive.store(false, std::memory_order_release);
    SetTimeScaleImmediate(1.0f);
}

static void AsciiToGxt(const char* src, uint16_t* dst, size_t maxChars) {
    size_t i = 0;
    while (src[i] != '\0' && i + 1 < maxChars) {
        dst[i] = static_cast<uint8_t>(src[i]);
        ++i;
    }
    dst[i] = 0;
}

// ============================================================================
// 1. Android Input Hooks (Volume Up = 24, Volume Down = 25)
//    Intercepts & blocks Android system volume bar during gameplay
// ============================================================================
static bool HandleVolumeKey(int32_t action, int32_t keyCode) {
    if (!g_Cfg.enabled) return false;
    if (IsGamePaused() && !g_Cfg.blockVolumeInPause) return false;

    if (keyCode == AKEYCODE_VOLUME_UP) { // 24
        if (action == AKEY_EVENT_ACTION_DOWN) {
            g_PendingCmd.store(static_cast<uint8_t>(FocusCmd::Activate), std::memory_order_release);
        }
        return true; // Consume DOWN & UP so Android OS volume UI never appears
    }

    if (keyCode == AKEYCODE_VOLUME_DOWN) { // 25
        if (action == AKEY_EVENT_ACTION_DOWN) {
            g_PendingCmd.store(static_cast<uint8_t>(FocusCmd::Deactivate), std::memory_order_release);
            // Instant speed reset on cancel
            g_FocusActive.store(false, std::memory_order_release);
            SetTimeScaleImmediate(1.0f);
        }
        return true; // Consume DOWN & UP so Android OS volume UI never appears
    }

    return false;
}

// Primary Hook: Java_com_nvidia_devtech_NvEventQueueActivity_keyEvent
static jboolean Hook_NvKeyEvent(JNIEnv* env, jobject thiz, jint action,
                                jint unicodeChar, jint keyCode, jobject event) {
    // Handle both (action, unicodeChar, keyCode) and swapped (action, keyCode, unicodeChar) APK variants
    const jint resolvedKey = (keyCode != 0) ? keyCode : unicodeChar;
    if (HandleVolumeKey(static_cast<int32_t>(action), static_cast<int32_t>(resolvedKey))) {
        return JNI_TRUE;
    }

    if (Orig_NvKeyEvent) {
        return Orig_NvKeyEvent(env, thiz, action, unicodeChar, keyCode, event);
    }
    return JNI_FALSE;
}

// Secondary Fallback Hook: AND_KeyboardHandler (if NvEventQueueActivity_keyEvent is absent)
static void Hook_AndKeyboardHandler(int32_t action, int32_t keyCode, int32_t meta) {
    if (HandleVolumeKey(action, keyCode)) {
        return;
    }
    if (Orig_AndKeyboardHandler) {
        Orig_AndKeyboardHandler(action, keyCode, meta);
    }
}

// ============================================================================
// 2. Game Loop Hook: CTimer::Update() — Time Scale & Real-Time Energy Timer
// ============================================================================
static void Hook_CTimerUpdate() {
    const auto now = std::chrono::steady_clock::now();
    float realDt = 0.0f;
    if (g_HasClockRef) {
        realDt = std::chrono::duration<float>(now - g_LastTick).count();
        realDt = std::clamp(realDt, 0.0f, 0.1f);
    } else {
        g_HasClockRef = true;
    }
    g_LastTick = now;

    // Process pending Volume Up / Down command on the game thread
    const FocusCmd cmd = static_cast<FocusCmd>(
        g_PendingCmd.exchange(static_cast<uint8_t>(FocusCmd::None), std::memory_order_acq_rel)
    );
    if (cmd == FocusCmd::Activate) {
        if (!IsGamePaused()) {
            ActivateFocusImmediate();
        }
    } else if (cmd == FocusCmd::Deactivate) {
        DeactivateFocusImmediate();
    }

    // Pause safety: ensure time scale returns to normal while paused
    if (IsGamePaused()) {
        if (g_FocusActive.load(std::memory_order_acquire)) {
            DeactivateFocusImmediate();
        }
        if (Orig_CTimerUpdate) Orig_CTimerUpdate();
        return;
    }

    // Update Focus Energy & Time Scale
    if (g_FocusActive.load(std::memory_order_acquire)) {
        g_FocusEnergy = std::max(0.0f, g_FocusEnergy - realDt);
        if (g_FocusEnergy <= 0.0f) {
            // Energy depleted -> immediately restore normal speed
            DeactivateFocusImmediate();
        } else {
            SetTimeScaleImmediate(g_Cfg.slowTimeScale);
        }
    } else {
        if (g_FocusEnergy < g_Cfg.maxEnergySec) {
            g_FocusEnergy = std::min(g_Cfg.maxEnergySec, g_FocusEnergy + realDt * g_Cfg.rechargeRatePerSec);
        }
    }

    if (Orig_CTimerUpdate) {
        Orig_CTimerUpdate();
    }
}

// ============================================================================
// 3. Visual Filter & Focus Energy Bar: CHud::Draw()
// ============================================================================
static void DrawRectSafe(float x, float y, float w, float h, CRGBA col) {
    if (!CSprite2d_DrawRect) return;
    CRect rect{ x, y + h, x + w, y };
    CSprite2d_DrawRect(rect, col);
}

static void DrawHudLabel(float x, float y, float scaleW, float scaleH, CRGBA col, const char* text) {
    if (!CFont_PrintString || !CFont_SetScale || !CFont_SetColor) return;

    uint16_t buf[48]{};
    AsciiToGxt(text, buf, sizeof(buf) / sizeof(buf[0]));

    if (CFont_SetBackground)         CFont_SetBackground(0, 0);
    if (CFont_SetProportional)       CFont_SetProportional(1);
    if (CFont_SetFontStyle)          CFont_SetFontStyle(2);
    if (CFont_SetOrientation)        CFont_SetOrientation(0);
    if (CFont_SetDropShadowPosition) CFont_SetDropShadowPosition(1);
    if (CFont_SetDropColor)          CFont_SetDropColor(MakeRGBA(0, 0, 0, 210));

    CFont_SetScale(scaleW, scaleH);
    CFont_SetColor(col);
    CFont_PrintString(x, y, buf);
    if (CFont_RenderFontBuffer) {
        CFont_RenderFontBuffer();
    }
}

static void Hook_CHudDraw() {
    if (Orig_CHudDraw) {
        Orig_CHudDraw();
    }

    if (!g_Cfg.enabled || !g_RsGlobal || !CSprite2d_DrawRect) return;

    const bool active = g_FocusActive.load(std::memory_order_acquire);
    const float energyRatio = std::clamp(g_FocusEnergy / std::max(0.1f, g_Cfg.maxEnergySec), 0.0f, 1.0f);
    const bool showBar = g_Cfg.showHudEnergyBar && (active || energyRatio < 0.995f);

    // Nothing to render when Focus is OFF and energy is full
    if (!active && !showBar) return;

    const float screenW = static_cast<float>(g_RsGlobal->maximumWidth);
    const float screenH = static_cast<float>(g_RsGlobal->maximumHeight);
    if (screenW <= 1.0f || screenH <= 1.0f) return;

    // Save RenderWare states cleanly
    uint32_t prevZTest = 1, prevZWrite = 1, prevAlpha = 1;
    uint32_t prevSrc = static_cast<uint32_t>(rwBLENDSRCALPHA);
    uint32_t prevDst = static_cast<uint32_t>(rwBLENDINVSRCALPHA);

    if (RwRenderStateGet) {
        RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &prevZTest);
        RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, &prevZWrite);
        RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, &prevAlpha);
        RwRenderStateGet(rwRENDERSTATESRCBLEND, &prevSrc);
        RwRenderStateGet(rwRENDERSTATEDESTBLEND, &prevDst);
    }

    if (RwRenderStateSet) {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(0));
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(0));
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(1));
        RwRenderStateSet(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(rwBLENDSRCALPHA));
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(rwBLENDINVSRCALPHA));
    }

    // 1. Subtle Pale Purple Screen Filter (removed immediately when Focus is deactivated)
    if (active && g_Cfg.filterAlpha > 0) {
        DrawRectSafe(0.0f, 0.0f, screenW, screenH,
                     MakeRGBA(g_Cfg.filterR, g_Cfg.filterG, g_Cfg.filterB, g_Cfg.filterAlpha));

        // Soft darker violet top & bottom cinematic framing strips
        const uint8_t edgeAlpha = static_cast<uint8_t>(std::min(120, static_cast<int>(g_Cfg.filterAlpha) + 24));
        const float edgeH = screenH * 0.032f;
        DrawRectSafe(0.0f, 0.0f, screenW, edgeH, MakeRGBA(70, 22, 130, edgeAlpha));
        DrawRectSafe(0.0f, screenH - edgeH, screenW, edgeH, MakeRGBA(70, 22, 130, edgeAlpha));
    }

    // 2. Focus Energy / Stamina Bar on HUD
    if (showBar) {
        const float barW = screenW * 0.20f;
        const float barH = std::max(8.0f, screenH * 0.016f);
        const float barX = (screenW - barW) * 0.5f;
        const float barY = screenH * g_Cfg.hudBarPosY;
        const float pad  = 2.0f;

        // Dark backdrop container
        DrawRectSafe(barX - pad, barY - pad, barW + pad * 2.0f, barH + pad * 2.0f,
                     MakeRGBA(14, 10, 24, 195));

        // Subtle empty track
        DrawRectSafe(barX, barY, barW, barH, MakeRGBA(48, 34, 72, 175));

        // Active / Recharging fill
        CRGBA fillCol = active
            ? MakeRGBA(190, 105, 255, 245)  // Vibrant GTA 6 Focus Violet
            : MakeRGBA(135, 115, 210, 215); // Soft recharging lavender
        DrawRectSafe(barX, barY, barW * energyRatio, barH, fillCol);

        // Optional status text above bar
        char label[32];
        std::snprintf(label, sizeof(label), active ? "FOCUS %.1fs" : "RECHARGING %.0f%%",
                      active ? g_FocusEnergy : (energyRatio * 100.0f));
        DrawHudLabel(barX + barW * 0.5f, barY - screenH * 0.026f,
                     screenW * 0.00033f, screenH * 0.00075f,
                     active ? MakeRGBA(225, 175, 255, 255) : MakeRGBA(195, 185, 230, 220),
                     label);
    }

    // Restore RenderWare states cleanly
    if (RwRenderStateSet) {
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(static_cast<uintptr_t>(prevZTest)));
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(static_cast<uintptr_t>(prevZWrite)));
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(static_cast<uintptr_t>(prevAlpha)));
        RwRenderStateSet(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(static_cast<uintptr_t>(prevSrc)));
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(static_cast<uintptr_t>(prevDst)));
    }
}

// ============================================================================
// Symbol Resolution & AML Entry Points
// ============================================================================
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

extern "C" __attribute__((visibility("default"))) void OnModPreLoad() {}

ON_MOD_LOAD() {
    if (!aml) {
        Logger::Error("AML interface pointer is null!");
        return;
    }

    void* hGTASA = aml->GetLib("libGTASA.so");
    if (!hGTASA) {
        Logger::Error("Failed to locate libGTASA.so");
        return;
    }

    // Load or generate GTA6Focus.ini
    std::string cfgPath = std::string(aml->GetConfigPath()) + "/GTA6Focus.ini";
    Config ini(cfgPath.c_str());
    g_Cfg.Load(ini);
    if (!ini.IsLoaded()) {
        ini.Save();
        Logger::Info("Created default config at %s", cfgPath.c_str());
    }

    if (!g_Cfg.enabled) {
        Logger::Info("GTA6Focus is disabled via GTA6Focus.ini");
        return;
    }

    g_FocusEnergy = g_Cfg.maxEnergySec;

    // Resolve core GTA SA symbols
    ResolveSym(hGTASA, "RsGlobal", g_RsGlobal, true);
    ResolveSym(hGTASA, "_ZN6CTimer13ms_fTimeScaleE", g_TimeScale, true);
    ResolveSym(hGTASA, "_ZN6CTimer11m_UserPauseE", g_UserPause, false);
    ResolveSym(hGTASA, "_ZN6CTimer12m_CodePauseE", g_CodePause, false);

    ResolveSym(hGTASA, "_Z16RwRenderStateSet13RwRenderStatePv", RwRenderStateSet, false);
    ResolveSym(hGTASA, "_Z16RwRenderStateGet13RwRenderStatePv", RwRenderStateGet, false);
    ResolveSym(hGTASA, "_ZN9CSprite2d8DrawRectERK5CRectRK5CRGBA", CSprite2d_DrawRect, true);

    ResolveSym(hGTASA, "_ZN5CFont8SetScaleEff", CFont_SetScale, false);
    ResolveSym(hGTASA, "_ZN5CFont8SetColorE5CRGBA", CFont_SetColor, false);
    ResolveSym(hGTASA, "_ZN5CFont21SetDropShadowPositionEa", CFont_SetDropShadowPosition, false);
    ResolveSym(hGTASA, "_ZN5CFont10SetDropColorE5CRGBA", CFont_SetDropColor, false);
    ResolveSym(hGTASA, "_ZN5CFont10SetFontStyleEh", CFont_SetFontStyle, false);
    ResolveSym(hGTASA, "_ZN5CFont14SetOrientationEh", CFont_SetOrientation, false);
    ResolveSym(hGTASA, "_ZN5CFont15SetProportionalEh", CFont_SetProportional, false);
    ResolveSym(hGTASA, "_ZN5CFont13SetBackgroundEhh", CFont_SetBackground, false);
    ResolveSym(hGTASA, "_ZN5CFont11PrintStringEffPt", CFont_PrintString, false);
    ResolveSym(hGTASA, "_ZN5CFont16RenderFontBufferEv", CFont_RenderFontBuffer, false);

    if (!g_RsGlobal || !g_TimeScale || !CSprite2d_DrawRect) {
        Logger::Error("Core symbols missing; aborting GTA6Focus hooks.");
        return;
    }

    // Hook Input: NvEventQueueActivity::keyEvent (blocks Android system volume slider)
    uintptr_t symNvKey = aml->GetSym(hGTASA, "Java_com_nvidia_devtech_NvEventQueueActivity_keyEvent");
    if (symNvKey) {
        aml->Hook(reinterpret_cast<void*>(symNvKey),
                  reinterpret_cast<void*>(Hook_NvKeyEvent),
                  reinterpret_cast<void**>(&Orig_NvKeyEvent));
        Logger::Info("Hooked Java_com_nvidia_devtech_NvEventQueueActivity_keyEvent");
    } else {
        // Fallback to native AND_KeyboardHandler if JNI symbol is renamed
        uintptr_t symAndKey = aml->GetSym(hGTASA, "_Z19AND_KeyboardHandleriii");
        if (!symAndKey) symAndKey = aml->GetSym(hGTASA, "_Z19AND_KeyboardHandlerbii");
        if (symAndKey) {
            aml->Hook(reinterpret_cast<void*>(symAndKey),
                      reinterpret_cast<void*>(Hook_AndKeyboardHandler),
                      reinterpret_cast<void**>(&Orig_AndKeyboardHandler));
            Logger::Info("Hooked AND_KeyboardHandler fallback");
        } else {
            Logger::Error("Could not locate NvEventQueueActivity_keyEvent or AND_KeyboardHandler!");
        }
    }

    // Hook CTimer::Update for TimeScale & real-time 10s Focus energy
    uintptr_t symTimerUpdate = aml->GetSym(hGTASA, "_ZN6CTimer6UpdateEv");
    if (symTimerUpdate) {
        aml->Hook(reinterpret_cast<void*>(symTimerUpdate),
                  reinterpret_cast<void*>(Hook_CTimerUpdate),
                  reinterpret_cast<void**>(&Orig_CTimerUpdate));
        Logger::Info("Hooked CTimer::Update");
    } else {
        Logger::Error("Could not find CTimer::Update symbol!");
    }

    // Hook CHud::Draw for purple Focus screen filter & HUD energy bar
    uintptr_t symHudDraw = aml->GetSym(hGTASA, "_ZN4CHud4DrawEv");
    if (symHudDraw) {
        aml->Hook(reinterpret_cast<void*>(symHudDraw),
                  reinterpret_cast<void*>(Hook_CHudDraw),
                  reinterpret_cast<void**>(&Orig_CHudDraw));
        Logger::Info("Hooked CHud::Draw");
    } else {
        Logger::Error("Could not find CHud::Draw symbol!");
    }
}

ON_MOD_UNLOAD() {
    DeactivateFocusImmediate();
    Logger::Info("GTA6Focus unloaded and TimeScale restored.");
}
