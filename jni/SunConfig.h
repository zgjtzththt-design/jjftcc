#pragma once

#include <algorithm>
#include "mod/config.h"

struct SunModConfig {
    // Master switches
    bool enabled = true;
    bool replaceVanillaSun = false;        // Keep vanilla core or blend enhanced solar layers on top
    bool enhanceTimeCycle = true;          // Golden-hour warm sunlight & sky scatter tuning
    bool enhanceWaterReflection = true;    // Boost sun reflection shimmer on water/roads

    // Sun Disc & Atmospheric Corona
    float sunDiscScale = 1.15f;            // Scale of the bright solar photosphere
    float coronaIntensity = 1.0f;          // Rayleigh/Mie outer glow intensity (0.0 - 2.0)
    float coronaScale = 1.35f;             // Atmospheric scatter radius multiplier
    float shimmerSpeed = 1.4f;             // Subtle heat shimmer / solar pulse frequency
    float shimmerAmount = 0.045f;          // Subtle corona radius breathing amplitude

    // Optical Lens Flare & Anamorphic Streak
    bool lensFlareEnabled = true;
    float lensFlareIntensity = 0.85f;      // Chromatic ghost elements intensity (0.0 - 2.0)
    bool anamorphicStreak = true;          // Cinematic horizontal anamorphic flare bar
    float anamorphicIntensity = 0.65f;     // Intensity of the horizontal streak
    float anamorphicWidth = 0.42f;         // Screen-width fraction for anamorphic streak

    // Screen-Space Volumetric Sunbeams (Godrays)
    bool godraysEnabled = true;
    int godrayCount = 8;                   // 4 to 16 radial shafts (balanced for mobile GPU)
    float godrayIntensity = 0.55f;         // Brightness of radial light shafts
    float godrayLength = 0.65f;            // Shaft reach relative to screen height

    // Occlusion, Weather & Optimization
    float smoothFadeSpeed = 8.5f;          // Smooth transition speed when behind clouds/buildings
    float cloudDimming = 0.72f;            // How strongly clouds attenuate solar glare (0.0 - 1.0)
    float rainDimming = 0.90f;             // How strongly rain attenuates solar glare (0.0 - 1.0)
    float goldenHourWarmth = 1.0f;         // Warm orange/gold shift at low solar elevation

    void LoadFromConfig(Config& cfg) {
        enabled                = cfg.GetBool("General", "Enabled", enabled);
        replaceVanillaSun      = cfg.GetBool("General", "ReplaceVanillaSun", replaceVanillaSun);
        enhanceTimeCycle       = cfg.GetBool("General", "EnhanceTimeCycle", enhanceTimeCycle);
        enhanceWaterReflection = cfg.GetBool("General", "EnhanceWaterReflection", enhanceWaterReflection);

        sunDiscScale    = Clamp(cfg.GetFloat("Sun", "SunDiscScale", sunDiscScale), 0.25f, 3.0f);
        coronaIntensity = Clamp(cfg.GetFloat("Sun", "CoronaIntensity", coronaIntensity), 0.0f, 2.5f);
        coronaScale     = Clamp(cfg.GetFloat("Sun", "CoronaScale", coronaScale), 0.3f, 3.5f);
        shimmerSpeed    = Clamp(cfg.GetFloat("Sun", "ShimmerSpeed", shimmerSpeed), 0.0f, 5.0f);
        shimmerAmount   = Clamp(cfg.GetFloat("Sun", "ShimmerAmount", shimmerAmount), 0.0f, 0.2f);

        lensFlareEnabled    = cfg.GetBool("LensFlare", "Enabled", lensFlareEnabled);
        lensFlareIntensity  = Clamp(cfg.GetFloat("LensFlare", "Intensity", lensFlareIntensity), 0.0f, 2.5f);
        anamorphicStreak    = cfg.GetBool("LensFlare", "AnamorphicStreak", anamorphicStreak);
        anamorphicIntensity = Clamp(cfg.GetFloat("LensFlare", "AnamorphicIntensity", anamorphicIntensity), 0.0f, 2.0f);
        anamorphicWidth     = Clamp(cfg.GetFloat("LensFlare", "AnamorphicWidth", anamorphicWidth), 0.1f, 1.0f);

        godraysEnabled  = cfg.GetBool("Godrays", "Enabled", godraysEnabled);
        godrayCount     = std::clamp(cfg.GetInt("Godrays", "RayCount", godrayCount), 4, 16);
        godrayIntensity = Clamp(cfg.GetFloat("Godrays", "Intensity", godrayIntensity), 0.0f, 2.0f);
        godrayLength    = Clamp(cfg.GetFloat("Godrays", "Length", godrayLength), 0.15f, 1.25f);

        smoothFadeSpeed  = Clamp(cfg.GetFloat("Atmosphere", "SmoothFadeSpeed", smoothFadeSpeed), 1.0f, 25.0f);
        cloudDimming     = Clamp(cfg.GetFloat("Atmosphere", "CloudDimming", cloudDimming), 0.0f, 1.0f);
        rainDimming      = Clamp(cfg.GetFloat("Atmosphere", "RainDimming", rainDimming), 0.0f, 1.0f);
        goldenHourWarmth = Clamp(cfg.GetFloat("Atmosphere", "GoldenHourWarmth", goldenHourWarmth), 0.0f, 2.0f);
    }

private:
    static float Clamp(float v, float lo, float hi) {
        return std::max(lo, std::min(v, hi));
    }
};
