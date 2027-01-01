/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) / HOLZWEGpq */
/* Musical section-by-section randomizer for Voice, Patch Bay (strictly separated), and Sequencer.
 * Uses pure xorshift32 PRNG (microcontroller-safe, deterministic given seed). */
#pragma once
#include "Dsp.h"
#include "Params.h"
#include <algorithm>
#include <cstdint>

namespace hw
{
enum RndSection : uint8_t {
    RND_OSC = 0,         /* VCO, MOD VCO, FM */
    RND_MIX_FOLD,        /* Mixer levels, Noise tone, VCW Fold & Bias */
    RND_VCF_EG,          /* VCF Cutoff/Res/Mode, Blend, Order, EG1/EG2, TrigMix */
    RND_SPACE,           /* Space Reverb amount/room/tone */
    RND_PATCH,           /* Patch Bay cables ONLY (separated from voice sections) */
    RND_VOICE_ALL,       /* All voice sections (OSC + MIX/FOLD + VCF/EG + SPACE), leaving PATCH intact */
    RND_SEQ_GATE,        /* 32-step & 8-step gate triggers */
    RND_SEQ_PITCH,       /* 32-step & 8-step pitch CVs, ratchets, skips */
    RND_SEQ_XFORM,       /* Groove, Depth, Elastic Warp, Split/Swap, Story/Bass-Melody, Scatter/Torsion/Slice */
    RND_SEQ_ALL,         /* All sequencer sections */
    RND_ALL,             /* Full synth + patch + sequence */
    NRND_SECTION
};

inline int rndRange(uint32_t &rng, int lo, int hi)
{
    if (hi <= lo) return lo;
    const uint32_t span = (uint32_t)(hi - lo + 1);
    return lo + (int)(rndU(rng) % span);
}

inline void randomizeProgram(Program &prog, RndSection sec, uint32_t &rng)
{
    auto setR = [&](int p, int lo, int hi) {
        prog.p[p] = (int16_t)std::clamp(rndRange(rng, lo, hi), PARAMS[p].lo, PARAMS[p].hi);
    };

    switch (sec) {
    case RND_OSC:
        setR(P_VCO_FREQ, 180, 620);
        setR(P_VCO_EG1, -220, 220);
        setR(P_VCO_SEQ1, 700, 1000);
        setR(P_MOD_FREQ, 140, 760);
        setR(P_MOD_EG1, -240, 240);
        setR(P_MOD_SEQ2, 0, 800);
        setR(P_FM, 0, 520);
        break;

    case RND_MIX_FOLD:
        setR(P_VCO_LVL, 350, 820);
        setR(P_RING_LVL, 0, 480);
        setR(P_MOD_LVL, 0, 520);
        setR(P_NOISE_LVL, 0, 380);
        setR(P_NOISE_TONE, 150, 880);
        setR(P_FOLD, 0, 720);
        setR(P_VCW_EG1, -300, 350);
        setR(P_VCW_SEQ1, 0, 500);
        setR(P_BIAS, -280, 280);
        break;

    case RND_VCF_EG:
        setR(P_CUTOFF, 240, 820);
        setR(P_VCF_EG1, -260, 420);
        setR(P_VCF_SEQ2, 0, 520);
        setR(P_RES, 60, 680);
        setR(P_FMODE, 0, 450);
        setR(P_BLEND, 150, 920);
        setR(P_ORDER, 0, NORDER - 1);
        setR(P_TRIGMIX, 0, 650);
        setR(P_EG1_DEC, 140, 720);
        setR(P_EG2_DEC, 200, 780);
        setR(P_UMIX1, 150, 850);
        break;

    case RND_SPACE:
        setR(P_SPACE, 60, 680);
        setR(P_SPACE_ROOM, 0, 2);
        setR(P_SPACE_TONE, 0, 2);
        break;

    case RND_PATCH: {
        /* Strictly separated Patch Bay randomizer: 2..6 musical, non-colliding cables */
        for (int i = 0; i < NCABLE; i++) prog.cab[i] = Cable{-1, -1};
        static constexpr int8_t GOOD_OUTS[] = {O_MVCO, O_NOISE, O_EG1, O_EG2, O_UMIX, O_SEQ1CV, O_SEQ2CV, O_CLOCK};
        static constexpr int8_t GOOD_INS[] = {
            I_VCO_VOCT, I_MVCO_SYNC, I_MVCO_VOCT, I_BLEND, I_FOLD, I_CUTOFF, I_UMIX2, I_FLIP1, I_FLIP2
        };
        const int nCab = rndRange(rng, 2, 6);
        bool usedIn[NIN] = {};
        int written = 0;
        for (int tries = 0; tries < 32 && written < nCab; tries++) {
            int8_t o = GOOD_OUTS[rndU(rng) % (sizeof(GOOD_OUTS) / sizeof(GOOD_OUTS[0]))];
            int8_t in = GOOD_INS[rndU(rng) % (sizeof(GOOD_INS) / sizeof(GOOD_INS[0]))];
            if (usedIn[in]) continue;
            usedIn[in] = true;
            prog.cab[written++] = Cable{o, in};
        }
        break;
    }

    case RND_VOICE_ALL:
        randomizeProgram(prog, RND_OSC, rng);
        randomizeProgram(prog, RND_MIX_FOLD, rng);
        randomizeProgram(prog, RND_VCF_EG, rng);
        randomizeProgram(prog, RND_SPACE, rng);
        break;

    case RND_SEQ_GATE: {
        for (int s = 0; s < 2; s++) {
            prog.seq.bits[s] = 0;
            prog.seq32.gate[s] = 0;
            const int density = s == 0 ? rndRange(rng, 45, 80) : rndRange(rng, 30, 65);
            for (int i = 0; i < NSTEP32; i++) {
                const bool on = (i == 0 && s == 0) || (rndRange(rng, 0, 99) < density);
                prog.seq32.setGate(s, i, on);
                if (i < 8 && on) prog.seq.bits[s] |= (uint8_t)(1u << i);
            }
        }
        break;
    }

    case RND_SEQ_PITCH: {
        for (int s = 0; s < 2; s++) {
            for (int i = 0; i < NSTEP32; i++) {
                if (prog.seq32.lockAt(s, i)) continue;
                int16_t v = (int16_t)rndRange(rng, -550, 650);
                prog.seq32.cv[s][i] = v;
                prog.seq32.micro[s][i] = (int16_t)rndRange(rng, -120, 120);
                prog.seq32.vel[s][i] = (uint8_t)rndRange(rng, 70, 122);
                prog.seq32.gateLen[s][i] = (uint8_t)rndRange(rng, 55, 130);
                prog.seq32.rat[s][i] = (uint8_t)(rndRange(rng, 0, 99) < 16 ? rndRange(rng, 1, 2) : 0);
                prog.seq32.skip[s][i] = (uint8_t)(rndRange(rng, 0, 99) < 15 ? rndRange(rng, 10, 40) : 0);
                if (i < 8) prog.seq.cv[s][i] = v;
            }
        }
        setR(P_RANGE1, 260, 650);
        setR(P_RANGE2, 200, 600);
        break;
    }

    case RND_SEQ_XFORM:
        setR(P_QUANT, 2, NSCALE - 1);
        setR(P_GROOVE, 1, NGROOVE - 1);
        prog.p[P_GROOVE_DEPTH] = (int16_t)GROOVE_DEPTH_PRESETS[rndRange(rng, 1, NGROOVE_PRESET - 2)];
        setR(P_GROOVE_OVERLAP, 0, 600);
        setR(P_QUANT_AMT, 400, 1000);
        setR(P_TIME_WARP, -50, 50);
        setR(P_TIME_CURVE, -200, 200);
        setR(P_PITCH_WARP, -220, 260);
        setR(P_PITCH_ATTRACT, 0, NATTRACT - 1);
        setR(P_SPLIT_MODE, 0, NSPLIT - 1);
        setR(P_SWAP_MODE, 0, NSWAP - 1);
        setR(P_STORY_MODE, 0, NSTORY - 1);
        setR(P_STORY_AMT, 250, 880);
        setR(P_BASS_MELODY, -350, 350);
        setR(P_SCATTER, -360, 360);
        setR(P_TORSION, 0, 720);
        setR(P_SLICE, 0, 550);
        break;

    case RND_SEQ_ALL:
        randomizeProgram(prog, RND_SEQ_GATE, rng);
        randomizeProgram(prog, RND_SEQ_PITCH, rng);
        randomizeProgram(prog, RND_SEQ_XFORM, rng);
        break;

    case RND_ALL:
        randomizeProgram(prog, RND_VOICE_ALL, rng);
        randomizeProgram(prog, RND_PATCH, rng);
        randomizeProgram(prog, RND_SEQ_ALL, rng);
        break;

    default: break;
    }
}
} // namespace hw
