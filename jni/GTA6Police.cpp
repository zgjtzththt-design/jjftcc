#include "GTA6Police.h"
#include "mod/logger.h"

#include <cmath>
#include <algorithm>
#include <cstdio>

GTA6PoliceSystem g_GTA6Police;
void (*Orig_RegisterCrime)(void*, int32_t, const CVector&, uint32_t, bool) = nullptr;

namespace {
    inline float Saturate(float v) {
        return std::max(0.0f, std::min(1.0f, v));
    }

    inline uint8_t ToByte(float v) {
        return static_cast<uint8_t>(std::clamp(static_cast<int>(v + 0.5f), 0, 255));
    }

    inline float DistSq3D(const CVector& a, const CVector& b) {
        const float dx = a.x - b.x;
        const float dy = a.y - b.y;
        const float dz = a.z - b.z;
        return dx * dx + dy * dy + dz * dz;
    }

    void AsciiToGxt(const char* src, uint16_t* dst, size_t maxChars) {
        size_t i = 0;
        while (src[i] != '\0' && i + 1 < maxChars) {
            dst[i] = static_cast<uint8_t>(src[i]);
            ++i;
        }
        dst[i] = 0;
    }
}

void GTA6PoliceSystem::Initialize(const GTASABindings& bindings, const PoliceModConfig& config) {
    m_gtasa = bindings;
    m_cfg = config;
    m_phase = ePolicePhase::Idle;
    m_hasPendingReport = false;
    m_unseenTimerSec = 0.0f;
    m_evadedBannerTimer = 0.0f;
    Logger::Info("GTA6PoliceSystem initialized (Witness=%d, Evade=%d, Tactics=%d, HUD=%d)",
                 m_cfg.witnessSystemEnabled ? 1 : 0,
                 m_cfg.realisticEvadeEnabled ? 1 : 0,
                 m_cfg.tacticalEscalation ? 1 : 0,
                 m_cfg.hudEnabled ? 1 : 0);
}

float GTA6PoliceSystem::GetDeltaTime() const {
    if (m_gtasa.timeStep) {
        return std::clamp(*m_gtasa.timeStep / 50.0f, 0.001f, 0.1f);
    }
    return 1.0f / 30.0f;
}

bool GTA6PoliceSystem::IsSevereOrCopCrime(int32_t crimeType) const {
    switch (crimeType) {
        case CRIME_DAMAGED_COP:
        case CRIME_DAMAGED_COP_CAR:
        case CRIME_KILL_COP:
        case CRIME_SET_COP_CAR_ON_FIRE:
        case CRIME_HIT_COP_WITH_CAR:
        case CRIME_EXPLOSION:
        case CRIME_DESTROY_HELI:
        case CRIME_DESTROY_PLANE:
            return true;
        default:
            return false;
    }
}

float GTA6PoliceSystem::ComputeRequiredEvadeTime(uint32_t wantedLevel) const {
    if (wantedLevel == 0) return 0.0f;
    float base = m_cfg.baseEvadeTimeSec +
                 static_cast<float>(wantedLevel - 1) * m_cfg.evadeTimePerStarSec;

    // Rain & fog reduce police helicopter/patrol visibility, speeding up evasion slightly
    float weatherFactor = 0.0f;
    if (m_gtasa.rain) {
        weatherFactor = std::max(weatherFactor, Saturate(*m_gtasa.rain));
    }
    if (m_gtasa.foggyness) {
        weatherFactor = std::max(weatherFactor, Saturate(*m_gtasa.foggyness) * 0.8f);
    }
    const float multiplier = 1.0f - (weatherFactor * m_cfg.weatherStealthBonus);
    return std::max(4.0f, base * multiplier);
}

bool GTA6PoliceSystem::OnRegisterCrime(CWantedHeader* wanted, int32_t crimeType,
                                       const CVector& crimePos, uint32_t crimeId,
                                       bool policeDontCare) {
    if (!m_cfg.enabled || !wanted || policeDontCare || m_suppressIntercept) {
        return true;
    }

    m_lastCrimePos = crimePos;

    // If player is already wanted or witness system is disabled, let crime escalate normally
    if (!m_cfg.witnessSystemEnabled || wanted->m_nWantedLevel > 0) {
        if (m_hasPendingReport) {
            m_hasPendingReport = false;
        }
        return true;
    }

    // Crimes directly against police or massive explosions alert dispatch immediately
    if (m_cfg.instantCopCrimes && IsSevereOrCopCrime(crimeType)) {
        m_hasPendingReport = false;
        return true;
    }

    // If a witness is already calling 911 and another crime happens nearby, confirm immediately!
    if (m_hasPendingReport) {
        const float sameZoneSq = (m_cfg.stealthEscapeRadius * 0.55f) * (m_cfg.stealthEscapeRadius * 0.55f);
        if (DistSq3D(crimePos, m_pendingCrimePos) <= sameZoneSq || crimeType == CRIME_KILL_PED) {
            m_hasPendingReport = false;
            return true;
        }
    }

    // Start GTA 6 Witness Dispatch window: hold crime instead of psychic instant stars
    m_hasPendingReport = true;
    m_pendingCrimeType = crimeType;
    m_pendingCrimePos  = crimePos;
    m_pendingCrimeId   = crimeId;
    m_dispatchTimerSec = m_cfg.dispatchDelaySec;
    m_phase            = ePolicePhase::WitnessReporting;

    return false;
}

void GTA6PoliceSystem::CommitPendingCrime(CWantedHeader* wanted) {
    m_hasPendingReport = false;
    if (!Orig_RegisterCrime || !wanted) return;

    m_suppressIntercept = true;
    Orig_RegisterCrime(wanted, m_pendingCrimeType, m_pendingCrimePos, m_pendingCrimeId, false);
    m_suppressIntercept = false;
}

void GTA6PoliceSystem::UpdatePendingDispatch(CWantedHeader* wanted, float dt) {
    if (!m_hasPendingReport) return;

    // Cancel pending dispatch if player already became wanted from another source
    if (wanted->m_nWantedLevel > 0) {
        m_hasPendingReport = false;
        return;
    }

    // Check if player escaped the witness zone before the 911 call completed
    if (m_gtasa.FindPlayerCentreOfWorld) {
        const CVector* playerPos = m_gtasa.FindPlayerCentreOfWorld(-1);
        if (playerPos) {
            const float escapeSq = m_cfg.stealthEscapeRadius * m_cfg.stealthEscapeRadius;
            if (DistSq3D(*playerPos, m_pendingCrimePos) > escapeSq) {
                m_hasPendingReport = false;
                m_phase = ePolicePhase::Idle;
                return;
            }
        }
    }

    m_dispatchTimerSec -= dt;
    if (m_dispatchTimerSec <= 0.0f) {
        CommitPendingCrime(wanted);
    }
}

void GTA6PoliceSystem::ApplyTacticalResponse(CWantedHeader* wanted) {
    if (!m_cfg.tacticalEscalation || !wanted) return;

    switch (wanted->m_nWantedLevel) {
        case 1:
            wanted->m_nMaxCopsInPursuit    = std::max(wanted->m_nMaxCopsInPursuit, m_cfg.maxCopsStar1);
            wanted->m_nMaxCopCarsInPursuit = std::max<uint8_t>(wanted->m_nMaxCopCarsInPursuit, 2);
            wanted->m_nChanceOnRoadBlock   = 0;
            break;
        case 2:
            wanted->m_nMaxCopsInPursuit    = std::max(wanted->m_nMaxCopsInPursuit, m_cfg.maxCopsStar2);
            wanted->m_nMaxCopCarsInPursuit = std::max<uint8_t>(wanted->m_nMaxCopCarsInPursuit, 3);
            wanted->m_nChanceOnRoadBlock   = std::max(wanted->m_nChanceOnRoadBlock, m_cfg.roadblockChanceStar2);
            break;
        case 3:
            wanted->m_nMaxCopsInPursuit    = std::max(wanted->m_nMaxCopsInPursuit, m_cfg.maxCopsStar3);
            wanted->m_nMaxCopCarsInPursuit = std::max<uint8_t>(wanted->m_nMaxCopCarsInPursuit, 4);
            wanted->m_nChanceOnRoadBlock   = std::max(wanted->m_nChanceOnRoadBlock, m_cfg.roadblockChanceStar3);
            break;
        case 4:
            wanted->m_nMaxCopsInPursuit    = std::max(wanted->m_nMaxCopsInPursuit, m_cfg.maxCopsStar4);
            wanted->m_nMaxCopCarsInPursuit = std::max<uint8_t>(wanted->m_nMaxCopCarsInPursuit, 5);
            wanted->m_nChanceOnRoadBlock   = std::max(wanted->m_nChanceOnRoadBlock, m_cfg.roadblockChanceStar4);
            break;
        case 5:
            wanted->m_nMaxCopsInPursuit    = std::max(wanted->m_nMaxCopsInPursuit, m_cfg.maxCopsStar5);
            wanted->m_nMaxCopCarsInPursuit = std::max<uint8_t>(wanted->m_nMaxCopCarsInPursuit, 6);
            wanted->m_nChanceOnRoadBlock   = 100;
            break;
        case 6:
        default:
            if (wanted->m_nWantedLevel >= 6) {
                wanted->m_nMaxCopsInPursuit    = std::max(wanted->m_nMaxCopsInPursuit, m_cfg.maxCopsStar6);
                wanted->m_nMaxCopCarsInPursuit = std::max<uint8_t>(wanted->m_nMaxCopCarsInPursuit, 7);
                wanted->m_nChanceOnRoadBlock   = 100;
            }
            break;
    }
}

void GTA6PoliceSystem::OnWantedUpdate(CWantedHeader* wanted) {
    if (!m_cfg.enabled || !wanted) return;

    const float dt = GetDeltaTime();
    m_statusFlashPhase += dt * 6.5f;
    if (m_statusFlashPhase > 62.8318f) m_statusFlashPhase -= 62.8318f;

    if (m_evadedBannerTimer > 0.0f) {
        m_evadedBannerTimer = std::max(0.0f, m_evadedBannerTimer - dt);
    }

    UpdatePendingDispatch(wanted, dt);

    const uint32_t level = wanted->m_nWantedLevel;
    if (level == 0) {
        if (m_lastKnownWanted > 0) {
            m_evadedBannerTimer = 2.8f;
            m_phase = ePolicePhase::EvadedNotice;
        } else if (!m_hasPendingReport && m_evadedBannerTimer <= 0.0f) {
            m_phase = ePolicePhase::Idle;
        }
        m_unseenTimerSec = 0.0f;
        m_lastKnownWanted = 0;
        return;
    }

    m_lastKnownWanted = level;
    m_evadedBannerTimer = 0.0f;

    // Apply GTA 6 tactical response scaling
    ApplyTacticalResponse(wanted);

    // Track visual contact vs perimeter search cooldown
    const bool copsSeePlayer = (wanted->m_nCopsInPursuit > 0);
    if (copsSeePlayer) {
        m_phase = ePolicePhase::ActivePursuit;
        m_unseenTimerSec = 0.0f;
    } else {
        m_phase = ePolicePhase::Searching;
        if (m_cfg.realisticEvadeEnabled) {
            m_requiredEvadeSec = ComputeRequiredEvadeTime(level);
            m_unseenTimerSec += dt;

            // Smoothly clear wanted level once player stays unseen for the GTA 6 search duration
            if (m_unseenTimerSec >= m_requiredEvadeSec && m_gtasa.CWanted_SetWantedLevel) {
                m_unseenTimerSec = 0.0f;
                m_gtasa.CWanted_SetWantedLevel(wanted, 0);
                wanted->m_nChaosLevel = 0;
                m_evadedBannerTimer = 2.8f;
                m_phase = ePolicePhase::EvadedNotice;
                m_lastKnownWanted = 0;
            }
        }
    }
}

void GTA6PoliceSystem::DrawFilledRect(float x, float y, float w, float h, CRGBA col) const {
    if (!m_gtasa.CSprite2d_DrawRect) return;
    CRect rect{ x, y + h, x + w, y };
    m_gtasa.CSprite2d_DrawRect(rect, col);
}

void GTA6PoliceSystem::DrawStatusText(float x, float y, float scaleW, float scaleH,
                                      CRGBA col, const char* text) const {
    if (!m_gtasa.CFont_PrintString || !m_gtasa.CFont_SetScale || !m_gtasa.CFont_SetColor) {
        return;
    }

    uint16_t gxtBuf[96]{};
    AsciiToGxt(text, gxtBuf, sizeof(gxtBuf) / sizeof(gxtBuf[0]));

    if (m_gtasa.CFont_SetBackground)         m_gtasa.CFont_SetBackground(0, 0);
    if (m_gtasa.CFont_SetProportional)       m_gtasa.CFont_SetProportional(1);
    if (m_gtasa.CFont_SetFontStyle)          m_gtasa.CFont_SetFontStyle(2); // Crisp HUD font
    if (m_gtasa.CFont_SetOrientation)        m_gtasa.CFont_SetOrientation(0); // Centered
    if (m_gtasa.CFont_SetDropShadowPosition) m_gtasa.CFont_SetDropShadowPosition(1);
    if (m_gtasa.CFont_SetDropColor)          m_gtasa.CFont_SetDropColor(MakeRGBA(0, 0, 0, 210));

    m_gtasa.CFont_SetScale(scaleW, scaleH);
    m_gtasa.CFont_SetColor(col);
    m_gtasa.CFont_PrintString(x, y, gxtBuf);
    if (m_gtasa.CFont_RenderFontBuffer) {
        m_gtasa.CFont_RenderFontBuffer();
    }
}

void GTA6PoliceSystem::DrawSirenEdgeVignette(float screenW, float screenH, float pulse) const {
    if (!m_cfg.sirenVignette || !m_gtasa.CSprite2d_DrawRect) return;

    // Alternating red & blue police light strips at left/right top corners
    const float redWeight  = 0.5f + 0.5f * std::sin(pulse);
    const float blueWeight = 1.0f - redWeight;
    const float maxAlpha   = 255.0f * m_cfg.sirenPulseIntensity * 0.45f;

    const float barH = screenH * 0.012f;
    const float halfW = screenW * 0.5f;

    DrawFilledRect(0.0f, 0.0f, halfW, barH, MakeRGBA(235, 35, 45, ToByte(maxAlpha * redWeight)));
    DrawFilledRect(halfW, 0.0f, halfW, barH, MakeRGBA(35, 115, 255, ToByte(maxAlpha * blueWeight)));
}

void GTA6PoliceSystem::OnHudDraw() {
    if (!m_cfg.enabled || !m_cfg.hudEnabled || !m_gtasa.rsGlobal) return;
    if (m_phase == ePolicePhase::Idle) return;

    const float screenW = static_cast<float>(m_gtasa.rsGlobal->maximumWidth);
    const float screenH = static_cast<float>(m_gtasa.rsGlobal->maximumHeight);
    if (screenW <= 1.0f || screenH <= 1.0f) return;

    // Save RenderWare alpha/blend states before drawing HUD overlays
    uint32_t prevZTest = 1;
    uint32_t prevZWrite = 1;
    uint32_t prevAlpha = 1;
    uint32_t prevSrc = static_cast<uint32_t>(rwBLENDSRCALPHA);
    uint32_t prevDst = static_cast<uint32_t>(rwBLENDINVSRCALPHA);

    if (m_gtasa.RwRenderStateGet) {
        m_gtasa.RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &prevZTest);
        m_gtasa.RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, &prevZWrite);
        m_gtasa.RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, &prevAlpha);
        m_gtasa.RwRenderStateGet(rwRENDERSTATESRCBLEND, &prevSrc);
        m_gtasa.RwRenderStateGet(rwRENDERSTATEDESTBLEND, &prevDst);
    }

    if (m_gtasa.RwRenderStateSet) {
        m_gtasa.RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
        m_gtasa.RwRenderStateSet(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(0));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(0));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(1));
        m_gtasa.RwRenderStateSet(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(rwBLENDSRCALPHA));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(rwBLENDINVSRCALPHA));
    }

    // Subtle top siren pulse only during active pursuit
    if (m_phase == ePolicePhase::ActivePursuit) {
        DrawSirenEdgeVignette(screenW, screenH, m_statusFlashPhase);
    }

    // Sleek GTA 6 Police Status Pill at top-center
    const float boxW = screenW * 0.25f;
    const float boxH = screenH * 0.044f;
    const float boxX = (screenW - boxW) * 0.5f;
    const float boxY = screenH * m_cfg.hudPosY;

    // Dark translucent backdrop + thin progress bar underneath
    DrawFilledRect(boxX, boxY, boxW, boxH, MakeRGBA(12, 14, 20, 185));

    const float barH = std::max(2.0f, screenH * 0.0055f);
    const float barY = boxY + boxH - barH;

    const float textX = boxX + boxW * 0.5f;
    const float textY = boxY + boxH * 0.16f;
    const float fontScaleW = screenW * 0.00038f;
    const float fontScaleH = screenH * 0.00088f;

    switch (m_phase) {
        case ePolicePhase::WitnessReporting: {
            const float progress = 1.0f - Saturate(m_dispatchTimerSec / std::max(0.1f, m_cfg.dispatchDelaySec));
            DrawFilledRect(boxX, barY, boxW * progress, barH, MakeRGBA(255, 185, 45, 240));
            DrawStatusText(textX, textY, fontScaleW, fontScaleH,
                           MakeRGBA(255, 205, 85, 255), "WITNESS CALLING 911 - FLEE AREA");
            break;
        }
        case ePolicePhase::ActivePursuit: {
            const bool redPhase = (std::sin(m_statusFlashPhase) >= 0.0f);
            CRGBA barCol = redPhase ? MakeRGBA(240, 45, 55, 245) : MakeRGBA(45, 130, 255, 245);
            DrawFilledRect(boxX, barY, boxW, barH, barCol);
            DrawStatusText(textX, textY, fontScaleW, fontScaleH,
                           MakeRGBA(245, 248, 255, 255), "POLICE: VISUAL CONTACT");
            break;
        }
        case ePolicePhase::Searching: {
            const float progress = Saturate(m_unseenTimerSec / std::max(1.0f, m_requiredEvadeSec));
            DrawFilledRect(boxX, barY, boxW * progress, barH, MakeRGBA(85, 190, 255, 240));
            char label[64];
            const int rem = std::max(1, static_cast<int>(std::ceil(m_requiredEvadeSec - m_unseenTimerSec)));
            std::snprintf(label, sizeof(label), "SEARCHING - EVADE (%ds)", rem);
            DrawStatusText(textX, textY, fontScaleW, fontScaleH,
                           MakeRGBA(175, 225, 255, 255), label);
            break;
        }
        case ePolicePhase::EvadedNotice: {
            const float fade = Saturate(m_evadedBannerTimer / 0.8f);
            DrawFilledRect(boxX, barY, boxW, barH, MakeRGBA(70, 220, 140, ToByte(235.0f * fade)));
            DrawStatusText(textX, textY, fontScaleW, fontScaleH,
                           MakeRGBA(140, 245, 185, ToByte(255.0f * fade)), "POLICE EVADED");
            break;
        }
        default:
            break;
    }

    // Restore RenderWare states cleanly
    if (m_gtasa.RwRenderStateSet) {
        m_gtasa.RwRenderStateSet(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(static_cast<uintptr_t>(prevZTest)));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(static_cast<uintptr_t>(prevZWrite)));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(static_cast<uintptr_t>(prevAlpha)));
        m_gtasa.RwRenderStateSet(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(static_cast<uintptr_t>(prevSrc)));
        m_gtasa.RwRenderStateSet(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(static_cast<uintptr_t>(prevDst)));
    }
}
