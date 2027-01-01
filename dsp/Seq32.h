/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) / HOLZWEGpq */
/* 32-step shared AB Loop sequencer data structure (fixed-size POD, microcontroller-friendly):
 *   - 32 steps per track (SEQ1, SEQ2), split into Section A and Section B (default 16+16, adjustable 1..31)
 *   - Shared AB Loop Ratio (A Only, 1:1, 2:1, 3:1, 4:1, 7:1, 1:2, 1:3, 2:2, 3:2, B Only, A+B 32)
 *   - Per-step unquantized micro-timing (-500..+500 = -0.5..+0.5 step), recorded velocity, gate length,
 *     lock, skip chance, and ratchets. */
#pragma once
#include <algorithm>
#include <cstdint>

namespace hw
{
constexpr int NSTEP32 = 32;
constexpr int NAB_RATIO = 12;

struct AbRatioDef {
    const char *name;
    uint8_t a;         /* repetitions of Section A (0 = B only) */
    uint8_t b;         /* repetitions of Section B (0 = A only) */
    bool linear32;     /* true = single continuous 32-step pass across A+B */
};

inline constexpr AbRatioDef AB_RATIOS[NAB_RATIO] = {
    {"A Only",       1, 0, false},
    {"1:1 (A-B)",    1, 1, false},
    {"2:1 (A-A-B)",  2, 1, false},
    {"3:1 (3A-1B)",  3, 1, false},
    {"4:1 (4A-1B)",  4, 1, false},
    {"7:1 (7A-1B)",  7, 1, false},
    {"1:2 (A-B-B)",  1, 2, false},
    {"1:3 (1A-3B)",  1, 3, false},
    {"2:2 (2A-2B)",  2, 2, false},
    {"3:2 (3A-2B)",  3, 2, false},
    {"B Only",       0, 1, false},
    {"A+B 32",       1, 1, true},
};

struct Seq32 {
    uint32_t gate[2] = {};              /* 32-bit trigger mask for SEQ1 (0) and SEQ2 (1) */
    uint32_t lock[2] = {};              /* 32-bit CORRUPT lock mask */
    int16_t  cv[2][NSTEP32] = {};       /* -1000..1000 (-5 V..+5 V) */
    int16_t  micro[2][NSTEP32] = {};    /* unquantized micro-timing offset: -500..+500 (-0.5..+0.5 step) */
    uint8_t  gateLen[2][NSTEP32] = {};  /* 0 = default (100%), 1..200 = 1%..200% gate articulation */
    uint8_t  vel[2][NSTEP32] = {};      /* 0 = default (100%), 1..127 recorded velocity */
    uint8_t  skip[2][NSTEP32] = {};     /* 0..100% skip chance */
    uint8_t  rat[2][NSTEP32] = {};      /* 0..3 extra ratchets */

    bool gateAt(int s, int step) const
    {
        return ((gate[s ? 1 : 0] >> (step & 31)) & 1u) != 0u;
    }
    void setGate(int s, int step, bool on)
    {
        s = s ? 1 : 0;
        const uint32_t bit = 1u << (step & 31);
        if (on) gate[s] |= bit;
        else    gate[s] &= ~bit;
    }
    bool lockAt(int s, int step) const
    {
        return ((lock[s ? 1 : 0] >> (step & 31)) & 1u) != 0u;
    }
    void setLock(int s, int step, bool on)
    {
        s = s ? 1 : 0;
        const uint32_t bit = 1u << (step & 31);
        if (on) lock[s] |= bit;
        else    lock[s] &= ~bit;
    }
};

/* Compute active section index (0=A, 1=B), start slot, and step count for the given AB loop settings. */
inline void abSectionWindow(int ratioIdx, int abCycle, int splitPt, int stepLen,
                            int &outSection, int &outStart, int &outLen)
{
    const AbRatioDef &r = AB_RATIOS[std::clamp(ratioIdx, 0, NAB_RATIO - 1)];
    splitPt = std::clamp(splitPt, 1, NSTEP32 - 1);
    stepLen = std::clamp(stepLen, 1, NSTEP32);

    if (r.linear32) {
        outSection = 0;
        outStart = 0;
        outLen = std::clamp(stepLen, 1, NSTEP32);
        return;
    }
    const int tot = (int)r.a + (int)r.b;
    const int cyc = tot > 0 ? ((abCycle % tot) + tot) % tot : 0;
    if (r.a == 0) outSection = 1;
    else if (r.b == 0) outSection = 0;
    else outSection = (cyc < (int)r.a) ? 0 : 1;

    if (outSection == 0) {
        outStart = 0;
        outLen = std::max(1, std::min(stepLen, splitPt));
    } else {
        outStart = splitPt;
        outLen = std::max(1, std::min(stepLen, NSTEP32 - splitPt));
    }
}
} // namespace hw
