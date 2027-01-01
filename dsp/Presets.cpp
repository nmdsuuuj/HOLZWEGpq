/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) */
#include "Presets.h"
#include "EnvReach.h"
#include <cstdio>
#include <initializer_list>
#include <vector>

namespace hw
{
namespace
{
struct Set {
    int p, v;
};
struct Seq {
    uint8_t bits;
    int16_t cv[8];
};
Program make(const char *name, std::initializer_list<Set> sets, Seq s1, Seq s2, std::initializer_list<Cable> cables = {})
{
    Program p;
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", name);
    for (auto &s : sets) p.p[s.p] = (int16_t)s.v;
    p.seq.bits[0] = s1.bits;
    p.seq.bits[1] = s2.bits;
    for (int i = 0; i < 8; i++) {
        p.seq.cv[0][i] = s1.cv[i];
        p.seq.cv[1][i] = s2.cv[i];
    }
    p.buf = p.seq;
    int c = 0;
    for (auto &k : cables) p.cab[c++] = k;
    return p;
}
struct Seq32Init {
    uint32_t gate;
    int16_t cv[32];
};
Program make32(const char *name, std::initializer_list<Set> sets, Seq32Init s1, Seq32Init s2,
               std::initializer_list<Cable> cables = {})
{
    Program p;
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", name);
    p.p[P_AB_MODE] = 1;
    p.p[P_STEP_LEN] = 16;
    p.p[P_AB_SPLIT] = 16;
    p.p[P_AB_RATIO] = 1; /* 1:1 A-B */
    for (auto &s : sets) p.p[s.p] = (int16_t)s.v;
    p.seq32.gate[0] = s1.gate;
    p.seq32.gate[1] = s2.gate;
    for (int i = 0; i < 32; i++) {
        p.seq32.cv[0][i] = s1.cv[i];
        p.seq32.cv[1][i] = s2.cv[i];
        if (i < 8) {
            if ((s1.gate >> i) & 1u) p.seq.bits[0] |= (uint8_t)(1u << i);
            if ((s2.gate >> i) & 1u) p.seq.bits[1] |= (uint8_t)(1u << i);
            p.seq.cv[0][i] = s1.cv[i];
            p.seq.cv[1][i] = s2.cv[i];
        }
    }
    p.buf = p.seq;
    p.buf32 = p.seq32;
    int c = 0;
    for (auto &k : cables) p.cab[c++] = k;
    return p;
}
/* (bit 0 is step 1) */
std::vector<Program> build()
{
    std::vector<Program> v;
    /* the home base: a sine and a rhythm already in the sequencers - press RUN, turn SEQ1 CV RANGE; a touch of filter
       pluck and a little room, so the first note already breathes */
    v.push_back(make("Init Patch", {{P_VCF_EG1, 140}, {P_RES, 260}, {P_SPACE, 160}},
                     {0b01011011, {-120, 340, 80, 610, -420, 220, -260, 480}},
                     {0b10010101, {300, -500, 150, 700, -90, 420, -300, 60}}));
    /* SIGNATURE 1, the melody: a pentatonic line from SEQ1 that slowly loses its way (CORRUPT 1 just above zero),
       SEQ2 at five steps against it opening the filter and, by a cable, swinging BLEND between the folded and the
       filtered path - the same two bars never come back exactly */
    v.push_back(make("SIG Lost Trail",
                     {{P_VCO_FREQ, 460}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 420}, {P_QUANT, 3}, {P_CORRUPT1, 170},
                      {P_VCO_LVL, 580}, {P_RING_LVL, 230}, {P_MOD_FREQ, 560}, {P_MOD_LVL, 0},
                      {P_FOLD, 200}, {P_VCW_EG1, 180}, {P_BIAS, 60},
                      {P_CUTOFF, 500}, {P_VCF_EG1, 230}, {P_VCF_SEQ2, 300}, {P_RES, 420}, {P_FMODE, 180},
                      {P_RANGE2, 450}, {P_LEN2, 5}, {P_BLEND, 620}, {P_TRIGMIX, 260},
                      {P_EG1_DEC, 330}, {P_EG2_DEC, 540}, {P_TEMPO, 440}, {P_VOLUME, 680}, {P_SPACE, 380}},
                     {0b10110101, {0, 420, -180, 610, 250, -330, 120, 800}},
                     {0b00011011, {-600, 380, 900, -200, 500, 0, 0, 0}},
                     {Cable{O_SEQ2CV, I_BLEND}}));
    /* SIGNATURE 2, the percussion: the sine as a kick (EG1 throws the pitch down), noise for skin, the folder for
       wood; SEQ2 (six steps) adds ghost hits through EG TRIG MIX, a little CORRUPT on SEQ2 keeps the groove alive */
    v.push_back(make("SIG Tree Knock",
                     {{P_VCO_FREQ, 160}, {P_VCO_EG1, 330}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 180}, {P_QUANT, 3},
                      {P_VCO_LVL, 640}, {P_NOISE_LVL, 260}, {P_NOISE_TONE, 720}, {P_MOD_FREQ, 700}, {P_RING_LVL, 120},
                      {P_FOLD, 160}, {P_VCW_EG1, 200}, {P_BIAS, -80},
                      {P_CUTOFF, 640}, {P_VCF_EG1, 150}, {P_RES, 260},
                      {P_BLEND, 380}, {P_TRIGMIX, 480}, {P_EG1_DEC, 170}, {P_EG2_DEC, 300},
                      {P_LEN2, 6}, {P_CORRUPT2, 160}, {P_RANGE2, 300}, {P_VCF_SEQ2, 220},
                      {P_TEMPO, 500}, {P_VOLUME, 700}, {P_SPACE, 140}},
                     {0b10010001, {-400, 0, 0, 0, 120, 0, 0, 300}},
                     {0b00110100, {0, 0, 500, -200, 0, 800, 0, 0}}));
    /* SIGNATURE 3, the bass: FM from a slow MOD VCO into the sine, the wave folder before the filter (ORDER VCW > VCF),
       a minor-seventh arpeggio with seven steps against five; the MOD VCO, patched to FOLD, makes the folds growl */
    v.push_back(make("SIG Folded Root",
                     {{P_VCO_FREQ, 250}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 300}, {P_QUANT, 19}, {P_CORRUPT1, 120},
                      {P_MOD_FREQ, 610}, {P_FM, 430}, {P_MOD_SEQ2, 380}, {P_RANGE2, 380},
                      {P_VCO_LVL, 620}, {P_MOD_LVL, 90},
                      {P_ORDER, OR_VCW_VCF}, {P_FOLD, 380}, {P_VCW_EG1, 180}, {P_VCW_SEQ1, 200}, {P_BIAS, 140},
                      {P_CUTOFF, 430}, {P_VCF_EG1, 280}, {P_RES, 470}, {P_FMODE, 260},
                      {P_BLEND, 860}, {P_EG1_DEC, 420}, {P_EG2_DEC, 580}, {P_LEN1, 7}, {P_LEN2, 5},
                      {P_TRIGMIX, 150}, {P_TEMPO, 400}, {P_VOLUME, 650}, {P_SPACE, 220}},
                     {0b01101011, {-500, 0, 260, 0, 0, 700, -260, 0}},
                     {0b00010111, {200, -300, 600, 0, -100, 0, 0, 0}},
                     {Cable{O_MVCO, I_FOLD}}));

    /* ---- HOLZWEGpq Curated Genre Presets (32-step AB Loop + 3D Groove + Scales + Transforms) ---- */
    /* 4: DUB One Drop Sub — Roots One Drop bassline; turn SCALE knob to Persian/Arabic for instant Persian Dub */
    v.push_back(make32("DUB One Drop Sub",
                       {{P_VCO_FREQ, 210}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 360}, {P_QUANT, 19},
                        {P_VCO_LVL, 760}, {P_MOD_LVL, 120}, {P_MOD_FREQ, 210}, {P_FOLD, 120},
                        {P_CUTOFF, 340}, {P_VCF_EG1, 180}, {P_RES, 290}, {P_BLEND, 860},
                        {P_EG1_DEC, 260}, {P_EG2_DEC, 480}, {P_TEMPO, 415}, {P_SPACE, 520}, {P_SPACE_ROOM, 2}, {P_SPACE_TONE, 0},
                        {P_GROOVE, 1}, {P_GROOVE_DEPTH, 100}, {P_AB_RATIO, 2}},
                       {0x49444941u,
                        {-200, 0, 0, 0, 0, 0, 120, 0,  -200, 0, 0, 240, 0, 0, 120, 0,
                         -200, 0, 0, 0, 0, 0, 320, 0,  -200, 0, 120, 0, 0, 0, -80, 0}},
                       {0x10101010u,
                        {0, 0, 0, 0, 350, 0, 0, 0,  0, 0, 0, 0, 480, 0, 0, 0,
                         0, 0, 0, 0, 300, 0, 0, 0,  0, 0, 0, 0, 620, 0, 0, 0}}));

    /* 5: DUB Hat & Skank — solo hi-hat / rim articulation showcasing 3D Reggae One Drop groove */
    v.push_back(make32("DUB Hat & Skank",
                       {{P_VCO_FREQ, 620}, {P_VCO_LVL, 80}, {P_NOISE_LVL, 780}, {P_NOISE_TONE, 880},
                        {P_RING_LVL, 340}, {P_MOD_FREQ, 860}, {P_CUTOFF, 820}, {P_RES, 440}, {P_FMODE, 680},
                        {P_BLEND, 900}, {P_EG1_DEC, 120}, {P_EG2_DEC, 165}, {P_TEMPO, 425}, {P_SPACE, 320}, {P_SPACE_ROOM, 1},
                        {P_GROOVE, 1}, {P_GROOVE_DEPTH, 125}, {P_QUANT, 19}},
                       {0xFFFFFFFFu,
                        {0, 0, 200, 0, 0, 0, 280, 0,  100, 0, 220, 0, 0, 0, 300, 0,
                         0, 0, 200, 0, 0, 0, 280, 0,  120, 0, 240, 0, 0, 0, 340, 0}},
                       {0x44444444u,
                        {0, 0, 400, 0, 0, 0, 500, 0,  0, 0, 400, 0, 0, 0, 550, 0,
                         0, 0, 400, 0, 0, 0, 500, 0,  0, 0, 450, 0, 0, 0, 620, 0}}));

    /* 6: DUB Steppers Echo — hypnotic UK Dub Steppers pulse with resonant filter dub trails */
    v.push_back(make32("DUB Steppers Echo",
                       {{P_VCO_FREQ, 225}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 340}, {P_QUANT, 19},
                        {P_VCO_LVL, 680}, {P_NOISE_LVL, 140}, {P_NOISE_TONE, 680},
                        {P_FOLD, 220}, {P_CUTOFF, 410}, {P_VCF_EG1, 300}, {P_RES, 560}, {P_FMODE, 200},
                        {P_BLEND, 780}, {P_EG1_DEC, 240}, {P_EG2_DEC, 380}, {P_TEMPO, 520}, {P_SPACE, 640}, {P_SPACE_ROOM, 2},
                        {P_GROOVE, 3}, {P_GROOVE_DEPTH, 110}, {P_BASS_MELODY, -180}},
                       {0x55555555u,
                        {-240, 0, 0, 0, -240, 0, 120, 0,  -240, 0, 0, 0, -240, 0, 260, 0,
                         -240, 0, 0, 0, -240, 0, 120, 0,  -120, 0, 260, 0, 0, 0, 380, 0}},
                       {0x88888888u,
                        {0, 0, 0, 400, 0, 0, 0, -200,  0, 0, 0, 500, 0, 0, 0, 200,
                         0, 0, 0, 450, 0, 0, 0, -150,  0, 0, 0, 620, 0, 0, 0, 300}},
                       {Cable{O_SEQ2CV, I_CUTOFF}}));

    /* 7: FUNK Octave Ghost — snappy wavefolder funk bass with octave jumps, ghost notes & anticipation */
    v.push_back(make32("FUNK Octave Ghost",
                       {{P_VCO_FREQ, 255}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 440}, {P_QUANT, 13},
                        {P_VCO_LVL, 640}, {P_MOD_LVL, 220}, {P_MOD_FREQ, 255}, {P_ORDER, OR_VCW_VCF},
                        {P_FOLD, 360}, {P_VCW_EG1, 240}, {P_BIAS, 90},
                        {P_CUTOFF, 460}, {P_VCF_EG1, 340}, {P_RES, 410}, {P_BLEND, 880},
                        {P_EG1_DEC, 210}, {P_EG2_DEC, 310}, {P_TEMPO, 495}, {P_SPACE, 140},
                        {P_GROOVE, 14}, {P_GROOVE_DEPTH, 100}, {P_STORY_MODE, 7}, {P_STORY_AMT, 760}, {P_BASS_MELODY, -280}},
                       {0xB56DB56Bu,
                        {-300, 0, 200, -100, 0, 220, -300, 0,  -300, 120, 0, 340, -100, 220, 0, 380,
                         -300, 0, 200, -100, 0, 260, -300, 120, -200, 0, 320, 140, 200, 360, 0, 440}},
                       {0x22224444u,
                        {0, 200, 0, 0, 0, 300, 0, 0,  0, 240, 0, 0, 0, 420, 0, 0,
                         0, 0, 350, 0, 0, 0, 480, 0,  0, 0, 260, 0, 0, 0, 560, 0}}));

    /* 8: FUNK Persian Slap — Funk bass theory colliding with Arabic/Bhairav bright scale */
    v.push_back(make32("FUNK Persian Slap",
                       {{P_VCO_FREQ, 275}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 480}, {P_QUANT, 4},
                        {P_VCO_LVL, 620}, {P_RING_LVL, 140}, {P_FOLD, 420}, {P_VCW_EG1, 260},
                        {P_CUTOFF, 520}, {P_VCF_EG1, 300}, {P_RES, 360}, {P_BLEND, 580},
                        {P_EG1_DEC, 220}, {P_EG2_DEC, 340}, {P_TEMPO, 510}, {P_SPACE, 200},
                        {P_GROOVE, 7}, {P_GROOVE_DEPTH, 110}, {P_STORY_MODE, 7}, {P_STORY_AMT, 650}, {P_BASS_MELODY, -140}},
                       {0xD55BD55Bu,
                        {-240, 0, 80, 240, 0, -240, 340, 120,  -240, 180, 0, 400, -100, 260, 80, 0,
                         -240, 0, 100, 280, 0, -240, 420, 160,  -200, 220, 0, 480, 300, 180, 60, 0}},
                       {0x12481248u,
                        {100, 0, 0, 300, 0, 0, 450, 0,  100, 0, 0, 380, 0, 0, 520, 0,
                         120, 0, 0, 320, 0, 0, 480, 0,  160, 0, 0, 420, 0, 0, 600, 0}}));

    /* 9: JAZZ Walking Line — warm upright-flavored synth walking bass with chromatic approaches */
    v.push_back(make32("JAZZ Walking Line",
                       {{P_VCO_FREQ, 260}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 420}, {P_QUANT, 13},
                        {P_VCO_LVL, 700}, {P_MOD_LVL, 140}, {P_MOD_FREQ, 260}, {P_FOLD, 80},
                        {P_CUTOFF, 410}, {P_VCF_EG1, 160}, {P_RES, 180}, {P_BLEND, 920},
                        {P_EG1_DEC, 300}, {P_EG2_DEC, 460}, {P_TEMPO, 530}, {P_SPACE, 260}, {P_SPACE_ROOM, 0},
                        {P_GROOVE, 14}, {P_GROOVE_DEPTH, 115}, {P_STORY_MODE, 8}, {P_STORY_AMT, 720}, {P_BASS_MELODY, -220}},
                       {0x11111111u,
                        {-280, 0, 0, 0, -140, 0, 0, 0,   0, 0, 0, 0, 180, 0, 0, 0,
                         220, 0, 0, 0,  80, 0, 0, 0,  -80, 0, 0, 0, -200, 0, 0, 0}},
                       {0x04040404u,
                        {0, 0, 200, 0, 0, 0, 0, 0,  0, 0, 340, 0, 0, 0, 0, 0,
                         0, 0, 260, 0, 0, 0, 0, 0,  0, 0, 420, 0, 0, 0, 0, 0}}));

    /* 10: JAZZ Hybrid Lead — Bass<>Melody centered hybrid blending walking low notes & singing upper voice */
    v.push_back(make32("JAZZ Hybrid Lead",
                       {{P_VCO_FREQ, 360}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 480}, {P_QUANT, 12},
                        {P_VCO_LVL, 620}, {P_MOD_LVL, 200}, {P_MOD_FREQ, 540}, {P_FOLD, 180},
                        {P_CUTOFF, 560}, {P_VCF_EG1, 220}, {P_RES, 260}, {P_BLEND, 660},
                        {P_EG1_DEC, 340}, {P_EG2_DEC, 520}, {P_TEMPO, 480}, {P_SPACE, 380}, {P_SPACE_ROOM, 1},
                        {P_GROOVE, 15}, {P_GROOVE_DEPTH, 100}, {P_SPLIT_MODE, 1}, {P_STORY_MODE, 8}, {P_STORY_AMT, 520}},
                       {0x55AD55ADu,
                        {-240, 0, 280, 120, 0, 420, 0, 340,  -160, 0, 300, 0, 140, 0, 460, 0,
                         -240, 0, 320, 160, 0, 500, 0, 380,  -100, 0, 360, 0, 220, 0, 540, 0}},
                       {0x00000000u, {0}}));

    /* 11: SOUL Velvet Pocket — Dilla Neo-Soul groove with 9th/11th tail runs */
    v.push_back(make32("SOUL Velvet Pocket",
                       {{P_VCO_FREQ, 310}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 420}, {P_QUANT, 19},
                        {P_VCO_LVL, 660}, {P_MOD_LVL, 160}, {P_MOD_FREQ, 420}, {P_FM, 120},
                        {P_FOLD, 140}, {P_CUTOFF, 470}, {P_VCF_EG1, 240}, {P_RES, 300}, {P_BLEND, 780},
                        {P_EG1_DEC, 380}, {P_EG2_DEC, 560}, {P_TEMPO, 420}, {P_SPACE, 440}, {P_SPACE_ROOM, 1}, {P_SPACE_TONE, 0},
                        {P_GROOVE, 15}, {P_GROOVE_DEPTH, 115}, {P_STORY_MODE, 9}, {P_STORY_AMT, 820}, {P_BASS_MELODY, -90}},
                       {0xE929E929u,
                        {-200, 0, 0, 100, 0, 240, 0, 0,  -120, 0, 0, 260, 0, 340, 420, 500,
                         -200, 0, 0, 140, 0, 280, 0, 0,  -80, 0, 0, 300, 0, 400, 480, 580}},
                       {0x08080808u,
                        {0, 0, 0, 240, 0, 0, 0, 0,  0, 0, 0, 380, 0, 0, 0, 0,
                         0, 0, 0, 300, 0, 0, 0, 0,  0, 0, 0, 460, 0, 0, 0, 0}}));

    /* 12: PERSIAN Mirage — radiant Persian scale with Maqsum Arabic groove & Maqam ornaments */
    v.push_back(make32("PERSIAN Mirage",
                       {{P_VCO_FREQ, 440}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 460}, {P_QUANT, 5},
                        {P_VCO_LVL, 600}, {P_RING_LVL, 160}, {P_MOD_FREQ, 580}, {P_FOLD, 280}, {P_VCW_EG1, 220},
                        {P_CUTOFF, 610}, {P_VCF_EG1, 260}, {P_RES, 340}, {P_BLEND, 520},
                        {P_EG1_DEC, 320}, {P_EG2_DEC, 480}, {P_TEMPO, 470}, {P_SPACE, 460}, {P_SPACE_ROOM, 2}, {P_SPACE_TONE, 2},
                        {P_GROOVE, 9}, {P_GROOVE_DEPTH, 110}, {P_STORY_MODE, 1}, {P_STORY_AMT, 680}, {P_BASS_MELODY, 120}},
                       {0xAD55AD55u,
                        {0, 0, 140, 0, 320, 0, 420, 0,  220, 0, 480, 360, 0, 200, 0, 60,
                         0, 0, 180, 0, 380, 0, 520, 0,  320, 0, 600, 440, 0, 280, 0, 120}},
                       {0x11441144u,
                        {0, 0, 260, 0, 0, 0, 440, 0,  0, 0, 320, 0, 0, 0, 560, 0,
                         0, 0, 260, 0, 0, 0, 480, 0,  0, 0, 360, 0, 0, 0, 620, 0}},
                       {Cable{O_SEQ2CV, I_FOLD}}));

    /* 13: RAGA Hamsadhwani — joyful luminous Carnatic 5-note raga with Gamelan Ombak wave & Narrative Arc */
    v.push_back(make32("RAGA Hamsadhwani",
                       {{P_VCO_FREQ, 470}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 500}, {P_QUANT, 11},
                        {P_VCO_LVL, 640}, {P_MOD_LVL, 140}, {P_MOD_FREQ, 470}, {P_FOLD, 220},
                        {P_CUTOFF, 680}, {P_VCF_EG1, 200}, {P_RES, 280}, {P_BLEND, 600},
                        {P_EG1_DEC, 360}, {P_EG2_DEC, 540}, {P_TEMPO, 460}, {P_SPACE, 500}, {P_SPACE_ROOM, 2},
                        {P_GROOVE, 12}, {P_GROOVE_DEPTH, 120}, {P_STORY_MODE, 3}, {P_STORY_AMT, 740}, {P_SCATTER, 160}},
                       {0xB6DAB6DAu,
                        {0, 160, 0, 340, 500, 0, 340, 160,  0, 240, 0, 460, 640, 0, 460, 240,
                         160, 340, 0, 500, 720, 0, 500, 340,  160, 340, 0, 600, 780, 0, 460, 0}},
                       {0x00000000u, {0}}));

    /* 14: ARAB Rast Quarter — authentic quarter-tone Maqam Rast (QT) over earthy Egyptian Saidi pocket */
    v.push_back(make32("ARAB Rast Quarter",
                       {{P_VCO_FREQ, 410}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 440}, {P_QUANT, 7},
                        {P_VCO_LVL, 620}, {P_FOLD, 260}, {P_VCW_EG1, 190}, {P_BIAS, -60},
                        {P_CUTOFF, 560}, {P_VCF_EG1, 240}, {P_RES, 350}, {P_BLEND, 540},
                        {P_EG1_DEC, 280}, {P_EG2_DEC, 430}, {P_TEMPO, 475}, {P_SPACE, 400},
                        {P_GROOVE, 10}, {P_GROOVE_DEPTH, 115}, {P_STORY_MODE, 2}, {P_STORY_AMT, 720}},
                       {0x95D595D5u,
                        {0, 0, 160, 0, 290, 0, 410, 290,  0, 0, 410, 0, 580, 0, 720, 0,
                         0, 0, 160, 0, 290, 0, 580, 410,  290, 0, 160, 0, 0, 0, -120, 0}},
                       {0x24242424u,
                        {0, 0, 300, 0, 0, 450, 0, 0,  0, 0, 340, 0, 0, 520, 0, 0,
                         0, 0, 300, 0, 0, 450, 0, 0,  0, 0, 380, 0, 0, 600, 0, 0}}));

    /* 15: FX 5v7 Firework — 5-multiple pointillism invaded by 7-grid, pitch bounce & cross-section slice */
    v.push_back(make32("FX 5v7 Firework",
                       {{P_VCO_FREQ, 450}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 560}, {P_QUANT, 14},
                        {P_VCO_LVL, 580}, {P_RING_LVL, 240}, {P_MOD_FREQ, 640}, {P_FM, 220},
                        {P_FOLD, 340}, {P_VCW_EG1, 240}, {P_CUTOFF, 590}, {P_VCF_EG1, 280}, {P_RES, 440}, {P_BLEND, 480},
                        {P_EG1_DEC, 240}, {P_EG2_DEC, 390}, {P_TEMPO, 505}, {P_SPACE, 540}, {P_SPACE_ROOM, 2},
                        {P_GROOVE, 11}, {P_GROOVE_DEPTH, 150}, {P_PITCH_WARP, 220}, {P_PITCH_ATTRACT, 2},
                        {P_SPLIT_MODE, 9}, {P_SCATTER, 320}, {P_TORSION, 760}, {P_SLICE, 360}},
                       {0xA55AA55Au,
                        {0, 260, 0, -180, 420, 0, 120, 0,  -300, 0, 540, 0, 200, -120, 0, 640,
                         80, 340, 0, -240, 480, 0, 180, 0,  -220, 0, 600, 0, 260, -80, 0, 720}},
                       {0x00000000u, {0}},
                       {Cable{O_SEQ2CV, I_BLEND}}));

    for (auto &p : v)   /* (made with the envelope's shorter reach: the same sound on the longer one) */
        for (int i : {(int)P_VCF_EG1}) p.p[i] = (int16_t)swtd_reach_upgrade(&ENV_REACH, (float)p.p[i]);
    return v;
}
const std::vector<Program> &all()
{
    static const std::vector<Program> v = build();
    return v;
}
} // namespace
const int NFACTORY = (int)all().size();
const Program *const FACTORY = all().data();
} // namespace hw
