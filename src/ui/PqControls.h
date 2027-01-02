/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) / HOLZWEGpq */
/* Tactile hardware-inspired controls for HOLZWEGpq's bright pastel-silver main panel:
 *   - PqMiniKey      : compact ceramic-cream key with larger legible label & pastel lit states
 *   - PqGroove7Switch: 7-position instant switch (-400, -200, -100, 0, +100, +200, +400 %)
 *   - PqMultiSlider  : 16-step swipeable pitch & gate multi-slider + live Groove/Firework/Slice dots
 *                      + direct 16-step Volca Active Step / Selection strip (left-swipe = Active, Shift/Right-swipe = Select)
 *   - PqMatrix4x4    : 4x4 illuminated LED button matrix multiplexed across STEP / ACTV / LEN / PAT / SNAP / REC / SHIFT */
#pragma once
#include "../PluginProcessor.h"
#include "Look.h"
#include <cmath>
#include <functional>

namespace pq
{
struct SharedUiState {
    int matrixMode = 0;          /* 0=STEP, 1=ACTV, 2=LEN, 3=PAT, 4=SNAP, 5=REC, 6=SHIFT */
    int editSection = 0;         /* 0=A (steps 0..15), 1=B (steps 16..31) */
    int editTrack = 0;           /* 0=SEQ1, 1=SEQ2 */
    bool saveArmed = false;      /* tap SAVE then a 4x4 PAT/SNAP pad to instant-save */
    uint32_t selMask = 0x000Fu;  /* selected steps for sequence-only Edit / Copy / Paste */
};

/* Compact ceramic-cream key with high-legibility label */
class PqMiniKey : public juce::Component
{
public:
    PqMiniKey(juce::String label, juce::Colour accentCol, std::function<void()> click,
              std::function<bool()> litFn = nullptr, std::function<juce::String()> dynText = nullptr)
        : text(std::move(label)), accent(accentCol), onClick(std::move(click)),
          isLit(std::move(litFn)), textFn(std::move(dynText))
    {
        setRepaintsOnMouseActivity(true);
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(1.2f);
        const bool lit = isLit ? isLit() : false;
        const bool hov = isMouseOver();
        g.setColour(Colour(0xff6b625b).withAlpha(0.18f));
        g.fillRoundedRectangle(r.translated(0.5f, 1.1f), 3.5f);
        if (lit) {
            g.setGradientFill(ColourGradient(accent.brighter(0.14f), r.getX(), r.getY(),
                                             accent.darker(0.06f), r.getX(), r.getBottom(), false));
        } else {
            g.setGradientFill(ColourGradient(Colour(hov ? 0xfffbf8f3 : 0xfff4efe8), r.getX(), r.getY(),
                                             Colour(0xffe5ded4), r.getX(), r.getBottom(), false));
        }
        g.fillRoundedRectangle(r, 3.5f);
        g.setColour(lit ? accent.darker(0.32f) : Colour(0xffa79d93).withAlpha(0.90f));
        g.drawRoundedRectangle(r, 3.5f, 1.0f);
        const String shown = textFn ? textFn() : text;
        g.setColour(lit ? Colour(0xff231e1c) : Colour(0xff312a26));
        g.setFont(rvui::font(rvui::Face::label, juce::jlimit(11.5f, 14.5f, r.getHeight() * 0.62f)));
        g.drawFittedText(shown, r.reduced(2.5f, 0.5f).toNearestInt(), Justification::centred, 1, 0.80f);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() && onRightClick) { onRightClick(); repaint(); return; }
        if (!e.mods.isPopupMenu() && onClick) { onClick(); repaint(); }
    }
    std::function<void()> onRightClick;
    juce::String text;
    juce::Colour accent;
    std::function<void()> onClick;
    std::function<bool()> isLit;
    std::function<juce::String()> textFn;
};

/* 7-position instant switch for Groove Depth (-400, -200, -100, 0, +100, +200, +400 %) */
class PqGroove7Switch : public juce::Component
{
public:
    PqGroove7Switch(HolzwegProcessor &p, std::function<void(int)> onTouch)
        : proc(p), touchParam(std::move(onTouch))
    {
        setRepaintsOnMouseActivity(true);
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(Colour(0xffe7e0d7));
        g.fillRoundedRectangle(b, 4.0f);
        g.setColour(Colour(0xffab9f94));
        g.drawRoundedRectangle(b, 4.0f, 1.0f);

        const int cur = proc.value(hw::P_GROOVE_DEPTH);
        const float cw = b.getWidth() / (float)hw::NGROOVE_PRESET;
        static const char *const LBL[hw::NGROOVE_PRESET] = {"-400", "-200", "-100", "0%", "+100", "+200", "+400"};
        for (int i = 0; i < hw::NGROOVE_PRESET; i++) {
            auto r = Rectangle<float>(b.getX() + (float)i * cw, b.getY(), cw, b.getHeight()).reduced(1.4f);
            const bool active = cur == hw::GROOVE_DEPTH_PRESETS[i];
            if (active) {
                const Colour c = i == 3 ? Colour(0xffd7cec3) : (i < 3 ? Colour(0xff92d4bc) : Colour(0xfff0a79a));
                g.setColour(c);
                g.fillRoundedRectangle(r, 3.0f);
                g.setColour(Colour(0xff231e1c));
            } else {
                g.setColour(Colour(0xfff7f3ed));
                g.fillRoundedRectangle(r, 3.0f);
                g.setColour(Colour(0xff423a35));
            }
            g.setFont(rvui::font(rvui::Face::label, 12.5f));
            g.drawFittedText(LBL[i], r.toNearestInt(), Justification::centred, 1, 0.85f);
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        const int idx = juce::jlimit(0, hw::NGROOVE_PRESET - 1, (int)(e.position.x / (float)getWidth() * (float)hw::NGROOVE_PRESET));
        proc.setGrooveDepthPreset(idx);
        if (touchParam) touchParam(hw::P_GROOVE_DEPTH);
        repaint();
    }
private:
    HolzwegProcessor &proc;
    std::function<void(int)> touchParam;
};

/* Compact 16-step swipeable pitch & gate multi-slider + live Groove/Firework/Slice dots + Active/Select strip */
class PqMultiSlider : public juce::Component
{
public:
    PqMultiSlider(HolzwegProcessor &p, SharedUiState &st) : proc(p), state(st) {}

    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto full = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(Colour(0xfff5f0e9));
        g.fillRoundedRectangle(full, 5.0f);
        g.setColour(Colour(0xffa79d93));
        g.drawRoundedRectangle(full, 5.0f, 1.2f);

        const float padX = 5.0f;
        const float innerW = full.getWidth() - padX * 2.0f;
        const float colW = innerW / 16.0f;
        const Rectangle<float> dotBand(full.getX() + padX, full.getY() + 3.0f, innerW, 17.0f);
        const Rectangle<float> gateBand(full.getX() + padX, dotBand.getBottom() + 2.0f, innerW, 15.0f);
        const Rectangle<float> actBand(full.getX() + padX, full.getBottom() - 21.0f, innerW, 17.0f);
        const Rectangle<float> barBand(full.getX() + padX, gateBand.getBottom() + 3.0f, innerW, actBand.getY() - gateBand.getBottom() - 6.0f);

        const hw::Seq32 m = proc.seq32Shown();
        const int tr = state.editTrack ? 1 : 0;
        const int secOfs = state.editSection ? 16 : 0;
        const int playSlot = proc.playHead32[tr].load();
        const int split = juce::jlimit(1, 31, proc.value(hw::P_AB_SPLIT));
        const int stepLen = juce::jlimit(1, 32, proc.value(hw::P_STEP_LEN));
        const int activeLen = state.editSection == 0 ? std::min(stepLen, split) : std::min(stepLen, 32 - split);
        const bool isRunning = proc.value(hw::P_RUN) != 0 || proc.led[3].load() > 0.5f;

        /* Top mini timeline: Groove & Transformed Firework/Slice event dots + live phase cursor */
        g.setColour(Colour(0xffe9e2d8));
        g.fillRoundedRectangle(dotBand, 2.5f);
        const int grv = juce::jlimit(0, hw::NGROOVE - 1, proc.value(hw::P_GROOVE));
        const float gDepth = (float)proc.value(hw::P_GROOVE_DEPTH);
        const float gOv = proc.value(hw::P_GROOVE_OVERLAP) * 0.001f;
        const hw::GrooveBank gb = proc.grooveBankShown();
        int actSlots[hw::NSTEP32];
        const int actCount = m.collectActiveSlots(secOfs, std::max(1, activeLen), actSlots);
        float gPh[32];
        hw::computeGroovePhases(grv, actCount, gDepth, gOv, gPh, &gb);
        for (int k = 0; k < actCount; k++) {
            const float x = dotBand.getX() + gPh[k] * dotBand.getWidth();
            g.setColour(Colour((k & 3) == 0 ? 0xff978d82 : 0xffc4bbb0));
            g.drawVerticalLine((int)std::lround(x), dotBand.getY() + 2.0f, dotBand.getBottom() - 2.0f);
        }
        const hw::TransformedTrack tt = proc.xformShown(tr);
        for (int i = 0; i < tt.count; i++) {
            const float x = dotBand.getX() + tt.ev[i].phase * dotBand.getWidth();
            const float yNorm = juce::jlimit(0.0f, 1.0f, 0.5f - tt.ev[i].volts * 0.14f);
            const float y = dotBand.getY() + 3.0f + yNorm * (dotBand.getHeight() - 6.0f);
            const Colour dc = tt.ev[i].layer ? Colour(0xffd47264) : Colour(0xff2c8c72);
            g.setColour(dc.withAlpha(0.22f));
            g.fillEllipse(x - 3.8f, y - 3.8f, 7.6f, 7.6f);
            g.setColour(dc);
            g.fillEllipse(x - 2.4f, y - 2.4f, 4.8f, 4.8f);
        }
        if (isRunning && proc.activeSection.load() == state.editSection) {
            const float cx = dotBand.getX() + proc.sectionPhase.load() * dotBand.getWidth();
            g.setColour(Colour(0xff3d3530).withAlpha(0.75f));
            g.drawVerticalLine((int)std::lround(cx), dotBand.getY(), dotBand.getBottom());
        }

        /* Center zero line in pitch multi-slider */
        const float midY = barBand.getCentreY();
        g.setColour(Colour(0xffbfb5aa));
        g.drawHorizontalLine((int)std::lround(midY), barBand.getX(), barBand.getRight());

        /* 16 steps: Gate + Pitch + Volca Active/Select strip */
        const Colour barCol = tr == 0 ? Colour(0xff6ec4a7) : Colour(0xffe99587);
        const Colour barEdge = tr == 0 ? Colour(0xff358c71) : Colour(0xffc46658);
        for (int i = 0; i < 16; i++) {
            const int slot = (secOfs + i) & 31;
            const bool inLen = i < activeLen;
            const bool isAct = m.activeAt(slot);
            const bool isSel = ((state.selMask >> slot) & 1u) != 0u;
            const bool gateOn = m.gateAt(tr, slot);
            const bool isPlay = isRunning && (playSlot == slot);
            const float x0 = full.getX() + padX + (float)i * colW;
            const float visAlpha = (inLen && isAct) ? 1.0f : 0.36f;

            /* Gate pad */
            auto gr = Rectangle<float>(x0 + 1.5f, gateBand.getY(), colW - 3.0f, gateBand.getHeight());
            g.setColour(isPlay ? Colour(0xffe9c286) : (gateOn ? barCol.withAlpha(0.95f * visAlpha) : Colour(inLen ? 0xffe4ddd4 : 0xffece6de)));
            g.fillRoundedRectangle(gr, 2.0f);
            g.setColour(gateOn ? barEdge.withAlpha(0.55f * visAlpha) : Colour((i & 3) == 0 ? 0xffb3a99e : 0xffcfc6bc));
            g.drawRoundedRectangle(gr, 2.0f, 0.8f);

            /* Pitch bar */
            auto br = Rectangle<float>(x0 + 2.0f, barBand.getY(), colW - 4.0f, barBand.getHeight());
            g.setColour(Colour((inLen && isAct) ? ((i & 3) == 0 ? 0xffeae3da : 0xfff0eae2) : 0xffe2dbd1));
            g.fillRoundedRectangle(br, 2.0f);

            const float norm = juce::jlimit(-1.0f, 1.0f, (float)m.cv[tr][slot] * 0.001f);
            const float yVal = midY - norm * (barBand.getHeight() * 0.45f);
            const float top = std::min(midY, yVal);
            const float h = std::max(2.5f, std::fabs(yVal - midY));
            g.setColour(barCol.withAlpha((gateOn ? 0.94f : 0.34f) * visAlpha));
            g.fillRoundedRectangle(Rectangle<float>(br.getX() + 1.0f, top, br.getWidth() - 2.0f, h), 1.5f);

            if (isPlay) {
                g.setColour(Colour(0xffc9893d).withAlpha(0.85f));
                g.drawRoundedRectangle(br, 2.0f, 1.4f);
            } else if (isSel) {
                g.setColour(Colour(0xffd07a45).withAlpha(0.75f));
                g.drawRoundedRectangle(br, 2.0f, 1.2f);
            }

            /* Bottom strip: Volca Active Step (fill) + Selection highlight (bold coral-amber border) */
            auto ar = Rectangle<float>(x0 + 1.5f, actBand.getY(), colW - 3.0f, actBand.getHeight());
            g.setColour(isAct ? (isSel ? Colour(0xfff1c98d) : Colour(0xffcfe7dd)) : Colour(0xffe1dad1));
            g.fillRoundedRectangle(ar, 2.5f);
            g.setColour(isSel ? Colour(0xffc96348) : (isAct ? Colour(0xff5a9d86) : Colour(0xffb5aba0)));
            g.drawRoundedRectangle(ar, 2.5f, isSel ? 1.6f : 0.8f);
            g.setColour(isAct ? Colour(0xff2c2522) : Colour(0xff9c9288));
            g.setFont(rvui::font(rvui::Face::label, 10.5f));
            g.drawFittedText(String(slot + 1), ar.toNearestInt(), Justification::centred, 1, 0.85f);
        }
    }

    void mouseDown(const juce::MouseEvent &e) override
    {
        const float h = (float)getHeight();
        const float gateBottom = 38.0f;
        const float actTop = h - 24.0f;
        const int col = colAt(e.position.x);
        const int slot = ((state.editSection ? 16 : 0) + col) & 31;
        const int tr = state.editTrack ? 1 : 0;
        const hw::Seq32 m = proc.seq32Shown();

        if (e.position.y >= actTop) {
            if (e.mods.isPopupMenu() || e.mods.isShiftDown()) {
                /* Paint Selection mask (selMask) for sequence-only Edit / Copy / Paste */
                dragMode = 3;
                swipeVal = ((state.selMask >> slot) & 1u) ? 0 : 1;
            } else {
                /* Paint Volca Active Step ON/OFF */
                dragMode = 2;
                swipeVal = m.activeAt(slot) ? 0 : 1;
            }
        } else if (e.mods.isPopupMenu()) {
            return;
        } else if (e.position.y < gateBottom) {
            dragMode = 1; /* Gate swipe */
            swipeVal = m.gateAt(tr, slot) ? 0 : 1;
        } else {
            dragMode = 0; /* Pitch swipe */
        }
        applyAt(e.position);
    }

    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (dragMode < 0) return;
        applyAt(e.position);
    }

    void mouseUp(const juce::MouseEvent &) override { dragMode = -1; }

    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        const int col = colAt(e.position.x);
        const int slot = ((state.editSection ? 16 : 0) + col) & 31;
        const int tr = state.editTrack ? 1 : 0;
        if (e.position.y >= (float)getHeight() - 24.0f) {
            /* Double-click Active/Select bar: solo-select this step or reset all active */
            state.selMask = (1u << slot);
        } else {
            proc.setCell32(hw::Engine::CELL_CV, tr, slot, 0);
            if (proc.value(hw::P_AB_MODE) == 0) proc.setValue(hw::P_AB_MODE, 1);
        }
        repaint();
    }

private:
    int colAt(float x) const
    {
        const float padX = 5.0f;
        const float innerW = std::max(1.0f, (float)getWidth() - padX * 2.0f);
        return juce::jlimit(0, 15, (int)std::floor((x - padX) / innerW * 16.0f));
    }

    void applyAt(juce::Point<float> pos)
    {
        const int col = colAt(pos.x);
        const int slot = ((state.editSection ? 16 : 0) + col) & 31;
        const int tr = state.editTrack ? 1 : 0;
        if (dragMode == 3) {
            const uint32_t bit = 1u << slot;
            if (swipeVal) state.selMask |= bit;
            else state.selMask &= ~bit;
        } else if (dragMode == 2) {
            proc.setActiveStep(slot, swipeVal != 0);
        } else if (dragMode == 1) {
            if (proc.value(hw::P_AB_MODE) == 0) proc.setValue(hw::P_AB_MODE, 1);
            proc.setCell32(hw::Engine::CELL_BIT, tr, slot, swipeVal);
        } else if (dragMode == 0) {
            if (proc.value(hw::P_AB_MODE) == 0) proc.setValue(hw::P_AB_MODE, 1);
            const float topY = 40.0f;
            const float botY = (float)getHeight() - 25.0f;
            const float h = std::max(10.0f, botY - topY);
            const float t = juce::jlimit(0.0f, 1.0f, 1.0f - (pos.y - topY) / h);
            const int cv = (int)std::lround(t * 2000.0f) - 1000;
            proc.setCell32(hw::Engine::CELL_CV, tr, slot, cv);
        }
        repaint();
    }

    HolzwegProcessor &proc;
    SharedUiState &state;
    int dragMode = -1; /* 0=pitch, 1=gate, 2=active, 3=select */
    int swipeVal = 1;
};

/* 4x4 Illuminated LED Button Matrix multiplexed across STEP / ACTV / LEN / PAT / SNAP / REC / SHIFT */
class PqMatrix4x4 : public juce::Component
{
public:
    PqMatrix4x4(HolzwegProcessor &p, SharedUiState &st, std::function<void(const juce::String &)> sayFn)
        : proc(p), state(st), say(std::move(sayFn)) {}

    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(Colour(0xffece6de));
        g.fillRoundedRectangle(b, 5.0f);
        g.setColour(Colour(0xffa79d93));
        g.drawRoundedRectangle(b, 5.0f, 1.2f);

        const float pad = 4.0f;
        const float cw = (b.getWidth() - pad * 2.0f) / 4.0f;
        const float ch = (b.getHeight() - pad * 2.0f) / 4.0f;
        const hw::Seq32 m = proc.seq32Shown();
        const int tr = state.editTrack ? 1 : 0;
        const int secOfs = state.editSection ? 16 : 0;
        const int playSlot = proc.playHead32[tr].load();
        const bool running = proc.value(hw::P_RUN) != 0 || proc.led[3].load() > 0.5f;

        static const char *const REC_LBL[16] = {
            "REC", "TRK", "FRZ", "BAKE", "Q 0%", "Q 50", "Q100", "A>B",
            "B>A", "CLRA", "CLRB", "CLAL", "A ON", "1:1", "2:1", "3:1"
        };
        static const char *const SHF_LBL[16] = {
            "<<-1", "+1>>", "0.5x", "2.0x", "SH 1", "SH 2", "RSWP", "P<>R",
            "STUT", "5v7!", "SLIC", "RUBR", "CMB1", "CMB2", "CMB3", "RSTW"
        };

        for (int idx = 0; idx < 16; idx++) {
            const int r = idx / 4, c = idx % 4;
            auto cell = Rectangle<float>(b.getX() + pad + (float)c * cw, b.getY() + pad + (float)r * ch, cw, ch).reduced(2.0f);
            Colour ledCol(0xfff8f4ee);
            bool bright = false;
            bool isSel = false;
            String lbl = String(idx + 1);

            switch (state.matrixMode) {
            case 0: { /* STEP: Mint Green (SEQ1) / Salmon Pink (SEQ2) */
                const int slot = (secOfs + idx) & 31;
                const bool on = m.gateAt(tr, slot);
                const bool isPlay = running && playSlot == slot;
                isSel = ((state.selMask >> slot) & 1u) != 0u;
                if (isPlay) { ledCol = Colour(0xfff2cf94); bright = true; }
                else if (on) { ledCol = tr ? Colour(0xfff0a79a) : Colour(0xff92d6be); bright = true; }
                else if (m.lockAt(tr, slot)) { ledCol = Colour(0xffe6dbc8); }
                if (!m.activeAt(slot)) ledCol = ledCol.interpolatedWith(Colour(0xffded7cd), 0.55f);
                break;
            }
            case 1: { /* ACTV: Korg Volca Sample Active Step mode (hardware 4x4 workflow!) */
                const int slot = (secOfs + idx) & 31;
                const bool act = m.activeAt(slot);
                const bool isPlay = running && playSlot == slot;
                isSel = ((state.selMask >> slot) & 1u) != 0u;
                if (isPlay) { ledCol = Colour(0xfff2cf94); bright = true; }
                else if (act) { ledCol = Colour(0xff98d6b8); bright = true; }
                else { ledCol = Colour(0xffe5ded5); }
                lbl = act ? ("A" + String(slot + 1)) : ("-" + String(slot + 1));
                break;
            }
            case 2: { /* LEN */
                const int stepLen = proc.value(hw::P_STEP_LEN);
                const int target = (state.editSection ? 16 : 0) + idx + 1;
                if (target <= stepLen) { ledCol = target == stepLen ? Colour(0xff8bc7cf) : Colour(0xffc7e3e6); bright = true; }
                lbl = String(target);
                break;
            }
            case 3: { /* PAT (16 x 4 banks) */
                const bool used = proc.patternUsed(proc.activePatBank, idx);
                const bool cur = proc.activePatSlot == idx;
                if (state.saveArmed) { ledCol = cur ? Colour(0xffeb9b90) : Colour(0xfff4d7d2); bright = cur; }
                else if (cur) { ledCol = Colour(0xff96d6aa); bright = true; }
                else if (used) { ledCol = Colour(0xffcde8d5); }
                lbl = "P" + String(idx + 1);
                break;
            }
            case 4: { /* SNAP (16 x 8 banks) */
                const bool used = proc.snapshotUsed(proc.activeSnapBank, idx);
                const bool cur = proc.activeSnapSlot == idx;
                if (state.saveArmed) { ledCol = cur ? Colour(0xffeb9b90) : Colour(0xfff4d7d2); bright = cur; }
                else if (cur) { ledCol = Colour(0xffedca94); bright = true; }
                else if (used) { ledCol = Colour(0xfff0e2ca); }
                lbl = "S" + String(idx + 1);
                break;
            }
            case 5: { /* REC */
                lbl = REC_LBL[idx];
                if (idx == 0 && proc.value(hw::P_REC)) { ledCol = Colour(0xffee9990); bright = true; }
                else if (idx == 2 && proc.value(hw::P_FREEZE)) { ledCol = Colour(0xff92d6be); bright = true; }
                else ledCol = Colour(0xfff5efe8);
                break;
            }
            case 6: { /* SHIFT live performance & phrase warp pads */
                lbl = SHF_LBL[idx];
                ledCol = (idx == 15) ? Colour(0xfff2dbd7) : Colour(0xffefeaf2);
                if (idx == 6 && proc.value(hw::P_SWAP_MODE) == 1) { ledCol = Colour(0xffcfb8de); bright = true; }
                if (idx == 7 && proc.value(hw::P_SWAP_MODE) == 2) { ledCol = Colour(0xffcfb8de); bright = true; }
                break;
            }
            default: break;
            }

            g.setColour(ledCol);
            g.fillRoundedRectangle(cell, 3.5f);
            g.setColour(isSel ? Colour(0xffc96348) : (bright ? ledCol.darker(0.32f) : Colour(0xffbdb3a8)));
            g.drawRoundedRectangle(cell, 3.5f, isSel ? 2.0f : 1.0f);
            g.setColour(bright ? Colour(0xff231e1c) : Colour(0xff423a35));
            g.setFont(rvui::font(rvui::Face::label, 13.0f));
            g.drawFittedText(lbl, cell.reduced(1.5f).toNearestInt(), Justification::centred, 1, 0.80f);
        }
    }

    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() && state.matrixMode != 3 && state.matrixMode != 4 &&
            state.matrixMode != 0 && state.matrixMode != 1) return;
        const int idx = padAt(e.position);
        const bool altSave = e.mods.isPopupMenu() || e.mods.isShiftDown() || state.saveArmed;
        if (state.matrixMode == 0 || state.matrixMode == 1) {
            const int tr = state.editTrack ? 1 : 0;
            const int slot = ((state.editSection ? 16 : 0) + idx) & 31;
            const hw::Seq32 m = proc.seq32Shown();
            if (e.mods.isShiftDown() || e.mods.isPopupMenu()) {
                /* Shift/Right-swipe paints selection mask for Copy/Paste/Edit */
                swipeKind = 2;
                swipeVal = ((state.selMask >> slot) & 1u) ? 0 : 1;
                if (swipeVal) state.selMask |= (1u << slot);
                else state.selMask &= ~(1u << slot);
            } else if (state.matrixMode == 1) {
                /* ACTV mode: Volca Sample Active Step toggle/swipe */
                swipeKind = 1;
                swipeVal = m.activeAt(slot) ? 0 : 1;
                proc.setActiveStep(slot, swipeVal != 0);
            } else {
                /* STEP mode: Gate toggle/swipe */
                if (proc.value(hw::P_AB_MODE) == 0) proc.setValue(hw::P_AB_MODE, 1);
                swipeKind = 0;
                swipeVal = m.gateAt(tr, slot) ? 0 : 1;
                proc.setCell32(hw::Engine::CELL_BIT, tr, slot, swipeVal);
            }
            repaint();
            return;
        }
        swipeKind = -1;
        handlePad(idx, altSave);
        repaint();
    }

    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (swipeKind < 0) return;
        const int idx = padAt(e.position);
        const int tr = state.editTrack ? 1 : 0;
        const int slot = ((state.editSection ? 16 : 0) + idx) & 31;
        if (swipeKind == 2) {
            if (swipeVal) state.selMask |= (1u << slot);
            else state.selMask &= ~(1u << slot);
        } else if (swipeKind == 1) {
            proc.setActiveStep(slot, swipeVal != 0);
        } else if (swipeKind == 0) {
            proc.setCell32(hw::Engine::CELL_BIT, tr, slot, swipeVal);
        }
        repaint();
    }

    void mouseUp(const juce::MouseEvent &) override { swipeKind = -1; }

private:
    int padAt(juce::Point<float> p) const
    {
        const int c = juce::jlimit(0, 3, (int)(p.x / std::max(1.0f, (float)getWidth()) * 4.0f));
        const int r = juce::jlimit(0, 3, (int)(p.y / std::max(1.0f, (float)getHeight()) * 4.0f));
        return r * 4 + c;
    }

    void handlePad(int idx, bool saveAction)
    {
        switch (state.matrixMode) {
        case 2: { /* LEN */
            if (proc.value(hw::P_AB_MODE) == 0) proc.setValue(hw::P_AB_MODE, 1);
            const int target = (state.editSection ? 16 : 0) + idx + 1;
            proc.setValue(hw::P_STEP_LEN, target);
            if (say) say("STEP LEN " + juce::String(target));
            break;
        }
        case 3: { /* PAT */
            if (saveAction) {
                proc.savePattern(proc.activePatBank, idx);
                state.saveArmed = false;
                if (say) say("SAVED PAT B" + juce::String(proc.activePatBank + 1) + "-" + juce::String(idx + 1));
            } else {
                if (proc.loadPattern(proc.activePatBank, idx)) {
                    if (say) say("LOAD PAT B" + juce::String(proc.activePatBank + 1) + "-" + juce::String(idx + 1));
                } else {
                    if (say) say("EMPTY PAT (SAVE + PAD)");
                }
            }
            break;
        }
        case 4: { /* SNAP */
            if (saveAction) {
                proc.saveSnapshot(proc.activeSnapBank, idx);
                state.saveArmed = false;
                if (say) say("SAVED SNAP B" + juce::String(proc.activeSnapBank + 1) + "-" + juce::String(idx + 1));
            } else {
                if (proc.loadSnapshot(proc.activeSnapBank, idx)) {
                    if (say) say("LOAD SNAP B" + juce::String(proc.activeSnapBank + 1) + "-" + juce::String(idx + 1));
                } else {
                    if (say) say("EMPTY SNAP (SAVE + PAD)");
                }
            }
            break;
        }
        case 5: { /* REC utilities */
            if (proc.value(hw::P_AB_MODE) == 0) proc.setValue(hw::P_AB_MODE, 1);
            switch (idx) {
            case 0: proc.setValue(hw::P_REC, proc.value(hw::P_REC) ? 0 : 1); break;
            case 1: state.editTrack ^= 1; proc.setRecTrack(state.editTrack); break;
            case 2: proc.setValue(hw::P_FREEZE, proc.value(hw::P_FREEZE) ? 0 : 1); break;
            case 3: proc.freezeTransformToSeq32(); if (say) say("FROZE XFORM TO SEQ32"); break;
            case 4: proc.setValue(hw::P_QUANT_AMT, 0); if (say) say("QUANT 0% (RAW)"); break;
            case 5: proc.setValue(hw::P_QUANT_AMT, 500); if (say) say("QUANT 50%"); break;
            case 6: proc.setValue(hw::P_QUANT_AMT, 1000); if (say) say("QUANT 100%"); break;
            case 7: { /* Copy A -> B */
                const hw::Seq32 m = proc.seq32Shown();
                const int tr = state.editTrack ? 1 : 0;
                for (int i = 0; i < 16; i++) {
                    proc.setCell32(hw::Engine::CELL_BIT, tr, 16 + i, m.gateAt(tr, i) ? 1 : 0);
                    proc.setCell32(hw::Engine::CELL_CV, tr, 16 + i, m.cv[tr][i]);
                    proc.setCell32(hw::Engine::CELL_MICRO, tr, 16 + i, m.micro[tr][i]);
                }
                if (say) say("COPIED A -> B");
                break;
            }
            case 8: { /* Copy B -> A */
                const hw::Seq32 m = proc.seq32Shown();
                const int tr = state.editTrack ? 1 : 0;
                for (int i = 0; i < 16; i++) {
                    proc.setCell32(hw::Engine::CELL_BIT, tr, i, m.gateAt(tr, 16 + i) ? 1 : 0);
                    proc.setCell32(hw::Engine::CELL_CV, tr, i, m.cv[tr][16 + i]);
                    proc.setCell32(hw::Engine::CELL_MICRO, tr, i, m.micro[tr][16 + i]);
                }
                if (say) say("COPIED B -> A");
                break;
            }
            case 9: for (int i = 0; i < 16; i++) proc.setCell32(hw::Engine::CELL_BIT, state.editTrack, i, 0); if (say) say("CLEARED A"); break;
            case 10: for (int i = 16; i < 32; i++) proc.setCell32(hw::Engine::CELL_BIT, state.editTrack, i, 0); if (say) say("CLEARED B"); break;
            case 11: proc.button(hw::Engine::B_CLEAR); if (say) say("CLEARED ALL"); break;
            case 12: proc.setValue(hw::P_AB_RATIO, 0); break;
            case 13: proc.setValue(hw::P_AB_RATIO, 1); break;
            case 14: proc.setValue(hw::P_AB_RATIO, 2); break;
            case 15: proc.setValue(hw::P_AB_RATIO, 3); break;
            default: break;
            }
            break;
        }
        case 6: { /* SHIFT live performance pads */
            if (proc.value(hw::P_AB_MODE) == 0) proc.setValue(hw::P_AB_MODE, 1);
            switch (idx) {
            case 0: proc.shiftSeq32(-1, -1); if (say) say("SHIFT -1"); break;
            case 1: proc.shiftSeq32(-1, +1); if (say) say("SHIFT +1"); break;
            case 2: proc.setValue(hw::P_TIME_WARP, -100); if (say) say("TIME 0.5x"); break;
            case 3: proc.setValue(hw::P_TIME_WARP, +100); if (say) say("TIME 2.0x"); break;
            case 4: proc.shiftSeq32(0, +1); if (say) say("SHIFT SEQ1"); break;
            case 5: proc.shiftSeq32(1, +1); if (say) say("SHIFT SEQ2"); break;
            case 6: proc.setValue(hw::P_SWAP_MODE, proc.value(hw::P_SWAP_MODE) == 1 ? 0 : 1); break;
            case 7: proc.setValue(hw::P_SWAP_MODE, proc.value(hw::P_SWAP_MODE) == 2 ? 0 : 2); break;
            case 8: proc.setValue(hw::P_SCATTER, proc.value(hw::P_SCATTER) < -200 ? 0 : -320); break;
            case 9: proc.setValue(hw::P_SPLIT_MODE, 9); proc.setValue(hw::P_TORSION, proc.value(hw::P_TORSION) > 500 ? 0 : 680); break;
            case 10: proc.setValue(hw::P_SLICE, proc.value(hw::P_SLICE) > 300 ? 0 : 540); break;
            case 11: proc.setValue(hw::P_TIME_CURVE, proc.value(hw::P_TIME_CURVE) == 0 ? 280 : -proc.value(hw::P_TIME_CURVE)); break;
            case 12: proc.applyCombo(1); if (say) say("COMBO: MAQAM DOTS"); break;
            case 13: proc.applyCombo(2); if (say) say("COMBO: 5v7 FIREWORK"); break;
            case 14: proc.applyCombo(3); if (say) say("COMBO: SHADOW HARP"); break;
            case 15: proc.applyCombo(0); if (say) say("WARP RESET"); break;
            default: break;
            }
            break;
        }
        default: break;
        }
    }

    HolzwegProcessor &proc;
    SharedUiState &state;
    std::function<void(const juce::String &)> say;
    int swipeKind = -1; /* 0=gate, 1=active, 2=select */
    int swipeVal = 1;
};
} // namespace pq
