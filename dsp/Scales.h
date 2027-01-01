/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) / HOLZWEGpq */
/* Cents-based musical scale quantizer centered on bright Persian, Middle Eastern,
 * Arab (including authentic quarter-tone maqamat), and Indian ragas/thaats.
 * Pure C++17 constexpr tables for direct Flash/RODATA placement on microcontrollers. */
#pragma once
#include <cmath>
#include <cstdint>

namespace hw
{
constexpr int NSCALE = 20;

struct ScaleDef {
    const char *name;
    uint8_t count;          /* 0 = unquantized */
    int16_t cents[12];      /* ascending pitch classes in [0, 1200) cents */
};

/* Indices 0..3 preserve compatibility with upstream Init/Major/Pentatonic tests & presets
 * while presenting bright Indian/Middle Eastern/Persian/Arab scales right on the panel knob. */
inline constexpr ScaleDef SCALES[NSCALE] = {
    {"Unquantized",       0, {0}},
    {"Chromatic",        12, {0, 100, 200, 300, 400, 500, 600, 700, 800, 900, 1000, 1100}},
    {"Bilawal (Major)",   7, {0, 200, 400, 500, 700, 900, 1100}},
    {"Bhupali (Pent)",    5, {0, 200, 400, 700, 900}},
    {"Arabic (Bhairav)",  7, {0, 100, 400, 500, 700, 800, 1100}},  /* Double Harmonic Major / Hijaz Kar */
    {"Persian",           7, {0, 100, 400, 500, 600, 800, 1100}},  /* Radiant exotic Persian */
    {"Hijaz",             7, {0, 100, 400, 500, 700, 800, 1000}},  /* Phrygian Dominant */
    {"Maqam Rast (QT)",   7, {0, 200, 350, 500, 700, 900, 1050}},  /* Joyful Arab Rast w/ quarter-tones */
    {"Maqam Suznak (QT)", 7, {0, 200, 350, 500, 700, 800, 1100}},  /* Rast lower + Hijaz upper */
    {"Maqam Ajam",        7, {0, 200, 400, 500, 700, 900, 1050}},  /* Bright Arab Ajam shading */
    {"Maqam Nahawand",    7, {0, 200, 300, 500, 700, 800, 1100}},  /* Expressive Harmonic Minor */
    {"Hamsadhwani",       5, {0, 200, 400, 700, 1100}},            /* Bright joyful Carnatic 1-2-3-5-7 */
    {"Kalyan (Lydian)",   7, {0, 200, 400, 600, 700, 900, 1100}},  /* Luminous Indian Lydian */
    {"Khamaj (Mixolyd)",  7, {0, 200, 400, 500, 700, 900, 1000}},  /* Bright groovy Mixolydian */
    {"Marwa",             6, {0, 100, 400, 600, 900, 1100}},       /* Radiant sunset raga (no 5th) */
    {"Purvi",             7, {0, 100, 400, 600, 700, 800, 1100}},  /* Shimmering dusk raga */
    {"Charukeshi",        7, {0, 200, 400, 500, 700, 800, 1000}},  /* Bright lower + soulful upper */
    {"Durga",             5, {0, 200, 500, 700, 900}},             /* Open luminous 1-2-4-5-6 */
    {"Ahir Bhairav",      7, {0, 100, 400, 500, 700, 900, 1000}},  /* Warm bright dawn raga */
    {"Min Pent (Dub)",    5, {0, 300, 500, 700, 1000}},            /* Funk / Dub / Neo-Soul staple */
};

/* Quantize 1V/oct voltage to the nearest degree of `scaleIdx`, adding optional semitone transpose. */
inline float quantizeVolts(float volts, int scaleIdx, int transposeSemis = 0)
{
    if (scaleIdx <= 0 || scaleIdx >= NSCALE) return volts;
    const ScaleDef &sc = SCALES[scaleIdx];
    if (sc.count == 0) return volts;

    const float targetCents = volts * 1200.0f;
    const int baseOct = (int)std::floor(targetCents / 1200.0f);
    float bestCents = targetCents;
    float bestDist = 1e9f;

    for (int oct = baseOct - 1; oct <= baseOct + 1; oct++) {
        const float octBase = (float)oct * 1200.0f;
        for (int i = 0; i < (int)sc.count; i++) {
            const float cand = octBase + (float)sc.cents[i];
            const float dist = std::fabs(cand - targetCents);
            if (dist < bestDist) {
                bestDist = dist;
                bestCents = cand;
            }
        }
    }
    return (bestCents + (float)transposeSemis * 100.0f) / 1200.0f;
}
} // namespace hw
