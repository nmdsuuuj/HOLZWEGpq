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
    /* 4: DUB One Drop Sub — Roots One Drop sub bass (74 BPM, Groove Depth 80%); turn SCALE to Persian/Arab anytime */
    v.push_back(make32("DUB One Drop Sub",
                       {{P_VCO_FREQ, 215}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 340}, {P_QUANT, 19},
                        {P_VCO_LVL, 760}, {P_MOD_LVL, 100}, {P_MOD_FREQ, 215}, {P_FOLD, 90},
                        {P_CUTOFF, 330}, {P_VCF_EG1, 170}, {P_RES, 260}, {P_BLEND, 880},
                        {P_EG1_DEC, 260}, {P_EG2_DEC, 490}, {P_TEMPO, 433}, {P_SPACE, 480}, {P_SPACE_ROOM, 2}, {P_SPACE_TONE, 0},
                        {P_GROOVE, 1}, {P_GROOVE_DEPTH, 80}, {P_AB_RATIO, 2}},
                       /* Classic sparse roots sub bass: heavy beat 1 & 3, offbeat pickup on 'a' of 2 & '&' of 4 */
                       {0x49404941u,
                        {-220, 0, 0, 0, 0, 0, 120, 0,  -220, 0, 0, 220, 0, 0, 120, 0,
                         -220, 0, 0, 0, 0, 0, 280, 0,  -220, 0, 120, 0, 0, 0, -60, 0}},
                       {0x10101010u,
                        {0, 0, 0, 0, 320, 0, 0, 0,  0, 0, 0, 0, 440, 0, 0, 0,
                         0, 0, 0, 0, 280, 0, 0, 0,  0, 0, 0, 0, 560, 0, 0, 0}}));

    /* 5: DUB Hat & Skank — solo hi-hat / rim articulation showcasing 3D Reggae One Drop groove (74 BPM, Depth 90%) */
    v.push_back(make32("DUB Hat & Skank",
                       {{P_VCO_FREQ, 640}, {P_VCO_LVL, 60}, {P_NOISE_LVL, 800}, {P_NOISE_TONE, 900},
                        {P_RING_LVL, 280}, {P_MOD_FREQ, 880}, {P_CUTOFF, 830}, {P_RES, 400}, {P_FMODE, 700},
                        {P_BLEND, 920}, {P_EG1_DEC, 110}, {P_EG2_DEC, 155}, {P_TEMPO, 433}, {P_SPACE, 280}, {P_SPACE_ROOM, 1},
                        {P_GROOVE, 1}, {P_GROOVE_DEPTH, 90}, {P_QUANT, 19}},
                       {0xFFFFFFFFu,
                        {0, 0, 180, 0, 0, 0, 240, 0,  80, 0, 180, 0, 0, 0, 260, 0,
                         0, 0, 180, 0, 0, 0, 240, 0,  100, 0, 200, 0, 0, 0, 280, 0}},
                       {0x44444444u,
                        {0, 0, 360, 0, 0, 0, 440, 0,  0, 0, 360, 0, 0, 0, 480, 0,
                         0, 0, 360, 0, 0, 0, 440, 0,  0, 0, 400, 0, 0, 0, 520, 0}}));

    /* 6: DUB Steppers Echo — hypnotic UK Dub Steppers 4-on-floor pulse (122 BPM, Depth 80%) */
    v.push_back(make32("DUB Steppers Echo",
                       {{P_VCO_FREQ, 225}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 320}, {P_QUANT, 19},
                        {P_VCO_LVL, 680}, {P_NOISE_LVL, 120}, {P_NOISE_TONE, 680},
                        {P_FOLD, 200}, {P_CUTOFF, 410}, {P_VCF_EG1, 280}, {P_RES, 540}, {P_FMODE, 180},
                        {P_BLEND, 800}, {P_EG1_DEC, 230}, {P_EG2_DEC, 370}, {P_TEMPO, 568}, {P_SPACE, 580}, {P_SPACE_ROOM, 2},
                        {P_GROOVE, 3}, {P_GROOVE_DEPTH, 80}, {P_BASS_MELODY, -120}},
                       {0x55555555u,
                        {-220, 0, 0, 0, -220, 0, 120, 0,  -220, 0, 0, 0, -220, 0, 240, 0,
                         -220, 0, 0, 0, -220, 0, 120, 0,  -100, 0, 240, 0, 0, 0, 340, 0}},
                       {0x88888888u,
                        {0, 0, 0, 360, 0, 0, 0, -180,  0, 0, 0, 440, 0, 0, 0, 180,
                         0, 0, 0, 400, 0, 0, 0, -140,  0, 0, 0, 520, 0, 0, 0, 260}},
                       {Cable{O_SEQ2CV, I_CUTOFF}}));

    /* 7: FUNK Octave Ghost — snappy wavefolder funk bass with tight 16th-locked pocket (102 BPM, MPC 56% @ 80%) */
    v.push_back(make32("FUNK Octave Ghost",
                       {{P_VCO_FREQ, 255}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 420}, {P_QUANT, 13},
                        {P_VCO_LVL, 640}, {P_MOD_LVL, 200}, {P_MOD_FREQ, 255}, {P_ORDER, OR_VCW_VCF},
                        {P_FOLD, 320}, {P_VCW_EG1, 220}, {P_BIAS, 80},
                        {P_CUTOFF, 470}, {P_VCF_EG1, 320}, {P_RES, 390}, {P_BLEND, 880},
                        {P_EG1_DEC, 200}, {P_EG2_DEC, 290}, {P_TEMPO, 520}, {P_SPACE, 130},
                        {P_GROOVE, 14}, {P_GROOVE_DEPTH, 80}, {P_STORY_MODE, 7}, {P_STORY_AMT, 520}, {P_BASS_MELODY, -140}},
                       /* Classic P-Funk / Bootsy 16th pattern: root on 1, syncopated '&' of 2, octave pops on 4 */
                       {0xA549A549u,
                        {-280, 0, 0, 180, 0, 0, 240, 0,  -280, 0, 140, 0, 0, 260, 0, 340,
                         -280, 0, 0, 180, 0, 0, 280, 0,  -180, 0, 240, 0, 140, 340, 0, 400}},
                       {0x22224444u,
                        {0, 180, 0, 0, 0, 280, 0, 0,  0, 220, 0, 0, 0, 380, 0, 0,
                         0, 0, 320, 0, 0, 0, 420, 0,  0, 0, 240, 0, 0, 0, 500, 0}}));

    /* 8: FUNK Persian Slap — Funk bass meeting bright Arabic Hijaz/Bhairav scale (104 BPM, Samba Swing @ 75%) */
    v.push_back(make32("FUNK Persian Slap",
                       {{P_VCO_FREQ, 275}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 440}, {P_QUANT, 4},
                        {P_VCO_LVL, 620}, {P_RING_LVL, 120}, {P_FOLD, 360}, {P_VCW_EG1, 240},
                        {P_CUTOFF, 530}, {P_VCF_EG1, 280}, {P_RES, 340}, {P_BLEND, 620},
                        {P_EG1_DEC, 210}, {P_EG2_DEC, 320}, {P_TEMPO, 525}, {P_SPACE, 180},
                        {P_GROOVE, 7}, {P_GROOVE_DEPTH, 75}, {P_STORY_MODE, 7}, {P_STORY_AMT, 440}, {P_BASS_MELODY, -80}},
                       {0x95599559u,
                        {-220, 0, 0, 220, 100, 0, 300, 0,  -220, 0, 160, 0, 360, 0, 0, 100,
                         -220, 0, 0, 260, 120, 0, 380, 0,  -160, 0, 220, 0, 420, 0, 140, 0}},
                       {0x12481248u,
                        {100, 0, 0, 280, 0, 0, 400, 0,  100, 0, 0, 340, 0, 0, 460, 0,
                         120, 0, 0, 300, 0, 0, 440, 0,  160, 0, 0, 380, 0, 0, 520, 0}}));

    /* 9: JAZZ Walking Line — warm upright-style walking bass with swung chromatic approaches (116 BPM, Depth 85%) */
    v.push_back(make32("JAZZ Walking Line",
                       {{P_VCO_FREQ, 265}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 400}, {P_QUANT, 13},
                        {P_VCO_LVL, 700}, {P_MOD_LVL, 120}, {P_MOD_FREQ, 265}, {P_FOLD, 70},
                        {P_CUTOFF, 420}, {P_VCF_EG1, 150}, {P_RES, 170}, {P_BLEND, 920},
                        {P_EG1_DEC, 300}, {P_EG2_DEC, 450}, {P_TEMPO, 555}, {P_SPACE, 240}, {P_SPACE_ROOM, 0},
                        {P_GROOVE, 14}, {P_GROOVE_DEPTH, 85}, {P_STORY_MODE, 8}, {P_STORY_AMT, 520}, {P_BASS_MELODY, -120}},
                       {0x11111111u,
                        {-260, 0, 0, 0, -120, 0, 0, 0,   0, 0, 0, 0, 160, 0, 0, 0,
                         200, 0, 0, 0,  80, 0, 0, 0,  -80, 0, 0, 0, -180, 0, 0, 0}},
                       {0x04040404u,
                        {0, 0, 180, 0, 0, 0, 0, 0,  0, 0, 300, 0, 0, 0, 0, 0,
                         0, 0, 240, 0, 0, 0, 0, 0,  0, 0, 380, 0, 0, 0, 0, 0}}));

    /* 10: JAZZ Hybrid Lead — walking bass & singing upper voice split cleanly (96 BPM, Dilla @ 70%) */
    v.push_back(make32("JAZZ Hybrid Lead",
                       {{P_VCO_FREQ, 360}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 460}, {P_QUANT, 12},
                        {P_VCO_LVL, 620}, {P_MOD_LVL, 180}, {P_MOD_FREQ, 540}, {P_FOLD, 160},
                        {P_CUTOFF, 560}, {P_VCF_EG1, 210}, {P_RES, 240}, {P_BLEND, 680},
                        {P_EG1_DEC, 330}, {P_EG2_DEC, 500}, {P_TEMPO, 504}, {P_SPACE, 360}, {P_SPACE_ROOM, 1},
                        {P_GROOVE, 15}, {P_GROOVE_DEPTH, 70}, {P_SPLIT_MODE, 1}, {P_STORY_MODE, 8}, {P_STORY_AMT, 380}},
                       {0x55295529u,
                        {-220, 0, 0, 260, 0, 120, 0, 0,  -140, 0, 280, 0, 140, 0, 420, 0,
                         -220, 0, 0, 300, 0, 160, 0, 0,  -80, 0, 340, 0, 200, 0, 480, 0}},
                       {0x00000000u, {0}}));

    /* 11: SOUL Velvet Pocket — Dilla Neo-Soul pocket with warm 9th/11th bar-4 tail fill (86 BPM, Depth 80%) */
    v.push_back(make32("SOUL Velvet Pocket",
                       {{P_VCO_FREQ, 315}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 400}, {P_QUANT, 19},
                        {P_VCO_LVL, 660}, {P_MOD_LVL, 150}, {P_MOD_FREQ, 420}, {P_FM, 100},
                        {P_FOLD, 130}, {P_CUTOFF, 480}, {P_VCF_EG1, 220}, {P_RES, 280}, {P_BLEND, 800},
                        {P_EG1_DEC, 370}, {P_EG2_DEC, 540}, {P_TEMPO, 474}, {P_SPACE, 420}, {P_SPACE_ROOM, 1}, {P_SPACE_TONE, 0},
                        {P_GROOVE, 15}, {P_GROOVE_DEPTH, 80}, {P_STORY_MODE, 9}, {P_STORY_AMT, 580}, {P_BASS_MELODY, -60}},
                       {0xE129E129u,
                        {-180, 0, 0, 100, 0, 220, 0, 0,  -100, 0, 0, 0, 0, 320, 400, 480,
                         -180, 0, 0, 140, 0, 260, 0, 0,  -60, 0, 0, 0, 0, 380, 460, 540}},
                       {0x08080808u,
                        {0, 0, 0, 220, 0, 0, 0, 0,  0, 0, 0, 340, 0, 0, 0, 0,
                         0, 0, 0, 280, 0, 0, 0, 0,  0, 0, 0, 420, 0, 0, 0, 0}}));

    /* 12: PERSIAN Mirage — radiant Persian scale with Arabic Maqsum pocket & crisp 32nd ornaments (98 BPM, Depth 75%) */
    v.push_back(make32("PERSIAN Mirage",
                       {{P_VCO_FREQ, 440}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 440}, {P_QUANT, 5},
                        {P_VCO_LVL, 600}, {P_RING_LVL, 140}, {P_MOD_FREQ, 580}, {P_FOLD, 250}, {P_VCW_EG1, 200},
                        {P_CUTOFF, 610}, {P_VCF_EG1, 240}, {P_RES, 320}, {P_BLEND, 560},
                        {P_EG1_DEC, 310}, {P_EG2_DEC, 460}, {P_TEMPO, 509}, {P_SPACE, 440}, {P_SPACE_ROOM, 2}, {P_SPACE_TONE, 2},
                        {P_GROOVE, 9}, {P_GROOVE_DEPTH, 75}, {P_STORY_MODE, 1}, {P_STORY_AMT, 460}, {P_BASS_MELODY, 80}},
                       {0xA555A555u,
                        {0, 0, 140, 0, 300, 0, 400, 0,  200, 0, 460, 0, 0, 200, 0, 60,
                         0, 0, 180, 0, 360, 0, 480, 0,  300, 0, 560, 0, 0, 260, 0, 120}},
                       {0x11441144u,
                        {0, 0, 240, 0, 0, 0, 400, 0,  0, 0, 300, 0, 0, 0, 500, 0,
                         0, 0, 240, 0, 0, 0, 440, 0,  0, 0, 340, 0, 0, 0, 560, 0}},
                       {Cable{O_SEQ2CV, I_FOLD}}));

    /* 13: RAGA Hamsadhwani — joyful luminous Carnatic 5-note raga with gentle Gamelan wave (104 BPM, Depth 70%) */
    v.push_back(make32("RAGA Hamsadhwani",
                       {{P_VCO_FREQ, 470}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 480}, {P_QUANT, 11},
                        {P_VCO_LVL, 640}, {P_MOD_LVL, 120}, {P_MOD_FREQ, 470}, {P_FOLD, 200},
                        {P_CUTOFF, 680}, {P_VCF_EG1, 190}, {P_RES, 260}, {P_BLEND, 620},
                        {P_EG1_DEC, 350}, {P_EG2_DEC, 520}, {P_TEMPO, 525}, {P_SPACE, 480}, {P_SPACE_ROOM, 2},
                        {P_GROOVE, 12}, {P_GROOVE_DEPTH, 70}, {P_STORY_MODE, 3}, {P_STORY_AMT, 520}},
                       {0xB55AB55Au,
                        {0, 160, 0, 320, 480, 0, 320, 0,  0, 240, 0, 440, 600, 0, 440, 240,
                         160, 320, 0, 480, 680, 0, 480, 0,  160, 320, 0, 560, 720, 0, 440, 0}},
                       {0x00000000u, {0}}));

    /* 14: ARAB Rast Quarter — authentic quarter-tone Maqam Rast (QT) over Egyptian Saidi pocket (94 BPM, Depth 80%) */
    v.push_back(make32("ARAB Rast Quarter",
                       {{P_VCO_FREQ, 410}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 420}, {P_QUANT, 7},
                        {P_VCO_LVL, 620}, {P_FOLD, 240}, {P_VCW_EG1, 180}, {P_BIAS, -50},
                        {P_CUTOFF, 560}, {P_VCF_EG1, 220}, {P_RES, 330}, {P_BLEND, 560},
                        {P_EG1_DEC, 280}, {P_EG2_DEC, 430}, {P_TEMPO, 498}, {P_SPACE, 380},
                        {P_GROOVE, 10}, {P_GROOVE_DEPTH, 80}, {P_STORY_MODE, 2}, {P_STORY_AMT, 580}},
                       {0x95559555u,
                        {0, 0, 160, 0, 290, 0, 410, 0,  0, 0, 410, 0, 560, 0, 680, 0,
                         0, 0, 160, 0, 290, 0, 560, 0,  290, 0, 160, 0, 0, 0, -100, 0}},
                       {0x24242424u,
                        {0, 0, 280, 0, 0, 420, 0, 0,  0, 0, 320, 0, 0, 480, 0, 0,
                         0, 0, 280, 0, 0, 420, 0, 0,  0, 0, 360, 0, 0, 540, 0, 0}}));

    /* 15: FX 5v7 Firework — razor-sharp 5-tuplet vs 7-tuplet interference & rhythmic firework sparks (108 BPM, Depth 70%) */
    v.push_back(make32("FX 5v7 Firework",
                       {{P_VCO_FREQ, 450}, {P_VCO_SEQ1, 1000}, {P_RANGE1, 520}, {P_QUANT, 14},
                        {P_VCO_LVL, 580}, {P_RING_LVL, 200}, {P_MOD_FREQ, 640}, {P_FM, 180},
                        {P_FOLD, 300}, {P_VCW_EG1, 220}, {P_CUTOFF, 590}, {P_VCF_EG1, 260}, {P_RES, 400}, {P_BLEND, 520},
                        {P_EG1_DEC, 240}, {P_EG2_DEC, 380}, {P_TEMPO, 535}, {P_SPACE, 500}, {P_SPACE_ROOM, 2},
                        {P_GROOVE, 11}, {P_GROOVE_DEPTH, 70}, {P_PITCH_WARP, 180}, {P_PITCH_ATTRACT, 2},
                        {P_SPLIT_MODE, 9}, {P_SCATTER, 240}, {P_TORSION, 640}, {P_SLICE, 260}},
                       {0xA55AA55Au,
                        {0, 240, 0, -160, 380, 0, 120, 0,  -260, 0, 480, 0, 180, -100, 0, 580,
                         80, 300, 0, -200, 440, 0, 160, 0,  -180, 0, 540, 0, 240, -60, 0, 640}},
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
