/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) / HOLZWEGpq */
/* 3D World & Reggae/Dub Groove engine (empirically calibrated + runtime-swappable GrooveBank):
 *   - timing[16]: micro-timing offset in % of one 16th-note step at 100% depth (realistic human range: -16..+16%)
 *   - accent[16]: dynamic accent contour (55..120, 100 = neutral)
 *   - gate[16]  : articulation / decay feel (55..118, 100 = neutral; models closed/open hi-hat & pocket weight)
 * Supports continuous Depth in [-400%, +400%], 7-point quick switch presets, continuous Overlap morphing
 * from monotonic elastic phase warp (0) to full step-overtaking flam/polyrhythm (1000), and swappable
 * external GrooveBank profiles (JSON groove packs or 1-bar MIDI groove extraction).
 * Pure C++17 POD / constexpr ROM tables for direct Flash/RODATA placement on microcontrollers. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace hw
{
constexpr int NGROOVE = 16;
constexpr int NGROOVE_PRESET = 7;

inline constexpr int GROOVE_DEPTH_PRESETS[NGROOVE_PRESET] = {-400, -200, -100, 0, 100, 200, 400};

struct GrooveDef {
    const char *name;
    int8_t timing[16];     /* % of a 16th-note step at 100% depth (empirical human pocket: ~-15..+15) */
    uint8_t accent[16];    /* 100 = neutral (1.0x velocity) */
    uint8_t gate[16];      /* 100 = neutral (1.0x decay/gate feel) */
};

/* Empirically grounded 16-slot factory groove library:
 * Quarter-note anchors stay tight (~0..+4% of a 16th = 0..5 ms at 110 BPM) while subdivisions carry
 * authentic stylistic micro-timing, velocity contour, and hi-hat/pocket gate articulation. */
inline constexpr GrooveDef GROOVES[NGROOVE] = {
    /* 0: Straight (quantized grid) */
    {"Straight",
     {  0,  0,  0,  0,   0,  0,  0,  0,   0,  0,  0,  0,   0,  0,  0,  0},
     {100,100,100,100, 100,100,100,100, 100,100,100,100, 100,100,100,100},
     {100,100,100,100, 100,100,100,100, 100,100,100,100, 100,100,100,100}},

    /* 1: Roots Reggae One Drop (Carlton Barrett / Bob Marley feel)
     * Rock-solid quarter spine (beat 3 subtly authoritative +3), gentle 56% triplet-leaning 8th offbeats (+10..+12),
     * dry choked closed-hat 16th skips & slightly lifted open offbeat '&' articulation. */
    {"Reggae One Drop",
     {  0, +8, +10, +6,   +1, +9, +12, +6,   +3, +9, +10, +5,   +1, +10, +12, +6},
     { 92, 62, 106, 68,   86, 64, 114, 70,  118, 66, 108, 70,   88,  64, 116, 72},
     { 72, 58, 112, 62,   74, 58, 116, 64,  108, 60, 112, 62,   76,  58, 118, 64}},

    /* 2: Reggae Rockers (Sly & Robbie)
     * Driving 4-beat backbone with crisp, elastic 16th chug and tight offbeat skank release. */
    {"Reggae Rockers",
     {  0, +11, +8, +4,   +1, +12, +9, +4,   +2, +11, +8, +4,   +1, +12, +10, +4},
     {112,  68, 104, 74,  104,  66, 114, 76,  116,  68, 106, 74,  106,  66, 116, 76},
     { 88,  60, 110, 64,   82,  60, 114, 66,   92,  60, 110, 64,   84,  60, 116, 66}},

    /* 3: UK Dub Steppers
     * Anchored heavy quarter pulse (0, 0, +1, 0) with subtle hypnotic trailing 16th shadows. */
    {"Dub Steppers",
     {  0, +12, +6, +3,    0, +13, +7, +3,   +1, +12, +6, +4,    0, +13, +7, +2},
     {118,  64, 96, 72,  110,  62, 102, 70,  120,  64, 98, 72,  112,  62, 104, 70},
     {102,  58, 108, 64,   96,  58, 112, 64,  106,  58, 108, 66,   98,  58, 114, 64}},

    /* 4: Rub-a-Dub
     * Dry, crisp 16th bounce with clean pocket breathing room between hits. */
    {"Rub-a-Dub",
     {  0, +10, +6, +2,   +2, +11, +7, +2,   +3, +10, +6, +1,   +2, +12, +7, +2},
     {108,  66, 102, 72,   90,  64, 114, 70,  116,  66, 104, 74,   92,  64, 116, 72},
     { 76,  55, 106, 60,   72,  55, 112, 60,   96,  56, 106, 60,   74,  55, 112, 62}},

    /* 5: West Africa 12/8 (Polak & London Malian Jembe S-M-L elastic ratio mapped to 4-step cells)
     * Short-Medium-Long rolling subdivision feel: crisp forward 2nd, buoyant 3rd & 4th. */
    {"West Africa 12/8",
     {  0, -6, +5, +10,    0, -6, +6, +10,    0, -5, +5, +10,   +1, -6, +6, +9},
     {114, 78, 106, 88,   98, 80, 110, 84,  114, 78, 108, 86,   98, 78, 110, 88},
     { 98, 74, 104, 82,   90, 74, 106, 80,   98, 76, 104, 82,   92, 74, 108, 82}},

    /* 6: Afrobeat (Tony Allen)
     * Grounded kick/beat-1, subtly relaxed backbeat (+3), lightly pushed '&' with crisp ghost chatter. */
    {"Afrobeat",
     {  0, +8, -2, +6,   +3, +9, -1, +7,   +1, +8, -2, +6,   +3, +10, -1, +5},
     {112, 70, 102, 86,   94, 72, 110, 78,  108, 70, 104, 88,   96,  70, 112, 80},
     { 92, 64, 96,  84,   82, 66, 108, 72,   90, 64, 98,  86,   84,  66, 110, 74}},

    /* 7: Brazilian Samba (Gerischer 2006 Bahian Samba empirical 16th-note phrasing)
     * 1 anchored, 2 slightly compressed/early (-9), 3 gently forward (+4), 4 buoyant pickup (+10). */
    {"Samba Swing",
     {  0, -9, +4, +10,    0, -9, +5, +10,    0, -8, +4, +11,    0, -9, +5, +10},
     {110, 78, 92, 112,  104, 76, 94, 114,  112, 78, 92, 114,  104, 76, 94, 114},
     { 96, 70, 88, 108,   92, 70, 90, 110,   96, 70, 88, 110,   92, 70, 90, 110}},

    /* 8: Bossa / Son Clave (3-2 clave gravity with subtle Latin 16th lilt) */
    {"Son Clave",
     {  0, +6, +3, +8,   +1, +7, +4, -2,    0, +7, +5, -2,   +2, +8, +3, -2},
     {116, 76, 84, 112,   84, 78, 110, 80,   94, 78, 112, 80,  110, 76, 88, 82},
     {106, 74, 82, 108,   80, 74, 104, 78,   90, 76, 108, 78,  104, 74, 86, 80}},

    /* 9: Maqsum (Arabic) — Dum-Tak-.-Tak-Dum-.-Tak-. contour with natural darbuka lilt */
    {"Maqsum (Arabic)",
     {  0, +7, +4, -2,    0, +8, +5, -3,   +1, +8, +3, -2,   +2, +9, +5, -2},
     {118, 72, 108, 78,   84, 74, 110, 76,  116, 72, 86, 78,  110, 74, 88, 76},
     {110, 68, 96,  72,   78, 68, 98,  70,  112, 68, 80, 72,   98, 70, 82, 72}},

    /* 10: Saidi (Egypt) — earthy Dum-Tak-.-Dum-Dum-.-Tak-. swing */
    {"Saidi (Egypt)",
     {  0, +9, +4, -2,   +2, +10, +5, -3,   +2, +9, +6, -2,   +1, +10, +5, -3},
     {118, 74, 108, 76,   86,  76, 114, 78,  120, 74, 84, 76,  108,  76, 88, 78},
     {112, 68, 94,  70,   80,  68, 110, 72,  114, 68, 80, 70,   98,  70, 82, 72}},

    /* 11: Balkan Aksak — subtle, musical asymmetric 2+2+3 elastic stretch */
    {"Balkan Aksak",
     {  0, -4, -7, -8,   -5, -2, +2, +5,   +8, +9, +6, +3,    0, +4, +7, +3},
     {116, 82, 102, 84,  112, 82, 96, 86,  104, 118, 84, 104,  86, 110, 88, 90},
     {102, 80, 94,  80,  100, 80, 94, 84,  106, 112, 84, 96,   82, 104, 88, 88}},

    /* 12: Gamelan Ombak — gentle breathing rubato wave */
    {"Gamelan Ombak",
     {  0, +3, +6, +8,   +9, +8, +6, +3,    0, -3, -6, -8,   -9, -8, -5, -2},
     {110, 94, 104, 90,  114, 92, 102, 88,  112, 94, 104, 90,  108, 92, 100, 94},
     {108, 96, 106, 94,  112, 94, 104, 92,  108, 96, 106, 94,  106, 94, 102, 96}},

    /* 13: Matsuri (Awa) — crisp Japanese haneru 16th bounce */
    {"Matsuri (Awa)",
     {  0, +13, +2, +11,    0, +14, +3, +12,    0, +13, +2, +11,    0, +15, +3, +10},
     {114,  84, 108, 92,  110,  82, 110, 94,  116,  84, 108, 92,  110,  82, 112, 94},
     { 96,  72, 104, 80,   94,  72, 106, 82,   98,  72, 104, 80,   94,  74, 106, 84}},

    /* 14: MPC 56% Swing (Roger Linn classic 56% 16th swing = +12% on odd 16ths, subtle backbeat weight) */
    {"MPC 56% Swing",
     {  0, +12,  0, +12,   +1, +12,  0, +12,    0, +12,  0, +12,   +1, +12,  0, +12},
     {112,  84, 102, 86,  110,  84, 104, 86,  112,  84, 102, 86,  110,  84, 104, 86},
     {102,  82, 96,  84,  104,  82, 96,  84,  102,  82, 96,  84,  104,  82, 96,  84}},

    /* 15: Dilla Neo-Soul (grounded kick, subtly laid-back snare +7, slightly early '&' -3, swung ghosts +11) */
    {"Dilla Neo-Soul",
     {  0, +10, -3, +12,   +7, +12, -2, +10,    0, +10, -3, +12,   +8, +13, -2, +9},
     {114,  68, 94,  80,  110,  64, 96,  76,  112,  70, 92,  82,  114,  66, 98, 78},
     { 96,  62, 88,  78,  106,  60, 90,  74,   94,  64, 86,  80,  108,  62, 92, 76}},
};

/* Runtime-swappable POD groove table (zero heap, microcontroller-ready).
 * Users can load external JSON groove packs or import 1-bar MIDI groove templates at runtime. */
struct GrooveSlot {
    char name[24] = {};
    int8_t timing[16] = {};
    uint8_t accent[16] = {};
    uint8_t gate[16] = {};
};

struct GrooveBank {
    GrooveSlot slot[NGROOVE];
    bool custom[NGROOVE] = {};

    void loadFactory()
    {
        for (int i = 0; i < NGROOVE; i++) {
            std::memset(slot[i].name, 0, sizeof slot[i].name);
            std::strncpy(slot[i].name, GROOVES[i].name, sizeof(slot[i].name) - 1);
            for (int k = 0; k < 16; k++) {
                slot[i].timing[k] = GROOVES[i].timing[k];
                slot[i].accent[k] = GROOVES[i].accent[k];
                slot[i].gate[k] = GROOVES[i].gate[k];
            }
            custom[i] = false;
        }
    }
};

inline float wrap01(float x)
{
    x -= std::floor(x);
    if (x >= 1.0f) x -= 1.0f;
    if (x < 0.0f) x += 1.0f;
    return x;
}

inline const int8_t *grooveTimingPtr(int grooveIdx, const GrooveBank *bank)
{
    if (bank != nullptr) return bank->slot[grooveIdx].timing;
    return GROOVES[grooveIdx].timing;
}
inline const uint8_t *grooveAccentPtr(int grooveIdx, const GrooveBank *bank)
{
    if (bank != nullptr) return bank->slot[grooveIdx].accent;
    return GROOVES[grooveIdx].accent;
}
inline const uint8_t *grooveGatePtr(int grooveIdx, const GrooveBank *bank)
{
    if (bank != nullptr) return bank->slot[grooveIdx].gate;
    return GROOVES[grooveIdx].gate;
}

/* Compute trigger phases [0, 1) for a loop of `len` steps (1..32).
 *   depthPct : -400..+400 (% scale of groove timing offsets)
 *   overlap  : 0..1 (0 = strictly monotonic elastic phase warp, 1 = unconstrained overtaking & wrap) */
inline void computeGroovePhases(int grooveIdx, int len, float depthPct, float overlap, float *outPhase,
                                const GrooveBank *bank = nullptr)
{
    len = std::clamp(len, 1, 32);
    if (grooveIdx <= 0 || grooveIdx >= NGROOVE || std::fabs(depthPct) < 1e-4f) {
        const float inv = 1.0f / (float)len;
        for (int i = 0; i < len; i++) outPhase[i] = (float)i * inv;
        return;
    }
    const int8_t *tim = grooveTimingPtr(grooveIdx, bank);
    const float dScale = depthPct * 0.01f;              /* -4.0 .. +4.0 */
    const float ov = std::clamp(overlap, 0.0f, 1.0f);
    const float invLen = 1.0f / (float)len;

    /* 1. Unconstrained ("free") target step positions in step units */
    float basePos[33];
    for (int i = 0; i < len; i++) {
        const float ofs = (float)tim[i & 15] * 0.01f * dScale;
        basePos[i] = (float)i + ofs;
    }
    basePos[len] = (float)len + (float)tim[0] * 0.01f * dScale;

    /* 2. Monotonic elastic warp ("smooth"): clamp each interval width >= minWidth, renormalize to len */
    float smoothPos[32];
    const float minW = 0.08f;                           /* never collapses to zero or reverses */
    float w[32];
    float sumW = 0.0f;
    for (int i = 0; i < len; i++) {
        float wi = basePos[i + 1] - basePos[i];
        if (wi < minW) wi = minW;
        w[i] = wi;
        sumW += wi;
    }
    const float norm = (float)len / (sumW > 1e-6f ? sumW : (float)len);
    float acc = std::clamp(basePos[0], -0.25f, 0.25f);
    for (int i = 0; i < len; i++) {
        smoothPos[i] = acc;
        acc += w[i] * norm;
    }

    /* 3. Blend smooth elastic warp -> wide-range step overtaking, then wrap into [0, 1) */
    const float ovGain = 1.0f + ov * 4.0f;              /* wide overtake extremity range (1.0x .. 5.0x) */
    for (int i = 0; i < len; i++) {
        const float freePos = (float)i + (float)tim[i & 15] * 0.01f * dScale * ovGain;
        const float pos = smoothPos[i] * (1.0f - ov) + freePos * ov;
        outPhase[i] = wrap01(pos * invLen);
    }
}

/* Accent velocity multiplier for step `stepIdx` at `depthPct` (returns 1.0 when Straight or depth == 0). */
inline float grooveAccent(int grooveIdx, int stepIdx, float depthPct, const GrooveBank *bank = nullptr)
{
    if (grooveIdx <= 0 || grooveIdx >= NGROOVE) return 1.0f;
    const float amt = std::clamp(std::fabs(depthPct) * 0.01f, 0.0f, 1.0f);
    if (amt <= 1e-4f) return 1.0f;
    const float a = (float)grooveAccentPtr(grooveIdx, bank)[stepIdx & 15] * 0.01f;
    return std::clamp(1.0f + (a - 1.0f) * amt, 0.40f, 1.30f);
}

/* Gate/decay articulation multiplier for step `stepIdx` at `depthPct` (returns 1.0 when Straight or depth == 0). */
inline float grooveGate(int grooveIdx, int stepIdx, float depthPct, const GrooveBank *bank = nullptr)
{
    if (grooveIdx <= 0 || grooveIdx >= NGROOVE) return 1.0f;
    const float amt = std::clamp(std::fabs(depthPct) * 0.01f, 0.0f, 1.0f);
    if (amt <= 1e-4f) return 1.0f;
    const float gt = (float)grooveGatePtr(grooveIdx, bank)[stepIdx & 15] * 0.01f;
    return std::clamp(1.0f + (gt - 1.0f) * amt, 0.48f, 1.25f);
}
} // namespace hw
