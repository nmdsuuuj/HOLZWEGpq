/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) / HOLZWEGpq */
/* Independent memory banks (compact POD structs, ~54 KB total for microcontroller Flash/SRAM):
 *   - PatternBank  : 4 banks x 16 patterns = 64 sequence patterns (Seq32 + SeqMem + sequence/groove/transform params)
 *   - SnapshotBank : 8 banks x 16 snapshots = 128 sound snapshots (voice params + 32 patch cables ONLY)
 * Switching a pattern never disturbs voice sound or cables; switching a snapshot never disturbs the running sequence. */
#pragma once
#include "Params.h"
#include <algorithm>
#include <cstdint>

namespace hw
{
constexpr int NPAT_BANKS = 4;
constexpr int NPAT_SLOTS = 16;
constexpr int NPAT_TOTAL = NPAT_BANKS * NPAT_SLOTS; /* 64 */

constexpr int NSNAP_BANKS = 8;
constexpr int NSNAP_SLOTS = 16;
constexpr int NSNAP_TOTAL = NSNAP_BANKS * NSNAP_SLOTS; /* 128 */

/* Parameter partition helpers: strictly separate Voice (Snapshot) vs Sequence (Pattern) parameters */
inline bool isSeqParam(int p)
{
    switch (p) {
    case P_TEMPO:
    case P_CORRUPT1: case P_CORRUPT2:
    case P_RANGE1: case P_RANGE2:
    case P_LEN1: case P_LEN2:
    case P_CHAIN: case P_QUANT:
    case P_UNIPOLAR:
    case P_AB_MODE: case P_STEP_LEN: case P_AB_SPLIT: case P_AB_RATIO:
    case P_FREEZE: case P_QUANT_AMT:
    case P_GROOVE: case P_GROOVE_DEPTH: case P_GROOVE_OVERLAP:
    case P_TIME_WARP: case P_TIME_CURVE: case P_PITCH_WARP: case P_PITCH_ATTRACT:
    case P_SPLIT_MODE: case P_SWAP_MODE:
    case P_STORY_MODE: case P_STORY_AMT: case P_BASS_MELODY:
    case P_SCATTER: case P_TORSION: case P_SLICE: case P_COMBO:
        return true;
    default:
        return false;
    }
}

inline bool isVoiceParam(int p)
{
    if (p < 0 || p >= NPARAM) return false;
    if (p == P_RUN || p == P_REC || p == P_CLOCK || p == P_KBD || p == P_RESET_RECALL) return false;
    return !isSeqParam(p);
}

struct PatternSlot {
    uint8_t used = 0;
    Seq32 seq32;
    SeqMem seq8;
    int16_t seqP[32] = {};   /* compact store of all isSeqParam() values */
};

struct SnapshotSlot {
    uint8_t used = 0;
    int16_t voiceP[36] = {}; /* compact store of all isVoiceParam() values */
    Cable cab[NCABLE];
};

struct BankMemory {
    PatternSlot patterns[NPAT_TOTAL];
    SnapshotSlot snapshots[NSNAP_TOTAL];

    static int patIndex(int bank, int slot)
    {
        return std::clamp(bank, 0, NPAT_BANKS - 1) * NPAT_SLOTS + std::clamp(slot, 0, NPAT_SLOTS - 1);
    }
    static int snapIndex(int bank, int slot)
    {
        return std::clamp(bank, 0, NSNAP_BANKS - 1) * NSNAP_SLOTS + std::clamp(slot, 0, NSNAP_SLOTS - 1);
    }

    void savePattern(int bank, int slot, const Program &prog)
    {
        PatternSlot &ps = patterns[patIndex(bank, slot)];
        ps.used = 1;
        ps.seq32 = prog.seq32;
        ps.seq8 = prog.seq;
        int k = 0;
        for (int p = 0; p < NPARAM && k < 32; p++)
            if (isSeqParam(p)) ps.seqP[k++] = prog.p[p];
    }

    bool loadPattern(int bank, int slot, Program &prog) const
    {
        const PatternSlot &ps = patterns[patIndex(bank, slot)];
        if (!ps.used) return false;
        prog.seq32 = ps.seq32;
        prog.seq = ps.seq8;
        int k = 0;
        for (int p = 0; p < NPARAM && k < 32; p++)
            if (isSeqParam(p)) prog.p[p] = ps.seqP[k++];
        return true;
    }

    void saveSnapshot(int bank, int slot, const Program &prog)
    {
        SnapshotSlot &ss = snapshots[snapIndex(bank, slot)];
        ss.used = 1;
        int k = 0;
        for (int p = 0; p < NPARAM && k < 36; p++)
            if (isVoiceParam(p)) ss.voiceP[k++] = prog.p[p];
        for (int i = 0; i < NCABLE; i++) ss.cab[i] = prog.cab[i];
    }

    bool loadSnapshot(int bank, int slot, Program &prog) const
    {
        const SnapshotSlot &ss = snapshots[snapIndex(bank, slot)];
        if (!ss.used) return false;
        int k = 0;
        for (int p = 0; p < NPARAM && k < 36; p++)
            if (isVoiceParam(p)) prog.p[p] = ss.voiceP[k++];
        for (int i = 0; i < NCABLE; i++) prog.cab[i] = ss.cab[i];
        return true;
    }

    bool patternUsed(int bank, int slot) const { return patterns[patIndex(bank, slot)].used != 0; }
    bool snapshotUsed(int bank, int slot) const { return snapshots[snapIndex(bank, slot)].used != 0; }
};
} // namespace hw
