/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) */
/* HOLZWEG's engine alone (no JUCE): it plays in tune, the envelopes are as long as they say, no program sounds by itself,
 * the sequencers step, shift, rotate back, chain and corrupt as the manual says, the quantizer keeps its scale, the
 * host's clock drives them, every program and every one-cable patch (and a screaming one) stays finite and under
 * -3 dBFS (the ear's guard), CC 74 never holds the cutoff, and nothing costs anything when nothing plays.
 * Run: build-tests/engine_tests (exit 1 on a failure). */
#include "Banks.h"
#include "Engine.h"
#include "Presets.h"
#include "Randomizer.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
#include <complex>

using namespace hw;
static int fails = 0;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            std::printf("FAIL: " __VA_ARGS__);                                                                         \
            std::printf("\n");                                                                                         \
            fails++;                                                                                                   \
        }                                                                                                              \
    } while (0)

static const float SR = 48000.0f;
struct Run {
    std::vector<float> L;
    float peak = 0.0f;
    bool finite = true;
};
static Run play(Engine &e, int samples)
{
    Run r;
    r.L.resize((size_t)samples);
    std::vector<float> R((size_t)samples);
    for (int at = 0; at < samples; at += 256) {
        int n = std::min(256, samples - at);
        e.render(r.L.data() + at, R.data() + at, n);
    }
    for (float x : r.L) {
        if (!std::isfinite(x)) r.finite = false;
        r.peak = std::max(r.peak, std::fabs(x));
    }
    return r;
}
static float rms(const std::vector<float> &x, size_t a, size_t b)
{
    double s = 0.0;
    for (size_t i = a; i < b && i < x.size(); i++) s += (double)x[i] * x[i];
    return (float)std::sqrt(s / (double)std::max<size_t>(1, b - a));
}
static float pitchHz(const std::vector<float> &x, size_t a, size_t b)
{
    int n = 0;
    size_t first = 0, last = 0;
    for (size_t i = a + 1; i < b; i++)
        if (x[i - 1] <= 0.0f && x[i] > 0.0f) {
            if (!n) first = i;
            last = i;
            n++;
        }
    return n > 1 ? (float)(n - 1) * SR / (float)(last - first) : 0.0f;
}
static int bitsOn(const SeqMem &m) { return __builtin_popcount(m.bits[0]) + __builtin_popcount(m.bits[1]); }

int main()
{
    /* ---- in tune: the sine at its knob (Init: 20 Hz * 250^0.42), long decay */
    {
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[0];
        p.p[P_EG2_DEC] = 1000;
        e.setProgram(p);
        e.setFinish(false);
        e.button(Engine::B_TRIGGER);
        Run r = play(e, (int)SR);
        float want = 20.0f * std::pow(250.0f, 0.42f);
        float hz = pitchHz(r.L, 2000, 20000);
        CHECK(std::fabs(hz / want - 1.0f) < 0.03f, "VCO at %.1f Hz, want %.1f", hz, want);
        /* the longest decay (EG2 at max, > 5 s): one second on, still clearly sounding */
        float a = rms(r.L, 2000, 4000), b = rms(r.L, (size_t)SR - 2000, (size_t)SR);
        CHECK(b > a * 0.2f, "long decay died: %.4f -> %.4f", a, b);
    }
    /* ---- the keyboard: a note a fifth up plays a fifth up (KBD on) */
    {
        Engine e;
        e.prepare(SR);
        Program kp = FACTORY[0];
        kp.p[P_SPACE] = 0;                                  /* (the room's tail would blur the zero crossings) */
        e.setProgram(kp);
        e.setFinish(false);
        e.noteOn(67, 1.0f);
        Run r = play(e, 12000);
        float want = 20.0f * std::pow(250.0f, 0.42f) * std::pow(2.0f, 7.0f / 12.0f);
        float hz = pitchHz(r.L, 1000, 9000);
        CHECK(std::fabs(hz / want - 1.0f) < 0.03f, "note 67 at %.1f Hz, want %.1f", hz, want);
    }
    /* ---- no program sounds by itself; every program, run, stays finite and under -3 dBFS */
    for (int i = 0; i < NFACTORY; i++) {
        Engine e;
        e.prepare(SR);
        e.setProgram(FACTORY[i]);
        Run quiet = play(e, (int)SR / 2);
        CHECK(quiet.peak < 1e-3f, "%s sounds by itself (%.4f)", FACTORY[i].name, quiet.peak);
        e.setParam(P_RUN, 1);
        Run r = play(e, (int)SR * 6);
        CHECK(r.finite && r.peak <= 0.7080f, "%s: finite %d peak %.3f", FACTORY[i].name, r.finite, r.peak);
        CHECK(rms(r.L, 0, r.L.size()) > 0.005f, "%s runs silent", FACTORY[i].name);
    }
    /* ---- the sequencer: steps at TEMPO, triggers only on bits that are on */
    {
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[0];
        p.seq.bits[0] = 0b00000001;
        p.seq.bits[1] = 0;
        p.p[P_TEMPO] = 500;                            /* 15 * 40^0.5 = 94.9 BPM, sixteenths: 6.32 steps a second */
        e.setProgram(p);
        e.setParam(P_RUN, 1);
        int hits = 0, last = 0;
        bool prev = false;
        for (int b = 0; b < (int)(SR * 5.064f) / 256; b++) {
            std::vector<float> L(256), R(256);
            e.render(L.data(), R.data(), 256);
            bool on = e.led(4) > 0.5f;
            if (on && !prev) hits++;
            prev = on;
            last = e.playHead(0);
        }
        /* 5.06 s * 6.32 = 32 steps: 4 times round eight, one bit on */
        CHECK(hits >= 3 && hits <= 5, "one bit in eight fired %d times in 32 steps", hits);
        (void)last;
    }
    /* ---- BIT SHIFT and its reset, LENGTH, CHAIN, CLEAR */
    {
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[0];
        e.setProgram(p);
        SeqMem a = e.seqMem();
        e.button(Engine::B_SHIFT, 0);
        CHECK(e.seqMem().bits[0] == (uint8_t)((a.bits[0] << 1) | (a.bits[0] >> 7)), "BIT SHIFT 1 is not a rotation right");
        CHECK(e.seqMem().cv[0][1] == a.cv[0][0], "BIT SHIFT left the voltage behind");
        e.button(Engine::B_SHIFT, 0);
        e.button(Engine::B_ROTATE_RESET, 0);
        CHECK(e.seqMem().bits[0] == a.bits[0] && e.seqMem().cv[0][3] == a.cv[0][3], "rotate reset did not bring it back");
        e.button(Engine::B_LEN, 1);
        CHECK(e.lenRequest(1) == 7, "LENGTH 2 did not ask for 7");
        e.setParam(P_CHAIN, 1);
        e.setParam(P_RUN, 1);
        bool seen[16] = {};
        for (int b = 0; b < 2000; b++) {
            std::vector<float> L(256), R(256);
            e.render(L.data(), R.data(), 256);
            int h = e.playHead(0);
            if (h >= 0 && h < 16) seen[h] = true;
        }
        int n = 0;
        for (bool s : seen) n += s;
        CHECK(n == 16, "CHAIN SEQ: the play head saw %d of 16 bits", n);
        e.button(Engine::B_CLEAR);
        CHECK(bitsOn(e.seqMem()) == 0, "CLEAR left bits");
    }
    /* ---- CORRUPT: at zero the loop stays, at full it changes */
    {
        for (int full = 0; full < 2; full++) {
            Engine e;
            e.prepare(SR);
            Program p = FACTORY[0];
            p.p[P_CORRUPT1] = full ? 1000 : 0;
            p.p[P_TEMPO] = 900;
            e.setProgram(p);
            SeqMem a = e.seqMem();
            e.setParam(P_RUN, 1);
            play(e, (int)SR * 3);
            bool same = a.bits[0] == e.seqMem().bits[0];
            for (int i = 0; i < 8; i++) same = same && a.cv[0][i] == e.seqMem().cv[0][i];
            CHECK(full ? !same : same, "CORRUPT %s: the sequence %s", full ? "full" : "off", same ? "stayed" : "changed");
        }
    }
    /* ---- the quantizer: major scale, every SEQ1 CV lands on a scale note */
    {
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[0];
        p.p[P_RANGE1] = 1000;
        p.p[P_QUANT] = 2;
        p.seq.bits[0] = 0xFF;
        p.p[P_TEMPO] = 900;
        p.p[P_CORRUPT1] = 400;
        e.setProgram(p);
        e.setParam(P_RUN, 1);
        static const bool MAJ[12] = {1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1};
        int bad = 0, seen = 0;
        for (int b = 0; b < 600; b++) {
            std::vector<float> L(256), R(256);
            e.render(L.data(), R.data(), 256);
            float semis = e.seqCv(0) * 12.0f;
            int n = (int)std::lround(semis);
            if (std::fabs(semis - (float)n) > 0.01f || !MAJ[((n % 12) + 12) % 12]) bad++;
            if (n != 0) seen++;
        }
        CHECK(bad == 0 && seen > 50, "major scale: %d notes off the scale (%d seen)", bad, seen);
    }
    /* ---- the host's clock: sixteenths while the host plays, nothing when it stops */
    {
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[0];
        p.seq.bits[0] = 0xFF;
        p.p[P_CLOCK] = CK_HOST_16;
        e.setProgram(p);
        double ppq = 0.0;
        int hits = 1, prevHead = 0;
        for (int b = 0; b < (int)(SR * 2.0f) / 256; b++) {
            e.host(true, ppq, 120.0);
            std::vector<float> L(256), R(256);
            e.render(L.data(), R.data(), 256);
            ppq += 256.0 / SR * 2.0;
            if (e.playHead(0) != prevHead) hits++;
            prevHead = e.playHead(0);
        }
        CHECK(hits >= 15 && hits <= 17, "host 1/16 at 120 BPM: %d steps in 2 s, want 16", hits);
        e.host(false, ppq, 120.0);
        Run r = play(e, (int)SR * 3);
        int h0 = e.playHead(0);
        play(e, (int)SR);
        CHECK(e.playHead(0) == h0, "host stopped, still stepping");
    }
    /* ---- the ear's guard: every one-cable patch, and a screaming one, finite and under -3 dBFS */
    {
        int bad = 0;
        for (int o = 0; o < NOUT; o++)
            for (int i = 0; i < NIN; i++) {
                Engine e;
                e.prepare(SR);
                Program p = FACTORY[1];
                p.cab[0] = Cable{(int8_t)o, (int8_t)i};
                p.p[P_RUN] = 1;
                p.p[P_TEMPO] = 800;
                e.setProgram(p);
                Run r = play(e, (int)SR / 3);
                if (!r.finite || r.peak > 0.7080f) {
                    bad++;
                    if (bad < 4) std::printf("  patch %s -> %s: finite %d peak %.3f\n", OUT_NAME[o], IN_NAME[i], r.finite, r.peak);
                }
            }
        CHECK(bad == 0, "%d one-cable patches broke the guard", bad);
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[0];
        for (int q : {P_VCO_LVL, P_RING_LVL, P_MOD_LVL, P_NOISE_LVL, P_FOLD, P_RES, P_FM, P_VOLUME, P_UMIX1, P_RANGE1, P_RANGE2,
                      P_CORRUPT1, P_CORRUPT2, P_TEMPO, P_MOD_FREQ, P_VCO_FREQ, P_CUTOFF})
            p.p[q] = 1000;
        p.p[P_VCW_EG1] = p.p[P_VCF_EG1] = p.p[P_BIAS] = 500;
        p.p[P_EG1_DEC] = p.p[P_EG2_DEC] = 1000;
        p.p[P_RUN] = 1;
        p.p[P_SPACE] = 1000;
        p.cab[0] = Cable{O_VCA, I_VCO_VOCT};
        p.cab[1] = Cable{O_MIXER, I_CUTOFF};
        p.cab[2] = Cable{O_VCA, I_VCW_IN};
        p.cab[3] = Cable{O_NOISE, I_FOLD};
        e.setProgram(p);
        Run r = play(e, (int)SR * 3);
        CHECK(r.finite && r.peak <= 0.7080f, "screaming patch: finite %d peak %.3f", r.finite, r.peak);
    }
    /* ---- CC 74 moves the cutoff around its knob, never holds it */
    {
        auto bright = [](int cut, bool cc) {
            Engine e;
            e.prepare(SR);
            Program p = FACTORY[0];
            p.p[P_EG2_DEC] = 1000;
            p.p[P_VCO_LVL] = 1000;
            p.p[P_NOISE_LVL] = 700;
            p.p[P_CUTOFF] = 300;
            e.setProgram(p);
            e.setFinish(false);
            if (cc) e.cutoffCC(0.5f);
            e.setParam(P_CUTOFF, cut);
            e.button(Engine::B_TRIGGER);
            Run r = play(e, 9600);
            float d = 0.0f;
            for (size_t i = 1; i < r.L.size(); i++) d += std::fabs(r.L[i] - r.L[i - 1]);
            return d;
        };
        CHECK(bright(900, true) > bright(300, true) * 1.5f, "after CC 74 the cutoff knob does nothing");
    }
    /* ---- nothing playing costs nothing */
    {
        Engine e;
        e.prepare(SR);
        e.setProgram(FACTORY[0]);
        play(e, (int)SR * 2);
        auto t0 = std::chrono::steady_clock::now();
        play(e, (int)SR * 10);
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        CHECK(ms < 20.0, "idle: 10 s took %.1f ms", ms);
    }
    /* ---- every patch input does what it should (with the knob that lets it through turned up) */
    {
        struct Case { int in, src; int ms; void (*setup)(Program &); };
        auto plain = [](Program &) {};
        const Case cases[] = {
            {I_VCO_VOCT, O_MVCO, 600, plain},
            {I_MVCO_SYNC, O_CLOCK, 600, [](Program &p) { p.p[P_MOD_LVL] = 600; p.p[P_MOD_FREQ] = 500; }},
            {I_MVCO_VOCT, O_EG1, 600, [](Program &p) { p.p[P_MOD_LVL] = 600; p.p[P_MOD_FREQ] = 500; }},
            {I_BLEND, O_MVCO, 600, [](Program &p) { p.p[P_FOLD] = 400; p.p[P_BLEND] = 500; }},
            {I_VCW_IN, O_MVCO, 600, [](Program &p) { p.p[P_BLEND] = 0; }},
            {I_FOLD, O_MVCO, 600, [](Program &p) { p.p[P_VCW_EG1] = 400; p.p[P_BLEND] = 0; }},
            {I_VCW_VCA, O_MVCO, 600, [](Program &p) { p.p[P_BLEND] = 0; }},
            {I_VCF_IN, O_MVCO, 600, plain},
            {I_CUTOFF, O_MVCO, 600, [](Program &p) { p.p[P_VCF_EG1] = 400; }},
            {I_VCF_VCA, O_MVCO, 600, plain},
            {I_EG2_TRIG, O_CLOCK, 600, plain},
            {I_TRIGGER, O_CLOCK, 600, plain},
            {I_FLIP1, O_CLOCK, 2000, [](Program &p) { p.p[P_RUN] = 1; p.p[P_TEMPO] = 800; p.p[P_RANGE1] = 600; }},
            {I_CLOCK1, O_MVCO, 2000, [](Program &p) { p.p[P_RUN] = 1; p.p[P_RANGE1] = 600; p.p[P_MOD_FREQ] = 600; }},
            {I_RESET, O_CLOCK, 2000, [](Program &p) { p.p[P_RUN] = 1; p.p[P_TEMPO] = 900; p.p[P_RANGE1] = 600; }},
        };
        for (auto &c : cases) {
            Program p = FACTORY[0];
            p.p[P_EG2_DEC] = 1000;
            p.p[P_EG1_DEC] = 800;
            p.p[P_MOD_FREQ] = 420;
            c.setup(p);
            Program q = p;
            q.cab[0] = Cable{(int8_t)c.src, (int8_t)c.in};
            Engine a, b;
            a.prepare(SR);
            b.prepare(SR);
            a.setProgram(p);
            b.setProgram(q);
            a.button(Engine::B_TRIGGER);
            b.button(Engine::B_TRIGGER);
            Run x = play(a, 48 * c.ms), y = play(b, 48 * c.ms);
            double d = 0.0;
            for (size_t i = 0; i < x.L.size(); i++) d += std::fabs(x.L[i] - y.L[i]);
            CHECK(d / (double)x.L.size() > 1e-3, "patching %s into %s changes nothing", OUT_NAME[c.src], IN_NAME[c.in]);
        }
        /* U MIX: its inputs reach its output */
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[0];
        p.cab[0] = Cable{O_MVCO, I_UMIX2};
        e.setProgram(p);
        play(e, 4800);
        CHECK(e.jackLevel(O_UMIX) > 1.0f, "U MIX 2 does not reach U MIX 1+2 (%.2f V)", e.jackLevel(O_UMIX));
    }
    /* ---- a cable into TRIGGER plays even when nothing else does (the idle check must not swallow it) */
    {
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[0];
        p.cab[0] = Cable{O_CLOCK, I_TRIGGER};
        e.setProgram(p);
        play(e, (int)SR * 2);
        Run r = play(e, (int)SR);
        CHECK(rms(r.L, 0, r.L.size()) > 0.005f, "TRIGGER from CLOCK fell asleep");
    }
    /* ---- the resonance rises to a clear peak at the cutoff, the lows stay */
    {
        auto at = [](int res, float f) {
            Engine e;
            e.prepare(SR);
            e.setFinish(false);
            Program q = FACTORY[0];
            q.p[P_VCO_LVL] = 0;
            q.p[P_NOISE_LVL] = 400;
            q.p[P_CUTOFF] = (int)(1000.0 * std::log(50.0) / std::log(1000.0));    /* 1 kHz */
            q.p[P_RES] = res;
            q.p[P_EG2_DEC] = 1000;
            e.setProgram(q);
            e.button(Engine::B_TRIGGER);
            Run r = play(e, 20000);
            std::complex<double> s = 0;
            const int N = 8192;
            for (int n = 0; n < N; n++) s += std::polar((double)r.L[r.L.size() - N + n] * (0.5 - 0.5 * std::cos(2.0 * M_PI * n / N)), -2.0 * M_PI * f * n / SR);
            return std::abs(s);
        };
        CHECK(at(1000, 1000.0f) > 8.0 * at(0, 1000.0f), "resonance: no clear peak at the cutoff");
        CHECK(at(1000, 250.0f) > 0.8 * at(0, 250.0f), "resonance eats the lows");
    }
    /* ---- SPACE: off it adds nothing (both sides the same), turned up the room grows - a small one low, long at the top */
    {
        auto tail = [](int space, bool &mono, int room = 1, int tone = 1, double *hf = nullptr) {
            Engine e;
            e.prepare(SR);
            Program p = FACTORY[0];
            p.p[P_EG2_DEC] = 250;
            p.p[P_SPACE] = space;
            p.p[P_SPACE_ROOM] = (int16_t)room;
            p.p[P_SPACE_TONE] = (int16_t)tone;
            e.setProgram(p);
            e.button(Engine::B_TRIGGER);
            const int N = 48000 * 3;
            std::vector<float> L((size_t)N + 256), R((size_t)N + 256);
            for (int a = 0; a < N; a += 256) e.render(L.data() + a, R.data() + a, 256);
            mono = true;
            double q = 0.0;
            for (int i = 0; i < N; i++) {
                mono = mono && L[(size_t)i] == R[(size_t)i];
                if (i > 48000 && i < 96000) q += (double)L[(size_t)i] * L[(size_t)i];
            }
            if (hf) {                                         /* the tail's highs: its first difference's share */
                double d = 0.0, a = 0.0;
                for (int i = 48001; i < 96000; i++) { double x = L[(size_t)i] - 2.0 * L[(size_t)i - 1] + (double)L[(size_t)i - 2]; d += x * x; a += (double)L[(size_t)i] * L[(size_t)i]; }
                *hf = d / (a + 1e-20);
            }
            return 10.0 * std::log10(q / 48000.0 + 1e-14);
        };
        bool m0, m3, m10;
        double t0 = tail(0, m0), t3 = tail(300, m3), t10 = tail(1000, m10);
        CHECK(m0 && t0 < -100.0, "SPACE off: not dry (mono %d, tail %.1f dB)", m0, t0);
        CHECK(!m10, "SPACE up: no stereo");
        CHECK(t3 > t0 + 15.0 && t10 > t3 + 25.0 && t10 < -20.0, "SPACE: tails %.1f / %.1f / %.1f dB", t0, t3, t10);
        /* the right-click menu: ROOM shorter than HALL shorter than SPACE; DARK duller than BRIGHT; HALL/WARM the default */
        bool mx;
        double hd = 0, hb = 0;
        double r0 = tail(700, mx, 0), r1 = tail(700, mx, 1), r2 = tail(700, mx, 2);
        tail(700, mx, 1, 0, &hd);
        tail(700, mx, 1, 2, &hb);
        CHECK(r0 < r1 - 6.0 && r2 > r1 + 2.0, "SPACE rooms: %.1f / %.1f / %.1f dB", r0, r1, r2);
        CHECK(hb > hd * 1.25, "SPACE colours: dark %.6f bright %.6f", hd, hb);
        Program ip;
        programInit(ip);
        CHECK(ip.p[P_SPACE_ROOM] == 1 && ip.p[P_SPACE_TONE] == 1, "SPACE: not HALL/WARM by default");
        for (int ro = 0; ro < 3; ro++)
            for (int to = 0; to < 3; to++) {
                double v = tail(1000, mx, ro, to);
                CHECK(std::isfinite(v) && v < -15.0, "SPACE %d/%d at the top: %.1f dB", ro, to, v);
            }
    }
    /* ---- the EDIT view's cells: a locked cell stays under full CORRUPT, a 100 % skip never triggers, three ratchets
       make four triggers a step, and the old programs (all 0) stay as the hardware */
    {
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[0];
        p.p[P_CORRUPT1] = 1000;
        p.p[P_TEMPO] = 900;
        p.seq.lock[0] = 0xFF;
        e.setProgram(p);
        SeqMem a = e.seqMem();
        e.setParam(P_RUN, 1);
        play(e, (int)SR * 3);
        bool same = a.bits[0] == e.seqMem().bits[0];
        for (int i = 0; i < 8; i++) same = same && a.cv[0][i] == e.seqMem().cv[0][i];
        CHECK(same, "locked cells changed under CORRUPT");
    }
    {
        auto trigs = [](int skip, int rat) {
            Engine e;
            e.prepare(SR);
            Program p = FACTORY[0];
            p.p[P_TEMPO] = 250;
            p.seq.bits[0] = 0xFF;
            for (int i = 0; i < 8; i++) { p.seq.skip[0][i] = (uint8_t)skip; p.seq.rat[0][i] = (uint8_t)rat; }
            e.setProgram(p);
            e.setParam(P_RUN, 1);
            int n = 0;
            bool was = false;
            std::vector<float> L(32), R(32);
            for (int b = 0; b < (int)SR * 4 / 32; b++) {
                e.render(L.data(), R.data(), 32);
                bool on = e.jackLevel(O_SEQ1TRIG) > 1.0f;
                if (on && !was) n++;
                was = on;
            }
            return n;
        };
        const int plain = trigs(0, 0), skipped = trigs(100, 0), rat = trigs(0, 3);
        CHECK(plain >= 4, "SEQ 1 triggers (%d)", plain);
        CHECK(skipped == 0, "a 100 %% skip still triggered %d times", skipped);
        CHECK(rat >= plain * 4 - 4 && rat <= plain * 4 + 4, "three ratchets: %d triggers (plain %d)", rat, plain);
    }
    {
        Program p;
        programInit(p);
        float v = Engine::cellVolts(p, p.seq, 0, 0);
        CHECK(std::isfinite(v), "cellVolts");
    }
    /* ---- Phase 1: Persian, Arab (quarter-tone Maqam Rast), and Indian bright scales ---- */
    {
        /* Persian (idx 5): 0, 100, 400, 500, 600, 800, 1100 cents */
        float pCents = quantizeVolts(620.0f / 1200.0f, 5, 0) * 1200.0f;
        CHECK(std::fabs(pCents - 600.0f) < 1.0f, "Persian quantize 620c -> %.1fc (want 600c)", pCents);
        /* Maqam Rast (QT, idx 7): 0, 200, 350, 500, 700, 900, 1050 cents */
        float rCents = quantizeVolts(340.0f / 1200.0f, 7, 0) * 1200.0f;
        CHECK(std::fabs(rCents - 350.0f) < 1.0f, "Maqam Rast QT 340c -> %.1fc (want 350c)", rCents);
        float r7Cents = quantizeVolts(1060.0f / 1200.0f, 7, 0) * 1200.0f;
        CHECK(std::fabs(r7Cents - 1050.0f) < 1.0f, "Maqam Rast QT 1060c -> %.1fc (want 1050c)", r7Cents);
        /* Hamsadhwani (idx 11): 0, 200, 400, 700, 1100 cents */
        float hCents = quantizeVolts(500.0f / 1200.0f, 11, 0) * 1200.0f;
        CHECK(std::fabs(hCents - 400.0f) < 1.0f, "Hamsadhwani 500c -> %.1fc (want 400c)", hCents);
    }
    /* ---- Phase 1: 3D Groove (±400%, 7-point quick presets, smooth warp vs overtaking overlap) ---- */
    {
        float smoothPh[16], overPh[16];
        computeGroovePhases(1, 16, 400.0f, 0.0f, smoothPh);   /* Reggae One Drop +400%, monotonic warp */
        computeGroovePhases(1, 16, 400.0f, 1.0f, overPh);     /* Reggae One Drop +400%, full overtake */
        int monoBreaks = 0, overBreaks = 0;
        for (int i = 1; i < 16; i++) {
            if (smoothPh[i] < smoothPh[i - 1]) monoBreaks++;
            if (overPh[i] < overPh[i - 1]) overBreaks++;
        }
        CHECK(monoBreaks <= 1, "smooth +400%% groove broke monotonicity (%d wraps)", monoBreaks);
        CHECK(overBreaks >= 2, "overtake +400%% groove did not overtake neighbors (%d inversions)", overBreaks);
        /* Verify Reggae One Drop accent & gate contrast (recognizable even on solo hat) */
        float accDown = grooveAccent(1, 8, 100.0f), accGhost = grooveAccent(1, 1, 100.0f);
        float gtOpen = grooveGate(1, 6, 100.0f), gtChoke = grooveGate(1, 1, 100.0f);
        CHECK(accDown > accGhost * 1.4f, "Reggae One Drop accent contrast too weak (%.2f vs %.2f)", accDown, accGhost);
        CHECK(gtOpen > gtChoke * 1.6f, "Reggae One Drop hat gate contrast too weak (%.2f vs %.2f)", gtOpen, gtChoke);

        /* Audio safety across all 16 grooves at -400% and +400% with full overlap */
        int bad = 0;
        for (int g = 0; g < NGROOVE; g++) {
            for (int preset : {0, 6}) {
                Engine e;
                e.prepare(SR);
                Program p = FACTORY[0];
                p.p[P_GROOVE] = (int16_t)g;
                p.p[P_GROOVE_OVERLAP] = 1000;
                p.p[P_TEMPO] = 650;
                p.p[P_RUN] = 1;
                e.setProgram(p);
                e.setGrooveDepthPreset(preset);
                Run r = play(e, (int)SR / 2);
                if (!r.finite || r.peak > 0.7080f) bad++;
            }
        }
        CHECK(bad == 0, "%d extreme ±400%% groove runs broke safety guard", bad);
    }
    /* ---- Phase 1: 32-step shared AB Loop (1:1 visits all 32, 2:1 ratio, step length, split point) ---- */
    {
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[0];
        p.p[P_AB_MODE] = 1;
        p.p[P_STEP_LEN] = 16;
        p.p[P_AB_SPLIT] = 16;
        p.p[P_AB_RATIO] = 1; /* 1:1 (A-B) */
        p.p[P_TEMPO] = 900;
        p.p[P_RUN] = 1;
        for (int i = 0; i < 32; i++) {
            p.seq32.setGate(0, i, true);
            p.seq32.setGate(1, i, true);
            p.seq32.cv[0][i] = (int16_t)((i - 16) * 40);
            p.seq32.cv[1][i] = (int16_t)((16 - i) * 40);
        }
        e.setProgram(p);
        bool seen0[32] = {}, seen1[32] = {};
        std::vector<float> L(64), R(64);
        for (int b = 0; b < 3000; b++) {
            e.render(L.data(), R.data(), 64);
            seen0[e.playHead32(0) & 31] = true;
            seen1[e.playHead32(1) & 31] = true;
        }
        int c0 = 0, c1 = 0;
        for (int i = 0; i < 32; i++) { c0 += seen0[i]; c1 += seen1[i]; }
        CHECK(c0 == 32 && c1 == 32, "AB 1:1 saw %d / %d of 32 steps", c0, c1);

        /* Verify 2:1 ratio (A twice as often as B) across complete A-A-B cycles */
        p.p[P_AB_RATIO] = 2; /* 2:1 (A-A-B) */
        p.p[P_STEP_LEN] = 8;
        e.setProgram(p);
        int inA = 0, inB = 0, prevSec = 0, cycles = 0;
        for (int b = 0; b < 8000 && cycles < 6; b++) {
            e.render(L.data(), R.data(), 64);
            int sec = e.activeSection();
            if (prevSec == 1 && sec == 0) cycles++;
            if (cycles < 6) {
                if (sec == 0) inA++;
                else inB++;
            }
            prevSec = sec;
        }
        float ratio = (float)inA / (float)std::max(1, inB);
        CHECK(cycles == 6 && ratio > 1.9f && ratio < 2.1f, "AB 2:1 time ratio A/B = %.2f (cycles=%d, want 2.0)", ratio, cycles);

        /* Verify asymmetric split 24+8 */
        p.p[P_AB_RATIO] = 1;
        p.p[P_AB_SPLIT] = 24;
        p.p[P_STEP_LEN] = 24;
        e.setProgram(p);
        bool seenSplit[32] = {};
        for (int b = 0; b < 3500; b++) {
            e.render(L.data(), R.data(), 64);
            seenSplit[e.playHead32(0) & 31] = true;
        }
        int cs = 0;
        for (int i = 0; i < 32; i++) cs += seenSplit[i];
        CHECK(cs == 32, "AB asymmetric split 24+8 saw %d of 32 steps", cs);
    }
    /* ---- Phase 1: Unquantized real-time recording & continuous QUANT_AMT morph ---- */
    {
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[0];
        p.p[P_AB_MODE] = 1;
        p.p[P_STEP_LEN] = 16;
        p.p[P_AB_SPLIT] = 16;
        p.p[P_AB_RATIO] = 0; /* A Only */
        p.p[P_TEMPO] = 500;  /* ~94.9 BPM -> ~7593 samples/step at 48k */
        p.p[P_REC] = 1;
        p.p[P_RUN] = 1;
        p.p[P_QUANT_AMT] = 0; /* pure unquantized playback */
        p.seq32 = Seq32{};
        e.setProgram(p);
        /* Advance ~2.32 steps into Section A, then record note 67 (G4) held for ~0.7 steps */
        play(e, 17600);
        e.noteOn(67, 0.85f);
        play(e, 5300);
        e.noteOff(67);
        const Seq32 rec = e.seq32Mem();
        int recSlot = -1;
        for (int i = 0; i < 16; i++) if (rec.gateAt(0, i)) recSlot = i;
        CHECK(recSlot >= 0, "unquantized recording did not capture gate");
        if (recSlot >= 0) {
            CHECK(std::abs(rec.micro[0][recSlot]) >= 120,
                  "unquantized recording micro offset too small (%d)", (int)rec.micro[0][recSlot]);
            CHECK(rec.vel[0][recSlot] > 90, "recorded velocity %d too low", (int)rec.vel[0][recSlot]);
            CHECK(rec.gateLen[0][recSlot] >= 40 && rec.gateLen[0][recSlot] <= 120,
                  "recorded gateLen %d out of expected range", (int)rec.gateLen[0][recSlot]);

            /* Measure first trigger sample with QUANT_AMT=0 (raw) vs QUANT_AMT=1000 (quantized) */
            auto firstTrigSample = [&](int qAmt) {
                Engine t;
                t.prepare(SR);
                Program q = p;
                q.p[P_REC] = 0;
                q.p[P_QUANT_AMT] = (int16_t)qAmt;
                q.seq32 = rec;
                t.setProgram(q);
                std::vector<float> L(16), R(16);
                for (int s = 0; s < (int)SR * 3; s += 16) {
                    t.render(L.data(), R.data(), 16);
                    if (t.led(4) > 0.5f) return s;
                }
                return -1;
            };
            int tRaw = firstTrigSample(0);
            int tQ = firstTrigSample(1000);
            CHECK(tRaw >= 0 && tQ >= 0 && std::abs(tRaw - tQ) > 600,
                  "QUANT_AMT morph did not shift timing (raw=%d, quant=%d)", tRaw, tQ);
        }
    }
    /* ---- Phase 1: Sequence Freeze stops CORRUPT in both legacy and 32-step AB mode ---- */
    {
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[0];
        p.p[P_AB_MODE] = 1;
        p.p[P_CORRUPT1] = 1000;
        p.p[P_FREEZE] = 1;
        p.p[P_TEMPO] = 900;
        p.p[P_RUN] = 1;
        p.seq32.gate[0] = 0xAAAAAAAAu;
        for (int i = 0; i < 32; i++) p.seq32.cv[0][i] = (int16_t)(i * 25 - 400);
        e.setProgram(p);
        Seq32 before = e.seq32Mem();
        play(e, (int)SR * 2);
        Seq32 after = e.seq32Mem();
        bool same = before.gate[0] == after.gate[0];
        for (int i = 0; i < 32; i++) same = same && before.cv[0][i] == after.cv[0][i];
        CHECK(same, "FREEZE failed to stop CORRUPT in 32-step AB mode");
    }
    /* ---- Phase 2: Pitch ±400% reflection + PLAYED / UNPLAYED attractors ---- */
    {
        Seq32 s{};
        /* Record only C (0c) and G (700c) inside Major scale (0,200,400,500,700,900,1100) */
        const int16_t cvs[4] = {0, 117, 0, 117};
        for (int i = 0; i < 4; i++) {
            s.setGate(0, i * 4, true);
            s.cv[0][i * 4] = cvs[i];
        }
        XformParams xp;
        xp.scaleIdx = 2; /* Bilawal (Major) */
        xp.pitchWarp = -250; /* reflect & invert at -250% */
        xp.pitchAttract = 1; /* PLAYED: must stay on C or G (0c or 700c) */
        TransformedTrack tPlayed, tUnplayed;
        buildTransformedTrack(s, 0, 0, 16, 0, 0, xp, tPlayed);
        xp.pitchAttract = 2; /* UNPLAYED: must land ONLY on {200, 400, 500, 900, 1100} cents */
        buildTransformedTrack(s, 0, 0, 16, 0, 0, xp, tUnplayed);
        CHECK(tPlayed.count == 4 && tUnplayed.count == 4, "attractor event counts %d / %d", tPlayed.count, tUnplayed.count);
        int badPlayed = 0, badUnplayed = 0;
        for (int i = 0; i < tPlayed.count; i++) {
            int pc = ((int)std::lround(tPlayed.ev[i].volts * 1200.0f) % 1200 + 1200) % 1200;
            if (std::abs(pc - 0) > 25 && std::abs(pc - 700) > 25 && std::abs(pc - 1200) > 25) badPlayed++;
        }
        for (int i = 0; i < tUnplayed.count; i++) {
            int pc = ((int)std::lround(tUnplayed.ev[i].volts * 1200.0f) % 1200 + 1200) % 1200;
            if (std::abs(pc - 0) <= 25 || std::abs(pc - 700) <= 25 || std::abs(pc - 1200) <= 25) badUnplayed++;
        }
        CHECK(badPlayed == 0, "PLAYED attractor escaped recorded pitch classes (%d)", badPlayed);
        CHECK(badUnplayed == 0, "UNPLAYED attractor landed on played pitch classes (%d)", badUnplayed);
    }
    /* ---- Phase 2: Pitch<->Rhythm swap, Bass<->Melody morph, Scatter, Torsion 5v7, Slice, Combo & Freeze ---- */
    {
        Seq32 s{};
        for (int i = 0; i < 8; i++) {
            s.setGate(0, i * 2, true);
            s.cv[0][i * 2] = (int16_t)(-300 + i * 95);
        }
        /* Pitch <-> Rhythm transmutation changes both phases and pitches */
        XformParams xp;
        xp.swapMode = 2;
        TransformedTrack tRaw, tSwap;
        XformParams xpRaw;
        buildTransformedTrack(s, 0, 0, 16, 0, 0, xpRaw, tRaw);
        buildTransformedTrack(s, 0, 0, 16, 0, 0, xp, tSwap);
        float phDiff = 0.0f;
        for (int i = 0; i < std::min(tRaw.count, tSwap.count); i++)
            phDiff += std::fabs(tRaw.ev[i].phase - tSwap.ev[i].phase);
        CHECK(phDiff > 0.25f, "Pitch<->Rhythm transmutation did not alter timing (diff=%.3f)", phDiff);

        /* Bass <-> Melody morph shifts average pitch lower for Bass and higher for Melody */
        XformParams xpBass, xpMel;
        xpBass.bassMel = -450;
        xpMel.bassMel = 450;
        TransformedTrack tBass, tMel;
        buildTransformedTrack(s, 0, 0, 16, 0, 0, xpBass, tBass);
        buildTransformedTrack(s, 0, 0, 16, 0, 0, xpMel, tMel);
        auto avgV = [](const TransformedTrack &t) {
            float sum = 0.0f;
            for (int i = 0; i < t.count; i++) sum += t.ev[i].volts;
            return t.count > 0 ? sum / (float)t.count : 0.0f;
        };
        CHECK(avgV(tBass) + 1.0f < avgV(tMel), "Bass<->Melody morph register shift too small (%.2f vs %.2f V)", avgV(tBass), avgV(tMel));

        /* Scatter firework expands event count; Slice thins it back toward minimalism */
        XformParams xpFw;
        xpFw.scatter = 420;
        TransformedTrack tFw, tSliced;
        buildTransformedTrack(s, 0, 0, 16, 0, 0, xpFw, tFw);
        xpFw.slice = 850;
        buildTransformedTrack(s, 0, 0, 16, 0, 0, xpFw, tSliced);
        CHECK(tFw.count > tRaw.count, "Firework scatter did not expand notes (%d vs %d)", tFw.count, tRaw.count);
        CHECK(tSliced.count < tFw.count, "Slice cross-section did not thin firework (%d vs %d)", tSliced.count, tFw.count);

        /* All 12 Combos + Engine freezeTransformToSeq32 stay safe and finite */
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[4];
        e.setProgram(p);
        e.setParam(P_RUN, 1);
        int badCombo = 0;
        for (int c = 0; c < NCOMBO; c++) {
            e.applyCombo(c);
            Run r = play(e, (int)SR / 4);
            if (!r.finite || r.peak > 0.7080f) badCombo++;
        }
        CHECK(badCombo == 0, "%d transform combos broke audio guard", badCombo);
        e.applyCombo(2); /* 5v7 Firework */
        e.freezeTransformToSeq32();
        CHECK(e.seq32Mem().gate[0] != 0u, "freezeTransformToSeq32 produced empty pattern");
    }
    /* ---- Phase 3: Independent 64 Pattern (16x4) & 128 Snapshot (16x8) Banks + Separate Patch Randomizer ---- */
    {
        BankMemory banks;
        Program a = FACTORY[4]; /* DUB One Drop Sub */
        Program b = FACTORY[12]; /* PERSIAN Mirage */
        banks.savePattern(2, 11, a);
        banks.saveSnapshot(6, 14, b);
        CHECK(banks.patternUsed(2, 11) && !banks.patternUsed(0, 0), "pattern bank used flag mismatch");
        CHECK(banks.snapshotUsed(6, 14) && !banks.snapshotUsed(0, 0), "snapshot bank used flag mismatch");

        /* Load voice snapshot B onto running sequence A: voice & cables change, sequence stays A! */
        Program mix = a;
        CHECK(banks.loadSnapshot(6, 14, mix), "loadSnapshot failed");
        CHECK(mix.p[P_CUTOFF] == b.p[P_CUTOFF] && mix.p[P_FOLD] == b.p[P_FOLD], "snapshot did not load voice params");
        CHECK(mix.cab[0].out == b.cab[0].out && mix.cab[0].in == b.cab[0].in, "snapshot did not load patch cables");
        CHECK(mix.seq32.gate[0] == a.seq32.gate[0] && mix.p[P_GROOVE] == a.p[P_GROOVE],
              "snapshot overwrote sequence pattern!");

        /* Randomizer: RND_VOICE_ALL must NOT touch cables; RND_PATCH must ONLY touch cables */
        uint32_t rng = 0xCAFEBABEu;
        Program rv = a;
        rv.cab[0] = Cable{O_MVCO, I_CUTOFF};
        randomizeProgram(rv, RND_VOICE_ALL, rng);
        CHECK(rv.cab[0].out == O_MVCO && rv.cab[0].in == I_CUTOFF, "RND_VOICE_ALL modified patch cables!");
        CHECK(rv.seq32.gate[0] == a.seq32.gate[0], "RND_VOICE_ALL modified sequence!");

        Program rp = a;
        randomizeProgram(rp, RND_PATCH, rng);
        CHECK(rp.p[P_CUTOFF] == a.p[P_CUTOFF] && rp.p[P_VCO_FREQ] == a.p[P_VCO_FREQ],
              "RND_PATCH modified voice knobs!");
        int nCab = 0;
        for (int i = 0; i < NCABLE; i++) if (rp.cab[i].out >= 0 && rp.cab[i].in >= 0) nCab++;
        CHECK(nCab >= 2 && nCab <= 6, "RND_PATCH generated %d cables (want 2..6)", nCab);
    }
    /* ---- Phase 5: Volca Sample Active Step, Selection-Only Edits, Copy/Paste & Swappable GrooveBank ---- */
    {
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[4];
        p.p[P_AB_MODE] = 1;
        p.p[P_AB_RATIO] = 0; /* A Only */
        p.p[P_STEP_LEN] = 16;
        p.p[P_TEMPO] = 880;
        p.p[P_RUN] = 1;
        p.seq32.gate[0] = 0xFFFFu;
        for (int i = 0; i < 16; i++) {
            p.seq32.cv[0][i] = (int16_t)(i * 50);
            p.seq32.micro[0][i] = (int16_t)((i - 8) * 10);
        }
        /* Disable steps 3, 5, 7, 10, 14 -> only 11 active steps should play */
        uint32_t actMask = 0xFFFFFFFFu & ~((1u << 3) | (1u << 5) | (1u << 7) | (1u << 10) | (1u << 14));
        p.seq32.activeMask = actMask;
        e.setProgram(p);
        bool seen[16] = {};
        std::vector<float> L(64), R(64);
        for (int b = 0; b < 1500; b++) {
            e.render(L.data(), R.data(), 64);
            seen[e.playHead32(0) & 15] = true;
        }
        int activeSeen = 0, inactiveSeen = 0;
        for (int i = 0; i < 16; i++) {
            if ((actMask >> i) & 1u) activeSeen += seen[i];
            else inactiveSeen += seen[i];
        }
        CHECK(activeSeen == 11 && inactiveSeen == 0,
              "Active Step saw %d/11 active and %d/5 inactive steps", activeSeen, inactiveSeen);

        /* Selection-only sequence edits: pitch +120 & micro +40 ONLY on steps 0..3 */
        uint32_t selA = 0x000Fu;
        int16_t origCv0 = e.seq32Mem().cv[0][0], origCv4 = e.seq32Mem().cv[0][4];
        int16_t origMicro0 = e.seq32Mem().micro[0][0], origMicro4 = e.seq32Mem().micro[0][4];
        e.editSelectedSteps(0, selA, SEL_PITCH_DELTA, 120);
        e.editSelectedSteps(0, selA, SEL_MICRO_DELTA, 40);
        CHECK(e.seq32Mem().cv[0][0] == origCv0 + 120 && e.seq32Mem().cv[0][4] == origCv4,
              "SEL_PITCH_DELTA leaked outside selection");
        CHECK(e.seq32Mem().micro[0][0] == origMicro0 + 40 && e.seq32Mem().micro[0][4] == origMicro4,
              "SEL_MICRO_DELTA leaked outside selection");

        /* Copy selected steps 0..3 and paste onto selected steps 8..11 */
        int copied = e.copySelected(0, selA);
        int pasted = e.pasteSelected(0, 0x0F00u);
        CHECK(copied == 4 && pasted == 4, "copy/paste count %d/%d", copied, pasted);
        CHECK(e.seq32Mem().cv[0][8] == e.seq32Mem().cv[0][0] && e.seq32Mem().micro[0][9] == e.seq32Mem().micro[0][1],
              "pasted steps do not match copied pitch/micro-timing");

        /* Swappable GrooveBank: load custom groove slot 1 and verify timing changes */
        GrooveBank gb;
        gb.loadFactory();
        gb.slot[1].timing[1] = 28;
        gb.custom[1] = true;
        float phFactory[16], phCustom[16];
        computeGroovePhases(1, 16, 100.0f, 0.0f, phFactory, nullptr);
        computeGroovePhases(1, 16, 100.0f, 0.0f, phCustom, &gb);
        CHECK(std::fabs(phCustom[1] - phFactory[1]) > 0.005f, "custom GrooveBank did not affect phase");
        e.setGrooveBank(gb);
        CHECK(e.grooves().slot[1].timing[1] == 28 && e.grooves().custom[1], "Engine::setGrooveBank did not store bank");
    }
    std::printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
