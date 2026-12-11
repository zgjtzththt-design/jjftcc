#pragma once

#include <cstdint>

// ============================================================================
// GTA San Andreas Mobile (ARMv7 / ARM64) ABI-Safe Types for GTA6Police
// ============================================================================

struct CVector {
    float x, y, z;
};

// Pure trivial POD aggregate so pass-by-value & pass-by-ref match ARMv7/ARM64 ABI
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
    rwBLENDZERO        = 1,
    rwBLENDONE         = 2,
    rwBLENDSRCALPHA    = 5,
    rwBLENDINVSRCALPHA = 6
};

// GTA SA eCrimeType subset
enum eCrimeType : int32_t {
    CRIME_NONE                    = 0,
    CRIME_FIRE_WEAPON             = 1,
    CRIME_DAMAGED_PED             = 2,
    CRIME_DAMAGED_COP             = 3,
    CRIME_DAMAGED_CAR             = 4,
    CRIME_DAMAGED_COP_CAR         = 5,
    CRIME_CAR_STEAL               = 6,
    CRIME_KILL_PED                = 8,
    CRIME_KILL_COP                = 9,
    CRIME_SET_PED_ON_FIRE         = 10,
    CRIME_SET_CAR_ON_FIRE         = 11,
    CRIME_SET_COP_CAR_ON_FIRE     = 12,
    CRIME_EXPLOSION               = 13,
    CRIME_HIT_PED_WITH_CAR        = 14,
    CRIME_HIT_COP_WITH_CAR        = 15,
    CRIME_DESTROY_HELI            = 16,
    CRIME_DESTROY_PLANE           = 17
};

// Fixed-width scalar prefix of GTA SA CWanted (identical offsets on ARMv7 & ARM64)
struct CWantedHeader {
    uint32_t m_nChaosLevel;              // 0x00
    uint32_t m_nChaosLevelBeforeParole;  // 0x04
    uint32_t m_nLastTimeWantedDecreased; // 0x08
    uint32_t m_nLastTimeWantedLevelChanged; // 0x0C
    uint32_t m_nTimeOfParole;            // 0x10
    float    m_fMultiplier;              // 0x14
    uint8_t  m_nCopsInPursuit;           // 0x18
    uint8_t  m_nMaxCopsInPursuit;        // 0x19
    uint8_t  m_nMaxCopCarsInPursuit;     // 0x1A
    uint8_t  m_nCopsBeatenSuspect;       // 0x1B
    uint16_t m_nChanceOnRoadBlock;       // 0x1C
    uint8_t  m_nFlags;                   // 0x1E (bit 0: PoliceBackOff, bit 1: PoliceBackOffGarage, etc.)
    uint8_t  m_nPad;                     // 0x1F
    uint32_t m_nCurrentChaseTime;        // 0x20
    uint32_t m_nCurrentChaseTimeCounter; // 0x24
    uint8_t  m_bTimeCounting;            // 0x28
    uint8_t  m_nPad2[3];                 // 0x29
    uint32_t m_nWantedLevel;             // 0x2C
    uint32_t m_nWantedLevelBeforeParole; // 0x30
};

static_assert(sizeof(CWantedHeader) == 0x34, "CWantedHeader size mismatch");

struct GTASABindings {
    RsGlobalType* rsGlobal = nullptr;
    float* timeStep = nullptr;
    uint32_t* timeInMs = nullptr;
    float* rain = nullptr;
    float* foggyness = nullptr;

    // RenderWare & 2D HUD Drawing
    int32_t (*RwRenderStateSet)(RwRenderState state, void* value) = nullptr;
    int32_t (*RwRenderStateGet)(RwRenderState state, void* value) = nullptr;
    void (*CSprite2d_DrawRect)(const CRect& rect, const CRGBA& color) = nullptr;

    // CFont for crisp GTA 6 status banner
    void (*CFont_SetScale)(float w, float h) = nullptr;
    void (*CFont_SetColor)(CRGBA color) = nullptr;
    void (*CFont_SetDropShadowPosition)(int8_t pos) = nullptr;
    void (*CFont_SetDropColor)(CRGBA color) = nullptr;
    void (*CFont_SetFontStyle)(uint8_t style) = nullptr;
    void (*CFont_SetOrientation)(uint8_t align) = nullptr;
    void (*CFont_SetProportional)(uint8_t prop) = nullptr;
    void (*CFont_SetBackground)(uint8_t bg, uint8_t includeWrap) = nullptr;
    void (*CFont_PrintString)(float x, float y, uint16_t* text) = nullptr;
    void (*CFont_RenderFontBuffer)() = nullptr;

    // CWanted & Player helpers
    void (*CWanted_SetWantedLevel)(void* wanted, int32_t level) = nullptr;
    void (*CWanted_SetWantedLevelNoDrop)(void* wanted, int32_t level) = nullptr;
    void* (*FindPlayerPed)(int32_t playerId) = nullptr;
    const CVector* (*FindPlayerCentreOfWorld)(int32_t playerId) = nullptr;
};
