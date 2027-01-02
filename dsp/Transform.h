/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) / HOLZWEGpq */
/* Non-destructive continuous-phase multi-stage phrase transformation engine (Stages 0..3):
 *   Stage 0: Elastic Warp (time stretch, rubber accel/decel curve, pitch ±400% wavefolder bounce,
 *            and 3-state pitch attractor: SCALE / PLAYED / UNPLAYED)
 *   Stage 1: Music-theory SPLIT (10 decomposition modes) & SWAP (Off / Rhythm Swap / Pitch<->Rhythm)
 *   Stage 2: STORY (Narrative melodic transforms + Funk/Jazz/Neo-Soul bass theory) & BASS<->MELODY morph
 *   Stage 3: FX & SPACE (SCATTER stutter pointillism <-> musical firework fractal, TORSION razor-sharp
 *            5-vs-7 prime interference, SLICE cross-section minimal aperture) + curated COMBO recipes.
 * Every rhythmic insertion/anticipation/ornament snaps to true metrical subdivisions (16th, 32nd,
 * triplet, dotted-8th, 5-tuplet, 7-tuplet) aligned to the active Groove pocket.
 * Fixed-size stack/POD buffers only (zero heap allocation) for direct microcontroller deployment. */
#pragma once
#include "Groove.h"
#include "Scales.h"
#include "Seq32.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace hw
{
constexpr int NSPLIT = 10;
constexpr int NSWAP = 3;
constexpr int NATTRACT = 3;
constexpr int NSTORY = 10;
constexpr int NCOMBO = 12;
constexpr int MAX_XFORM_EVENTS = 64;

inline const char *const ATTRACT_NAME[NATTRACT] = {"Scale", "Played", "Unplayed"};

inline const char *const SPLIT_NAME[NSPLIT] = {
    "Time A/B",
    "Pitch Hi/Lo",
    "Hocket Alt",
    "Additive 3+2",
    "Additive 3+2+2",
    "Skeleton/Orn",
    "Contour Up/Dn",
    "Isorhythm",
    "Fibonacci",
    "Prime 5 vs 7",
};

inline const char *const SWAP_NAME[NSWAP] = {"Off", "Rhythm Swap", "Pitch<>Rhythm"};

inline const char *const STORY_NAME[NSTORY] = {
    "Off",
    "Maqam Orn",
    "Call & Resp",
    "Narrative Arc",
    "Seq Climb",
    "Canon Invert",
    "Tail Var",
    "Funk Bass",
    "Jazz Walk",
    "Neo-Soul R&B",
};

struct ComboRecipe {
    const char *name;
    int16_t timeWarp, timeCurve, pitchWarp;
    uint8_t attract, split, swap, story;
    int16_t storyAmt, bassMel, scatter, torsion, slice;
};

inline constexpr ComboRecipe COMBOS[NCOMBO] = {
    /* 0: Bypass / Clean */
    {"Bypass",            0,    0,  100, 0, 0, 0, 0,    0,    0,    0,    0,    0},
    /* 1: Maqam Pointillism — crisp 32nd-note ornaments carved into minimal stutter dots */
    {"Maqam Dots",        0,    0,  125, 0, 2, 0, 1,  620,  140, -280,  180,  340},
    /* 2: 5 vs 7 Firework Slice — razor-sharp 5-tuplet pointillism invaded by 7-tuplet & dotted-8th sparks */
    {"5v7 Firework",      0,    0,  180, 0, 9, 0, 3,  520,   60,  280,  720,  300},
    /* 3: Unplayed Shadow Harp — ±220% reflected onto notes you DIDN'T play */
    {"Shadow Harp",       0,    0, -220, 2, 1, 0, 5,  640,  180,  240,  260,  160},
    /* 4: Pitch<->Rhythm Transmute — pitch becomes rhythm, duration becomes melody */
    {"Transmute",         0,    0,  140, 1, 3, 2, 2,  580,   40,  100,  200,   80},
    /* 5: Funk Octave Ghost — tight 16th-locked funk anticipation & octave pops */
    {"Funk Pocket",       0,    0,  100, 1, 5, 0, 7,  720, -260,    0,    0,    0},
    /* 6: Jazz Walk to Lead — walking bass with clean swung chromatic approaches */
    {"Jazz Hybrid",       0,    0,  110, 0, 6, 0, 8,  680,  -80,    0,    0,    0},
    /* 7: Neo-Soul Velvet — laid-back pocket with tight 9th/11th bar-4 tail fills */
    {"Neo-Soul Fill",     0,    0,  120, 1, 4, 0, 9,  700, -120,    0,    0,    0},
    /* 8: Stutter Minimal — crisp 32nd-note stutters sculpted by cross-section slice */
    {"Stutter Slice",     0,    0, -140, 1, 2, 1, 6,  520,    0, -380,  340,  560},
    /* 9: Fractal Raga Arc — 4-bar story arc blooming into dotted-8th fractal arpeggios */
    {"Fractal Raga",      0,    0,  240, 0, 8, 0, 3,  760,  220,  360,  380,  200},
    /* 10: Isorhythm Twist — decoupled color/talea with clean step-quantized canon torsion */
    {"Isorhythm",         0,    0,  160, 0, 7, 1, 4,  640,   60,  160,  540,  240},
    /* 11: Dub Sub Mirror — deep bass mirror canon with unplayed upper echoes */
    {"Dub Mirror",        0,    0, -160, 2, 1, 0, 5,  680, -240,  180,  220,  260},
};

struct XformParams {
    int timeWarp = 0;        /* -200..+200 -> 0.25x..4.0x */
    int timeCurve = 0;       /* -500..+500 rubber accel/decel */
    int pitchWarp = 100;     /* -400..+400 % */
    int pitchAttract = 0;    /* 0=Scale, 1=Played, 2=Unplayed */
    int splitMode = 0;       /* 0..NSPLIT-1 */
    int swapMode = 0;        /* 0..NSWAP-1 */
    int storyMode = 0;       /* 0..NSTORY-1 */
    int storyAmt = 0;        /* 0..1000 */
    int bassMel = 0;         /* -500..+500 */
    int scatter = 0;         /* -500..+500 */
    int torsion = 0;         /* 0..1000 */
    int slice = 0;           /* 0..1000 */
    int scaleIdx = 2;        /* 0..NSCALE-1 */
    int grooveIdx = 0;       /* 0..NGROOVE-1 */
    float grooveDepth = 0.0f;/* -400..+400 */
    float grooveOverlap = 0.0f;
    float quantAmt = 1.0f;   /* 0..1 */
    float rangeVolts = 2.0f; /* pitch folding range half-span */
    const GrooveBank *grooveBank = nullptr;

    bool isBypass() const
    {
        return timeWarp == 0 && timeCurve == 0 && pitchWarp == 100 && pitchAttract == 0 &&
               splitMode == 0 && swapMode == 0 && storyMode == 0 && storyAmt == 0 &&
               bassMel == 0 && scatter == 0 && torsion == 0 && slice == 0;
    }
};

struct XformEvent {
    float phase = 0.0f;      /* [0, 1) trigger phase within active section */
    float volts = 0.0f;      /* raw pre-final-quantize 1V/oct voltage */
    float vel = 1.0f;        /* velocity 0.1..1.35 */
    float gateLen = 1.0f;    /* decay/gate multiplier 0.35..1.5 */
    uint8_t rat = 0;         /* 0..3 extra ratchets */
    uint8_t skip = 0;        /* 0..100% skip chance */
    uint8_t layer = 0;       /* 0 = Layer A, 1 = Layer B */
    int8_t origSlot = 0;     /* 0..31 source step index for playhead display */
    float stepPos = 0.0f;    /* musical step coordinate [0, activeLen) for tight metrical offsets */
};

struct TransformedTrack {
    XformEvent ev[MAX_XFORM_EVENTS];
    int count = 0;
};

/* Reflect (triangle wavefold) `v` cleanly inside [lo, hi]. */
inline float pitchBounce(float v, float lo, float hi)
{
    const float span = hi - lo;
    if (span <= 1e-4f) return lo;
    float u = (v - lo) / span;
    float m = std::fmod(u, 2.0f);
    if (m < 0.0f) m += 2.0f;
    if (m > 1.0f) m = 2.0f - m;
    return lo + m * span;
}

/* Snap `volts` to the nearest degree in a custom cents-set `candCents[0..candCount-1]` across octaves. */
inline float snapToCentsSet(float volts, const int16_t *candCents, int candCount)
{
    if (candCount <= 0) return volts;
    const float target = volts * 1200.0f;
    const int baseOct = (int)std::floor(target / 1200.0f);
    float best = target, bestD = 1e9f;
    for (int oct = baseOct - 1; oct <= baseOct + 1; oct++) {
        const float octBase = (float)oct * 1200.0f;
        for (int i = 0; i < candCount; i++) {
            const float c = octBase + (float)candCents[i];
            const float d = std::fabs(c - target);
            if (d < bestD) { bestD = d; best = c; }
        }
    }
    return best / 1200.0f;
}

/* Step a pitch by `steps` scale degrees within `scaleIdx`. */
inline float shiftScaleDegree(float volts, int scaleIdx, int degShift)
{
    if (degShift == 0 || scaleIdx <= 0 || scaleIdx >= NSCALE || SCALES[scaleIdx].count == 0)
        return volts + (float)degShift / 12.0f;
    const ScaleDef &sc = SCALES[scaleIdx];
    const int N = (int)sc.count;
    const float target = volts * 1200.0f;
    const int baseOct = (int)std::floor(target / 1200.0f);
    int bestOct = baseOct, bestIdx = 0;
    float bestD = 1e9f;
    for (int oct = baseOct - 1; oct <= baseOct + 1; oct++) {
        for (int i = 0; i < N; i++) {
            const float c = (float)oct * 1200.0f + (float)sc.cents[i];
            const float d = std::fabs(c - target);
            if (d < bestD) { bestD = d; bestOct = oct; bestIdx = i; }
        }
    }
    int totalIdx = bestOct * N + bestIdx + degShift;
    int newOct = (int)std::floor((float)totalIdx / (float)N);
    int newIdx = totalIdx - newOct * N;
    return ((float)newOct * 1200.0f + (float)sc.cents[newIdx]) / 1200.0f;
}

/* Deterministic lightweight hash in [0, 1) so non-destructive transforms are repeatable & musical. */
inline float detHash(uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t x = a * 2654435761u ^ (b * 2246822519u) ^ (c * 3266489917u);
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    return (float)(x & 0xFFFFu) / 65536.0f;
}

/* Convert a fractional musical step position [0, len) into a Groove-aligned phase in [0, 1).
 * Interpolates smoothly between adjacent Groove step anchors so 16th, 32nd, and triplet
 * subdivisions lock naturally into the active groove pocket instead of fighting it. */
inline float grooveStepPhase(float stepPos, int len, const float *groovePh)
{
    if (len <= 1) return 0.0f;
    float s = std::fmod(stepPos, (float)len);
    if (s < 0.0f) s += (float)len;
    const int i0 = ((int)std::floor(s)) % len;
    const int i1 = (i0 + 1) % len;
    const float frac = s - std::floor(s);
    const float p0 = groovePh[i0];
    float p1 = groovePh[i1];
    if (p1 < p0) p1 += 1.0f;
    if (i1 == 0 && p1 - p0 < 0.001f) p1 = p0 + 1.0f / (float)len;
    return wrap01(p0 + (p1 - p0) * frac);
}

/* Check if any existing event in buf[0..n-1] already sits within `minGap` phase of `ph`. */
inline bool hasNearPhase(const XformEvent *buf, int n, float ph, float minGap)
{
    for (int i = 0; i < n; i++) {
        if (buf[i].skip >= 100) continue;
        float d = std::fabs(buf[i].phase - ph);
        if (d > 0.5f) d = 1.0f - d;
        if (d < minGap) return true;
    }
    return false;
}

inline void buildTransformedTrack(const Seq32 &src, int track, int secStart, int secLen, int barIdx,
                                  int curSection, const XformParams &xp, TransformedTrack &out)
{
    out.count = 0;
    secLen = std::clamp(secLen, 1, NSTEP32);

    /* Respect Volca Sample Active Step mask: compact section down to active steps only */
    int activeSlots[NSTEP32];
    const int actLen = src.collectActiveSlots(secStart, secLen, activeSlots);
    const float invLen = 1.0f / (float)actLen;

    /* If SEQ2 is empty while SPLIT is active, derive SEQ2 from SEQ1's Layer B automatically */
    bool derivedLayerB = false;
    int srcTrack = track ? 1 : 0;
    if (srcTrack == 1 && (src.gate[1] == 0u) && (src.gate[0] != 0u) &&
        (xp.splitMode > 0 || xp.storyMode == 5 || xp.torsion > 0)) {
        srcTrack = 0;
        derivedLayerB = true;
    }

    float groovePh[NSTEP32];
    computeGroovePhases(xp.grooveIdx, actLen, xp.grooveDepth, xp.grooveOverlap, groovePh, xp.grooveBank);

    /* ---- Gather active source events ---- */
    XformEvent buf[MAX_XFORM_EVENTS];
    int n = 0;
    float sumPitch = 0.0f;
    int16_t playedCents[12];
    int playedCount = 0;

    for (int k = 0; k < actLen && n < MAX_XFORM_EVENTS; k++) {
        const int slot = activeSlots[k];
        if (!src.gateAt(srcTrack, slot)) continue;
        XformEvent e;
        const float rawPos = ((float)k + (float)src.micro[srcTrack][slot] * 0.001f) * invLen;
        float gPh = groovePh[k];
        const float diff = gPh - rawPos;
        if (diff > 0.5f) gPh -= 1.0f;
        else if (diff < -0.5f) gPh += 1.0f;
        e.phase = wrap01(rawPos * (1.0f - xp.quantAmt) + gPh * xp.quantAmt);
        e.stepPos = (float)k + (float)src.micro[srcTrack][slot] * 0.001f * (1.0f - xp.quantAmt);
        e.volts = (float)src.cv[srcTrack][slot] * 0.005f;
        const float recVel = src.vel[srcTrack][slot] > 0 ? (float)src.vel[srcTrack][slot] / 127.0f : 1.0f;
        e.vel = std::clamp(recVel * grooveAccent(xp.grooveIdx, k, xp.grooveDepth, xp.grooveBank), 0.15f, 1.30f);
        const float recGt = src.gateLen[srcTrack][slot] > 0 ? (float)src.gateLen[srcTrack][slot] * 0.01f : 1.0f;
        e.gateLen = std::clamp(recGt * grooveGate(xp.grooveIdx, k, xp.grooveDepth, xp.grooveBank), 0.40f, 1.45f);
        e.rat = std::min<uint8_t>(3, src.rat[srcTrack][slot]);
        e.skip = src.skip[srcTrack][slot];
        e.origSlot = (int8_t)slot;
        buf[n++] = e;
        sumPitch += e.volts;

        /* Record distinct played pitch class (quantized to current scale if active) */
        const float qv = (xp.scaleIdx > 0 && xp.scaleIdx < NSCALE) ? quantizeVolts(e.volts, xp.scaleIdx, 0) : e.volts;
        int pc = (int)std::lround(qv * 1200.0f) % 1200;
        if (pc < 0) pc += 1200;
        bool exists = false;
        for (int p = 0; p < playedCount; p++)
            if (std::abs((int)playedCents[p] - pc) <= 25) { exists = true; break; }
        if (!exists && playedCount < 12) playedCents[playedCount++] = (int16_t)pc;
    }
    if (n == 0) return;

    const float centerV = sumPitch / (float)n;

    /* Build UNPLAYED complement pitch-class set from active scale */
    int16_t unplayedCents[12];
    int unplayedCount = 0;
    {
        const int scIdx = (xp.scaleIdx > 0 && xp.scaleIdx < NSCALE) ? xp.scaleIdx : 2;
        const ScaleDef &sc = SCALES[scIdx];
        for (int i = 0; i < (int)sc.count && unplayedCount < 12; i++) {
            bool wasPlayed = false;
            for (int p = 0; p < playedCount; p++)
                if (std::abs((int)sc.cents[i] - (int)playedCents[p]) <= 25) { wasPlayed = true; break; }
            if (!wasPlayed) unplayedCents[unplayedCount++] = sc.cents[i];
        }
        if (unplayedCount == 0) {
            for (int i = 0; i < (int)sc.count && unplayedCount < 12; i++)
                unplayedCents[unplayedCount++] = sc.cents[i];
        }
    }

    /* ---- STAGE 0: Elastic Warp (Time stretch + rubber curve + Pitch ±400% bounce + 3-state Attractor) ---- */
    const float tScale = std::pow(2.0f, (float)xp.timeWarp * 0.01f);          /* 0.25 .. 4.0 */
    const float curveExp = std::pow(2.5f, -(float)xp.timeCurve / 500.0f);     /* 0.4 .. 2.5 */
    const float pScale = (float)xp.pitchWarp * 0.01f;                         /* -4.0 .. +4.0 */
    const float foldHalf = std::max(0.75f, xp.rangeVolts * 0.5f);             /* ±0.75V .. ±2.5V */
    for (int i = 0; i < n; i++) {
        float ph = buf[i].phase;
        if (xp.timeCurve != 0) ph = std::pow(std::clamp(ph, 0.0f, 1.0f), curveExp);
        if (xp.timeWarp != 0) ph = wrap01(ph * tScale);
        if (xp.timeCurve != 0 || xp.timeWarp != 0) {
            buf[i].phase = ph;
            buf[i].stepPos = ph * (float)actLen;
        }

        if (xp.pitchWarp != 100 || xp.pitchAttract != 0) {
            float v = centerV + (buf[i].volts - centerV) * pScale;
            if (std::fabs(pScale) > 1.001f || pScale < 0.0f)
                v = pitchBounce(v, centerV - foldHalf, centerV + foldHalf);
            if (xp.pitchAttract == 1 && playedCount > 0)
                v = snapToCentsSet(v, playedCents, playedCount);
            else if (xp.pitchAttract == 2 && unplayedCount > 0)
                v = snapToCentsSet(v, unplayedCents, unplayedCount);
            buf[i].volts = v;
        }
    }

    /* ---- STAGE 1: SPLIT (Music-theory decomposition into Layer A=0 / Layer B=1) & SWAP ---- */
    float medianV = centerV;
    if (xp.splitMode == 1) {
        float tmp[MAX_XFORM_EVENTS];
        for (int i = 0; i < n; i++) tmp[i] = buf[i].volts;
        std::sort(tmp, tmp + n);
        medianV = tmp[n / 2];
    }
    for (int i = 0; i < n; i++) {
        uint8_t lay = 0;
        switch (xp.splitMode) {
        case 0: lay = (buf[i].phase >= 0.5f) ? 1 : 0; break;                         /* Time A/B */
        case 1: lay = (buf[i].volts <= medianV) ? 1 : 0; break;                      /* Pitch Hi(A)/Lo(B) */
        case 2: lay = (uint8_t)(i & 1); break;                                       /* Hocket alternating */
        case 3: lay = ((i % 5) >= 3) ? 1 : 0; break;                                 /* Additive 3+2 */
        case 4: lay = ((i % 7) == 3 || (i % 7) == 4) ? 1 : 0; break;                 /* Additive 3+2+2 */
        case 5: {                                                                     /* Skeleton vs Ornament */
            const int st = (int)std::lround(buf[i].stepPos) & 3;
            lay = (st == 0 || st == 2 || buf[i].gateLen >= 0.98f) ? 0 : 1;
            break;
        }
        case 6:                                                                       /* Contour Up vs Down */
            lay = (i > 0 && buf[i].volts > buf[i - 1].volts + 0.02f) ? 0 : 1;
            break;
        case 7:                                                                       /* Isorhythm (Color x Talea) */
            lay = ((i + barIdx) % 3 == 0) ? 1 : 0;
            break;
        case 8: {                                                                     /* Fibonacci indices */
            const int f = i + 1;
            const bool isFib = (f == 1 || f == 2 || f == 3 || f == 5 || f == 8 || f == 13 || f == 21);
            lay = isFib ? 0 : 1;
            break;
        }
        case 9:                                                                       /* Prime 5 vs 7 */
            lay = ((i % 3) == 2) ? 1 : 0;
            break;
        default: break;
        }
        buf[i].layer = lay;
    }

    /* Isorhythm: rotate pitches across bar repetitions independent of rhythm */
    if (xp.splitMode == 7 && n > 1) {
        float pitches[MAX_XFORM_EVENTS];
        for (int i = 0; i < n; i++) pitches[i] = buf[i].volts;
        const int rot = ((barIdx * 2) % n + n) % n;
        for (int i = 0; i < n; i++) buf[i].volts = pitches[(i + rot) % n];
    }

    /* Prime 5 vs 7 clean grid snap (Layer A -> exact 5-multiple grid; Layer B -> exact 7-division grid) */
    if (xp.splitMode == 9) {
        const float gridA = (actLen >= 12) ? 10.0f : 5.0f;
        const float gridB = 7.0f;
        for (int i = 0; i < n; i++) {
            const float g = buf[i].layer == 0 ? gridA : gridB;
            buf[i].phase = wrap01(std::round(buf[i].phase * g) / g);
            buf[i].stepPos = buf[i].phase * (float)actLen;
        }
    }

    /* SWAP: 1 = A/B Rhythm Swap, 2 = Pitch <-> Rhythm Transmutation (quantized cleanly to 16th grid) */
    if (xp.swapMode == 1 && n >= 2) {
        int idxA[MAX_XFORM_EVENTS], idxB[MAX_XFORM_EVENTS];
        int nA = 0, nB = 0;
        for (int i = 0; i < n; i++) {
            if (buf[i].layer == 0) idxA[nA++] = i;
            else idxB[nB++] = i;
        }
        const int pairs = std::min(nA, nB);
        for (int p = 0; p < pairs; p++) {
            std::swap(buf[idxA[p]].phase, buf[idxB[p]].phase);
            std::swap(buf[idxA[p]].stepPos, buf[idxB[p]].stepPos);
        }
    } else if (xp.swapMode == 2 && n >= 2) {
        /* Transmutation: Pitch height -> rhythmic step weight (quantized to musical half-step grid);
         * original inter-onset duration -> scale degree pitch! */
        float origPh[MAX_XFORM_EVENTS], origV[MAX_XFORM_EVENTS];
        for (int i = 0; i < n; i++) { origPh[i] = buf[i].phase; origV[i] = buf[i].volts; }
        float minV = origV[0], maxV = origV[0];
        for (int i = 1; i < n; i++) { minV = std::min(minV, origV[i]); maxV = std::max(maxV, origV[i]); }
        const float vSpan = std::max(0.25f, maxV - minV);
        float weights[MAX_XFORM_EVENTS], wSum = 0.0f;
        for (int i = 0; i < n; i++) {
            float normP = (origV[i] - minV) / vSpan;
            /* Higher notes become tighter 1-step runs, lower notes become 2..3-step pillars */
            weights[i] = std::round(3.0f - 2.0f * normP);
            if (weights[i] < 1.0f) weights[i] = 1.0f;
            wSum += weights[i];
        }
        float acc = 0.0f;
        for (int i = 0; i < n; i++) {
            const float nextPh = (i + 1 < n) ? origPh[i + 1] : (origPh[0] + 1.0f);
            float ioi = nextPh - origPh[i];
            if (ioi <= 0.0f) ioi += 1.0f;
            const int deg = (int)std::lround((ioi * (float)n - 1.0f) * 3.0f);
            buf[i].volts = shiftScaleDegree(centerV, xp.scaleIdx, std::clamp(deg, -7, 7));
            const float qStep = std::round((acc / std::max(1.0f, wSum)) * (float)actLen * 2.0f) * 0.5f;
            buf[i].stepPos = qStep;
            buf[i].phase = grooveStepPhase(qStep, actLen, groovePh);
            acc += weights[i];
        }
    }

    /* ---- STAGE 2: STORY (Crisp Metrical Melodic Narrative & Bass Theory) & BASS <-> MELODY Morph ---- */
    const float sAmt = std::clamp((float)xp.storyAmt * 0.001f, 0.0f, 1.0f);
    const float minSep = invLen * 0.22f;
    if (xp.storyMode > 0 && sAmt > 0.01f) {
        const int baseN = n;
        switch (xp.storyMode) {
        case 1: { /* Maqam / Raga Ornamentation: crisp 32nd-note (-0.5 step) grace turn before strong beats */
            const int stride = sAmt > 0.65f ? 1 : 2;
            const float graceSteps = sAmt > 0.72f ? 0.25f : 0.5f; /* exact 64th or 32nd pickup */
            for (int i = 0; i < baseN && n < MAX_XFORM_EVENTS; i += stride) {
                const float gStep = buf[i].stepPos - graceSteps;
                const float gPh = grooveStepPhase(gStep, actLen, groovePh);
                if (hasNearPhase(buf, n, gPh, minSep)) continue;
                XformEvent g = buf[i];
                const int dir = ((i + barIdx) & 1) ? 1 : -1;
                g.stepPos = gStep;
                g.phase = gPh;
                g.volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, dir);
                g.vel = std::clamp(buf[i].vel * 0.68f, 0.22f, 1.05f);
                g.gateLen = 0.52f;
                buf[n++] = g;
            }
            break;
        }
        case 2: { /* Call & Response: Section A lifts to scale 5th/2nd tension, Section B resolves home */
            for (int i = 0; i < baseN; i++) {
                if (curSection == 0 && i >= baseN - 2)
                    buf[i].volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, (int)std::lround(2.0f * sAmt));
                else if (curSection == 1 && i >= baseN - 2)
                    buf[i].volts = buf[i].volts * (1.0f - sAmt) + std::floor(buf[i].volts) * sAmt;
            }
            break;
        }
        case 3: { /* Narrative Arc: 4-bar 起承転結 story (preserving downbeats so pulse never collapses) */
            const int phase4 = barIdx & 3;
            for (int i = 0; i < baseN; i++) {
                const int st = (int)std::lround(buf[i].stepPos) & 3;
                if (phase4 == 0 && st != 0 && (i & 1) && sAmt > 0.45f)
                    buf[i].skip = (uint8_t)std::min(100, (int)buf[i].skip + (int)(55 * sAmt));
                else if (phase4 == 1)
                    buf[i].volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, (i & 1) ? 1 : 0);
                else if (phase4 == 2) {
                    buf[i].volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, (int)std::lround(3.0f * sAmt));
                    buf[i].vel = std::min(1.30f, buf[i].vel * (1.0f + 0.16f * sAmt));
                } else if (phase4 == 3 && i == baseN - 1) {
                    buf[i].volts = std::floor(buf[i].volts);
                    buf[i].gateLen = std::min(1.45f, buf[i].gateLen * 1.25f);
                }
            }
            break;
        }
        case 4: { /* Sequence Climb: melodic motif rises cleanly across 4 bars */
            const int stepUp = (barIdx & 3) * (sAmt > 0.55f ? 2 : 1);
            for (int i = 0; i < baseN; i++)
                buf[i].volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, stepUp);
            break;
        }
        case 5: { /* Canon / Inversion: Layer B mirrors Layer A at exact musical step delay (1, 2, 3, or 4 steps) */
            const float delaySteps = (float)std::clamp(1 + (int)std::floor(sAmt * 3.99f), 1, 4);
            for (int i = 0; i < baseN; i++) {
                if (buf[i].layer == 1) {
                    const float invV = centerV - (buf[i].volts - centerV);
                    buf[i].volts = buf[i].volts * (1.0f - sAmt) + invV * sAmt;
                    buf[i].stepPos += delaySteps;
                    buf[i].phase = grooveStepPhase(buf[i].stepPos, actLen, groovePh);
                }
            }
            break;
        }
        case 6: { /* Tail Variation: keep head 62%, evolve beat 4 tail each bar on scale degrees */
            for (int i = 0; i < baseN; i++) {
                if (buf[i].phase >= 0.62f) {
                    const int d = (int)std::lround((detHash((uint32_t)barIdx, (uint32_t)i, 19u) * 2.0f - 1.0f) * 3.0f * sAmt);
                    buf[i].volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, d);
                }
            }
            break;
        }
        case 7: { /* Funk Bass: root anchor on 1, exact 16th-note anticipation ("kui"), octave pops & empty-slot ghosts */
            const float rootV = std::floor(centerV) - (sAmt > 0.35f ? 1.0f : 0.0f);
            for (int i = 0; i < baseN; i++) {
                const int st16 = ((int)std::lround(buf[i].stepPos)) & 15;
                if (st16 == 0 || st16 == 8) {
                    buf[i].volts = buf[i].volts * (1.0f - sAmt) + rootV * sAmt;
                    buf[i].vel = std::min(1.30f, buf[i].vel * 1.15f);
                } else if ((st16 == 4 && sAmt > 0.68f) || (st16 == 12 && sAmt > 0.38f)) {
                    /* Exact 1-step (16th-note) anticipation locked to Groove grid! */
                    const float antStep = buf[i].stepPos - 1.0f;
                    const float antPh = grooveStepPhase(antStep, actLen, groovePh);
                    if (!hasNearPhase(buf, n, antPh, minSep)) {
                        buf[i].stepPos = antStep;
                        buf[i].phase = antPh;
                    }
                    buf[i].volts = rootV + (st16 == 12 ? 1.0f : (7.0f / 12.0f));
                } else if ((st16 & 1) && sAmt > 0.30f) {
                    buf[i].volts = rootV + 1.0f; /* crisp octave pop */
                    buf[i].gateLen = 0.56f;
                }
                /* Insert crisp 16th muted ghost note ONLY on genuinely empty next-16th slots */
                if (sAmt > 0.45f && (st16 == 2 || st16 == 10) && n < MAX_XFORM_EVENTS) {
                    const float gStep = buf[i].stepPos + 1.0f;
                    const float gPh = grooveStepPhase(gStep, actLen, groovePh);
                    if (!hasNearPhase(buf, n, gPh, invLen * 0.45f)) {
                        XformEvent ghost = buf[i];
                        ghost.stepPos = gStep;
                        ghost.phase = gPh;
                        ghost.volts = rootV;
                        ghost.vel = 0.44f;
                        ghost.gateLen = 0.40f;
                        buf[n++] = ghost;
                    }
                }
            }
            break;
        }
        case 8: { /* Jazz Walk: grounded walking pulse with chromatic half-step approaches on clean 16th/8th pickups */
            const float dropOct = sAmt > 0.35f ? 0.5f : 0.0f;
            for (int i = 0; i < baseN; i++) {
                buf[i].volts -= dropOct;
                if (n < MAX_XFORM_EVENTS && sAmt > 0.32f) {
                    const int nextIdx = (i + 1) % baseN;
                    float gapSteps = buf[nextIdx].stepPos - buf[i].stepPos;
                    if (gapSteps <= 0.0f) gapSteps += (float)actLen;
                    /* Only insert chromatic approach when there's clean breathing space (>= 3 steps) */
                    if (gapSteps >= 3.0f) {
                        const float pickStep = buf[nextIdx].stepPos - (gapSteps >= 4.0f && sAmt < 0.68f ? 2.0f : 1.0f);
                        const float pickPh = grooveStepPhase(pickStep, actLen, groovePh);
                        if (!hasNearPhase(buf, n, pickPh, invLen * 0.45f)) {
                            XformEvent app = buf[i];
                            const float targetV = buf[nextIdx].volts - (nextIdx > i ? dropOct : 0.0f);
                            const float approachDir = (targetV >= buf[i].volts) ? -1.0f : 1.0f;
                            app.stepPos = pickStep;
                            app.phase = pickPh;
                            app.volts = targetV + approachDir / 12.0f; /* exact chromatic half-step into target */
                            app.vel = std::clamp(buf[i].vel * 0.78f, 0.28f, 1.08f);
                            app.gateLen = 0.78f;
                            buf[n++] = app;
                        }
                    }
                }
            }
            break;
        }
        case 9: { /* Neo-Soul / R&B: deep root-5-b7 pocket on beats 1..3 + crisp 16th/32nd 9th/11th bar-4 tail fill */
            const float rootV = std::floor(centerV) - (sAmt > 0.4f ? 0.5f : 0.0f);
            for (int i = 0; i < baseN; i++) {
                if (buf[i].phase < 0.72f) {
                    const float pocketDeg = (i % 3 == 0) ? 0.0f : (i % 3 == 1 ? 7.0f / 12.0f : 10.0f / 12.0f);
                    buf[i].volts = buf[i].volts * (1.0f - 0.65f * sAmt) + (rootV + pocketDeg) * (0.65f * sAmt);
                } else {
                    /* Melodic 9th/11th/13th run locked cleanly to exact 32nd (+0.5 step) or 16th (+1.0 step) */
                    buf[i].volts = shiftScaleDegree(rootV + 1.0f, xp.scaleIdx, (i & 3) + 1);
                    if (n < MAX_XFORM_EVENTS && sAmt > 0.45f) {
                        const float fStep = buf[i].stepPos + (sAmt > 0.75f ? 0.5f : 1.0f);
                        const float fPh = grooveStepPhase(fStep, actLen, groovePh);
                        if (!hasNearPhase(buf, n, fPh, minSep)) {
                            XformEvent run = buf[i];
                            run.stepPos = fStep;
                            run.phase = fPh;
                            run.volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, 2);
                            run.vel = 0.80f;
                            run.gateLen = 0.68f;
                            buf[n++] = run;
                        }
                    }
                }
            }
            break;
        }
        default: break;
        }
    }

    /* BASS <-> MELODY continuous role morph (-500..+500) */
    if (xp.bassMel != 0) {
        const float bm = std::clamp((float)xp.bassMel / 500.0f, -1.0f, 1.0f);
        const float rootOct = std::floor(centerV);
        const int baseN = n;
        for (int i = 0; i < baseN; i++) {
            const int st = (int)std::lround(buf[i].stepPos) & 7;
            const bool isStrong = (st == 0);
            if (bm < 0.0f) {
                const float bAmt = -bm;
                const float targetLow = isStrong ? (rootOct - 1.0f) : (buf[i].volts - 1.0f * bAmt);
                buf[i].volts = buf[i].volts * (1.0f - bAmt * 0.85f) + targetLow * (bAmt * 0.85f);
                if (!isStrong && bAmt > 0.5f) buf[i].gateLen = std::max(0.45f, buf[i].gateLen * (1.0f - 0.20f * bAmt));
            } else {
                const float mAmt = bm;
                const float octLift = (track == 1 ? 1.0f : 0.75f) * mAmt;
                buf[i].volts += octLift;
                if (mAmt > 0.50f && !isStrong && n < MAX_XFORM_EVENTS && (i % 3 == 0)) {
                    const float pStep = buf[i].stepPos + 1.0f;
                    const float pPh = grooveStepPhase(pStep, actLen, groovePh);
                    if (!hasNearPhase(buf, n, pPh, invLen * 0.45f)) {
                        XformEvent mel = buf[i];
                        mel.stepPos = pStep;
                        mel.phase = pPh;
                        mel.volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, 2);
                        mel.vel = std::clamp(buf[i].vel * 0.78f, 0.28f, 1.10f);
                        buf[n++] = mel;
                    }
                }
            }
        }
    }

    /* ---- STAGE 3: FX & SPACE (Crisp Metrical SCATTER, Razor-Sharp 5v7 TORSION, Step-Aligned SLICE) ---- */
    /* 3A: SCATTER (-500..0 = crisp 32nd/triplet stutter & minimal subtraction; 0..+500 = rhythmic firework arpeggio) */
    if (xp.scatter != 0) {
        const float sc = std::clamp((float)xp.scatter / 500.0f, -1.0f, 1.0f);
        const int baseN = n;
        if (sc < 0.0f) {
            const float stAmt = -sc;
            const float subStep = stAmt > 0.65f ? (1.0f / 3.0f) : 0.5f; /* exact 16th-triplet or 32nd stutter */
            for (int i = 0; i < baseN; i++) {
                const int st = (int)std::lround(buf[i].stepPos) & 3;
                const float h = detHash((uint32_t)i, (uint32_t)barIdx, 71u);
                if (st != 0 && h < stAmt * 0.42f && baseN > 2) {
                    /* Subtract weak offbeat subdivisions while preserving downbeat spine */
                    buf[i].skip = 100;
                } else if ((i % 2 == 0) && n < MAX_XFORM_EVENTS) {
                    const int dots = 1 + (int)std::floor(stAmt * 2.5f);
                    buf[i].gateLen = std::max(0.38f, buf[i].gateLen * (1.0f - 0.45f * stAmt));
                    for (int d = 1; d <= dots && n < MAX_XFORM_EVENTS; d++) {
                        const float dStep = buf[i].stepPos + subStep * (float)d;
                        const float dPh = grooveStepPhase(dStep, actLen, groovePh);
                        if (hasNearPhase(buf, n, dPh, invLen * 0.18f)) continue;
                        XformEvent dot = buf[i];
                        dot.stepPos = dStep;
                        dot.phase = dPh;
                        dot.vel = std::clamp(buf[i].vel * (1.0f - 0.16f * (float)d), 0.25f, 1.15f);
                        dot.gateLen = 0.42f;
                        buf[n++] = dot;
                    }
                }
            }
        } else {
            /* Musical firework dispersion: sparks bloom on exact dotted-8th (+3), 8th (+2), or 16th (+1)
             * Groove-aligned grid intervals — zero random phase mush! */
            const float fw = sc;
            static constexpr float SPARK_STEPS[4] = {3.0f, 2.0f, 1.5f, 3.0f};
            const int echoes = (fw > 0.58f) ? 2 : 1;
            for (int i = 0; i < baseN; i++) {
                for (int e = 1; e <= echoes && n < MAX_XFORM_EVENTS; e++) {
                    const float deltaSt = SPARK_STEPS[(i + e) & 3] * (float)e;
                    const float spStep = buf[i].stepPos + deltaSt;
                    const float spPh = grooveStepPhase(spStep, actLen, groovePh);
                    if (hasNearPhase(buf, n, spPh, invLen * 0.35f)) continue;
                    XformEvent spark = buf[i];
                    spark.stepPos = spStep;
                    spark.phase = spPh;
                    const int degJump = ((i + e) & 1 ? 1 : -1) * (2 * e + (fw > 0.65f ? 2 : 1));
                    spark.volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, degJump);
                    spark.vel = std::clamp(buf[i].vel * (0.80f - 0.18f * (float)e), 0.24f, 1.10f);
                    spark.gateLen = std::min(1.40f, buf[i].gateLen * (1.0f + 0.18f * fw));
                    buf[n++] = spark;
                }
            }
        }
    }

    /* 3B: TORSION (Crisp step-quantized Layer B twist + razor-sharp 5-tuplet vs 7-tuplet polyrhythm) */
    if (xp.torsion > 0) {
        const float tor = std::clamp((float)xp.torsion * 0.001f, 0.0f, 1.0f);
        const float grid5 = (actLen >= 12) ? 10.0f : 5.0f;
        const float grid7 = 7.0f;
        /* Layer B rotates by clean integer step offset (Reich-style phase shifting) */
        const int shiftB = (int)std::lround(tor * 4.0f) + ((barIdx & 3) * (tor > 0.6f ? 1 : 0));
        for (int i = 0; i < n; i++) {
            if (buf[i].layer == 1 && shiftB > 0) {
                buf[i].stepPos += (float)shiftB;
                buf[i].phase = grooveStepPhase(buf[i].stepPos, actLen, groovePh);
            }
            /* Clean discrete snap (NO muddy partial-blend phases!):
             * As torsion rises, notes snap cleanly 100% onto the exact 5-multiple grid */
            const float h5 = detHash((uint32_t)i, 13u, 53u);
            if (h5 < tor * 0.85f) {
                buf[i].phase = wrap01(std::round(buf[i].phase * grid5) / grid5);
                buf[i].stepPos = buf[i].phase * (float)actLen;
            }
            /* 7-division destructor: cleanly snaps invaded notes 100% onto exact 7-tuplet nodes */
            const float h7 = detHash((uint32_t)i, (uint32_t)barIdx, 79u);
            if (tor > 0.30f && h7 < (tor - 0.25f) * 0.60f) {
                buf[i].phase = wrap01(std::round(buf[i].phase * grid7) / grid7);
                buf[i].stepPos = buf[i].phase * (float)actLen;
                buf[i].vel = std::min(1.30f, buf[i].vel * 1.15f);
                if (tor > 0.70f && (i % 3 == 0)) {
                    buf[i].rat = std::min<uint8_t>(2, (uint8_t)(buf[i].rat + 1));
                    buf[i].volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, (i & 1) ? 2 : -2);
                }
            }
        }
    }

    /* 3C: SLICE (Step-aligned cross-section visibility aperture — carves complex patterns back to minimal) */
    if (xp.slice > 0) {
        const float sl = std::clamp((float)xp.slice * 0.001f, 0.0f, 1.0f);
        const float winCenter = wrap01(std::round((0.125f + 0.375f * sl + 0.0625f * (float)(barIdx & 3)) * 16.0f) / 16.0f);
        const float winHalf = std::max(0.095f, 0.50f * (1.0f - sl * 0.80f));
        for (int i = 0; i < n; i++) {
            float dp = std::fabs(buf[i].phase - winCenter);
            if (dp > 0.5f) dp = 1.0f - dp;
            float dp2 = std::fabs(buf[i].phase - wrap01(winCenter + 0.5f));
            if (dp2 > 0.5f) dp2 = 1.0f - dp2;
            const bool visible = (dp <= winHalf) || (sl < 0.72f && dp2 <= winHalf * 0.45f);
            if (!visible) buf[i].skip = 100;
        }
    }

    /* Emit surviving events (filtering derived Layer B for SEQ2 when appropriate, deduplicating near-identical hits) */
    for (int i = 0; i < n && out.count < MAX_XFORM_EVENTS; i++) {
        if (buf[i].skip >= 100) continue;
        if (derivedLayerB && buf[i].layer == 0) continue;
        if (hasNearPhase(out.ev, out.count, buf[i].phase, 0.007f)) continue;
        out.ev[out.count++] = buf[i];
    }
}
} // namespace hw
