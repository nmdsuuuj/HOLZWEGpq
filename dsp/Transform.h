/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) / HOLZWEGpq */
/* Non-destructive continuous-phase multi-stage phrase transformation engine (Stages 0..3):
 *   Stage 0: Elastic Warp (time stretch, rubber accel/decel curve, pitch ±400% wavefolder bounce,
 *            and 3-state pitch attractor: SCALE / PLAYED / UNPLAYED)
 *   Stage 1: Music-theory SPLIT (10 decomposition modes) & SWAP (Off / Rhythm Swap / Pitch<->Rhythm)
 *   Stage 2: STORY (Narrative melodic transforms + Funk/Jazz/Neo-Soul bass theory) & BASS<->MELODY morph
 *   Stage 3: FX & SPACE (SCATTER stutter pointillism <-> slow firework fractal, TORSION 5-vs-7 prime
 *            interference, SLICE cross-section minimal aperture) + curated COMBO recipes.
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
    /* 1: Maqam Pointillism — Middle Eastern ornaments sliced into minimal stutter dots */
    {"Maqam Dots",        0,  120,  130, 0, 2, 0, 1,  750,  180, -320,  220,  420},
    /* 2: 5 vs 7 Firework Slice — 5-grid pointillism disrupted by 7-grid & firework spread */
    {"5v7 Firework",      0,    0,  220, 0, 9, 0, 3,  600,   80,  340,  780,  360},
    /* 3: Unplayed Shadow Harp — ±240% reflected onto notes you DIDN'T play */
    {"Shadow Harp",      40,  -80, -240, 2, 1, 0, 5,  700,  220,  260,  350,  180},
    /* 4: Pitch<->Rhythm Transmute — pitch becomes rhythm, duration becomes melody */
    {"Transmute",         0,    0,  150, 1, 3, 2, 2,  650,   40,  120,  260,  100},
    /* 5: Funk Octave Ghost — punchy funk bass with slight syncopated rhythm swap */
    {"Funk Pocket",       0,    0,  100, 1, 5, 0, 7,  850, -380,  -80,  120,    0},
    /* 6: Jazz Walk to Lead — walking bass hybrid morphing toward melody */
    {"Jazz Hybrid",       0,   60,  120, 0, 6, 0, 8,  800,  -80,   90,  160,    0},
    /* 7: Neo-Soul Velvet — laid-back pocket with 9th/11th fills & warm pitch bounce */
    {"Neo-Soul Fill",    15,  -60,  140, 1, 4, 0, 9,  820, -140,  110,  100,    0},
    /* 8: Stutter Minimal — aggressive stuttering clusters carved by cross-section slice */
    {"Stutter Slice",   -40,    0,  -150, 1, 2, 1, 6,  550,    0, -440,  420,  620},
    /* 9: Fractal Raga Arc — 4-bar story arc blooming into wide fractal arpeggios */
    {"Fractal Raga",     30,  140,  280, 0, 8, 0, 3,  880,  280,  420,  460,  240},
    /* 10: Isorhythm Twist — decoupled color/talea with phase torsion */
    {"Isorhythm",         0, -120,  180, 0, 7, 1, 4,  700,   60,  180,  640,  280},
    /* 11: Dub Sub Mirror — deep bass mirror canon with unplayed upper echoes */
    {"Dub Mirror",       50,  -90, -180, 2, 1, 0, 5,  760, -280,  200,  310,  300},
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

inline void buildTransformedTrack(const Seq32 &src, int track, int secStart, int secLen, int barIdx,
                                  int curSection, const XformParams &xp, TransformedTrack &out)
{
    out.count = 0;
    secLen = std::clamp(secLen, 1, NSTEP32);
    const float invLen = 1.0f / (float)secLen;

    /* If SEQ2 is empty while SPLIT is active, derive SEQ2 from SEQ1's Layer B automatically */
    bool derivedLayerB = false;
    int srcTrack = track ? 1 : 0;
    if (srcTrack == 1 && (src.gate[1] == 0u) && (src.gate[0] != 0u) &&
        (xp.splitMode > 0 || xp.storyMode == 5 || xp.torsion > 0)) {
        srcTrack = 0;
        derivedLayerB = true;
    }

    float groovePh[NSTEP32];
    computeGroovePhases(xp.grooveIdx, secLen, xp.grooveDepth, xp.grooveOverlap, groovePh);

    /* ---- Gather active source events ---- */
    XformEvent buf[MAX_XFORM_EVENTS];
    int n = 0;
    float sumPitch = 0.0f;
    int16_t playedCents[12];
    int playedCount = 0;

    for (int k = 0; k < secLen && n < MAX_XFORM_EVENTS; k++) {
        const int slot = (secStart + k) & 31;
        if (!src.gateAt(srcTrack, slot)) continue;
        XformEvent e;
        const float rawPos = ((float)k + (float)src.micro[srcTrack][slot] * 0.001f) * invLen;
        float gPh = groovePh[k];
        const float diff = gPh - rawPos;
        if (diff > 0.5f) gPh -= 1.0f;
        else if (diff < -0.5f) gPh += 1.0f;
        e.phase = wrap01(rawPos * (1.0f - xp.quantAmt) + gPh * xp.quantAmt);
        e.volts = (float)src.cv[srcTrack][slot] * 0.005f;
        const float recVel = src.vel[srcTrack][slot] > 0 ? (float)src.vel[srcTrack][slot] / 127.0f : 1.0f;
        e.vel = std::clamp(recVel * grooveAccent(xp.grooveIdx, k, xp.grooveDepth), 0.12f, 1.35f);
        const float recGt = src.gateLen[srcTrack][slot] > 0 ? (float)src.gateLen[srcTrack][slot] * 0.01f : 1.0f;
        e.gateLen = std::clamp(recGt * grooveGate(xp.grooveIdx, k, xp.grooveDepth), 0.35f, 1.50f);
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
        buf[i].phase = ph;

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
            const float beatDist = std::fabs(std::fmod(buf[i].phase * 4.0f + 0.5f, 1.0f) - 0.5f);
            lay = (beatDist < 0.14f || buf[i].gateLen >= 0.95f) ? 0 : 1;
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

    /* Prime 5 vs 7 base grid snap */
    if (xp.splitMode == 9) {
        for (int i = 0; i < n; i++) {
            const float grid = buf[i].layer == 0 ? 10.0f : 7.0f; /* 5-multiple (10) vs 7 */
            buf[i].phase = wrap01(std::round(buf[i].phase * grid) / grid);
        }
    }

    /* SWAP: 1 = A/B Rhythm Swap, 2 = Pitch <-> Rhythm Transmutation */
    if (xp.swapMode == 1 && n >= 2) {
        int idxA[MAX_XFORM_EVENTS], idxB[MAX_XFORM_EVENTS];
        int nA = 0, nB = 0;
        for (int i = 0; i < n; i++) {
            if (buf[i].layer == 0) idxA[nA++] = i;
            else idxB[nB++] = i;
        }
        const int pairs = std::min(nA, nB);
        for (int p = 0; p < pairs; p++)
            std::swap(buf[idxA[p]].phase, buf[idxB[p]].phase);
    } else if (xp.swapMode == 2 && n >= 2) {
        /* Transmutation: Pitch height -> inter-onset time interval; original IOI -> scale degree pitch! */
        float origPh[MAX_XFORM_EVENTS], origV[MAX_XFORM_EVENTS];
        for (int i = 0; i < n; i++) { origPh[i] = buf[i].phase; origV[i] = buf[i].volts; }
        float minV = origV[0], maxV = origV[0];
        for (int i = 1; i < n; i++) { minV = std::min(minV, origV[i]); maxV = std::max(maxV, origV[i]); }
        const float vSpan = std::max(0.25f, maxV - minV);
        float weights[MAX_XFORM_EVENTS], wSum = 0.0f;
        for (int i = 0; i < n; i++) {
            /* Higher pitch -> tighter (shorter) interval; lower pitch -> wider interval */
            float normP = (origV[i] - minV) / vSpan;
            weights[i] = 1.6f - 1.15f * normP;
            wSum += weights[i];
        }
        float acc = 0.0f;
        for (int i = 0; i < n; i++) {
            const float nextPh = (i + 1 < n) ? origPh[i + 1] : (origPh[0] + 1.0f);
            float ioi = nextPh - origPh[i];
            if (ioi <= 0.0f) ioi += 1.0f;
            /* Map IOI (density) -> scale degrees around centerV */
            const int deg = (int)std::lround((ioi * (float)n - 1.0f) * 4.0f);
            buf[i].volts = shiftScaleDegree(centerV, xp.scaleIdx, std::clamp(deg, -9, 9));
            buf[i].phase = wrap01(acc / std::max(1e-4f, wSum));
            acc += weights[i];
        }
    }

    /* ---- STAGE 2: STORY (Melodic Narrative + Funk/Jazz/Neo-Soul Bass Theory) & BASS <-> MELODY Morph ---- */
    const float sAmt = std::clamp((float)xp.storyAmt * 0.001f, 0.0f, 1.0f);
    if (xp.storyMode > 0 && sAmt > 0.01f) {
        const int baseN = n;
        switch (xp.storyMode) {
        case 1: { /* Maqam / Raga Ornamentation: insert grace notes / turns before structural notes */
            const int stride = sAmt > 0.65f ? 1 : 2;
            for (int i = 0; i < baseN && n < MAX_XFORM_EVENTS; i += stride) {
                XformEvent g = buf[i];
                const int dir = ((i + barIdx) & 1) ? 1 : -1;
                g.phase = wrap01(buf[i].phase - (0.025f + 0.02f * sAmt));
                g.volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, dir);
                g.vel = std::clamp(buf[i].vel * 0.72f, 0.2f, 1.1f);
                g.gateLen = 0.55f;
                buf[n++] = g;
            }
            break;
        }
        case 2: { /* Call & Response: Section A suspends on tension, Section B resolves to tonic/5th */
            for (int i = 0; i < baseN; i++) {
                if (curSection == 0 && i >= baseN - 2)
                    buf[i].volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, (int)std::lround(2.0f * sAmt));
                else if (curSection == 1 && i >= baseN - 2)
                    buf[i].volts = buf[i].volts * (1.0f - sAmt) + std::floor(buf[i].volts) * sAmt;
            }
            break;
        }
        case 3: { /* Narrative Arc: 4-bar起承転結 story */
            const int phase4 = barIdx & 3;
            for (int i = 0; i < baseN; i++) {
                if (phase4 == 0 && (i & 1) && sAmt > 0.4f) buf[i].skip = (uint8_t)std::min(100, (int)buf[i].skip + (int)(65 * sAmt));
                else if (phase4 == 1) buf[i].volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, (i & 1) ? 1 : 0);
                else if (phase4 == 2) {
                    buf[i].volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, (int)std::lround(4.0f * sAmt));
                    buf[i].vel = std::min(1.35f, buf[i].vel * (1.0f + 0.2f * sAmt));
                } else if (phase4 == 3 && i == baseN - 1) {
                    buf[i].volts = std::floor(buf[i].volts);
                    buf[i].gateLen = std::min(1.5f, buf[i].gateLen * 1.3f);
                }
            }
            break;
        }
        case 4: { /* Sequence Climb: melodic motif rises stepwise across bars */
            const int stepUp = (barIdx & 3) * (sAmt > 0.5f ? 2 : 1);
            for (int i = 0; i < baseN; i++)
                buf[i].volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, stepUp);
            break;
        }
        case 5: { /* Canon / Inversion: Layer B mirrors Layer A in pitch inversion & phase offset */
            for (int i = 0; i < baseN; i++) {
                if (buf[i].layer == 1) {
                    const float invV = centerV - (buf[i].volts - centerV);
                    buf[i].volts = buf[i].volts * (1.0f - sAmt) + invV * sAmt;
                    buf[i].phase = wrap01(buf[i].phase + 0.125f * sAmt);
                }
            }
            break;
        }
        case 6: { /* Tail Variation: keep head 60%, evolve tail 40% each bar */
            for (int i = 0; i < baseN; i++) {
                if (buf[i].phase >= 0.6f) {
                    const int d = (int)std::lround((detHash((uint32_t)barIdx, (uint32_t)i, 19u) * 2.0f - 1.0f) * 4.0f * sAmt);
                    buf[i].volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, d);
                }
            }
            break;
        }
        case 7: { /* Funk Bass: root anchor, offbeat octave/5th pops, 16th ghost notes & anticipation */
            const float rootV = std::floor(centerV) - 1.0f * sAmt;
            for (int i = 0; i < baseN; i++) {
                const int st16 = (int)std::floor(buf[i].phase * 16.0f) & 15;
                if (st16 == 0 || st16 == 8) {
                    buf[i].volts = buf[i].volts * (1.0f - sAmt) + rootV * sAmt;
                    buf[i].vel = std::min(1.35f, buf[i].vel * 1.18f);
                } else if (st16 == 4 || st16 == 12) {
                    /* Anticipation ("kui"): pull 1/16th early when sAmt > 0.45 */
                    if (sAmt > 0.45f) buf[i].phase = wrap01(buf[i].phase - 0.0625f * sAmt);
                    buf[i].volts = rootV + (st16 == 12 ? 1.0f : (7.0f / 12.0f));
                } else if (st16 & 1) {
                    buf[i].volts = rootV + 1.0f; /* funky octave pop */
                    buf[i].gateLen = 0.55f;
                }
                /* Insert crisp 16th muted ghost note before offbeats */
                if (sAmt > 0.35f && (i & 1) == 0 && n < MAX_XFORM_EVENTS) {
                    XformEvent ghost = buf[i];
                    ghost.phase = wrap01(buf[i].phase + 0.0625f);
                    ghost.volts = rootV;
                    ghost.vel = 0.42f;
                    ghost.gateLen = 0.38f;
                    buf[n++] = ghost;
                }
            }
            break;
        }
        case 8: { /* Jazz Walk: walking pulse with chromatic half-step approaches into target tones */
            for (int i = 0; i < baseN; i++) {
                buf[i].volts -= 0.75f * sAmt;
                if (n < MAX_XFORM_EVENTS && (i + 1) < baseN && sAmt > 0.25f) {
                    XformEvent app = buf[i];
                    const float nextV = buf[i + 1].volts - 0.75f * sAmt;
                    const float approachDir = (nextV >= buf[i].volts) ? -1.0f : 1.0f;
                    app.phase = wrap01(buf[i + 1].phase - (0.0625f + 0.04f * (1.0f - sAmt)));
                    app.volts = nextV + approachDir / 12.0f; /* chromatic approach! */
                    app.vel = std::clamp(buf[i].vel * 0.78f, 0.25f, 1.1f);
                    app.gateLen = 0.75f;
                    buf[n++] = app;
                }
            }
            break;
        }
        case 9: { /* Neo-Soul / R&B: deep root-5-b7 pocket + 9th/11th/13th melodic tail fill */
            const float rootV = std::floor(centerV) - 0.5f * sAmt;
            for (int i = 0; i < baseN; i++) {
                if (buf[i].phase < 0.72f) {
                    const float pocketDeg = (i % 3 == 0) ? 0.0f : (i % 3 == 1 ? 7.0f / 12.0f : 10.0f / 12.0f);
                    buf[i].volts = buf[i].volts * (1.0f - 0.7f * sAmt) + (rootV + pocketDeg) * (0.7f * sAmt);
                    buf[i].phase = wrap01(buf[i].phase + 0.012f * sAmt); /* laid-back pocket */
                } else {
                    /* Melodic 9th/11th/13th fill at bar tail */
                    buf[i].volts = shiftScaleDegree(rootV + 1.0f, xp.scaleIdx, (i & 3) + 1);
                    if (n < MAX_XFORM_EVENTS && sAmt > 0.4f) {
                        XformEvent run = buf[i];
                        run.phase = wrap01(buf[i].phase + 0.042f);
                        run.volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, 2);
                        run.vel = 0.82f;
                        run.gateLen = 0.70f;
                        buf[n++] = run;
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
            const bool isStrong = (buf[i].phase < 0.08f) || (std::fabs(buf[i].phase - 0.5f) < 0.08f);
            if (bm < 0.0f) {
                /* Morph toward BASS: lower register, root/5th gravity on downbeats, tight low focus */
                const float bAmt = -bm;
                const float targetLow = isStrong ? (rootOct - 1.0f) : (buf[i].volts - 1.25f * bAmt);
                buf[i].volts = buf[i].volts * (1.0f - bAmt * 0.85f) + targetLow * (bAmt * 0.85f);
                if (!isStrong && bAmt > 0.5f) buf[i].gateLen = std::max(0.4f, buf[i].gateLen * (1.0f - 0.25f * bAmt));
            } else {
                /* Morph toward MELODY: lift register, open upper extensions & passing ornaments */
                const float mAmt = bm;
                /* Hybrid feel on SEQ1 vs SEQ2: SEQ2 climbs slightly higher for lush bass+lead interplay */
                const float octLift = (track == 1 ? 1.25f : 0.85f) * mAmt;
                buf[i].volts += octLift;
                if (mAmt > 0.45f && !isStrong && n < MAX_XFORM_EVENTS && (i % 3 == 0)) {
                    XformEvent mel = buf[i];
                    mel.phase = wrap01(buf[i].phase + 0.045f);
                    mel.volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, 2);
                    mel.vel = std::clamp(buf[i].vel * 0.78f, 0.25f, 1.15f);
                    buf[n++] = mel;
                }
            }
        }
    }

    /* ---- STAGE 3: FX & SPACE (SCATTER, TORSION 5-vs-7, SLICE cross-section) ---- */
    /* 3A: SCATTER (-500..0 = stutter pointillism & minimal subtraction; 0..+500 = firework fractal dispersion) */
    if (xp.scatter != 0) {
        const float sc = std::clamp((float)xp.scatter / 500.0f, -1.0f, 1.0f);
        const int baseN = n;
        if (sc < 0.0f) {
            const float stAmt = -sc;
            for (int i = 0; i < baseN; i++) {
                const float h = detHash((uint32_t)i, (uint32_t)barIdx, 71u);
                if (h < stAmt * 0.45f && baseN > 2) {
                    /* Pointillist minimal subtraction on non-stuttered notes */
                    buf[i].skip = 100;
                } else if ((i % 2 == 0) && n < MAX_XFORM_EVENTS) {
                    /* Stuttering rapid-fire dot cluster */
                    const int dots = 1 + (int)std::floor(stAmt * 3.0f);
                    const float gap = 0.014f + 0.012f * (1.0f - stAmt);
                    buf[i].gateLen = std::max(0.35f, buf[i].gateLen * (1.0f - 0.5f * stAmt));
                    for (int d = 1; d <= dots && n < MAX_XFORM_EVENTS; d++) {
                        XformEvent dot = buf[i];
                        dot.phase = wrap01(buf[i].phase + gap * (float)d);
                        dot.vel = std::clamp(buf[i].vel * (1.0f - 0.14f * (float)d), 0.25f, 1.2f);
                        dot.gateLen = 0.40f;
                        buf[n++] = dot;
                    }
                }
            }
        } else {
            /* Slow firework dispersion / fractal arpeggio arcs */
            const float fw = sc;
            for (int i = 0; i < baseN; i++) {
                const float spreadPh = (detHash((uint32_t)i, 3u, 97u) - 0.5f) * 0.22f * fw;
                buf[i].phase = wrap01(buf[i].phase + spreadPh);
                const int echoes = (fw > 0.6f) ? 2 : 1;
                for (int e = 1; e <= echoes && n < MAX_XFORM_EVENTS; e++) {
                    XformEvent spark = buf[i];
                    const float arcPh = (0.075f * (float)e + 0.05f * fw) * (1.0f + 0.35f * (float)(i & 3));
                    spark.phase = wrap01(buf[i].phase + arcPh);
                    const int degJump = ((i + e) & 1 ? 1 : -1) * (2 * e + (int)std::lround(3.0f * fw));
                    spark.volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, degJump);
                    spark.vel = std::clamp(buf[i].vel * (0.82f - 0.18f * (float)e), 0.22f, 1.15f);
                    spark.gateLen = std::min(1.45f, buf[i].gateLen * (1.0f + 0.25f * fw));
                    buf[n++] = spark;
                }
            }
        }
    }

    /* 3B: TORSION (Layer spatial twist + 5-multiple pointillism invaded by 7-division destructor!) */
    if (xp.torsion > 0) {
        const float tor = std::clamp((float)xp.torsion * 0.001f, 0.0f, 1.0f);
        for (int i = 0; i < n; i++) {
            /* Twist Layer B phase relative to Layer A (Reich-like spatial warp) */
            if (buf[i].layer == 1)
                buf[i].phase = wrap01(buf[i].phase + tor * (0.18f + 0.05f * (float)(barIdx & 7)));

            /* Pull active events toward 5-multiple grid (15 or 10) proportional to torsion */
            const float grid5 = (secLen >= 16) ? 15.0f : 10.0f;
            const float snap5 = std::round(buf[i].phase * grid5) / grid5;
            buf[i].phase = wrap01(buf[i].phase * (1.0f - tor * 0.65f) + snap5 * (tor * 0.65f));

            /* 7-division wave interference: where a note collides with a 7-grid node, disrupt it! */
            const float dist7 = std::fabs(buf[i].phase * 7.0f - std::round(buf[i].phase * 7.0f));
            if (dist7 < 0.12f * tor) {
                if ((i + barIdx) % 3 == 0) {
                    buf[i].rat = std::min<uint8_t>(3, (uint8_t)(buf[i].rat + 1 + (tor > 0.65f ? 1 : 0)));
                    buf[i].volts = shiftScaleDegree(buf[i].volts, xp.scaleIdx, (i & 1) ? 3 : -2);
                } else {
                    buf[i].phase = wrap01(std::round(buf[i].phase * 7.0f) / 7.0f);
                    buf[i].vel = std::min(1.35f, buf[i].vel * 1.2f);
                }
            }
        }
    }

    /* 3C: SLICE (Cross-section visibility window — carves complex fireworks back into sparse minimal) */
    if (xp.slice > 0) {
        const float sl = std::clamp((float)xp.slice * 0.001f, 0.0f, 1.0f);
        /* Rotating slice center and narrowing phase+pitch aperture */
        const float winCenter = wrap01(0.15f + 0.37f * sl + 0.08f * (float)(barIdx & 3));
        const float winHalf = std::max(0.09f, 0.50f * (1.0f - sl * 0.82f));
        for (int i = 0; i < n; i++) {
            float dp = std::fabs(buf[i].phase - winCenter);
            if (dp > 0.5f) dp = 1.0f - dp;
            /* Secondary harmonic window on the opposite side creates sparse minimal dialogue */
            float dp2 = std::fabs(buf[i].phase - wrap01(winCenter + 0.5f));
            if (dp2 > 0.5f) dp2 = 1.0f - dp2;
            const bool visible = (dp <= winHalf) || (sl < 0.72f && dp2 <= winHalf * 0.45f);
            if (!visible) buf[i].skip = 100;
        }
    }

    /* Emit surviving events (filtering derived Layer B for SEQ2 when appropriate) */
    for (int i = 0; i < n && out.count < MAX_XFORM_EVENTS; i++) {
        if (buf[i].skip >= 100) continue;
        if (derivedLayerB && buf[i].layer == 0) continue;
        out.ev[out.count++] = buf[i];
    }
}
} // namespace hw
