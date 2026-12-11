#include "RealisticSun.h"
#include "mod/logger.h"

#include <cmath>
#include <algorithm>

RealisticSunRenderer g_RealisticSun;

namespace {
    constexpr float kPi = 3.14159265358979323846f;
    constexpr float kTwoPi = 6.28318530717958647692f;

    inline float Saturate(float v) {
        return std::max(0.0f, std::min(1.0f, v));
    }

    inline float Lerp(float a, float b, float t) {
        return a + (b - a) * t;
    }

    inline uint8_t ToByte(float v) {
        return static_cast<uint8_t>(std::clamp(static_cast<int>(v + 0.5f), 0, 255));
    }
}

void RealisticSunRenderer::Initialize(const GTASABindings& bindings, const SunModConfig& config) {
    m_gtasa = bindings;
    m_cfg = config;
    m_smoothVisibility = 0.0f;
    m_hasValidLastPos = false;
    PrecomputeTables();
    Logger::Info("RealisticSunRenderer initialized (Godrays=%d, Flares=%d, TimeCycle=%d)",
                 m_cfg.godraysEnabled ? 1 : 0,
                 m_cfg.lensFlareEnabled ? 1 : 0,
                 m_cfg.enhanceTimeCycle ? 1 : 0);
}

void RealisticSunRenderer::PrecomputeTables() {
    // Precompute godray wedge angles & weights once (no sin/cos loop per frame)
    const int count = std::clamp(m_cfg.godrayCount, 4, 16);
    const float halfSpread = (kPi / static_cast<float>(count)) * 0.42f;
    for (int i = 0; i < count; ++i) {
        // Non-uniform slight angle jitter for organic volumetric shaft appearance
        const float jitter = 0.14f * std::sin(static_cast<float>(i) * 2.37f);
        const float centerAngle = (kTwoPi * static_cast<float>(i) / static_cast<float>(count)) + jitter;
        const float a = centerAngle - halfSpread;
        const float b = centerAngle + halfSpread;
        m_rayTable[i].cosA = std::cos(a);
        m_rayTable[i].sinA = std::sin(a);
        m_rayTable[i].cosB = std::cos(b);
        m_rayTable[i].sinB = std::sin(b);
        m_rayTable[i].phase = static_cast<float>(i) * 1.17f;
        m_rayTable[i].weight = 0.72f + 0.28f * std::cos(static_cast<float>(i) * 1.9f);
    }

    // Optical multi-coated lens flare ghost chain along the sun-to-screen-center axis
    // axisPos: 0.0 = at sun, 1.0 = at screen center, >1.0 = opposite side of center
    m_flareElements = {{
        { 0.32f, 0.038f, 255, 220, 170, 0.42f, 0 }, // Warm inner soft ghost
        { 0.65f, 0.062f, 165, 225, 255, 0.26f, 2 }, // Cyan-blue chromatic ring
        { 0.88f, 0.025f, 255, 195, 130, 0.48f, 4 }, // Crisp amber aperture hex
        { 1.18f, 0.085f, 190, 235, 200, 0.22f, 3 }, // Subtle mint secondary halo
        { 1.46f, 0.044f, 255, 165, 215, 0.30f, 4 }, // Magenta-violet coated ghost
        { 1.72f, 0.110f, 255, 210, 145, 0.18f, 2 }, // Wide outer golden ring
        { 1.94f, 0.028f, 255, 245, 220, 0.45f, 0 }  // Tight specular glint
    }};
}

float RealisticSunRenderer::ComputeSolarElevation() const {
    if (m_gtasa.vectorToSun && m_gtasa.currentStoredValue) {
        const int idx = std::clamp(*m_gtasa.currentStoredValue, 0, 15);
        const CVector& sunVec = m_gtasa.vectorToSun[idx];
        // sunVec.z represents vertical elevation (-1.0 below horizon .. +1.0 zenith)
        return sunVec.z;
    }

    // Fallback from game clock if TimeCycle vector isn't resolved
    if (m_gtasa.gameClockHours && m_gtasa.gameClockMinutes) {
        const float hour = static_cast<float>(*m_gtasa.gameClockHours) +
                           static_cast<float>(*m_gtasa.gameClockMinutes) / 60.0f;
        // Daytime ~ 5:30 to 20:30
        if (hour < 5.0f || hour > 21.0f) return -0.3f;
        const float t = (hour - 5.0f) / 16.0f; // 0..1 across day
        return std::sin(t * kPi) * 0.92f;
    }
    return 0.45f;
}

float RealisticSunRenderer::ComputeWeatherTransmission() const {
    float trans = 1.0f;
    if (m_gtasa.cloudCoverage) {
        const float clouds = Saturate(*m_gtasa.cloudCoverage);
        trans *= (1.0f - clouds * m_cfg.cloudDimming);
    }
    if (m_gtasa.rain) {
        const float rain = Saturate(*m_gtasa.rain);
        trans *= (1.0f - rain * m_cfg.rainDimming);
    }
    if (m_gtasa.foggyness) {
        const float fog = Saturate(*m_gtasa.foggyness);
        trans *= (1.0f - fog * 0.45f);
    }
    return Saturate(trans);
}

void RealisticSunRenderer::ComputeAtmosphericColor(float elevation, float& outR, float& outG, float& outB) const {
    // Physically inspired Rayleigh + Mie atmospheric scattering curve
    // Low elevation (sunrise/sunset) -> rich amber/crimson-gold
    // High elevation (midday) -> warm crisp daylight white
    const float elev = Saturate((elevation + 0.05f) / 0.70f);
    const float warmth = m_cfg.goldenHourWarmth;

    // Sunset palette
    const float lowR = 1.00f;
    const float lowG = Lerp(0.56f, 0.42f, Saturate(warmth - 0.5f));
    const float lowB = Lerp(0.28f, 0.14f, Saturate(warmth * 0.8f));

    // Noon palette
    const float highR = 1.00f;
    const float highG = 0.95f;
    const float highB = 0.86f;

    const float curve = elev * elev * (3.0f - 2.0f * elev); // smoothstep
    outR = Lerp(lowR, highR, curve);
    outG = Lerp(lowG, highG, curve);
    outB = Lerp(lowB, highB, curve);
}

CSprite2d RealisticSunRenderer::GetCoronaSprite(int texIndex) const {
    CSprite2d sprite{ nullptr };
    if (m_gtasa.gpCoronaTexture) {
        sprite.m_pTexture = m_gtasa.gpCoronaTexture[std::clamp(texIndex, 0, 9)];
    }
    return sprite;
}

void RealisticSunRenderer::DrawAxisAlignedQuad(int texIndex, float cx, float cy,
                                               float halfW, float halfH, const CRGBA& color) const {
    CSprite2d sprite = GetCoronaSprite(texIndex);
    if (!sprite.m_pTexture) return;

    if (m_gtasa.CSprite2d_DrawQuad) {
        const float x1 = cx - halfW;
        const float x2 = cx + halfW;
        const float yBottom = cy + halfH;
        const float yTop = cy - halfH;
        // Triangle-strip order expected by GTA SA CSprite2d::Draw(x1,y1, x2,y2, x3,y3, x4,y4, color)
        m_gtasa.CSprite2d_DrawQuad(&sprite, x1, yBottom, x2, yBottom, x1, yTop, x2, yTop, color);
    } else if (m_gtasa.CSprite2d_Draw) {
        CRect rect{ cx - halfW, cy + halfH, cx + halfW, cy - halfH };
        m_gtasa.CSprite2d_Draw(&sprite, rect, color);
    }
}

void RealisticSunRenderer::DrawRotatedQuad(int texIndex, float cx, float cy, float halfW, float halfH,
                                           float cosTheta, float sinTheta, const CRGBA& color) const {
    CSprite2d sprite = GetCoronaSprite(texIndex);
    if (!sprite.m_pTexture || !m_gtasa.CSprite2d_DrawQuad) return;

    const float wx = halfW * cosTheta;
    const float wy = halfW * sinTheta;
    const float hx = -halfH * sinTheta;
    const float hy =  halfH * cosTheta;

    // Bottom-Left, Bottom-Right, Top-Left, Top-Right
    const float x1 = cx - wx + hx; const float y1 = cy - wy + hy;
    const float x2 = cx + wx + hx; const float y2 = cy + wy + hy;
    const float x3 = cx - wx - hx; const float y3 = cy - wy - hy;
    const float x4 = cx + wx - hx; const float y4 = cy + wy - hy;

    m_gtasa.CSprite2d_DrawQuad(&sprite, x1, y1, x2, y2, x3, y3, x4, y4, color);
}

void RealisticSunRenderer::RenderSolarDiscAndCorona(float sx, float sy, float baseSize, float vis,
                                                    float r, float g, float b, float elevation, float timeSec) {
    // Subtle solar heat-shimmer modulation
    const float shimmer = 1.0f + m_cfg.shimmerAmount * std::sin(timeSec * m_cfg.shimmerSpeed);

    // Layer 1: Wide Atmospheric Mie Scattering Halo (soft warm scatter)
    if (m_cfg.coronaIntensity > 0.001f) {
        const float haloRadius = baseSize * 2.65f * m_cfg.coronaScale * shimmer;
        const float haloAlpha = Saturate(vis * 0.34f * m_cfg.coronaIntensity);
        CRGBA haloCol(ToByte(r * 255.0f), ToByte(g * 225.0f), ToByte(b * 180.0f), ToByte(haloAlpha * 255.0f));
        DrawAxisAlignedQuad(0, sx, sy, haloRadius, haloRadius, haloCol);

        // Layer 2: Inner Tight Solar Corona (higher temperature glow)
        const float innerRadius = baseSize * 1.25f * m_cfg.coronaScale;
        const float innerAlpha = Saturate(vis * 0.58f * m_cfg.coronaIntensity);
        CRGBA innerCol(ToByte(r * 255.0f), ToByte(Lerp(g, 1.0f, 0.35f) * 255.0f), ToByte(Lerp(b, 1.0f, 0.25f) * 255.0f),
                       ToByte(innerAlpha * 255.0f));
        DrawAxisAlignedQuad(0, sx, sy, innerRadius, innerRadius, innerCol);
    }

    // Layer 3: Crisp Photosphere Disc (slightly larger and warmer near horizon due to refraction)
    const float horizonBoost = 1.0f + 0.18f * (1.0f - Saturate(elevation * 2.5f));
    const float discRadius = baseSize * 0.38f * m_cfg.sunDiscScale * horizonBoost;
    const float discAlpha = Saturate(vis * 0.92f);

    // Texture 1 is coronamoon / clean disc in GTA SA, texture 0 gives crisp bright core
    CRGBA discCol(ToByte(Lerp(r, 1.0f, 0.65f) * 255.0f),
                  ToByte(Lerp(g, 1.0f, 0.68f) * 255.0f),
                  ToByte(Lerp(b, 1.0f, 0.55f) * 255.0f),
                  ToByte(discAlpha * 255.0f));
    DrawAxisAlignedQuad(1, sx, sy, discRadius, discRadius, discCol);

    // Layer 4: Ultra-bright White-Hot Core Singularity
    const float coreRadius = discRadius * 0.85f;
    CRGBA coreCol(255, 250, 238, ToByte(Saturate(vis * 0.88f) * 255.0f));
    DrawAxisAlignedQuad(0, sx, sy, coreRadius, coreRadius, coreCol);
}

void RealisticSunRenderer::RenderGodrays(float sx, float sy, float screenW, float screenH,
                                         float vis, float r, float g, float b, float timeSec) {
    if (!m_cfg.godraysEnabled || m_cfg.godrayIntensity <= 0.001f || !m_gtasa.CSprite2d_DrawQuad) {
        return;
    }

    CSprite2d raySprite = GetCoronaSprite(0);
    if (!raySprite.m_pTexture) return;

    const float maxRayLen = screenH * m_cfg.godrayLength;
    const int count = std::clamp(m_cfg.godrayCount, 4, 16);

    for (int i = 0; i < count; ++i) {
        const RayDir& ray = m_rayTable[i];
        const float pulse = 0.82f + 0.18f * std::sin(timeSec * 0.9f + ray.phase);
        const float rayLen = maxRayLen * ray.weight * pulse;
        const float rayAlpha = Saturate(vis * 0.13f * m_cfg.godrayIntensity * ray.weight * pulse);

        if (rayAlpha < 0.004f) continue;

        // Draw wedge-shaped light shaft originating cleanly at the solar center
        const float nearOff = screenH * 0.012f;
        const float x1 = sx + ray.cosA * nearOff;
        const float y1 = sy + ray.sinA * nearOff;
        const float x2 = sx + ray.cosB * nearOff;
        const float y2 = sy + ray.sinB * nearOff;
        const float x3 = sx + ray.cosA * rayLen;
        const float y3 = sy + ray.sinA * rayLen;
        const float x4 = sx + ray.cosB * rayLen;
        const float y4 = sy + ray.sinB * rayLen;

        CRGBA rayCol(ToByte(r * 255.0f), ToByte(g * 235.0f), ToByte(b * 195.0f), ToByte(rayAlpha * 255.0f));
        m_gtasa.CSprite2d_DrawQuad(&raySprite, x1, y1, x2, y2, x3, y3, x4, y4, rayCol);
    }
    (void)screenW;
}

void RealisticSunRenderer::RenderAnamorphicAndFlares(float sx, float sy, float screenW, float screenH,
                                                     float vis, float r, float g, float b, float centerDistNorm) {
    // Attenuate flares smoothly when sun goes far off-screen
    const float screenFade = Saturate(1.0f - (centerDistNorm - 0.85f) * 1.6f);
    const float flareVis = vis * screenFade;
    if (flareVis <= 0.005f) return;

    // 1. Cinematic Horizontal Anamorphic Streak
    if (m_cfg.anamorphicStreak && m_cfg.anamorphicIntensity > 0.001f) {
        const float streakHalfW = screenW * m_cfg.anamorphicWidth;
        const float streakHalfH = screenH * 0.022f;
        const float streakAlpha = Saturate(flareVis * 0.36f * m_cfg.anamorphicIntensity);

        // Warm core streak + slight cool optical fringe
        CRGBA mainStreak(ToByte(Lerp(r, 1.0f, 0.3f) * 255.0f),
                         ToByte(Lerp(g, 0.92f, 0.3f) * 255.0f),
                         ToByte(Lerp(b, 1.0f, 0.4f) * 255.0f),
                         ToByte(streakAlpha * 255.0f));
        DrawAxisAlignedQuad(0, sx, sy, streakHalfW, streakHalfH, mainStreak);

        CRGBA blueFringe(135, 195, 255, ToByte(streakAlpha * 0.48f * 255.0f));
        DrawAxisAlignedQuad(0, sx, sy, streakHalfW * 1.22f, streakHalfH * 0.42f, blueFringe);
    }

    // 2. Multi-Element Optical Ghost Chain
    if (m_cfg.lensFlareEnabled && m_cfg.lensFlareIntensity > 0.001f) {
        const float cx = screenW * 0.5f;
        const float cy = screenH * 0.5f;
        const float dx = cx - sx;
        const float dy = cy - sy;

        // Slight angle-dependent intensity boost when looking near the sun
        const float alignBoost = 0.72f + 0.28f * (1.0f - Saturate(centerDistNorm));

        for (size_t i = 0; i < kFlareCount; ++i) {
            const FlareElement& el = m_flareElements[i];
            const float gx = sx + dx * el.axisPos;
            const float gy = sy + dy * el.axisPos;

            // Skip ghosts far outside viewport for fill-rate optimization
            if (gx < -screenW * 0.2f || gx > screenW * 1.2f ||
                gy < -screenH * 0.2f || gy > screenH * 1.2f) {
                continue;
            }

            const float size = screenH * el.sizeFactor;
            const float alpha = Saturate(flareVis * el.alpha * m_cfg.lensFlareIntensity * alignBoost);
            if (alpha < 0.004f) continue;

            // Blend element tint softly with atmospheric sun color
            CRGBA ghostCol(ToByte(Lerp(static_cast<float>(el.r), r * 255.0f, 0.35f)),
                           ToByte(Lerp(static_cast<float>(el.g), g * 255.0f, 0.35f)),
                           ToByte(Lerp(static_cast<float>(el.b), b * 255.0f, 0.35f)),
                           ToByte(alpha * 255.0f));
            DrawAxisAlignedQuad(el.texIndex, gx, gy, size, size, ghostCol);
        }
    }
}

void RealisticSunRenderer::RenderRealisticSun() {
    if (!m_cfg.enabled || !m_gtasa.rsGlobal || !m_gtasa.sunScreenX || !m_gtasa.sunScreenY) {
        return;
    }

    const float screenW = static_cast<float>(m_gtasa.rsGlobal->maximumWidth);
    const float screenH = static_cast<float>(m_gtasa.rsGlobal->maximumHeight);
    if (screenW <= 1.0f || screenH <= 1.0f) return;

    const float sx = *m_gtasa.sunScreenX;
    const float sy = *m_gtasa.sunScreenY;

    // Check if sun is off-screen / behind camera (GTA SA sets SunScreenX/Y <= -999 or far outside)
    const bool inFront = (sx > -screenW * 0.5f && sx < screenW * 1.5f &&
                          sy > -screenH * 0.5f && sy < screenH * 1.5f);

    const float elevation = ComputeSolarElevation();
    const bool aboveHorizon = (elevation > -0.06f);
    const bool blockedByClouds = m_gtasa.sunBlockedByClouds ? (*m_gtasa.sunBlockedByClouds) : false;

    float targetVis = 0.0f;
    if (inFront && aboveHorizon && !blockedByClouds) {
        const float horizonFade = Saturate((elevation + 0.06f) / 0.14f);
        targetVis = horizonFade * ComputeWeatherTransmission();
    }

    // Frame-rate independent exponential smoothing (eliminates harsh popping behind trees/clouds)
    float dt = 1.0f / 30.0f;
    if (m_gtasa.timeStep) {
        // GTA SA ms_fTimeStep is scaled around 1.0 at 30 FPS (timeStep / 50.0f = seconds roughly)
        dt = std::clamp(*m_gtasa.timeStep / 50.0f, 0.001f, 0.1f);
    }
    const float blend = 1.0f - std::exp(-m_cfg.smoothFadeSpeed * dt);
    m_smoothVisibility = Lerp(m_smoothVisibility, targetVis, blend);

    // Early out if completely occluded (saves GPU fill-rate on mobile)
    if (m_smoothVisibility < 0.003f || !inFront) {
        return;
    }

    // Save critical RenderWare states once before batched additive passes (32-bit RW state values)
    uint32_t prevSrcBlend = static_cast<uint32_t>(rwBLENDSRCALPHA);
    uint32_t prevDstBlend = static_cast<uint32_t>(rwBLENDINVSRCALPHA);
    uint32_t prevZTest = 1;
    uint32_t prevZWrite = 1;
    uint32_t prevAlpha = 1;
    uint32_t prevFog = 0;
    uint32_t prevFilter = static_cast<uint32_t>(rwFILTERLINEAR);
    uint32_t prevAddr = static_cast<uint32_t>(rwTEXTUREADDRESSWRAP);

    if (m_gtasa.RwRenderStateGet) {
        m_gtasa.RwRenderStateGet(rwRENDERSTATESRCBLEND, &prevSrcBlend);
        m_gtasa.RwRenderStateGet(rwRENDERSTATEDESTBLEND, &prevDstBlend);
        m_gtasa.RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &prevZTest);
        m_gtasa.RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, &prevZWrite);
        m_gtasa.RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, &prevAlpha);
        m_gtasa.RwRenderStateGet(rwRENDERSTATEFOGENABLE, &prevFog);
        m_gtasa.RwRenderStateGet(rwRENDERSTATETEXTUREFILTER, &prevFilter);
        m_gtasa.RwRenderStateGet(rwRENDERSTATETEXTUREADDRESS, &prevAddr);
    }

    if (m_gtasa.RwRenderStateSet) {
        m_gtasa.RwRenderStateSet(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(0));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(0));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(1));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEFOGENABLE, reinterpret_cast<void*>(0));
        m_gtasa.RwRenderStateSet(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(rwBLENDSRCALPHA));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(rwBLENDONE));
        m_gtasa.RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, reinterpret_cast<void*>(rwFILTERLINEAR));
        m_gtasa.RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, reinterpret_cast<void*>(rwTEXTUREADDRESSCLAMP));
    }

    float r = 1.0f, g = 0.9f, b = 0.75f;
    ComputeAtmosphericColor(elevation, r, g, b);

    const float timeSec = m_gtasa.timeInMs ? (static_cast<float>(*m_gtasa.timeInMs) * 0.001f) : 0.0f;

    // Distance from screen center normalized by half-diagonal
    const float cx = screenW * 0.5f;
    const float cy = screenH * 0.5f;
    const float halfDiag = std::sqrt(cx * cx + cy * cy);
    const float distFromCenter = std::sqrt((sx - cx) * (sx - cx) + (sy - cy) * (sy - cy));
    const float centerDistNorm = (halfDiag > 1.0f) ? (distFromCenter / halfDiag) : 0.0f;

    const float baseSize = screenH * 0.11f;

    // Render all additive passes
    RenderGodrays(sx, sy, screenW, screenH, m_smoothVisibility, r, g, b, timeSec);
    RenderSolarDiscAndCorona(sx, sy, baseSize, m_smoothVisibility, r, g, b, elevation, timeSec);
    RenderAnamorphicAndFlares(sx, sy, screenW, screenH, m_smoothVisibility, r, g, b, centerDistNorm);

    // Restore RenderWare states cleanly
    if (m_gtasa.RwRenderStateSet) {
        m_gtasa.RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
        m_gtasa.RwRenderStateSet(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(static_cast<uintptr_t>(prevSrcBlend)));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(static_cast<uintptr_t>(prevDstBlend)));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(static_cast<uintptr_t>(prevZTest)));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(static_cast<uintptr_t>(prevZWrite)));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(static_cast<uintptr_t>(prevAlpha)));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEFOGENABLE, reinterpret_cast<void*>(static_cast<uintptr_t>(prevFog)));
        m_gtasa.RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, reinterpret_cast<void*>(static_cast<uintptr_t>(prevFilter)));
        m_gtasa.RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, reinterpret_cast<void*>(static_cast<uintptr_t>(prevAddr)));
    }
}

void RealisticSunRenderer::OnTimeCycleUpdate() {
    if (!m_cfg.enabled || !m_cfg.enhanceTimeCycle || !m_gtasa.currentColours) {
        return;
    }

    const float elevation = ComputeSolarElevation();
    if (elevation <= -0.05f) return;

    CColourSet* cs = m_gtasa.currentColours;
    const float trans = ComputeWeatherTransmission();

    // Peak golden-hour factor when sun elevation is between 0.0 and 0.35
    const float goldenFactor = Saturate(1.0f - std::abs(elevation - 0.14f) / 0.24f) * trans * m_cfg.goldenHourWarmth;

    if (goldenFactor > 0.01f) {
        // Warm directional sunlight & atmospheric sun corona without over-saturating interiors/shadows
        cs->m_fDirectionalRed   = std::min(255.0f, cs->m_fDirectionalRed   * (1.0f + 0.18f * goldenFactor));
        cs->m_fDirectionalGreen = std::min(255.0f, cs->m_fDirectionalGreen * (1.0f + 0.07f * goldenFactor));
        cs->m_fDirectionalBlue  = std::max(0.0f,   cs->m_fDirectionalBlue  * (1.0f - 0.14f * goldenFactor));

        cs->m_nSunCoreRed   = static_cast<uint16_t>(std::min(255, static_cast<int>(cs->m_nSunCoreRed + 24.0f * goldenFactor)));
        cs->m_nSunCoreGreen = static_cast<uint16_t>(std::min(255, static_cast<int>(cs->m_nSunCoreGreen + 10.0f * goldenFactor)));

        cs->m_nSunCoronaRed   = static_cast<uint16_t>(std::min(255, static_cast<int>(cs->m_nSunCoronaRed + 28.0f * goldenFactor)));
        cs->m_nSunCoronaGreen = static_cast<uint16_t>(std::min(255, static_cast<int>(cs->m_nSunCoronaGreen + 12.0f * goldenFactor)));
    }

    // Subtle crisp daytime sun size & sprite brightness balance
    const float dayFactor = Saturate(elevation * 2.0f) * trans;
    cs->m_fSunSize = std::clamp(cs->m_fSunSize * Lerp(1.12f, 1.02f, dayFactor), 0.5f, 8.0f);
    cs->m_fSpriteBrightness = std::clamp(cs->m_fSpriteBrightness * (1.0f + 0.15f * dayFactor), 0.2f, 4.0f);
}
