#pragma once

#include <cstdint>

// ============================================================================
// RenderWare 3.6 & GTA San Andreas Mobile (ARMv7 / ARM64) ABI-Safe Types
// ============================================================================

struct RwRaster;

struct RwTexture {
    RwRaster* raster;
};

struct CVector {
    float x, y, z;
};

struct CRGBA {
    uint8_t r, g, b, a;
    constexpr CRGBA() : r(255), g(255), b(255), a(255) {}
    constexpr CRGBA(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha = 255)
        : r(red), g(green), b(blue), a(alpha) {}
};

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

// RenderWare render states used for additive solar/optical rendering
enum RwRenderState : int32_t {
    rwRENDERSTATENARENDERSTATE      = 0,
    rwRENDERSTATETEXTURERASTER      = 1,
    rwRENDERSTATETEXTUREADDRESS     = 2,
    rwRENDERSTATETEXTUREADDRESSU    = 3,
    rwRENDERSTATETEXTUREADDRESSV    = 4,
    rwRENDERSTATETEXTUREFILTER      = 9,
    rwRENDERSTATESRCBLEND           = 10,
    rwRENDERSTATEDESTBLEND          = 11,
    rwRENDERSTATEVERTEXALPHAENABLE  = 12,
    rwRENDERSTATEZTESTENABLE        = 6,
    rwRENDERSTATEZWRITEENABLE       = 8,
    rwRENDERSTATEFOGENABLE          = 14
};

enum RwBlendFunction : uintptr_t {
    rwBLENDZERO        = 1,
    rwBLENDONE         = 2,
    rwBLENDSRCCOLOR    = 3,
    rwBLENDINVSRCCOLOR = 4,
    rwBLENDSRCALPHA    = 5,
    rwBLENDINVSRCALPHA = 6,
    rwBLENDDESTALPHA   = 7,
    rwBLENDINVDESTALPHA= 8,
    rwBLENDDESTCOLOR   = 9,
    rwBLENDINVDESTCOLOR= 10
};

enum RwTextureFilterMode : uintptr_t {
    rwFILTERNEAREST = 1,
    rwFILTERLINEAR  = 2
};

enum RwTextureAddressMode : uintptr_t {
    rwTEXTUREADDRESSWRAP   = 1,
    rwTEXTUREADDRESSMIRROR = 2,
    rwTEXTUREADDRESSCLAMP  = 3
};

// GTA SA TimeCycle CColourSet (compatible layout across SA versions)
struct CColourSet {
    float m_fAmbientRed;
    float m_fAmbientGreen;
    float m_fAmbientBlue;
    float m_fAmbientRed_Obj;
    float m_fAmbientGreen_Obj;
    float m_fAmbientBlue_Obj;
    float m_fDirectionalRed;
    float m_fDirectionalGreen;
    float m_fDirectionalBlue;
    uint16_t m_nSkyTopRed;
    uint16_t m_nSkyTopGreen;
    uint16_t m_nSkyTopBlue;
    uint16_t m_nSkyBottomRed;
    uint16_t m_nSkyBottomGreen;
    uint16_t m_nSkyBottomBlue;
    uint16_t m_nSunCoreRed;
    uint16_t m_nSunCoreGreen;
    uint16_t m_nSunCoreBlue;
    uint16_t m_nSunCoronaRed;
    uint16_t m_nSunCoronaGreen;
    uint16_t m_nSunCoronaBlue;
    float m_fSunSize;
    float m_fSpriteSize;
    float m_fSpriteBrightness;
    uint16_t m_nShadowStrength;
    uint16_t m_nLightShadowStrength;
    uint16_t m_nPoleShadowStrength;
    float m_fFarClip;
    float m_fFogStart;
    float m_fLightsOnGroundBrightness;
    uint16_t m_nLowCloudsRed;
    uint16_t m_nLowCloudsGreen;
    uint16_t m_nLowCloudsBlue;
    uint16_t m_nFluffyCloudsBottomRed;
    uint16_t m_nFluffyCloudsBottomGreen;
    uint16_t m_nFluffyCloudsBottomBlue;
    float m_fWaterRed;
    float m_fWaterGreen;
    float m_fWaterBlue;
    float m_fWaterAlpha;
};

struct CSprite2d {
    RwTexture* m_pTexture;
};

// Resolved GTA SA engine pointers & functions
struct GTASABindings {
    RsGlobalType* rsGlobal = nullptr;
    RwTexture** gpCoronaTexture = nullptr;

    float* sunScreenX = nullptr;
    float* sunScreenY = nullptr;
    bool* sunBlockedByClouds = nullptr;

    CVector* vectorToSun = nullptr;          // CTimeCycle::m_VectorToSun[16]
    int32_t* currentStoredValue = nullptr;   // CTimeCycle::m_CurrentStoredValue
    CColourSet* currentColours = nullptr;    // CTimeCycle::m_CurrentColours

    uint8_t* gameClockHours = nullptr;
    uint8_t* gameClockMinutes = nullptr;

    float* cloudCoverage = nullptr;
    float* foggyness = nullptr;
    float* rain = nullptr;

    float* timeStep = nullptr;
    uint32_t* timeInMs = nullptr;

    // RenderWare & Sprite functions
    int32_t (*RwRenderStateSet)(RwRenderState state, void* value) = nullptr;
    int32_t (*RwRenderStateGet)(RwRenderState state, void* value) = nullptr;
    void (*CSprite2d_DrawQuad)(CSprite2d* self, float x1, float y1, float x2, float y2,
                               float x3, float y3, float x4, float y4,
                               const CRGBA& color) = nullptr;
    void (*CSprite2d_Draw)(CSprite2d* self, const CRect& rect, const CRGBA& color) = nullptr;
    void (*CSprite_RenderOneXLUSprite)(float x, float y, float z, float halfW, float halfH,
                                       uint8_t r, uint8_t g, uint8_t b, int16_t alpha,
                                       float rhw, uint8_t intensity, uint8_t udir, uint8_t vdir) = nullptr;
};
