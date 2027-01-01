/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) / HOLZWEGpq */
/* 3D World & Reggae/Dub Groove engine:
 *   - timing[16]: asymmetric micro-timing offset in % of one 16th-note step (-50..+50 at 100% depth)
 *   - accent[16]: dynamic accent contour (50..127, 100 = neutral)
 *   - gate[16]  : articulation / decay feel (30..125, 100 = neutral; models hi-hat choke vs open ring)
 * Supports continuous Depth in [-400%, +400%], 7-point quick switch presets, and continuous Overlap
 * morphing from monotonic elastic phase warp (0) to full step-overtaking flam/polyrhythm (1000).
 * Pure C++17 constexpr tables for direct Flash/RODATA placement on microcontrollers. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace hw
{
constexpr int NGROOVE = 16;
constexpr int NGROOVE_PRESET = 7;

inline constexpr int GROOVE_DEPTH_PRESETS[NGROOVE_PRESET] = {-400, -200, -100, 0, 100, 200, 400};

struct GrooveDef {
    const char *name;
    int8_t timing[16];     /* % of a 16th-note step at 100% depth */
    uint8_t accent[16];    /* 100 = neutral (1.0x velocity) */
    uint8_t gate[16];      /* 100 = neutral (1.0x decay/gate feel) */
};

inline constexpr GrooveDef GROOVES[NGROOVE] = {
    /* 0: Straight */
    {"Straight",
     {  0,  0,  0,  0,   0,  0,  0,  0,   0,  0,  0,  0,   0,  0,  0,  0},
     {100,100,100,100, 100,100,100,100, 100,100,100,100, 100,100,100,100},
     {100,100,100,100, 100,100,100,100, 100,100,100,100, 100,100,100,100}},

    /* 1: Roots Reggae One Drop — beat 1 poised, skank offbeats lingering, beat 3 deeply laid back,
     * asymmetric hat choke/release articulation recognizable even on a solo hi-hat */
    {"Reggae One Drop",
     {  0, +16, +12, -5,   +6, +22, +15, -4,  +18, +26, +14, -6,   +8, +24, +16, -5},
     { 92,  66, 104, 72,   84,  68, 114, 76,  122,  70, 106, 74,   86,  66, 116, 78},
     { 65,  55, 115, 60,   70,  55, 120, 62,  112,  58, 115, 60,   72,  55, 122, 65}},

    /* 2: Reggae Rockers (Sly & Robbie feel) — driving 4-beat spine with sticky elastic 16th offbeats */
    {"Reggae Rockers",
     {  0, +24, +10, -4,   +4, +26, +14, -3,   +8, +25, +12, -4,   +5, +28, +14, -3},
     {114,  72, 104, 76,  106,  70, 116, 78,  118,  72, 106, 76,  108,  70, 118, 80},
     { 88,  52, 112, 58,   80,  52, 118, 60,   92,  54, 112, 58,   82,  52, 120, 62}},

    /* 3: UK Dub Steppers — anchored heavy quarter pulse with hypnotic deep-dragging 16th shadows */
    {"Dub Steppers",
     {  0, +28, +16, +6,    0, +30, +18, +6,   +2, +32, +18, +8,    0, +30, +16, +4},
     {120,  64,  96, 72,  112,  62, 104, 70,  122,  64,  98, 74,  114,  62, 108, 72},
     {105,  48, 110, 56,   96,  48, 116, 56,  108,  50, 112, 58,   98,  48, 118, 58}},

    /* 4: Rub-a-Dub — dry crisp 16th bounce with wide breathing pockets */
    {"Rub-a-Dub",
     {  0, +20,  +8, -6,   +6, +24, +12, -6,  +10, +22, +10, -8,   +4, +26, +12, -4},
     {110,  68, 100, 74,   88,  66, 116, 72,  118,  68, 102, 76,   90,  66, 118, 74},
     { 72,  45, 108, 52,   66,  45, 115, 50,   96,  48, 108, 52,   68,  45, 116, 54}},

    /* 5: West Africa 12/8 — ternary Bembe/bell elasticity mapped onto 16 steps */
    {"West Africa 12/8",
     {  0, +22, +14, -8,   +4, +24, +12, -10,  +2, +22, +16, -8,   +6, +24, +10, -10},
     {118,  76, 108, 86,   96,  80, 114, 82,  116,  78, 110, 84,   98,  76, 112, 88},
     { 98,  68, 105, 76,   88,  68, 108, 74,   98,  70, 106, 76,   90,  68, 110, 78}},

    /* 6: Afrobeat Pocket — Tony Allen loose push-pull with ghosted offbeat chatter */
    {"Afrobeat",
     {  0, +14,  -4, +10,  +8, +18,  -2, +12,  +4, +16,  -4, +12,  +6, +20,  -2, +8},
     {114,  68, 102, 88,   92,  72, 112, 76,  108,  70, 104, 90,   96,  68, 116, 80},
     { 92,  58,  96, 82,   78,  60, 110, 68,   90,  58,  98, 84,   80,  60, 112, 70}},

    /* 7: Brazilian Samba — classic 16th-note phrasing (1 anchored, 2 early, 3 heavily late, 4 late) */
    {"Samba Swing",
     {  0,  -6, +22, +14,   0,  -6, +24, +14,   0,  -5, +22, +16,   0,  -6, +24, +14},
     {112,  76,  90, 114, 104,  74,  92, 116, 114,  76,  90, 118, 106,  74,  94, 116},
     { 95,  64,  86, 112,  90,  64,  88, 114,  96,  64,  86, 114,  92,  64,  90, 114}},

    /* 8: Bossa / Son Clave — 3-2 clave gravity with gentle lilt */
    {"Son Clave",
     {  0, +10, +6, +14,   +4, +12,  +8, -4,   +2, +12, +10, -4,   +6, +14,  +6, -4},
     {118,  74, 82, 114,   82,  76, 112, 78,   94,  76, 114, 78,  112,  74,  88, 80},
     {108,  70, 78, 112,   76,  70, 106, 74,   88,  72, 110, 74,  106,  70,  84, 76}},

    /* 9: Maqsum (Arabic) — Dum-Tak-.-Tak-Dum-.-Tak-. contour */
    {"Maqsum (Arabic)",
     {  0, +12, +8, -4,    0, +14, +10, -6,   +2, +14,  +6, -4,   +4, +16, +10, -4},
     {122,  70, 108, 76,   82,  72, 112, 74,  120,  70,  84, 76,  112,  72,  86, 74},
     {112,  62,  94, 66,   74,  62,  96, 64,  114,  62,  76, 66,   98,  64,  78, 66}},

    /* 10: Saidi (Egypt) — earthy Dum-Tak-.-Dum-Dum-.-Tak-. swing */
    {"Saidi (Egypt)",
     {  0, +16, +6, -4,   +4, +18,  +8, -6,   +6, +16, +10, -4,   +2, +18,  +8, -6},
     {122,  72, 108, 74,   84,  74, 116, 76,  124,  72,  82, 74,  110,  74,  86, 76},
     {114,  64,  92, 66,   76,  64, 112, 68,  118,  64,  76, 66,   96,  66,  78, 68}},

    /* 11: Balkan Aksak — asymmetric 2+2+3 elastic limping stretch across the bar */
    {"Balkan Aksak",
     {  0, -10, -16, -20, -14,  -6,  +4, +12, +18, +22, +14,  +6,  -2,  +8, +16, +6},
     {118,  80, 102,  82, 114,  80,  96,  84, 104, 120,  82, 104,  84, 112,  86, 90},
     {102,  76,  92,  76, 100,  76,  94,  80, 108, 116,  80,  96,  78, 104,  84, 86}},

    /* 12: Gamelan Ombak — shimmering breathing wave (accel/ritard ripple) */
    {"Gamelan Ombak",
     {  0,  +6, +14, +20, +24, +22, +16,  +8,   0,  -8, -16, -22, -24, -20, -12, -4},
     {112,  92, 104,  88, 116,  90, 102,  86, 114,  92, 104,  88, 110,  90, 100, 92},
     {112,  96, 108,  92, 116,  94, 106,  90, 112,  96, 108,  92, 110,  94, 104, 96}},

    /* 13: Matsuri / Awa — Japanese traditional bouncing haneru feel */
    {"Matsuri (Awa)",
     {  0, +26,  +4, +20,   0, +28,  +6, +22,   0, +26,  +4, +20,   0, +30,  +6, +18},
     {116,  82, 108,  92, 112,  80, 110,  94, 118,  82, 108,  92, 112,  80, 114, 96},
     { 96,  66, 104,  76,  94,  66, 106,  78,  98,  66, 104,  76,  94,  68, 108, 80}},

    /* 14: MPC 62% Swing — classic hip-hop/funk 62% 16th swing with subtle backbeat weight */
    {"MPC 62% Swing",
     {  0, +24,   0, +24,  +2, +24,   0, +24,   0, +24,   0, +24,  +2, +24,   0, +24},
     {114,  84, 102,  86, 112,  84, 104,  86, 114,  84, 102,  86, 112,  84, 104,  86},
     {102,  78,  96,  80, 104,  78,  96,  80, 102,  78,  96,  80, 104,  78,  96,  80}},

    /* 15: Dilla / Neo-Soul — off-kilter human pocket (late snares, rushing hats, ghost accents) */
    {"Dilla Neo-Soul",
     { -4, +14,  -6, +20, +16, +24,  -4, +18,  -2, +16,  -8, +22, +18, +26,  -4, +14},
     {116,  64,  92,  78, 112,  60,  96,  74, 114,  66,  90,  82, 116,  62,  98,  76},
     { 96,  54,  84,  74, 106,  52,  88,  70,  94,  56,  82,  76, 108,  54,  90,  72}},
};

inline float wrap01(float x)
{
    x -= std::floor(x);
    if (x >= 1.0f) x -= 1.0f;
    if (x < 0.0f) x += 1.0f;
    return x;
}

/* Compute trigger phases [0, 1) for a loop of `len` steps (1..32).
 *   depthPct : -400..+400 (% scale of groove timing offsets)
 *   overlap  : 0..1 (0 = strictly monotonic elastic phase warp, 1 = unconstrained overtaking & wrap) */
inline void computeGroovePhases(int grooveIdx, int len, float depthPct, float overlap, float *outPhase)
{
    len = std::clamp(len, 1, 32);
    if (grooveIdx <= 0 || grooveIdx >= NGROOVE || std::fabs(depthPct) < 1e-4f) {
        const float inv = 1.0f / (float)len;
        for (int i = 0; i < len; i++) outPhase[i] = (float)i * inv;
        return;
    }
    const GrooveDef &g = GROOVES[grooveIdx];
    const float dScale = depthPct * 0.01f;              /* -4.0 .. +4.0 */
    const float ov = std::clamp(overlap, 0.0f, 1.0f);
    const float invLen = 1.0f / (float)len;

    /* 1. Unconstrained ("free") target step positions in step units */
    float basePos[33];
    for (int i = 0; i < len; i++) {
        const float ofs = (float)g.timing[i & 15] * 0.01f * dScale;
        basePos[i] = (float)i + ofs;
    }
    basePos[len] = (float)len + (float)g.timing[0] * 0.01f * dScale;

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
    /* Preserve step 0's slight anchor shift only gently in smooth mode so downbeat stays grounded */
    float acc = std::clamp(basePos[0], -0.35f, 0.35f);
    for (int i = 0; i < len; i++) {
        smoothPos[i] = acc;
        acc += w[i] * norm;
    }

    /* 3. Blend smooth elastic warp -> wide-range step overtaking, then wrap into [0, 1) */
    const float ovGain = 1.0f + ov * 2.5f;              /* wide overtake extremity range (1.0x .. 3.5x) */
    for (int i = 0; i < len; i++) {
        const float freePos = (float)i + (float)g.timing[i & 15] * 0.01f * dScale * ovGain;
        const float pos = smoothPos[i] * (1.0f - ov) + freePos * ov;
        outPhase[i] = wrap01(pos * invLen);
    }
}

/* Accent velocity multiplier for step `stepIdx` at `depthPct` (returns 1.0 when Straight or depth == 0). */
inline float grooveAccent(int grooveIdx, int stepIdx, float depthPct)
{
    if (grooveIdx <= 0 || grooveIdx >= NGROOVE) return 1.0f;
    const float amt = std::clamp(std::fabs(depthPct) * 0.01f, 0.0f, 1.0f);
    if (amt <= 1e-4f) return 1.0f;
    const float a = (float)GROOVES[grooveIdx].accent[stepIdx & 15] * 0.01f;
    return std::clamp(1.0f + (a - 1.0f) * amt, 0.35f, 1.35f);
}

/* Gate/decay articulation multiplier for step `stepIdx` at `depthPct` (returns 1.0 when Straight or depth == 0). */
inline float grooveGate(int grooveIdx, int stepIdx, float depthPct)
{
    if (grooveIdx <= 0 || grooveIdx >= NGROOVE) return 1.0f;
    const float amt = std::clamp(std::fabs(depthPct) * 0.01f, 0.0f, 1.0f);
    if (amt <= 1e-4f) return 1.0f;
    const float gt = (float)GROOVES[grooveIdx].gate[stepIdx & 15] * 0.01f;
    return std::clamp(1.0f + (gt - 1.0f) * amt, 0.45f, 1.30f);
}
} // namespace hw
