#pragma once

#include "GTASATypes.h"
#include "PoliceConfig.h"

enum class ePolicePhase : uint8_t {
    Idle = 0,
    WitnessReporting,  // Crime committed, witness calling 911 (can still flee stealthily)
    ActivePursuit,     // Cops have visual contact
    Searching,         // Cops lost visual contact, perimeter search countdown active
    EvadedNotice       // Short confirmation banner when suspect successfully evades
};

class GTA6PoliceSystem {
public:
    void Initialize(const GTASABindings& bindings, const PoliceModConfig& config);

    // Intercepts CWanted::RegisterCrime / RegisterCrime_Immediately
    // Returns true if vanilla crime registration should proceed, false if held in witness queue
    bool OnRegisterCrime(CWantedHeader* wanted, int32_t crimeType, const CVector& crimePos,
                         uint32_t crimeId, bool policeDontCare);

    // Runs inside CWanted::Update hook
    void OnWantedUpdate(CWantedHeader* wanted);

    // Runs inside CHud::Draw hook
    void OnHudDraw();

private:
    GTASABindings   m_gtasa{};
    PoliceModConfig m_cfg{};

    ePolicePhase m_phase = ePolicePhase::Idle;

    // Witness dispatch queue (pending 911 report)
    bool     m_hasPendingReport   = false;
    int32_t  m_pendingCrimeType   = CRIME_NONE;
    CVector  m_pendingCrimePos    = { 0.0f, 0.0f, 0.0f };
    uint32_t m_pendingCrimeId     = 0;
    float    m_dispatchTimerSec   = 0.0f;

    // Reference player position updated during crime / tracking
    CVector  m_lastCrimePos       = { 0.0f, 0.0f, 0.0f };
    uint32_t m_lastKnownWanted    = 0;

    // Evasion & visual contact tracking
    float    m_unseenTimerSec     = 0.0f;
    float    m_requiredEvadeSec   = 14.0f;
    float    m_evadedBannerTimer  = 0.0f;
    float    m_statusFlashPhase   = 0.0f;
    bool     m_suppressIntercept  = false;

    // Helper methods
    float GetDeltaTime() const;
    bool  IsSevereOrCopCrime(int32_t crimeType) const;
    float ComputeRequiredEvadeTime(uint32_t wantedLevel) const;
    void  ApplyTacticalResponse(CWantedHeader* wanted);
    void  CommitPendingCrime(CWantedHeader* wanted);
    void  UpdatePendingDispatch(CWantedHeader* wanted, float dt);

    // HUD helpers
    void DrawFilledRect(float x, float y, float w, float h, CRGBA col) const;
    void DrawStatusText(float x, float y, float scaleW, float scaleH, CRGBA col, const char* text) const;
    void DrawSirenEdgeVignette(float screenW, float screenH, float pulse) const;
};

extern GTA6PoliceSystem g_GTA6Police;
extern void (*Orig_RegisterCrime)(void*, int32_t, const CVector&, uint32_t, bool);
