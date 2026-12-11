#pragma once

#include "GTASATypes.h"
#include "SunConfig.h"
#include <array>

struct FlareElement {
    float axisPos;    // Position along sun -> screenCenter -> opposite (-1.0 to +1.5)
    float sizeFactor; // Relative size
    uint8_t r, g, b;
    float alpha;
    int texIndex;     // Index into gpCoronaTexture (0: star, 2: ringA, 3: ringB, 4: hex)
};

class RealisticSunRenderer {
public:
    void Initialize(const GTASABindings& bindings, const SunModConfig& config);

    // Called inside CCoronas::DoSunAndMoon hook
    void RenderRealisticSun();

    // Called inside CTimeCycle::Update hook
    void OnTimeCycleUpdate();

    // Called inside CCoronas::RenderSunReflection hook (optional boost)
    bool ShouldBoostReflection() const { return m_cfg.enabled && m_cfg.enhanceWaterReflection; }
    float GetVisibilityFactor() const { return m_smoothVisibility; }

private:
    GTASABindings m_gtasa{};
    SunModConfig m_cfg{};

    // Smoothed state across frames (zero allocation)
    float m_smoothVisibility = 0.0f;
    float m_lastSunX = 0.0f;
    float m_lastSunY = 0.0f;
    bool  m_hasValidLastPos = false;

    // Precomputed radial godray direction unit table (max 16 rays)
    struct RayDir {
        float cosA, sinA;
        float cosB, sinB;
        float phase;
        float weight;
    };
    std::array<RayDir, 16> m_rayTable{};

    // Precomputed lens flare optical elements
    static constexpr size_t kFlareCount = 7;
    std::array<FlareElement, kFlareCount> m_flareElements{};

    void PrecomputeTables();

    // Atmospheric helpers
    float ComputeSolarElevation() const;
    float ComputeWeatherTransmission() const;
    void  ComputeAtmosphericColor(float elevation, float& outR, float& outG, float& outB) const;

    // Render passes (batched additive RenderWare calls with minimal state changes)
    void RenderSolarDiscAndCorona(float sx, float sy, float baseSize, float vis,
                                  float r, float g, float b, float elevation, float timeSec);
    void RenderGodrays(float sx, float sy, float screenW, float screenH,
                       float vis, float r, float g, float b, float timeSec);
    void RenderAnamorphicAndFlares(float sx, float sy, float screenW, float screenH,
                                   float vis, float r, float g, float b, float centerDistNorm);

    // Low-overhead quad helpers wrapping gpCoronaTexture via CSprite2d
    CSprite2d GetCoronaSprite(int texIndex) const;
    void DrawRotatedQuad(int texIndex, float cx, float cy, float halfW, float halfH,
                         float cosTheta, float sinTheta, const CRGBA& color) const;
    void DrawAxisAlignedQuad(int texIndex, float cx, float cy, float halfW, float halfH,
                             const CRGBA& color) const;
};

extern RealisticSunRenderer g_RealisticSun;
