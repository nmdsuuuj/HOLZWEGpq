/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) */
#include "EditView.h"
#include "../SwtdGesture.h"
#include "EditLook.h"
#include <cmath>
#include "../../common/SwtdPicture.h"

using namespace hw;
using namespace editlook;

namespace hwui
{
namespace
{
/* the layout (view units, 2104 x 790) */
constexpr float SF_X = 16.0f, SF_W = 2072.0f, SF_H = 236.0f;
constexpr float SF_Y[2] = {72.0f, 322.0f};
constexpr float CX0 = 290.0f, CW = 112.0f;
constexpr float BY = 572.0f, BH = 210.0f;
constexpr float MOD_X = 16.0f, MOD_W = 1010.0f, EG_X = 1042.0f, EG_W = 560.0f, CAB_X = 1618.0f, CAB_W = 470.0f;

/* Bright light-mode pastel Mint Green & Salmon Pink palette over warm cream-linen backdrop (zero halation) */
const juce::Colour CY(0xff2c8c72), PU(0xffc96759), AMB(0xffb8833e), YEL(0xffb58a3a), LAV(0xff84649c), TXT(0xff3b342f), DIM(0xff7d736a);

struct Mod { int p; const char *name; };
const Mod MODS[] = {{P_VCO_EG1, "VCO EG"}, {P_VCO_SEQ1, "VCO SEQ1"}, {P_MOD_EG1, "MOD EG"}, {P_MOD_SEQ2, "MOD SEQ2"}, {P_FM, "FM"},
                    {P_VCW_EG1, "FOLD EG"}, {P_VCW_SEQ1, "FOLD SEQ1"}, {P_VCF_EG1, "VCF EG"}, {P_VCF_SEQ2, "VCF SEQ2"}};
constexpr int NMOD = 9;

const char *const NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
juce::String noteOf(float volts)
{
    const int s = (int)std::lround(volts * 12.0f);
    const int pc = ((s % 12) + 12) % 12;
    const int oct = 4 + (int)std::floor((float)s / 12.0f);
    return juce::String(NOTE[pc]) + juce::String(oct);
}
float decayMs(int v) { return 10.0f * std::pow(600.0f, (float)v * 0.001f); }
float knobPos(int p, int v) { const auto &d = PARAMS[p]; return (float)(v - d.lo) / (float)juce::jmax(1, d.hi - d.lo); }
} // namespace

juce::Rectangle<float> EditView::rect(What w, int a, int b)
{
    const float y = SF_Y[a & 1];
    const float x = CX0 + (float)b * CW;
    switch (w) {
    case H_HOLD: return {768.0f, 16.0f, 58.0f, 40.0f};
    case H_ACT_ALL: return {832.0f, 16.0f, 52.0f, 40.0f};
    case H_COPY: return {890.0f, 16.0f, 54.0f, 40.0f};
    case H_PASTE: return {950.0f, 16.0f, 58.0f, 40.0f};
    case H_SEL_P: return {1014.0f, 16.0f, 74.0f, 40.0f};
    case H_SEL_U: return {1094.0f, 16.0f, 78.0f, 40.0f};
    case H_AB_SEC: return {1180.0f, 16.0f, 110.0f, 40.0f};
    case H_RUN: return {1300.0f, 16.0f, 96.0f, 40.0f};
    case H_RESET: return {1406.0f, 16.0f, 100.0f, 40.0f};
    case H_CHAIN: return {1516.0f, 16.0f, 110.0f, 40.0f};
    case H_QUANT: return {1636.0f, 16.0f, 200.0f, 40.0f};
    case H_SNAP: return {1846.0f, 16.0f, 120.0f, 40.0f};
    case H_RECALL: return {1976.0f, 16.0f, 112.0f, 40.0f};
    case H_LEN: return {40.0f, y + 30.0f, 120.0f, 38.0f};
    case H_FLIP: return {40.0f, y + 82.0f, 120.0f, 34.0f};
    case H_SHIFT: return {40.0f, y + 126.0f, 120.0f, 34.0f};
    case H_CORRUPT: return juce::Rectangle<float>(54.0f, 54.0f).withCentre({222.0f, y + 66.0f});
    case H_RANGE: return juce::Rectangle<float>(54.0f, 54.0f).withCentre({222.0f, y + 160.0f});
    case H_GATE: return {x + 6.0f, y + 20.0f, CW - 14.0f, 26.0f};
    case H_CV: return {x + 8.0f, y + 72.0f, 42.0f, 126.0f};
    case H_LOCK: return {x + 56.0f, y + 74.0f, 46.0f, 24.0f};
    case H_RAT: return {x + 56.0f, y + 104.0f, 46.0f, 24.0f};
    case H_CHANCE: return juce::Rectangle<float>(38.0f, 38.0f).withCentre({x + 79.0f, y + 158.0f});
    case H_ACTIVE: return {x + 6.0f, y + 204.0f, CW - 14.0f, 22.0f};
    case H_MOD: return juce::Rectangle<float>(58.0f, 58.0f).withCentre({MOD_X + 56.0f + (float)a * 110.0f, BY + 86.0f});
    case H_EG: return {EG_X + 20.0f + (float)a * 206.0f, BY + 166.0f, 196.0f, 30.0f};
    case H_TRIGMIX: return juce::Rectangle<float>(58.0f, 58.0f).withCentre({EG_X + 492.0f, BY + 86.0f});
    default: return {};
    }
}

std::vector<std::pair<juce::Rectangle<float>, juce::String>> EditView::layout()
{
    std::vector<std::pair<juce::Rectangle<float>, juce::String>> v;
    for (auto w : {H_HOLD, H_ACT_ALL, H_COPY, H_PASTE, H_SEL_P, H_SEL_U, H_AB_SEC, H_RUN, H_RESET, H_CHAIN, H_QUANT, H_SNAP, H_RECALL})
        v.push_back({rect(w), "top " + juce::String((int)w)});
    for (int s = 0; s < 2; s++) {
        for (auto w : {H_LEN, H_FLIP, H_SHIFT, H_CORRUPT, H_RANGE}) v.push_back({rect(w, s), "seq " + juce::String((int)w)});
        for (int c = 0; c < 16; c++)
            for (auto w : {H_GATE, H_CV, H_LOCK, H_RAT, H_CHANCE, H_ACTIVE})
                v.push_back({rect(w, s, c), "cell " + juce::String(s) + juce::String(c) + " " + juce::String((int)w)});
    }
    for (int m = 0; m < NMOD; m++) v.push_back({rect(H_MOD, m), "mod " + juce::String(m)});
    for (int k = 0; k < 2; k++) v.push_back({rect(H_EG, k), "eg " + juce::String(k)});
    v.push_back({rect(H_TRIGMIX), "trigmix"});
    return v;
}

EditView::Where EditView::at(juce::Point<float> q) const
{
    for (auto w : {H_HOLD, H_ACT_ALL, H_COPY, H_PASTE, H_SEL_P, H_SEL_U, H_AB_SEC, H_RUN, H_RESET, H_CHAIN, H_QUANT, H_SNAP, H_RECALL})
        if (rect(w).contains(q)) return {w, 0, 0};
    for (int s = 0; s < 2; s++) {
        for (auto w : {H_LEN, H_FLIP, H_SHIFT, H_CORRUPT, H_RANGE})
            if (rect(w, s).expanded(3.0f).contains(q)) return {w, s, 0};
        for (int c = 0; c < 16; c++)
            for (auto w : {H_GATE, H_CV, H_LOCK, H_RAT, H_CHANCE, H_ACTIVE})
                if (rect(w, s, c).expanded(w == H_CV ? 6.0f : 2.0f, 3.0f).contains(q)) return {w, s, c};
    }
    for (int m = 0; m < NMOD; m++)
        if (rect(H_MOD, m).expanded(6.0f).contains(q)) return {H_MOD, m, 0};
    for (int k = 0; k < 2; k++)
        if (rect(H_EG, k).contains(q)) return {H_EG, k, 0};
    if (rect(H_TRIGMIX).expanded(6.0f).contains(q)) return {H_TRIGMIX, 0, 0};
    return {};
}

/* the parameter behind a control (-1: a cell or a key) */
int EditView::paramOf(const Where &w) const
{
    switch (w.what) {
    case H_RUN: return P_RUN;
    case H_CHAIN: return P_CHAIN;
    case H_QUANT: return P_QUANT;
    case H_LEN: return proc.value(P_AB_MODE) ? P_STEP_LEN : (w.a ? P_LEN2 : P_LEN1);
    case H_CORRUPT: return w.a ? P_CORRUPT2 : P_CORRUPT1;
    case H_RANGE: return w.a ? P_RANGE2 : P_RANGE1;
    case H_MOD: return MODS[juce::jlimit(0, NMOD - 1, w.a)].p;
    case H_EG: return w.a ? P_EG2_DEC : P_EG1_DEC;
    case H_TRIGMIX: return P_TRIGMIX;
    default: return -1;
    }
}

void EditView::mouseDown(const juce::MouseEvent &e)
{
    const auto w = at(e.position);
    drag = {};
    const Seq32 m32 = proc.seq32Shown();
    const int p = paramOf(w);
    const int slot = ((editSec ? 16 : 0) + w.b) & 31;

    /* Right-click or Shift-click on H_ACTIVE paints the Selection mask (for Copy/Paste & Selection-Only Seq Edit) */
    if (w.what == H_ACTIVE) {
        selTrack = w.a;
        if (e.mods.isPopupMenu() || e.mods.isShiftDown()) {
            const int next = ((selMaskVal() >> slot) & 1u) ? 0 : 1;
            if (next) selMaskRef() |= (1u << slot); else selMaskRef() &= ~(1u << slot);
            drag = {w, next, e.position.x, e.position.y, true, next, true};
        } else {
            const int next = m32.activeAt(slot) ? 0 : 1;
            proc.setActiveStep(slot, next != 0);
            drag = {w, next, e.position.x, e.position.y, true, next, false};
        }
        repaint();
        return;
    }
    if (e.mods.isPopupMenu()) {   /* MIDI Learn / Forget MIDI, then the host's menu */
        if (p >= 0) swtd::MidiLearn::showMenuFor(*this, proc.param(p));
        return;
    }
    const int dir = e.mods.isShiftDown() ? -1 : 1;
    switch (w.what) {
    case H_HOLD: proc.toggleActiveHold(); repaint(); return;
    case H_ACT_ALL: proc.resetAllActiveSteps(); repaint(); return;
    case H_COPY: proc.copySelectedSteps(selTrack, selMaskVal()); repaint(); return;
    case H_PASTE: proc.pasteSelectedSteps(selTrack, selMaskVal()); repaint(); return;
    case H_SEL_P: {
        const auto r = rect(H_SEL_P);
        const int sgn = e.position.x < r.getCentreX() ? -1 : 1;
        proc.editSelectedSteps(selTrack, selMaskVal(), SEL_PITCH_DELTA, sgn * (e.mods.isShiftDown() ? 200 : 17));
        repaint();
        return;
    }
    case H_SEL_U: {
        const auto r = rect(H_SEL_U);
        const int sgn = e.position.x < r.getCentreX() ? -1 : 1;
        proc.editSelectedSteps(selTrack, selMaskVal(), SEL_MICRO_DELTA, sgn * (e.mods.isShiftDown() ? 10 : 40));
        repaint();
        return;
    }
    case H_AB_SEC:
        if (proc.value(P_AB_MODE) == 0) proc.setValue(P_AB_MODE, 1);
        editSec ^= 1;
        repaint();
        return;
    case H_RESET: proc.button(Engine::B_RESET); return;
    case H_SNAP: proc.button(Engine::B_BUFFER_SAVE); flash = juce::Time::getMillisecondCounterHiRes(); return;
    case H_RECALL: proc.button(Engine::B_RECALL); return;
    case H_FLIP: proc.button(Engine::B_FLIP, w.a); return;
    case H_SHIFT:
        if (proc.value(P_AB_MODE)) proc.shiftSeq32(w.a, dir);
        else proc.button(Engine::B_SHIFT, w.a);
        return;
    case H_GATE: {
        selTrack = w.a;
        const int next = m32.gateAt(w.a, slot) ? 0 : 1;
        cellTo(Engine::CELL_BIT, w.a, w.b, next);
        /* Enable horizontal swipe painting across adjacent step gates */
        drag = {w, next, e.position.x, e.position.y, true, next, false};
        return;
    }
    case H_LOCK: {
        selTrack = w.a;
        const int next = m32.lockAt(w.a, slot) ? 0 : 1;
        cellTo(Engine::CELL_LOCK, w.a, w.b, next);
        drag = {w, next, e.position.x, e.position.y, true, next, false};
        return;
    }
    case H_RAT: selTrack = w.a; cellTo(Engine::CELL_RAT, w.a, w.b, (m32.rat[w.a][slot] + 4 + dir) % 4); return;
    case H_CV: selTrack = w.a; drag = {w, m32.cv[w.a][slot], e.position.x, e.position.y, true, 0, false}; mouseDrag(e); return;
    case H_CHANCE: selTrack = w.a; drag = {w, 100 - m32.skip[w.a][slot], e.position.x, e.position.y, true, 0, false}; return;
    default: break;
    }
    if (p < 0) return;
    const auto &d = PARAMS[p];
    if (d.kind == K_ONOFF || d.kind == K_CHOICE) {
        const int n = d.hi - d.lo + 1;
        proc.setValue(p, d.lo + ((proc.value(p) - d.lo + dir) % n + n) % n);
        return;
    }
    drag = {w, proc.value(p), e.position.x, e.position.y, true, 0, false};
    swtd::gestureBegin(proc.param(p));   /* (one gesture for the whole drag, as a knob does) */
}

void EditView::mouseUp(const juce::MouseEvent &)
{
    if (drag.on) {
        const int p = paramOf(drag.w);
        if (p >= 0) swtd::gestureEnd(proc.param(p));
    }
    drag = {};
}

/* during a drag: only a value that changed goes on (a mouse sends many moves for the same value) */
void EditView::dragTo(int p, int v)
{
    v = juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, v);
    if (v == proc.value(p)) return;
    auto *q = proc.param(p);
    q->setValueNotifyingHost(q->convertTo0to1((float)v));
}

void EditView::cellTo(int what, int s, int c, int v)
{
    const int slot = ((editSec ? 16 : 0) + c) & 31;
    if ((editSec != 0 || c >= 8) && proc.value(P_AB_MODE) == 0)
        proc.setValue(P_AB_MODE, 1);
    proc.setCell32(what, s, slot, v);
    if (editSec == 0 && c < 8) {
        const SeqMem m = proc.seqShown();
        const int now = what == Engine::CELL_CV ? m.cv[s][c] : what == Engine::CELL_LOCK ? (m.lock[s] >> c) & 1
                      : what == Engine::CELL_SKIP ? m.skip[s][c] : what == Engine::CELL_RAT ? m.rat[s][c] : (m.bits[s] >> c) & 1;
        if (v != now) proc.setCell(what, s, c, v);
    }
}

void EditView::mouseDrag(const juce::MouseEvent &e)
{
    if (!drag.on) return;
    const float dy = drag.y0 - e.position.y;
    const float fine = e.mods.isShiftDown() ? 0.1f : 1.0f;
    /* Horizontal swipe across steps for Pitch Multi-Slider (H_CV), Gate (H_GATE), Lock (H_LOCK), and Active/Select (H_ACTIVE) */
    if (drag.w.what == H_ACTIVE) {
        const int col = juce::jlimit(0, 15, (int)std::floor((e.position.x - CX0) / CW));
        const int slot = ((editSec ? 16 : 0) + col) & 31;
        if (drag.selectSwipe) {
            if (drag.swipeVal) selMaskRef() |= (1u << slot);
            else selMaskRef() &= ~(1u << slot);
        } else {
            proc.setActiveStep(slot, drag.swipeVal != 0);
        }
        repaint();
        return;
    }
    if (drag.w.what == H_CV) {
        if (e.mods.isShiftDown()) {
            cellTo(Engine::CELL_CV, drag.w.a, drag.w.b, juce::jlimit(-1000, 1000, drag.start + (int)std::lround(dy * 2.0f)));
            return;
        }
        const int col = juce::jlimit(0, 15, (int)std::floor((e.position.x - CX0) / CW));
        auto r = rect(H_CV, drag.w.a, col);
        const float t = 1.0f - (e.position.y - r.getY()) / r.getHeight();
        cellTo(Engine::CELL_CV, drag.w.a, col, (int)std::lround(juce::jlimit(0.0f, 1.0f, t) * 2000.0f) - 1000);
        return;
    }
    if (drag.w.what == H_GATE) {
        const int col = juce::jlimit(0, 15, (int)std::floor((e.position.x - CX0) / CW));
        cellTo(Engine::CELL_BIT, drag.w.a, col, drag.swipeVal);
        return;
    }
    if (drag.w.what == H_LOCK) {
        const int col = juce::jlimit(0, 15, (int)std::floor((e.position.x - CX0) / CW));
        cellTo(Engine::CELL_LOCK, drag.w.a, col, drag.swipeVal);
        return;
    }
    if (drag.w.what == H_CHANCE) {
        const int c = juce::jlimit(0, 100, drag.start + (int)std::lround(dy * 100.0f / 220.0f * fine));
        cellTo(Engine::CELL_SKIP, drag.w.a, drag.w.b, 100 - c);
        return;
    }
    const int p = paramOf(drag.w);
    if (p < 0) return;
    const auto &d = PARAMS[p];
    /* EG boxes go sideways like the curves they move; LENGTH a cell per 16 px */
    const float mv = drag.w.what == H_EG ? (e.position.x - drag.x0) + dy : dy;
    const float per = d.kind == K_NUM ? 1.0f / 16.0f : (float)(d.hi - d.lo) / 220.0f * fine;
    dragTo(p, drag.start + (int)std::lround(mv * per));
}

void EditView::mouseDoubleClick(const juce::MouseEvent &e)
{
    const auto w = at(e.position);
    mouseUp(e);   /* (ends the gesture of the second click's drag) */
    if (w.what == H_CV) { cellTo(Engine::CELL_CV, w.a, w.b, 0); return; }
    if (w.what == H_CHANCE) { cellTo(Engine::CELL_SKIP, w.a, w.b, 0); return; }
    const int p = paramOf(w);
    if (p < 0 || PARAMS[p].kind == K_ONOFF || PARAMS[p].kind == K_CHOICE) return;
    proc.setValue(p, PARAMS[p].def);
}

void EditView::mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &wd)
{
    const auto w = at(e.position);
    const int dir = swtd::wheelSteps(this, wd);
    if (dir == 0) return;
    const Seq32 m32 = proc.seq32Shown();
    const int slot = ((editSec ? 16 : 0) + w.b) & 31;
    if (w.what == H_CV) { cellTo(Engine::CELL_CV, w.a, w.b, juce::jlimit(-1000, 1000, m32.cv[w.a][slot] + dir * 20)); return; }
    if (w.what == H_CHANCE) { cellTo(Engine::CELL_SKIP, w.a, w.b, juce::jlimit(0, 100, m32.skip[w.a][slot] - dir * 5)); return; }
    const int p = paramOf(w);
    if (p < 0 || PARAMS[p].kind == K_ONOFF || PARAMS[p].kind == K_CHOICE) return;
    const int step = PARAMS[p].kind == K_NUM ? 1 : 10;
    proc.setValue(p, juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, proc.value(p) + dir * step));
}

uint64_t EditView::signature() const
{
    uint64_t h = 1469598103934665603ull;
    auto mix = [&h](int64_t v) { h = (h ^ (uint64_t)v) * 1099511628211ull; };
    mix(editSec);
    mix((int64_t)selMaskVal());
    mix(selTrack);
    mix(proc.isActiveHold() ? 1 : 0);
    mix(proc.clipboardCount());
    for (int i = 0; i < NPARAM; i++) mix(proc.value(i));
    const Seq32 m32 = proc.seq32Shown();
    mix((int64_t)m32.activeMask);
    for (int s = 0; s < 2; s++) {
        mix(m32.gate[s]); mix(m32.lock[s]);
        for (int c = 0; c < NSTEP32; c++) {
            mix(m32.cv[s][c]); mix(m32.skip[s][c]); mix(m32.rat[s][c]); mix(m32.micro[s][c]);
        }
        mix(proc.playHead[s].load()); mix(proc.playHead32[s].load()); mix(proc.writeHead[s].load());
    }
    mix(proc.activeSection.load());
    mix(proc.led[3].load() > 0.5f);
    mix(juce::Time::getMillisecondCounterHiRes() - flash < 600.0);
    for (auto &c : proc.cables()) { mix(c.out); mix(c.in); }
    const Where w = isMouseOver(true) ? at(getMouseXYRelative().toFloat()) : Where{};
    mix(w.what * 64 + w.a * 16 + w.b);
    return h | 1;
}

void EditView::paint(juce::Graphics &g)
{
    const float sc = juce::jlimit(0.25f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const uint64_t sig = signature();
    if (!img.isValid() || std::abs(sc - imgScale) > 0.01f || sig != shownSig) {
        const int iw = juce::jmax(1, (int)std::ceil((float)W * sc)), ih = juce::jmax(1, (int)std::ceil((float)H * sc));
        if (!img.isValid() || img.getWidth() != iw || img.getHeight() != ih) img = swtd::picture(juce::Image::RGB, iw, ih, false);
        juce::Graphics ig(img);
        ig.addTransform(juce::AffineTransform::scale(sc));
        render(ig);
        renders++;
        imgScale = sc;
        shownSig = sig;
    }
    g.drawImageTransformed(img, juce::AffineTransform::scale(1.0f / imgScale));
}

void EditView::render(juce::Graphics &g)
{
    glass(g, (float)W, (float)H);
    const Program prog = proc.currentProgram();
    const Seq32 m32 = proc.seq32Shown();
    const auto P = [&](int p) { return (int)prog.p[p]; };
    const auto mouse = getMouseXYRelative().toFloat();
    const Where hov = isMouseOver(true) ? at(mouse) : Where{};
    const auto over = [&](What w, int a = 0, int b = 0) { return hov.what == w && hov.a == a && hov.b == b; };
    const bool running = P(P_RUN) != 0 || proc.led[3].load() > 0.5f;
    const bool chain = P(P_CHAIN) != 0;
    const bool abOn = P(P_AB_MODE) != 0;
    const double now = juce::Time::getMillisecondCounterHiRes();

    /* ---- the top line */
    dotText(g, "EDIT 32", {24.0f, 18.0f, 152.0f, 36.0f}, 26.0f, CY, juce::Justification::centredLeft);
    char tb[32];
    paramText(P_TEMPO, P(P_TEMPO), tb, sizeof tb);
    juce::String clk = (P(P_CLOCK) == CK_INT ? juce::String(tb) : juce::String(CLOCK_NAME[juce::jlimit(0, NCLOCK - 1, P(P_CLOCK))])) +
                       " - GRV " + proc.grooveName(P(P_GROOVE)) + " (" + juce::String(P(P_GROOVE_DEPTH)) + "%)" +
                       " - T" + juce::String(selTrack + 1) + " ACT/SHIFT-SEL";
    dotText(g, clk.toUpperCase(), {180.0f, 24.0f, 580.0f, 24.0f}, 12.5f, DIM, juce::Justification::centredLeft);

    /* Volca Active Step & Selection-Only Sequence Edit tools in top bar */
    const bool holdOn = proc.isActiveHold();
    box(g, rect(H_HOLD), AMB, holdOn, over(H_HOLD));
    dotText(g, "HOLD", rect(H_HOLD).reduced(4.0f), 12.0f, AMB, juce::Justification::centred, holdOn || over(H_HOLD));
    box(g, rect(H_ACT_ALL), CY, false, over(H_ACT_ALL));
    dotText(g, "ALL", rect(H_ACT_ALL).reduced(4.0f), 12.0f, CY, juce::Justification::centred, over(H_ACT_ALL));
    box(g, rect(H_COPY), LAV, false, over(H_COPY));
    dotText(g, "COPY", rect(H_COPY).reduced(4.0f), 12.0f, LAV, juce::Justification::centred, over(H_COPY));
    const int clipN = proc.clipboardCount();
    box(g, rect(H_PASTE), LAV, clipN > 0, over(H_PASTE));
    dotText(g, clipN > 0 ? ("PST " + juce::String(clipN)) : "PASTE", rect(H_PASTE).reduced(4.0f), 11.5f, LAV, juce::Justification::centred, clipN > 0 || over(H_PASTE));
    box(g, rect(H_SEL_P), CY, false, over(H_SEL_P));
    dotText(g, "P-  P+", rect(H_SEL_P).reduced(4.0f), 12.0f, CY, juce::Justification::centred, over(H_SEL_P));
    box(g, rect(H_SEL_U), PU, false, over(H_SEL_U));
    dotText(g, "M-  M+", rect(H_SEL_U).reduced(4.0f), 12.0f, PU, juce::Justification::centred, over(H_SEL_U));

    box(g, rect(H_AB_SEC), AMB, editSec == 1, over(H_AB_SEC));
    dotText(g, editSec ? "SEC B 17-32" : "SEC A 1-16", rect(H_AB_SEC).reduced(6.0f), 11.5f, AMB, juce::Justification::centred, editSec == 1 || over(H_AB_SEC));
    box(g, rect(H_RUN), CY, running, over(H_RUN));
    dotText(g, running ? "STOP" : "RUN", rect(H_RUN).reduced(8.0f), 13.0f, CY, juce::Justification::centred, running || over(H_RUN));
    box(g, rect(H_RESET), CY, false, over(H_RESET));
    dotText(g, "RESET", rect(H_RESET).reduced(8.0f), 13.0f, CY, juce::Justification::centred, over(H_RESET));
    box(g, rect(H_CHAIN), CY, chain, over(H_CHAIN));
    dotText(g, "CHAIN", rect(H_CHAIN).reduced(8.0f), 13.0f, CY, juce::Justification::centred, chain);
    box(g, rect(H_QUANT), TXT, false, over(H_QUANT));
    dotText(g, juce::String(SCALE_NAME[juce::jlimit(0, NSCALE - 1, P(P_QUANT))]).toUpperCase(), rect(H_QUANT).reduced(10.0f), 12.0f, TXT);
    const bool snapLit = now - flash < 600.0;
    box(g, rect(H_SNAP), AMB, snapLit, over(H_SNAP));
    dotText(g, "SNAPSHOT", rect(H_SNAP).reduced(8.0f), 13.0f, AMB, juce::Justification::centred, true);
    box(g, rect(H_RECALL), AMB, false, over(H_RECALL));
    dotText(g, "RECALL", rect(H_RECALL).reduced(8.0f), 13.0f, AMB, juce::Justification::centred, over(H_RECALL));

    /* ---- the two 16-step swipeable sequences (Section A 1..16 or Section B 17..32) */
    const int secOfs = editSec ? 16 : 0;
    const int splitPt = juce::jlimit(1, 31, P(P_AB_SPLIT));
    const int stepLen = juce::jlimit(1, 32, P(P_STEP_LEN));
    const uint32_t selMask = selMaskVal();
    for (int s = 0; s < 2; s++) {
        const float y = SF_Y[s];
        const juce::Colour SC = s == 0 ? CY : PU;   /* SEQ 1: Mint Green, SEQ 2: Salmon Pink */
        frame(g, {SF_X, y, SF_W, SF_H}, "SEQ " + juce::String(s + 1) + (editSec ? " (B)" : " (A)") + (selTrack == s ? " *" : ""), SC);
        const int len = abOn ? (editSec == 0 ? std::min(stepLen, splitPt) : std::min(stepLen, 32 - splitPt))
                             : juce::jlimit(1, 8, P(s ? P_LEN2 : P_LEN1));
        box(g, rect(H_LEN, s), SC, false, over(H_LEN, s));
        dotText(g, "LEN " + juce::String(len), rect(H_LEN, s).reduced(8.0f), 15.0f, SC);
        box(g, rect(H_FLIP, s), SC, false, over(H_FLIP, s));
        dotText(g, "FLIP", rect(H_FLIP, s).reduced(8.0f), 12.0f, SC, juce::Justification::centred, over(H_FLIP, s));
        box(g, rect(H_SHIFT, s), SC, false, over(H_SHIFT, s));
        dotText(g, "SHIFT", rect(H_SHIFT, s).reduced(8.0f), 12.0f, SC, juce::Justification::centred, over(H_SHIFT, s));
        const int cp = s ? P_CORRUPT2 : P_CORRUPT1, rp = s ? P_RANGE2 : P_RANGE1;
        segKnob(g, rect(H_CORRUPT, s), knobPos(cp, P(cp)), -2.4f, 2.4f, false, LAV);
        dotText(g, "CORRUPT", rect(H_CORRUPT, s).withY(rect(H_CORRUPT, s).getBottom() + 6.0f).withHeight(12.0f).expanded(30.0f, 0.0f), 10.0f, LAV);
        segKnob(g, rect(H_RANGE, s), knobPos(rp, P(rp)), -2.4f, 2.4f, false, SC);
        dotText(g, "RANGE", rect(H_RANGE, s).withY(rect(H_RANGE, s).getBottom() + 6.0f).withHeight(12.0f).expanded(30.0f, 0.0f), 10.0f, SC);

        const int ph8 = proc.playHead[s].load(), ph32 = proc.playHead32[s].load();
        for (int c = 0; c < 16; c++) {
            const int slot = (secOfs + c) & 31;
            const float x = CX0 + (float)c * CW;
            const bool used = c < len;
            const bool isAct = m32.activeAt(slot);
            const bool isSel = ((selMask >> slot) & 1u) != 0u;
            const bool play = running && (abOn ? (ph32 == slot) : (!editSec && ph8 == s * 8 + c));
            const juce::Rectangle<float> cellR(x + 2.0f, y + 14.0f, CW - 4.0f, SF_H - 22.0f);
            if (play) box(g, cellR, AMB, true, false, 5.0f);
            else if (!used || !isAct) { g.setColour(juce::Colour(0xffd7cec2).withAlpha(0.58f)); g.fillRoundedRectangle(cellR, 5.0f); }
            if (isSel && selTrack == s) {
                g.setColour(PU.withAlpha(0.75f));
                g.drawRoundedRectangle(cellR, 5.0f, 1.8f);
            }
            const bool on = m32.gateAt(s, slot);
            const float a = (used && isAct) ? 1.0f : 0.42f;
            box(g, rect(H_GATE, s, c), SC.withMultipliedAlpha(a), on, over(H_GATE, s, c));
            if (on) lit(g, rect(H_GATE, s, c).reduced(5.0f, 5.0f), SC, a);
            const float v = Engine::cellVolts32(prog, m32, s, slot);
            dotText(g, juce::String(slot + 1) + " " + noteOf(v), {x + 6.0f, y + 50.0f, CW - 12.0f, 18.0f}, 12.0f,
                    SC.withMultipliedAlpha(a), juce::Justification::centred, on);
            /* the swipeable voltage bar, from the middle */
            auto br = rect(H_CV, s, c);
            g.setColour(juce::Colour(0xfffbf8f3).withAlpha(0.82f));
            g.fillRoundedRectangle(br, 3.0f);
            g.setColour(SC.withAlpha(over(H_CV, s, c) ? 0.72f : 0.34f));
            g.drawRoundedRectangle(br, 3.0f, 1.0f);
            const float mid = br.getCentreY(), hh = br.getHeight() * 0.5f * (float)m32.cv[s][slot] / 1000.0f;
            g.setColour(DIM.withAlpha(0.45f));
            g.fillRect(br.getX() - 3.0f, mid - 0.5f, br.getWidth() + 6.0f, 1.0f);
            if (std::abs(m32.cv[s][slot]) > 4)
                lit(g, {br.getX() + 5.0f, juce::jmin(mid, mid - hh), br.getWidth() - 10.0f, std::abs(hh)}, SC, (on ? 0.96f : 0.52f) * a);
            /* LOCK, ratchets, chance */
            const bool lk = m32.lockAt(s, slot);
            box(g, rect(H_LOCK, s, c), YEL, lk, over(H_LOCK, s, c));
            dotText(g, "LCK", rect(H_LOCK, s, c).reduced(3.0f), 9.5f, YEL, juce::Justification::centred, lk);
            const int rt = m32.rat[s][slot];
            box(g, rect(H_RAT, s, c), SC, rt > 0, over(H_RAT, s, c));
            dotText(g, juce::String(rt + 1) + "X", rect(H_RAT, s, c).reduced(3.0f), 9.5f, SC, juce::Justification::centred, rt > 0);
            const int ch = 100 - m32.skip[s][slot];
            segKnob(g, rect(H_CHANCE, s, c), (float)ch / 100.0f, -2.4f, 2.4f, false, SC.withMultipliedAlpha(a));
            dotText(g, juce::String(ch) + "%", {x + 54.0f, y + 182.0f, 52.0f, 14.0f}, 9.5f, ch < 100 ? SC : DIM);
            /* Volca Active Step + Selection + Micro-timing badge */
            const auto ar = rect(H_ACTIVE, s, c);
            const juce::Colour acCol = isSel ? PU : (isAct ? CY : DIM);
            box(g, ar, acCol, isAct || isSel, over(H_ACTIVE, s, c));
            const int mu = m32.micro[s][slot];
            juce::String actLbl = isAct ? (mu != 0 ? ((mu > 0 ? "+" : "") + juce::String(mu)) : "ACT") : "SKIP";
            dotText(g, actLbl, ar.reduced(3.0f), 9.5f, acCol, juce::Justification::centred, isAct || isSel);
        }
    }

    /* ---- MODULATION */
    frame(g, {MOD_X, BY, MOD_W, BH}, "MODULATION", CY);
    for (int i = 0; i < NMOD; i++) {
        const int p = MODS[i].p;
        const bool bip = PARAMS[p].kind == K_BIPOLAR;
        auto r = rect(H_MOD, i);
        segKnob(g, r, knobPos(p, P(p)), -2.4f, 2.4f, bip, CY);
        dotText(g, MODS[i].name, {r.getCentreX() - 54.0f, r.getBottom() + 12.0f, 108.0f, 12.0f}, 10.0f, CY);
        char vb[32];
        paramText(p, P(p), vb, sizeof vb);
        dotText(g, juce::String(vb).toUpperCase(), {r.getCentreX() - 54.0f, r.getBottom() + 32.0f, 108.0f, 12.0f}, 10.0f, DIM);
    }

    /* ---- ENVELOPES: both decays over the same time, drawn as they fall */
    frame(g, {EG_X, BY, EG_W, BH}, "ENVELOPES", CY);
    {
        const juce::Rectangle<float> area(EG_X + 24.0f, BY + 28.0f, 400.0f, 124.0f);
        g.setColour(juce::Colour(0xfffbf8f3).withAlpha(0.82f));
        g.fillRoundedRectangle(area, 4.0f);
        g.setColour(DIM.withAlpha(0.28f));
        g.drawRoundedRectangle(area, 4.0f, 1.0f);
        const float d1 = decayMs(P(P_EG1_DEC)), d2 = decayMs(P(P_EG2_DEC));
        const float span = juce::jmax(d1, d2) * 1.15f;
        for (int k = 0; k < 2; k++) {
            const float d = k ? d2 : d1;
            const juce::Colour col = k ? PU : CY;
            juce::Path c;
            for (int i = 0; i <= 120; i++) {
                const float t = span * (float)i / 120.0f;
                const float lv = std::exp(-6.9f * t / d);
                const auto pt = juce::Point<float>(area.getX() + area.getWidth() * (float)i / 120.0f, area.getBottom() - 4.0f - (area.getHeight() - 12.0f) * lv);
                if (i == 0) c.startNewSubPath(area.getX(), area.getBottom() - 4.0f), c.lineTo(pt);
                else c.lineTo(pt);
            }
            glowStroke(g, c, col, 1.6f);
            const float ex = area.getX() + area.getWidth() * d / span;
            g.setColour(col);
            g.fillEllipse(juce::Rectangle<float>(8.0f, 8.0f).withCentre({ex, area.getBottom() - 6.0f}));
            box(g, rect(H_EG, k), col, false, over(H_EG, k));
            char vb[32];
            paramText(k ? P_EG2_DEC : P_EG1_DEC, P(k ? P_EG2_DEC : P_EG1_DEC), vb, sizeof vb);
            dotText(g, (k ? "EG2 " : "EG1 ") + juce::String(vb).toUpperCase(), rect(H_EG, k).reduced(8.0f), 11.0f, col);
        }
        segKnob(g, rect(H_TRIGMIX), knobPos(P_TRIGMIX, P(P_TRIGMIX)), -2.4f, 2.4f, false, CY);
        dotText(g, "TRIG MIX", rect(H_TRIGMIX).withY(rect(H_TRIGMIX).getBottom() + 12.0f).withHeight(12.0f).expanded(30.0f, 0.0f), 10.0f, CY);
    }

    /* ---- CABLES: what is patched */
    frame(g, {CAB_X, BY, CAB_W, BH}, "CABLES", CY);
    {
        auto cab = proc.cables();
        int n = 0;
        for (auto &c : cab)
            if (c.out >= 0 && c.in >= 0 && n < 7) {
                const float ry = BY + 26.0f + (float)n * 24.0f;
                dotText(g, juce::String(OUT_NAME[c.out]).toUpperCase(), {CAB_X + 20.0f, ry, 190.0f, 14.0f}, 11.0f, CY, juce::Justification::centredLeft);
                dotText(g, ">", {CAB_X + 214.0f, ry, 20.0f, 14.0f}, 11.0f, DIM);
                dotText(g, juce::String(IN_NAME[c.in]).toUpperCase(), {CAB_X + 240.0f, ry, 210.0f, 14.0f}, 11.0f, CY, juce::Justification::centredLeft);
                n++;
            }
        if (n == 0) dotText(g, "NO CABLES - PATCH ON THE PANEL", {CAB_X + 20.0f, BY + 90.0f, CAB_W - 40.0f, 14.0f}, 11.0f, DIM);
    }
}
} // namespace hwui
