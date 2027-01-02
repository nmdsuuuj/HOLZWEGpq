/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) / HOLZWEGpq */
/* 32-step shared AB Loop sequencer data structure (fixed-size POD, microcontroller-friendly):
 *   - 32 steps per track (SEQ1, SEQ2), split into Section A and Section B (default 16+16, adjustable 1..31)
 *   - Shared AB Loop Ratio (A Only, 1:1, 2:1, 3:1, 4:1, 7:1, 1:2, 1:3, 2:2, 3:2, B Only, A+B 32)
 *   - Korg Volca Sample-style Active Step mask (`activeMask`): skips inactive steps to form live odd-meter loops
 *   - Selection-only sequence-parameter editing (Pitch, Micro-timing, GateLen, Velocity, Rotate) + Copy/Paste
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
    uint32_t activeMask = 0xFFFFFFFFu;  /* Volca Sample-style Active Step mask (1 = played, 0 = skipped) */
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
    bool activeAt(int step) const
    {
        return ((activeMask >> (step & 31)) & 1u) != 0u;
    }
    void setActive(int step, bool on)
    {
        const uint32_t bit = 1u << (step & 31);
        if (on) activeMask |= bit;
        else    activeMask &= ~bit;
    }
    /* Collect ordered active step indices within [secStart, secStart + secLen).
     * Always returns >= 1 step (falls back to secStart if all steps in the window are disabled). */
    int collectActiveSlots(int secStart, int secLen, int outSlots[NSTEP32]) const
    {
        secLen = std::clamp(secLen, 1, NSTEP32);
        int cnt = 0;
        for (int k = 0; k < secLen; k++) {
            const int slot = (secStart + k) & 31;
            if (activeAt(slot)) outSlots[cnt++] = slot;
        }
        if (cnt == 0) {
            outSlots[0] = secStart & 31;
            cnt = 1;
        }
        return cnt;
    }
};

/* Sequence-only cell snapshot for selection-based Copy & Paste (microcontroller-safe POD) */
struct StepCell {
    bool gate = false;
    bool lock = false;
    int16_t cv = 0;
    int16_t micro = 0;
    uint8_t gateLen = 0;
    uint8_t vel = 0;
    uint8_t skip = 0;
    uint8_t rat = 0;
};

struct StepClipboard {
    StepCell cells[NSTEP32];
    int count = 0;
};

/* Copy sequence-only data (pitch, micro-timing, gate, gateLen, vel, rat, skip, lock) from selected steps. */
inline int copySelectedSteps(const Seq32 &src, int track, uint32_t selMask, StepClipboard &clip)
{
    const int s = track ? 1 : 0;
    clip.count = 0;
    for (int i = 0; i < NSTEP32; i++) {
        if (((selMask >> i) & 1u) == 0u) continue;
        StepCell &c = clip.cells[clip.count++];
        c.gate = src.gateAt(s, i);
        c.lock = src.lockAt(s, i);
        c.cv = src.cv[s][i];
        c.micro = src.micro[s][i];
        c.gateLen = src.gateLen[s][i];
        c.vel = src.vel[s][i];
        c.skip = src.skip[s][i];
        c.rat = src.rat[s][i];
    }
    return clip.count;
}

/* Paste clipboard sequence-only cells onto target selected steps (wrapping cyclically if target is larger). */
inline int pasteSelectedSteps(Seq32 &dst, int track, uint32_t dstMask, const StepClipboard &clip)
{
    if (clip.count <= 0) return 0;
    const int s = track ? 1 : 0;
    int written = 0;
    for (int i = 0; i < NSTEP32; i++) {
        if (((dstMask >> i) & 1u) == 0u) continue;
        const StepCell &c = clip.cells[written % clip.count];
        dst.setGate(s, i, c.gate);
        dst.setLock(s, i, c.lock);
        dst.cv[s][i] = c.cv;
        dst.micro[s][i] = c.micro;
        dst.gateLen[s][i] = c.gateLen;
        dst.vel[s][i] = c.vel;
        dst.skip[s][i] = c.skip;
        dst.rat[s][i] = c.rat;
        written++;
    }
    return written;
}

/* Selection-only sequence edits: strictly affects sequence data (pitch, micro-timing, gateLen, vel, rotate). */
enum SeqSelOp {
    SEL_PITCH_DELTA = 0,   /* arg = delta CV (-1000..+1000) */
    SEL_MICRO_DELTA = 1,   /* arg = delta micro (-500..+500; arg == 0 resets micro to 0) */
    SEL_GATELEN_DELTA = 2, /* arg = delta gateLen% (-200..+200) */
    SEL_VEL_DELTA = 3,     /* arg = delta velocity (-127..+127) */
    SEL_ROTATE = 4,        /* arg = -1 or +1: rotate cells ONLY within selected mask */
    SEL_GATE_SET = 5,      /* arg = 0 (off), 1 (on), 2 (invert) */
};

inline void applySelectedSeqEdit(Seq32 &dst, int track, uint32_t selMask, int op, int arg)
{
    if (selMask == 0u) return;
    const int s = track ? 1 : 0;
    if (op == SEL_ROTATE) {
        int idxs[NSTEP32], cnt = 0;
        for (int i = 0; i < NSTEP32; i++)
            if ((selMask >> i) & 1u) idxs[cnt++] = i;
        if (cnt < 2) return;
        StepClipboard tmp;
        copySelectedSteps(dst, s, selMask, tmp);
        const int d = ((arg % cnt) + cnt) % cnt;
        for (int k = 0; k < cnt; k++) {
            const int dstSlot = idxs[(k + d) % cnt];
            const StepCell &c = tmp.cells[k];
            dst.setGate(s, dstSlot, c.gate);
            dst.setLock(s, dstSlot, c.lock);
            dst.cv[s][dstSlot] = c.cv;
            dst.micro[s][dstSlot] = c.micro;
            dst.gateLen[s][dstSlot] = c.gateLen;
            dst.vel[s][dstSlot] = c.vel;
            dst.skip[s][dstSlot] = c.skip;
            dst.rat[s][dstSlot] = c.rat;
        }
        return;
    }
    for (int i = 0; i < NSTEP32; i++) {
        if (((selMask >> i) & 1u) == 0u) continue;
        switch (op) {
        case SEL_PITCH_DELTA:
            dst.cv[s][i] = (int16_t)std::clamp((int)dst.cv[s][i] + arg, -1000, 1000);
            break;
        case SEL_MICRO_DELTA:
            if (arg == 0) dst.micro[s][i] = 0;
            else dst.micro[s][i] = (int16_t)std::clamp((int)dst.micro[s][i] + arg, -500, 500);
            break;
        case SEL_GATELEN_DELTA: {
            int cur = dst.gateLen[s][i] == 0 ? 100 : (int)dst.gateLen[s][i];
            dst.gateLen[s][i] = (uint8_t)std::clamp(cur + arg, 15, 200);
            break;
        }
        case SEL_VEL_DELTA: {
            int cur = dst.vel[s][i] == 0 ? 100 : (int)dst.vel[s][i];
            dst.vel[s][i] = (uint8_t)std::clamp(cur + arg, 10, 127);
            break;
        }
        case SEL_GATE_SET:
            if (arg == 2) dst.setGate(s, i, !dst.gateAt(s, i));
            else dst.setGate(s, i, arg != 0);
            break;
        default: break;
        }
    }
}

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
