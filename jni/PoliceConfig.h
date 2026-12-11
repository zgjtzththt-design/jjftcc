#pragma once

#include <algorithm>
#include "mod/config.h"

struct PoliceModConfig {
    // Master switches
    bool enabled = true;

    // 1. GTA 6 Witness & 911 Dispatch Delay System
    bool  witnessSystemEnabled = true;
    float dispatchDelaySec     = 4.2f;   // Time before witnesses alert police dispatch
    float stealthEscapeRadius  = 42.0f;  // Meters to flee crime site to cancel pending dispatch
    bool  instantCopCrimes     = true;   // Attacking cops / explosions trigger instant dispatch

    // 2. GTA 6 Search, Line-of-Sight & Evasion Cooldown
    bool  realisticEvadeEnabled = true;
    float baseEvadeTimeSec      = 14.0f; // Seconds unseen at 1-star to lose wanted level
    float evadeTimePerStarSec   = 6.0f;  // Additional unseen seconds added per star level
    float weatherStealthBonus   = 0.35f; // Faster cooldown during heavy rain/fog (0.0 - 0.7)

    // 3. Tactical Police Escalation & Squad Sizing
    bool     tacticalEscalation = true;
    uint8_t  maxCopsStar1 = 3;
    uint8_t  maxCopsStar2 = 6;
    uint8_t  maxCopsStar3 = 10;
    uint8_t  maxCopsStar4 = 14;
    uint8_t  maxCopsStar5 = 18;
    uint8_t  maxCopsStar6 = 22;
    uint16_t roadblockChanceStar2 = 25;
    uint16_t roadblockChanceStar3 = 65;
    uint16_t roadblockChanceStar4 = 90;

    // 4. GTA 6 HUD Indicator & Siren Edge Pulse
    bool  hudEnabled         = true;
    bool  sirenVignette      = true;     // Red/Blue ambient screen edge pulse during chase
    float sirenPulseIntensity = 0.28f;   // 0.05 - 0.60
    float hudPosY            = 0.145f;   // Vertical anchor (top-right / top-center fraction)

    void LoadFromConfig(Config& cfg) {
        enabled = cfg.GetBool("General", "Enabled", enabled);

        witnessSystemEnabled = cfg.GetBool("WitnessDispatch", "Enabled", witnessSystemEnabled);
        dispatchDelaySec     = Clamp(cfg.GetFloat("WitnessDispatch", "DispatchDelaySec", dispatchDelaySec), 1.0f, 15.0f);
        stealthEscapeRadius  = Clamp(cfg.GetFloat("WitnessDispatch", "StealthEscapeRadius", stealthEscapeRadius), 15.0f, 150.0f);
        instantCopCrimes     = cfg.GetBool("WitnessDispatch", "InstantCopCrimes", instantCopCrimes);

        realisticEvadeEnabled = cfg.GetBool("Evasion", "Enabled", realisticEvadeEnabled);
        baseEvadeTimeSec      = Clamp(cfg.GetFloat("Evasion", "BaseEvadeTimeSec", baseEvadeTimeSec), 4.0f, 60.0f);
        evadeTimePerStarSec   = Clamp(cfg.GetFloat("Evasion", "EvadeTimePerStarSec", evadeTimePerStarSec), 1.0f, 25.0f);
        weatherStealthBonus   = Clamp(cfg.GetFloat("Evasion", "WeatherStealthBonus", weatherStealthBonus), 0.0f, 0.7f);

        tacticalEscalation   = cfg.GetBool("Tactics", "Enabled", tacticalEscalation);
        maxCopsStar1         = ClampByte(cfg.GetInt("Tactics", "MaxCopsStar1", maxCopsStar1), 1, 25);
        maxCopsStar2         = ClampByte(cfg.GetInt("Tactics", "MaxCopsStar2", maxCopsStar2), 2, 25);
        maxCopsStar3         = ClampByte(cfg.GetInt("Tactics", "MaxCopsStar3", maxCopsStar3), 3, 28);
        maxCopsStar4         = ClampByte(cfg.GetInt("Tactics", "MaxCopsStar4", maxCopsStar4), 4, 30);
        maxCopsStar5         = ClampByte(cfg.GetInt("Tactics", "MaxCopsStar5", maxCopsStar5), 5, 32);
        maxCopsStar6         = ClampByte(cfg.GetInt("Tactics", "MaxCopsStar6", maxCopsStar6), 6, 35);
        roadblockChanceStar2 = ClampU16(cfg.GetInt("Tactics", "RoadblockChanceStar2", roadblockChanceStar2), 0, 100);
        roadblockChanceStar3 = ClampU16(cfg.GetInt("Tactics", "RoadblockChanceStar3", roadblockChanceStar3), 0, 100);
        roadblockChanceStar4 = ClampU16(cfg.GetInt("Tactics", "RoadblockChanceStar4", roadblockChanceStar4), 0, 100);

        hudEnabled          = cfg.GetBool("HUD", "Enabled", hudEnabled);
        sirenVignette       = cfg.GetBool("HUD", "SirenVignette", sirenVignette);
        sirenPulseIntensity = Clamp(cfg.GetFloat("HUD", "SirenPulseIntensity", sirenPulseIntensity), 0.05f, 0.65f);
        hudPosY             = Clamp(cfg.GetFloat("HUD", "HudPosY", hudPosY), 0.05f, 0.85f);
    }

private:
    static float Clamp(float v, float lo, float hi) {
        return std::max(lo, std::min(v, hi));
    }
    static uint8_t ClampByte(int v, int lo, int hi) {
        return static_cast<uint8_t>(std::clamp(v, lo, hi));
    }
    static uint16_t ClampU16(int v, int lo, int hi) {
        return static_cast<uint16_t>(std::clamp(v, lo, hi));
    }
};
