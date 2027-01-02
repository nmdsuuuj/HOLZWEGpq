/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include <cstdlib>
#include <map>
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "BinaryData.h"
#include "ui/MoogKnob.h"
#include "ui/Keys.h"
#include "../common/SwtdPicture.h"

using namespace rvui;
using namespace hw;
using Panel = HolzwegPanel;

namespace
{
constexpr float PI = 3.14159265f;
constexpr float LG = 1.0f;                      /* (the legends' print factor: one place for all of them) */
inline float deg(float d) { return d * PI / 180.0f; }
/* the panel as on the instrument (measured from its photo): inner width : height = 2.36 : 1, the walnut cheeks either
 * side; everything placed by its fraction of the panel (u across the inner panel, v down) */
constexpr float CHEEK = 36, IW = 2032, PH = 860;
inline float X(float u) { return CHEEK + u * IW; }
inline float Y(float v) { return v * PH; }
/* the light at a point of the panel: the room's dimness there (as paintBackground lays it over the panel), the
 * lamp's direction (it hangs up to the left of the instrument) and how far it is */
inline mknob::Light lightAt(float x, float y)
{
    mknob::Light l;
    const float cx = X(0.36f), cy = Y(0.40f), rad = std::hypot(X(1.02f) - cx, Y(1.1f) - cy);
    const float t = std::hypot(x - cx, y - cy) / rad;
    l.dark = juce::jlimit(0.0f, 0.16f, 0.03f + 0.13f * t);   /* bright studio light on brushed silver panel */
    const float lampX = X(-0.15f), lampY = -700.0f, dx = lampX - x, dy = lampY - y;
    l.lamp = std::atan2(dx, -dy);
    l.dist = juce::jlimit(0.6f, 1.6f, std::hypot(dx, dy) / (PH * 1.4f));
    return l;
}
/* the sizes: the big knobs' skirt, the small knobs, the jacks' nuts, the keys, the bit lights */
constexpr float DB = 94, DS = 36;
/* the silver panel's warm cocoa-charcoal silkscreen ink */
inline const juce::Colour SILK_INK(0xff2e2a27);
inline const juce::Colour SILK_SUB(0xff6f6760);
/* the patch bay's grid as printed: (in: index into In, out: -1 - index into Out) */
const int GRID[8][4] = {
    {I_VCO_VOCT, I_MVCO_SYNC, I_MVCO_VOCT, -1 - O_VCA},
    {I_BLEND, -1 - O_MVCO, -1 - O_NOISE, -1 - O_MIXER},
    {I_VCW_IN, I_FOLD, I_VCW_VCA, -1 - O_EG1},
    {I_VCF_IN, I_CUTOFF, I_VCF_VCA, -1 - O_EG2},
    {I_UMIX1, I_UMIX2, -1 - O_UMIX, I_EG2_TRIG},
    {I_CLOCK1, I_FLIP1, -1 - O_SEQ1CV, -1 - O_SEQ1TRIG},
    {I_CLOCK2, I_FLIP2, -1 - O_SEQ2CV, -1 - O_SEQ2TRIG},
    {I_MIDI, I_TRIGGER, I_RESET, -1 - O_CLOCK},
};
/* every knob: original top-half voice layout gently lifted ~5% to make room for the upgraded sequencer & groove deck */
struct KnobAt {
    int p;
    float u, v;
    bool big;
    const char *name, *lo, *hi;
    int style;          /* big: 0 a ring with a few ticks, 1 a crown of fine ticks; small: 0 plain, 1 arrow to the left, 2 at the end of an arrow, 3 its name beside it */
};
const KnobAt KNOBS[] = {
    /* Top-half original voice sections (preserved skeleton, gently shifted upward) */
    {P_VCO_FREQ, 0.047f, 0.145f, true, "VCO FREQUENCY", "20Hz", "5kHz", 0},
    {P_VCO_EG1, 0.139f, 0.158f, false, "EG1 AMT", "(-)", "(+)", 1},
    {P_VCO_SEQ1, 0.193f, 0.158f, false, "SEQ1 AMT", "", "QTZ", 2},
    {P_FM, 0.163f, 0.272f, false, "MOD\xe2\x86\x92VCO FM AMT", "", "", 0},
    {P_MOD_FREQ, 0.045f, 0.392f, true, "MOD VCO FREQUENCY", "LO", "1.3kHz", 0},
    {P_MOD_EG1, 0.137f, 0.402f, false, "EG1 AMT", "(-)", "(+)", 1},
    {P_MOD_SEQ2, 0.191f, 0.402f, false, "SEQ2 AMT", "", "QTZ", 2},
    {P_VCO_LVL, 0.252f, 0.125f, false, "VCO LVL", "", "", 0},
    {P_NOISE_LVL, 0.295f, 0.198f, false, "NOISE LVL", "", "", 0},
    {P_RING_LVL, 0.251f, 0.272f, false, "RING MOD LVL", "", "", 0},
    {P_NOISE_TONE, 0.295f, 0.348f, false, "NOISE TONE", "", "", 0},
    {P_MOD_LVL, 0.251f, 0.425f, false, "MOD VCO LVL", "", "", 0},
    {P_FOLD, 0.371f, 0.145f, true, "VCW FOLD", "", "", 1},
    {P_VCW_EG1, 0.451f, 0.156f, false, "EG1 / CV AMT", "(-)", "(+)", 1},
    {P_VCW_SEQ1, 0.507f, 0.156f, false, "SEQ1 AMT", "", "", 2},
    {P_BIAS, 0.589f, 0.145f, true, "VCW BIAS", "(-)", "(+)", 1},
    {P_BLEND, 0.681f, 0.145f, true, "BLEND", "VCW", "VCF", 1},
    {P_VOLUME, 0.770f, 0.145f, true, "VOLUME", "", "", 1},
    {P_CUTOFF, 0.371f, 0.392f, true, "VCF CUTOFF", "20Hz", "20kHz", 1},
    {P_VCF_EG1, 0.451f, 0.400f, false, "EG1 / CV AMT", "(-)", "(+)", 1},
    {P_VCF_SEQ2, 0.507f, 0.400f, false, "SEQ2 AMT", "", "", 2},
    {P_RES, 0.590f, 0.392f, true, "RESONANCE", "", "", 1},
    {P_FMODE, 0.681f, 0.392f, true, "FILTER MODE", "LP", "BP", 1},
    {P_UMIX1, 0.772f, 0.392f, true, "U MIX 1 LVL", "", "", 1},

    /* Lower-left: Transport, Tempo, Step Length, Panel Scale Quantizer & AB Loop Ratio */
    {P_TEMPO, 0.112f, 0.626f, true, "TEMPO", "", "", 0},
    {P_STEP_LEN, 0.042f, 0.866f, false, "STEP LEN", "1", "32", 0},
    {P_QUANT, 0.095f, 0.866f, false, "SCALE", "", "", 0},
    {P_AB_RATIO, 0.144f, 0.866f, false, "AB RATIO", "", "", 0},

    /* Center-right Row A (under Mini Multi-Slider + 7-pt Switch + Active Bar): 3D Groove & Elastic Warp */
    {P_GROOVE, 0.378f, 0.776f, false, "GROOVE", "", "", 0},
    {P_GROOVE_DEPTH, 0.427f, 0.776f, false, "DEPTH", "-400", "+400", 0},
    {P_GROOVE_OVERLAP, 0.476f, 0.776f, false, "OVERLAP", "SM", "OV", 0},
    {P_QUANT_AMT, 0.525f, 0.776f, false, "QUANT", "RAW", "GRD", 0},
    {P_TIME_WARP, 0.574f, 0.776f, false, "TIME", ".25x", "4x", 0},
    {P_PITCH_WARP, 0.623f, 0.776f, false, "PITCH", "-400", "+400", 0},

    /* Center-right Row B: Phrase/Story & Firework/Slice */
    {P_SPLIT_MODE, 0.378f, 0.880f, false, "SPLIT", "", "", 0},
    {P_STORY_MODE, 0.427f, 0.880f, false, "STORY", "", "", 0},
    {P_STORY_AMT, 0.476f, 0.880f, false, "STORY AMT", "", "", 0},
    {P_BASS_MELODY, 0.525f, 0.880f, false, "BASS<>MEL", "BS", "ML", 0},
    {P_SCATTER, 0.574f, 0.880f, false, "SCATTER", "ST", "FW", 0},
    {P_TORSION, 0.623f, 0.880f, false, "TORSION", "", "5v7", 0},
    {P_SLICE, 0.666f, 0.880f, false, "SLICE", "", "", 0},

    /* Lower-right: Corrupt, Range, Space & Envelopes (adjacent to Patch Bay) */
    {P_CORRUPT1, 0.700f, 0.576f, false, "CORRUPT 1", "", "", 0},
    {P_CORRUPT2, 0.700f, 0.674f, false, "CORRUPT 2", "", "", 0},
    {P_RANGE1, 0.744f, 0.576f, false, "RANGE 1", "", "", 0},
    {P_RANGE2, 0.744f, 0.674f, false, "RANGE 2", "", "", 0},
    {P_SPACE, 0.785f, 0.576f, false, "SPACE", "", "", 0},
    {P_TRIGMIX, 0.704f, 0.818f, false, "TRIG MIX", "S1", "S2", 0},
    {P_EG1_DEC, 0.758f, 0.778f, false, "EG1 DECAY", "", "", 0},
    {P_EG2_DEC, 0.758f, 0.874f, false, "EG2 DECAY", "", "", 0},
};
/* Section accent colours for lower-deck sequencer / groove / transform / FX knob rings & pointers */
inline juce::Colour sectionAccent(int p)
{
    switch (p) {
    case P_STEP_LEN: case P_QUANT: case P_AB_RATIO:
        return juce::Colour(0xff1e7f8c);           /* Teal: Scale & AB Loop */
    case P_GROOVE: case P_GROOVE_DEPTH: case P_GROOVE_OVERLAP:
        return juce::Colour(0xff228c6c);           /* Mint-Emerald: 3D Groove */
    case P_QUANT_AMT: case P_TIME_WARP: case P_PITCH_WARP:
        return juce::Colour(0xffc27b26);           /* Warm Amber: Elastic Warp */
    case P_SPLIT_MODE: case P_STORY_MODE: case P_STORY_AMT: case P_BASS_MELODY:
        return juce::Colour(0xffc7594c);           /* Terracotta-Salmon: Phrase / Story */
    case P_SCATTER: case P_TORSION: case P_SLICE:
        return juce::Colour(0xff7d58a6);           /* Plum-Lavender: Firework / Slice */
    case P_SPACE:
        return juce::Colour(0xff7d58a6);           /* Plum-Lavender: Space FX */
    case P_CORRUPT1: case P_CORRUPT2: case P_RANGE1: case P_RANGE2:
    case P_TRIGMIX: case P_EG1_DEC: case P_EG2_DEC:
        return juce::Colour(0xff4a7864);           /* Sage-Slate: Seq Mod & Envelopes */
    default:
        return juce::Colour();                     /* Transparent: top-half classic voice knobs */
    }
}
constexpr float U_ORDER = 0.480f, V_ORDER = 0.264f;
/* legacy button/LED anchor references kept for helpers */
constexpr float BU[4] = {0.191f, 0.229f, 0.269f, 0.309f}, BV[3] = {0.696f, 0.775f, 0.860f};
constexpr float LEDU0 = 0.402f, LEDDU = 0.0198f, LEDV1 = 0.690f, LEDV2 = 0.854f;
constexpr float PBU[4] = {0.831f, 0.873f, 0.915f, 0.957f};
constexpr float PBV[8] = {0.129f, 0.232f, 0.333f, 0.436f, 0.538f, 0.641f, 0.745f, 0.848f};

/* muted pastel-vintage patch cable colours */
const juce::uint32 CABLE_COL[] = {0xffd98b7e, 0xffdfc086, 0xff81b5a8, 0xff8ec29c, 0xffdba182, 0xffcfc8be, 0xffb39ac4, 0xff6e6761};

/* NIGHT: the studio dark, one warm desk lamp up to the left of the synth. Its light falls on everything alike - steel,
 * print, knobs, switches, jacks - so they sit in one picture; what glows by itself (the LEDs, the program window) is
 * drawn after it, untouched. lum: how much of the lamp a point of the panel gets (0..1) */
bool nightLook = false;   /* (tried 11.12.2026, not wanted: the calm palette instead) */
inline float lampAt(float x, float y)
{
    const float cx = 600.0f, cy = 330.0f, R = 600.0f;                /* (the pool of light under the shade) */
    const float dx = (x - cx) / R, dy = (y - cy) / (R * 0.82f);
    return juce::jlimit(0.0f, 1.0f, 0.06f + 0.97f * std::exp(-(dx * dx + dy * dy)));
}
/* the bulb's colour (linear), what it does to everything it lights */
constexpr float BULB_R = 1.0f, BULB_G = 0.80f, BULB_B = 0.56f;
/* a part drawn under the bulb: painted, then each pixel multiplied by its warm light */
template <class F> void underBulb(juce::Component &c, juce::Graphics &g, F &&paintIt)
{
    if (!nightLook) { paintIt(g); return; }
    const float sc = juce::jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    juce::Image im = swtd::picture(juce::Image::ARGB, juce::jmax(1, (int)std::ceil((float)c.getWidth() * sc)), juce::jmax(1, (int)std::ceil((float)c.getHeight() * sc)), true);
    {
        juce::Graphics ig(im);
        ig.addTransform(juce::AffineTransform::scale(sc));
        paintIt(ig);
    }
    juce::Image::BitmapData bd(im, juce::Image::BitmapData::readWrite);
    const float kr = std::pow(BULB_R, 1.0f / 2.2f), kg = std::pow(BULB_G, 1.0f / 2.2f), kb = std::pow(BULB_B, 1.0f / 2.2f);
    for (int y = 0; y < bd.height; y++)
        for (int x = 0; x < bd.width; x++) {
            auto *p = (juce::PixelARGB *)bd.getPixelPointer(x, y);
            p->setARGB(p->getAlpha(), (juce::uint8)(p->getRed() * kr), (juce::uint8)(p->getGreen() * kg), (juce::uint8)(p->getBlue() * kb));
        }
    g.drawImage(im, c.getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
}

static bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p != nullptr)
        swtd::MidiLearn::showMenuFor(c, p);   /* MIDI Learn / Forget MIDI, then the host's menu */
    return true;
}

/* ------------------------------------------------------------------------------- a knob --- */
/* a star knob on a parameter: turned as a whole (the rendered knob at its angle); a switch-knob (angles: its printed
 * positions) clicks from one to the next */
class Knob : public juce::Component, public Panel::Live
{
public:
    Knob(Panel &pn, int param, rvart::Tone t, float capD, std::vector<float> positions = {})
        : panel(pn), p(param), tone(t), d(capD), angles(std::move(positions))
    {
        bipolar = PARAMS[p].lo < 0;
    }
    static juce::Rectangle<float> boundsAt(float x, float y, float capD) { const float s = capD + (capD > 60.0f ? 24.0f : 34.0f); return juce::Rectangle<float>(s, s).withCentre({x, y}); }
    juce::Rectangle<float> cap() const { return getLocalBounds().toFloat().withSizeKeepingCentre(d, d); }
    float angleNow() const
    {
        const int v = panel.proc.value(p);
        if (!angles.empty()) return deg(angles[(size_t)juce::jlimit(0, (int)angles.size() - 1, v - PARAMS[p].lo)]);
        const float t = (float)(v - PARAMS[p].lo) / (float)(PARAMS[p].hi - PARAMS[p].lo);
        return deg(-150.0f + 300.0f * t);
    }
    /* the Labyrinth's knobs: big ones fluted with a spun cap, small ones glossy domes (mknob, src/ui/MoogKnob.cpp) */
    void paint(juce::Graphics &g) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        const auto at = getBoundsInParent().toFloat().getCentre();          /* (where it stands on the panel) */
        const auto light = lightAt(at.x, at.y);
        const float ang = angleNow();
        if (d <= 60.0f && accent.getAlpha() > 0) {
            /* Color-coded outer value-sweep ring around lower-deck section knobs */
            const float rr = d * 0.5f + 4.8f;
            juce::Path track;
            track.addCentredArc(c.x, c.y, rr, rr, 0.0f, deg(-150.0f), deg(150.0f), true);
            g.setColour(juce::Colour(0xff4a423c).withAlpha(0.20f));
            g.strokePath(track, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            const float a0 = bipolar ? 0.0f : deg(-150.0f);
            if (std::fabs(ang - a0) > 0.02f) {
                juce::Path arc;
                arc.addCentredArc(c.x, c.y, rr, rr, 0.0f, std::min(a0, ang), std::max(a0, ang), true);
                g.setColour(accent);
                g.strokePath(arc, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            if (bipolar) {
                g.setColour(accent.withAlpha(0.75f));
                g.drawLine(c.x, c.y - rr - 2.6f, c.x, c.y - rr + 1.0f, 1.8f);
            }
        }
        if (d > 60.0f) mknob::drawBig(g, c, d, ang, (juce::uint32)seed, light);
        else mknob::drawSmall(g, c, d, ang, (juce::uint32)seed, light);
        if (d <= 60.0f && accent.getAlpha() > 0) {
            /* Bright color-coded indicator needle on the glossy cap */
            const float r0 = 4.2f, r1 = d * 0.5f - 2.2f;
            const float sx = std::sin(ang), cy = -std::cos(ang);
            g.setColour(juce::Colours::black.withAlpha(0.45f));
            g.drawLine(c.x + sx * r0, c.y + cy * r0, c.x + sx * r1, c.y + cy * r1, 4.0f);
            g.setColour(accent.interpolatedWith(juce::Colours::white, 0.36f));
            g.drawLine(c.x + sx * r0, c.y + cy * r0, c.x + sx * r1, c.y + cy * r1, 2.4f);
        }
    }
    void poll() override
    {
        int v = panel.proc.value(p);
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = e.mods.isPopupMenu();
        if (rightClick && p == P_SPACE) { spaceMenu(); return; }
        if (rightClick && p == P_GROOVE) { panel.grooveMenu(getScreenBounds()); return; }
        if (hostMenu(*this, e, panel.proc.param(p)))
            return;
        startY = e.position.y;
        startV = panel.proc.value(p);
        swtd::gestureBegin(panel.proc.param(p));
        panel.touch(p);
    }
    /* SPACE's own menu: the room's size and its colour (no predelay in any of them), then the host's menu */
    void spaceMenu()
    {
        using namespace juce;
        auto choice = [this](int q, const char *const names[], const char *const notes[]) {
            PopupMenu m;
            for (int i = 0; i < 3; i++)
                m.addItem(String(names[i]) + "   " + notes[i], true, panel.proc.value(q) == i, [this, q, i] {
                    auto *pp = panel.proc.param(q);
                    swtd::gestureBegin(pp);
                    pp->setValueNotifyingHost(pp->convertTo0to1((float)i));
                    swtd::gestureEnd(pp);
                    panel.say(String(PARAMS[q].name) + ": " + PARAMS[q].choice[i]);
                });
            return m;
        };
        static const char *const RN[] = {"ROOM", "HALL", "SPACE"}, *const RD[] = {"(small and close)", "(the default)", "(huge, a long tail)"};
        static const char *const TN[] = {"DARK", "WARM", "BRIGHT"}, *const TD[] = {"(soft highs)", "(the default)", "(more air)"};
        PopupMenu m;
        m.addSectionHeader("SPACE");
        m.addSubMenu("Room: " + String(RN[panel.proc.value(P_SPACE_ROOM)]), choice(P_SPACE_ROOM, RN, RD));
        m.addSubMenu("Colour: " + String(TN[panel.proc.value(P_SPACE_TONE)]), choice(P_SPACE_TONE, TN, TD));
        if (auto *ed = findParentComponentOfClass<AudioProcessorEditor>())
            if (auto *ctx = ed->getHostContext())
                if (auto hm = ctx->getContextMenuForParameter(panel.proc.param(p))) {
                    m.addSeparator();
                    m.addSubMenu("Host (MIDI learn ...)", hm->getEquivalentPopupMenu());
                }
        if (isShowing()) m.showMenuAsync(PopupMenu::Options().withTargetComponent(this));
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu())
            return;
        float dy = startY - e.position.y;
        const int lo = PARAMS[p].lo, hi = PARAMS[p].hi, range = hi - lo;
        float px = juce::jlimit(0.22f, 22.0f, 240.0f / (float)juce::jmax(1, range)) * (e.mods.isShiftDown() ? 4.0f : 1.0f);
        rvart::setFastRender(true);
        set(juce::jlimit(lo, hi, startV + (int)std::lround(dy / px)));
        panel.touch(p);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (rightClick) { rightClick = false; return; }
        swtd::gestureEnd(panel.proc.param(p));
        rvart::setFastRender(false);
        repaint();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int dir = swtd::wheelSteps(this, w);
        if (!dir) return;
        const int range = PARAMS[p].hi - PARAMS[p].lo;
        auto *q = panel.proc.param(p);
        set(juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, panel.proc.value(p) + dir * (range > 100 ? 10 : 1)));
        swtd::gestureTouch(this, q);
        panel.touch(p);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        auto *q = panel.proc.param(p);
        swtd::gestureBegin(q);
        q->setValueNotifyingHost(q->getDefaultValue());
        swtd::gestureEnd(q);
    }
    swtd::Found tip() const { swtd::Found f; f.param = panel.proc.param(p); f.label = juce::String(tipName(p)); return f; }
    bool isBipolar() const { return bipolar; }
    bool isSwitch() const { return !angles.empty(); }
    int seed = 1;
    juce::Colour accent;
    const int p;

private:
    Panel &panel;
    rvart::Tone tone;
    float d;
    std::vector<float> angles;
    bool bipolar = false, rightClick = false;
    int shown = -99999, startV = 0;
    float startY = 0.0f;
    void set(int v)
    {
        auto *q = panel.proc.param(p);
        q->setValueNotifyingHost(q->convertTo0to1((float)v));
    }
};

/* --------------------------------------------------------------------------- a slide switch --- */
/* the chrome lever in its black slot (vertical: positions top to bottom; across: left to right), a value for each */
class Slide : public juce::Component, public Panel::Live
{
public:
    Slide(Panel &pn, int param, bool across, std::vector<int> values) : panel(pn), p(param), horiz(across), vals(std::move(values)) {}
    static constexpr float LEN = 62, WID = 22;
    static juce::Rectangle<float> boundsAt(float x, float y, bool across) { return across ? juce::Rectangle<float>(LEN + 34, WID + 44).withCentre({x, y}) : juce::Rectangle<float>(WID + 44, LEN + 34).withCentre({x, y}); }
    int index() const
    {
        int v = panel.proc.value(p);
        for (size_t i = 0; i < vals.size(); i++) if (vals[i] == v) return (int)i;
        return 0;
    }
    juce::Point<float> posOf(int i) const
    {
        auto c = getLocalBounds().toFloat().getCentre();
        float t = vals.size() < 2 ? 0.0f : ((float)i / (float)(vals.size() - 1) - 0.5f) * (LEN - WID);
        return horiz ? c.translated(t, 0.0f) : c.translated(0.0f, t);
    }
    void paint(juce::Graphics &g) override { underBulb(*this, g, [this](juce::Graphics &gg) { paintSlide(gg); }); }
    void paintSlide(juce::Graphics &g)
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        auto slot = horiz ? Rectangle<float>(LEN, WID).withCentre(c) : Rectangle<float>(WID, LEN).withCentre(c);
        /* the slot: a black hole in the steel, its far edge catching a hair of light */
        g.setColour(Colour(0xff050506));
        g.fillRoundedRectangle(slot, WID * 0.5f);
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.8f), slot.getX(), slot.getY(), Colours::transparentBlack, slot.getX(), slot.getY() + 6.0f, false));
        g.fillRoundedRectangle(slot, WID * 0.5f);
        g.setColour(Colours::white.withAlpha(0.07f));
        g.drawRoundedRectangle(slot.expanded(0.6f), WID * 0.5f, 0.8f);
        /* the lever: rendered chrome, leaning to its position */
        auto tip = posOf(index());
        float off = horiz ? tip.x - c.x : tip.y - c.y;
        rvart::chromeLever(g, c, horiz, off, LEN, WID);
    }
    void poll() override
    {
        int i = index();
        if (i != shown) { shown = i; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, panel.proc.param(p)))
            return;
        pick(e.position);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu()) pick(e.position);
    }
    swtd::Found tip() const { swtd::Found f; f.param = panel.proc.param(p); f.label = juce::String(tipName(p)); return f; }
    const int p;

private:
    Panel &panel;
    bool horiz;
    std::vector<int> vals;
    int shown = -1;
    void pick(juce::Point<float> at)
    {
        int best = 0;
        float bd = 1e9f;
        for (size_t i = 0; i < vals.size(); i++) {
            float dd = posOf((int)i).getDistanceFrom(at);
            if (dd < bd) { bd = dd; best = (int)i; }
        }
        if (vals[(size_t)best] != panel.proc.value(p)) {
            panel.proc.setValue(p, vals[(size_t)best]);
            panel.touch(p);
        }
    }
};

/* ---------------------------------------------------------------------------- a round key --- */
class Cap : public juce::Component, public Panel::Live
{
public:
    Cap(std::function<void(bool)> press, std::function<bool()> lit = {}) : onPress(std::move(press)), isLit(std::move(lit)) {}
    static constexpr float D = 26;
    /* a round plastic key in its dark hole, rendered as BA-55 renders its step buttons (pixel by pixel, lit by the
       desk lamp, the room in its gloss); every key its own wear and sits a hair differently. Pressed it sinks. */
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        const float d = b.getWidth() - 14.0f, margin = 3.0f;
        const float px = jlimit(1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor() * 1.0f);
        const float gloss = big ? 0.85f : 0.55f;
        auto img = keys::key(d, margin, colour, (juce::uint32)seed, gloss, px);
        auto c = b.getCentre();
        Random rr(seed);
        c.x += (rr.nextFloat() - 0.5f) * 0.7f;
        c.y += (rr.nextFloat() - 0.5f) * 0.5f + (down ? 0.8f : 0.0f);
        const float S = d + margin * 2.0f;
        /* the shadow it casts away from the lamp (upper left), soft, inside its own square */
        const auto L = lightAt((float)getX() + c.x, (float)getY() + c.y);
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(down ? 0.35f : 0.55f), c.x + 1.6f, c.y + 2.4f, Colours::transparentBlack, c.x + 1.6f + S * 0.62f, c.y + 2.4f, true));
        g.fillEllipse(Rectangle<float>(S * 1.24f, S * 1.24f).withCentre(c.translated(1.6f, 2.4f)));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.setOpacity(down ? 0.82f : 1.0f);
        g.drawImage(img, Rectangle<float>(S, S).withCentre(c));
        g.setOpacity(1.0f);
        g.setColour(Colours::black.withAlpha(jlimit(0.0f, 0.8f, L.dark)));
        g.fillEllipse(Rectangle<float>(S, S).withCentre(c).reduced(margin - 1.4f));
    }
    bool big = false;
    juce::Colour colour{0xff1d1e20};
    void poll() override {}
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) { if (menu && isShowing()) menu(); return; }
        down = true;
        repaint();
        if (onPress) onPress(true);
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!down) return;
        down = false;
        repaint();
        if (onPress && !e.mods.isPopupMenu()) onPress(false);
    }
    juce::String label;
    std::function<void()> menu;      /* (right-click: what the original does with two keys at once) */
    int seed = 3;
    swtd::Found tip() const { swtd::Found f; f.label = label; return f; }

private:
    std::function<void(bool)> onPress;
    std::function<bool()> isLit;
    bool down = false;
};

/* ------------------------------------------------------------------------------- an LED --- */
/* a round 3 mm lens: dark amber when off, lit from inside with its glow on the steel (inside its own square) */
class Led : public juce::Component, public Panel::Live
{
public:
    explicit Led(std::function<float()> lv) : level(std::move(lv)) { setInterceptsMouseClicks(false, false); }
    static juce::Rectangle<float> boundsAt(float x, float y) { return juce::Rectangle<float>(30, 30).withCentre({x, y}); }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        const float r = 4.2f, v = nightLook ? 0.0f : jlimit(0.0f, 1.0f, shown);
        const Colour a = col::accent;
        if (v > 0.02f) {
            ColourGradient glow(a.withAlpha(0.42f * v), c.x, c.y, a.withAlpha(0.0f), c.x + 14.0f, c.y, true);
            g.setGradientFill(glow);
            g.fillEllipse(Rectangle<float>(28.0f, 28.0f).withCentre(c));
        }
        g.setColour(Colours::black.withAlpha(0.7f));
        g.fillEllipse(Rectangle<float>(r * 2.6f, r * 2.6f).withCentre(c.translated(0.5f, 0.8f)));
        Colour off = col::accentOff.brighter(0.25f), on = a.interpolatedWith(Colours::white, 0.55f);
        ColourGradient lens(off.interpolatedWith(on, v), c.x - r * 0.3f, c.y - r * 0.3f, off.interpolatedWith(col::accentDeep, v), c.x + r, c.y + r, true);
        g.setGradientFill(lens);
        g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.55f + 0.3f * v));
        g.fillEllipse(Rectangle<float>(r * 0.7f, r * 0.55f).withCentre(c.translated(-r * 0.35f, -r * 0.4f)));
    }
    void poll() override
    {
        float v = level ? level() : 0.0f;
        if (std::abs(v - shown) > 0.03f) { shown = v; repaint(); }
    }
    /* its light, over the lamp's (the panel calls it at night) */
    void paintGlow(juce::Graphics &g, juce::Point<float> c) const
    {
        using namespace juce;
        const float r = 4.2f, v = jlimit(0.0f, 1.0f, shown);
        if (v < 0.02f) return;
        const Colour a = col::accent;
        ColourGradient glow(a.withAlpha(0.55f * v), c.x, c.y, a.withAlpha(0.0f), c.x + 15.0f, c.y, true);
        g.setGradientFill(glow);
        g.fillEllipse(Rectangle<float>(30.0f, 30.0f).withCentre(c));
        ColourGradient lens(a.interpolatedWith(Colours::white, 0.6f).withAlpha(v), c.x - r * 0.3f, c.y - r * 0.3f, col::accentDeep.withAlpha(v), c.x + r, c.y + r, true);
        g.setGradientFill(lens);
        g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.6f * v));
        g.fillEllipse(Rectangle<float>(r * 0.7f, r * 0.55f).withCentre(c.translated(-r * 0.35f, -r * 0.4f)));
    }

private:
    std::function<float()> level;
    float shown = -1.0f;
};

/* ---------------------------------------------------------------------------- a bit's light --- */
/* a bicolour 3 mm lens: red where a bit is on, green where the play head stands (orange on an on bit), the write head
 * blinking cyan when it runs ahead of the play head; for a moment the scale or a length instead. A click flips the bit. */
class BitLed : public juce::Component, public Panel::Live
{
public:
    BitLed(Panel &pn, int c) : panel(pn), cell(c) {}
    static juce::Rectangle<float> boundsAt(float x, float y) { return juce::Rectangle<float>(34, 34).withCentre({x, y}); }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        const float r = 6.0f;
        float lr = red, lg = green;
        float v = jmax(lr, lg);
        /* the bits' two lights: cyan where a bit is on, lila where the play head stands (both: a mix of the two) */
        const float cr = 0.10f * lr + 0.72f * lg, cg = 0.88f * lr + 0.28f * lg, cb = 1.0f * lr + 1.0f * lg, m = jmax(0.001f, jmax(cr, jmax(cg, cb)));
        Colour lit = Colour::fromFloatRGBA(cr / m, cg / m, cb / m, 1.0f);
        /* this lens's own life: a 3 mm diffused LED is never a perfect disc - the die sits off-centre, the epoxy
           throws a streak where it is thicker, one shines a touch warmer or cooler, brighter or duller */
        Random rr(cell * 977 + 31);
        const float ox = (rr.nextFloat() - 0.5f) * 1.6f, oy = (rr.nextFloat() - 0.5f) * 1.4f;      /* the die */
        const float strength = 0.75f + 0.45f * rr.nextFloat();
        const float streakA = rr.nextFloat() * 3.1416f, streakL = 9.0f + 6.0f * rr.nextFloat();
        const float tint = (rr.nextFloat() - 0.5f) * 0.18f;
        lit = Colour::fromFloatRGBA(jlimit(0.0f, 1.0f, lit.getFloatRed() + tint), lit.getFloatGreen(), jlimit(0.0f, 1.0f, lit.getFloatBlue() - tint * 0.5f), 1.0f);
        const float vv = v * strength;
        if (v > 0.02f) {
            /* the spill on the panel: an uneven halo (two offset blooms), and the epoxy's streak */
            for (int k = 0; k < 2; k++) {
                float gx = c.x + ox * (1.4f + k) + (rr.nextFloat() - 0.5f) * 2.0f, gy = c.y + oy * (1.4f + k) + (rr.nextFloat() - 0.5f) * 2.0f;
                float gr = (k ? 12.5f : 9.0f) * (0.9f + 0.1f * rr.nextFloat());
                ColourGradient glow(lit.withAlpha((k ? 0.26f : 0.42f) * vv), gx, gy, lit.withAlpha(0.0f), gx + gr, gy, true);
                g.setGradientFill(glow);
                g.fillEllipse(Rectangle<float>(gr * 2.0f, gr * 2.0f * (0.85f + 0.15f * rr.nextFloat())).withCentre({gx, gy}));
            }
            /* the epoxy's thicker side: a soft, stretched bloom one way, its length its own */
            Graphics::ScopedSaveState ss(g);
            g.addTransform(AffineTransform::rotation(streakA, c.x, c.y));
            ColourGradient st(lit.withAlpha(0.16f * vv), c.x, c.y, lit.withAlpha(0.0f), c.x + streakL, c.y, true);
            g.setGradientFill(st);
            g.fillEllipse(Rectangle<float>(streakL * 2.0f, streakL * 0.9f).withCentre(c));
        }
        /* the bezel (a hole in the steel), the lens: frosted epoxy, the die a bright spot off the middle */
        g.setColour(Colours::black.withAlpha(0.7f));
        g.fillEllipse(Rectangle<float>(r * 2.7f, r * 2.7f).withCentre(c.translated(0.6f, 1.0f)));
        g.setColour(Colour(0xff0c0d0c));
        g.fillEllipse(Rectangle<float>(r * 2.45f, r * 2.45f).withCentre(c));
        Colour off = Colour(0xff2a2c32).interpolatedWith(Colour(0xff34302c), rr.nextFloat() * 0.5f);
        Colour rim = off.interpolatedWith(lit.darker(0.55f), vv);
        g.setColour(rim);
        g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
        if (vv > 0.02f) {
            Colour hot = lit.interpolatedWith(Colours::white, 0.45f + 0.25f * rr.nextFloat());
            ColourGradient in(hot.withAlpha(jmin(1.0f, vv)), c.x + ox, c.y + oy, lit.withAlpha(0.55f * vv), c.x + ox + r * 1.1f, c.y + oy, true);
            in.addColour(0.35, lit.interpolatedWith(Colours::white, 0.2f).withAlpha(0.9f * jmin(1.0f, vv)));
            g.setGradientFill(in);
            g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
            g.setColour(Colours::white.withAlpha(0.55f * vv));
            g.fillEllipse(Rectangle<float>(r * 0.55f, r * 0.45f).withCentre(c.translated(ox, oy)));
        } else {
            /* unlit: the frosted lens shows the room dimly, the die a faint grey speck */
            g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f), c.x - r * 0.4f, c.y - r * 0.4f, Colours::transparentWhite, c.x + r, c.y + r, true));
            g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
            g.setColour(Colours::white.withAlpha(0.05f));
            g.fillEllipse(Rectangle<float>(1.6f, 1.4f).withCentre(c.translated(ox, oy)));
        }
        /* the lamp's highlight on the dome: its place and size a little different on every lens */
        const float hx = -r * (0.30f + 0.12f * rr.nextFloat()), hy = -r * (0.36f + 0.1f * rr.nextFloat());
        g.setColour(Colours::white.withAlpha((0.22f + 0.22f * rr.nextFloat()) * (1.0f - 0.4f * vv)));
        g.fillEllipse(Rectangle<float>(r * (0.5f + 0.3f * rr.nextFloat()), r * (0.32f + 0.2f * rr.nextFloat())).withCentre(c.translated(hx, hy)));
        g.setColour(Colours::white.withAlpha(0.08f));
        g.drawEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c).reduced(0.4f), 0.7f);
    }
    void poll() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const int s = cell / 8, b = cell % 8;
        float r = 0.0f, gg = 0.0f;
        if (panel.overlay != 0 && now < panel.overlayUntil) {
            if (panel.overlay == 1) {            /* the scale: all green, the chosen one red */
                const int q = panel.proc.value(P_QUANT);
                if (q == cell) r = 1.0f; else gg = 0.55f;
            } else if (panel.overlay == 2 || panel.overlay == 3) {
                const int ls = panel.overlay - 2;
                if (s == ls && b < panel.proc.value(ls ? P_LEN2 : P_LEN1)) gg = 1.0f;
            } else if (panel.overlay == 4)
                gg = ((int)(now / 120.0) % 2) ? 1.0f : 0.15f;
        } else {
            auto m = panel.proc.seqShown();
            const bool on = (m.bits[s] >> b) & 1;
            const bool run = panel.proc.led[3].load() > 0.5f;
            int ph[2] = {panel.proc.playHead[0].load(), panel.proc.playHead[1].load()};
            int wh[2] = {panel.proc.writeHead[0].load(), panel.proc.writeHead[1].load()};
            bool play = ph[0] == cell || ph[1] == cell;
            bool write = (wh[0] == cell && wh[0] != ph[0]) || (wh[1] == cell && wh[1] != ph[1]);
            bool inLen = b < panel.proc.value(s ? P_LEN2 : P_LEN1) || panel.proc.value(P_CHAIN);
            if (on) r = inLen ? 0.85f : 0.25f;
            if (play) { gg = 1.0f; if (on) r = 0.25f; }   /* (the play head lila, a touch of cyan on an on bit) */
            (void)run;
            if (write && ((int)(now / 160.0) % 2)) r = 1.0f;
        }
        if (std::abs(r - red) > 0.02f || std::abs(gg - green) > 0.02f) {
            red = r;
            green = gg;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        panel.proc.command(HolzwegProcessor::C_TOGGLE, cell);
    }
    swtd::Found tip() const { swtd::Found f; f.label = "BIT"; return f; }

private:
    Panel &panel;
    int cell;
    float red = -1.0f, green = -1.0f;
};

/* ------------------------------------------------------------------------- a patch point --- */
/* a 3.5 mm socket: its knurled chrome nut on the coat, the dark hole. Pull a cable from it: from an output to an
 * input or back; a click on a patched input takes its cable up again (let it go anywhere else: it is gone).
 * Right-click: the cables at this point. */
class PatchJack : public juce::Component
{
public:
    PatchJack(Panel &pn, bool isOut, int idx) : panel(pn), out(isOut), index(idx) {}
    static juce::Rectangle<float> boundsAt(float x, float y) { return juce::Rectangle<float>(66, 66).withCentre({x, y}); }
    /* a 3.5 mm jack as on the instrument's photo: a satin-chrome hex nut with softened corners, each turned a little
     * its own way; inside it the big polished bushing - a bright rim, a step down, the wide black hole */
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        const float R = 27.0f;
        Random rr(index * 31 + (out ? 7 : 3));
        const float turn = deg(rr.nextFloat() * 60.0f);               /* (no nut sits like the next) */
        const float tone = 0.92f + 0.12f * rr.nextFloat();
        /* how much this one has been used: the plugs' wear, its own share of the lamp */
        const float wear = std::pow(rr.nextFloat(), 0.7f), shine = 0.75f + 0.5f * rr.nextFloat(), jit = deg((rr.nextFloat() - 0.5f) * 40.0f);
        auto sh = [tone](int v) { return (uint8)jlimit(0, 255, (int)std::lround((float)v * tone)); };
        auto grey = [&](int v, int warm = 0) { return Colour(sh(v + warm), sh(v), sh(v - warm)); };
        Path hex;
        for (int k = 0; k < 6; k++) {
            float a = turn + deg(60.0f * (float)k);
            Point<float> q(c.x + R * std::sin(a), c.y - R * std::cos(a));
            if (k == 0) hex.startNewSubPath(q); else hex.lineTo(q);
        }
        hex.closeSubPath();
        hex = hex.createPathWithRoundedCorners(4.5f);
        const auto L = lightAt((float)getX() + c.x, (float)getY() + c.y);
        const float lx = std::sin(L.lamp), ly = -std::cos(L.lamp), k = 3.0f + 3.0f * L.dist;
        DropShadow(Colour(0xc8000000), 9, {(int)std::lround(-lx * k), (int)std::lround(-ly * k)}).drawForPath(g, hex);
        DropShadow(Colour(0xe0000000), 2, {0, 1}).drawForPath(g, hex);
        /* the nut: satin chrome, a broad reflection of the room top left, darker toward the bottom right */
        g.setGradientFill(ColourGradient(grey(168, 4), c.x - R * 0.7f, c.y - R * 0.8f, grey(70, 2), c.x + R * 0.8f, c.y + R * 0.8f, false));
        g.fillPath(hex);
        {
            Graphics::ScopedSaveState ss(g);
            g.reduceClipRegion(hex);
            /* its faces: each tilted a hair, a band of its own light */
            for (int k = 0; k < 6; k++) {
                float am = turn + deg(30.0f + 60.0f * (float)k);
                float lit = std::cos(am - (L.lamp + jit)) * shine;
                Point<float> q(c.x + R * 0.78f * std::sin(am), c.y - R * 0.78f * std::cos(am));
                Colour fc = lit > 0 ? Colours::white.withAlpha(0.20f * lit) : Colours::black.withAlpha(-0.22f * lit);
                g.setGradientFill(ColourGradient(fc, q.x, q.y, fc.withAlpha(0.0f), c.x, c.y, true));
                g.fillEllipse(Rectangle<float>(R * 1.1f, R * 1.1f).withCentre(q));
            }
            /* fine machining lines across the top, a fingerprint's dull patch now and then */
            g.setColour(Colours::white.withAlpha(0.035f));
            for (int i = -6; i <= 6; i++) {
                float o = (float)i * 4.0f;
                g.drawLine(c.x - R + o, c.y - R - o * 0.2f, c.x + R + o, c.y + R - o * 0.2f, 0.5f);
            }
            if (rr.nextFloat() < 0.45f) {                   /* a fingerprint's dull patch, or a little tarnish */
                Point<float> q = c.translated((rr.nextFloat() - 0.5f) * R, (rr.nextFloat() - 0.5f) * R);
                Colour tc = rr.nextFloat() < 0.5f ? Colour(0x2a101010) : Colour(0x24302418);
                g.setGradientFill(ColourGradient(tc, q.x, q.y, tc.withAlpha((uint8)0), q.x + R * (0.35f + 0.3f * rr.nextFloat()), q.y, true));
                g.fillEllipse(Rectangle<float>(R * (0.6f + 0.6f * rr.nextFloat()), R * 0.8f).withCentre(q));
            }
            /* wrench marks on a corner or two of the nut */
            for (int i = 0, n = (int)(wear * 3.0f); i < n; i++) {
                float a = turn + deg(60.0f * (float)rr.nextInt(6)) + deg((rr.nextFloat() - 0.5f) * 10.0f);
                Point<float> q(c.x + R * 0.88f * std::sin(a), c.y - R * 0.88f * std::cos(a));
                g.setColour(Colours::white.withAlpha(0.10f + 0.12f * rr.nextFloat()));
                g.drawLine(q.x, q.y, q.x - 4.0f * std::cos(a), q.y - 4.0f * std::sin(a), 0.6f);
            }
        }
        /* the edges: the rounded corners and the lower right catching a hard line of light */
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.55f), c.x - R, c.y - R, Colours::white.withAlpha(0.05f), c.x, c.y, false));
        g.strokePath(hex, PathStrokeType(1.0f));
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.0f), c.x, c.y, Colours::white.withAlpha(0.45f), c.x + R * 0.8f, c.y + R * 0.8f, false));
        g.strokePath(hex, PathStrokeType(0.8f));
        /* the bushing: polished, rising out of the nut - a bright rim lit top left, its shadow on the nut */
        const float rb = 21.0f;
        g.setColour(Colours::black.withAlpha(0.45f));
        g.fillEllipse(Rectangle<float>(2 * rb + 2.0f, 2 * rb + 2.0f).withCentre(c.translated(1.2f, 2.0f)));
        {   /* the lamp's reflection on it: from the lamp's side, its strength and place its own */
            const float la = L.lamp + jit, hx = std::sin(la), hy = -std::cos(la);
            const int top = jlimit(150, 250, (int)(205.0f + 40.0f * (shine - 1.0f) * 2.0f));
            g.setGradientFill(ColourGradient(grey(top, 3), c.x + hx * rb * 0.75f, c.y + hy * rb * 0.75f, grey(58, 2), c.x - hx * rb * 0.75f, c.y - hy * rb * 0.75f, false));
            g.fillEllipse(Rectangle<float>(2 * rb, 2 * rb).withCentre(c));
            g.setColour(Colours::white.withAlpha(0.22f + 0.2f * shine * (1.0f - L.dark)));
            g.drawEllipse(Rectangle<float>(2 * rb - 1.6f, 2 * rb - 1.6f).withCentre(c), 0.7f);
            /* a sharp glint of the lamp on the rim, a short arc */
            Path arc;
            const float a0 = la - deg(18.0f + 14.0f * rr.nextFloat()), a1 = la + deg(10.0f + 16.0f * rr.nextFloat());
            arc.addCentredArc(c.x, c.y, rb - 1.2f, rb - 1.2f, 0.0f, a0, a1, true);
            g.setColour(Colours::white.withAlpha((0.25f + 0.35f * shine) * (1.0f - L.dark)));
            g.strokePath(arc, PathStrokeType(1.1f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        /* the step down inside it: lit the other way (it is a hollow) */
        const float rs = rb * 0.87f;
        g.setGradientFill(ColourGradient(grey(40, 1), c.x - rs * 0.7f, c.y - rs * 0.7f, grey(205, 3), c.x + rs * 0.7f, c.y + rs * 0.8f, false));
        g.fillEllipse(Rectangle<float>(2 * rs, 2 * rs).withCentre(c));
        const float rl = rs * 0.93f;
        g.setGradientFill(ColourGradient(grey(150, 2), c.x - rl * 0.6f, c.y - rl * 0.7f, grey(52, 1), c.x + rl * 0.6f, c.y + rl * 0.7f, false));
        g.fillEllipse(Rectangle<float>(2 * rl, 2 * rl).withCentre(c));
        /* the hole: wide and deep, the sleeve's edge a faint ring inside */
        const float rh = rb * 0.70f;
        g.setGradientFill(ColourGradient(Colour(0xff000000), c.x + 1.0f, c.y + 1.5f, Colour(0xff151515), c.x + rh, c.y + rh, true));
        g.fillEllipse(Rectangle<float>(2 * rh, 2 * rh).withCentre(c));
        g.setColour(Colour(0xff2c2c2c));
        g.drawEllipse(Rectangle<float>(rh * 1.1f, rh * 1.1f).withCentre(c.translated(0.8f, 1.6f)), 0.9f);
        /* where the plugs go in and out: the hole's lip rubbed bright, little arcs of scratches round it, a dark
           smudge of the plugs' grime - more on the much-used ones */
        g.setColour(Colours::white.withAlpha(0.10f + 0.22f * wear));
        g.drawEllipse(Rectangle<float>(2 * rh + 1.4f, 2 * rh + 1.4f).withCentre(c), 0.8f + 0.6f * wear);
        for (int i = 0, n = 2 + (int)(wear * 9.0f); i < n; i++) {
            Path s;
            const float rad = rh + 1.2f + (rl - rh - 1.6f) * rr.nextFloat(), a0 = rr.nextFloat() * 6.283f, len = deg(8.0f + 40.0f * rr.nextFloat());
            s.addCentredArc(c.x, c.y, rad, rad, 0.0f, a0, a0 + len, true);
            g.setColour((rr.nextFloat() < 0.7f ? Colours::white : Colours::black).withAlpha(0.08f + 0.16f * rr.nextFloat()));
            g.strokePath(s, PathStrokeType(0.45f));
        }
        if (wear > 0.5f) {
            const float a = rr.nextFloat() * 6.283f, q = (rh + rl) * 0.5f;
            Point<float> m(c.x + q * std::sin(a), c.y - q * std::cos(a));
            g.setGradientFill(ColourGradient(Colour(0x30100c08), m.x, m.y, Colour(0x00100c08), m.x + 5.0f, m.y, true));
            g.fillEllipse(Rectangle<float>(10.0f, 8.0f).withCentre(m));
        }
        /* the room's dimness where it sits, as on the panel round it */
        g.setColour(Colours::black.withAlpha(jlimit(0.0f, 0.8f, L.dark)));
        g.fillPath(hex);
        /* dust settled at the nut's foot */
        for (int i = 0, n = 1 + rr.nextInt(3); i < n; i++) {
            float a = rr.nextFloat() * 6.28f, q = R * (0.75f + 0.2f * rr.nextFloat());
            g.setColour(Colour(0xffa8a196).withAlpha(0.25f + 0.2f * rr.nextFloat()));
            g.fillEllipse(Rectangle<float>(0.9f, 0.9f).withCentre(c.translated(q * std::sin(a), -q * std::cos(a))));
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) { panel.cableMenu(out, index); return; }
        if (!out && index == I_MIDI) { panel.say("MIDI comes from the host"); return; }
        panel.cableDown(out, index);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu()) panel.cableDrag(e.getEventRelativeTo(&panel).position);
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu()) panel.cableUp(e.getEventRelativeTo(&panel).position);
    }
    swtd::Found tip() const
    {
        swtd::Found f;
        f.label = out ? juce::String(OUT_NAME[index]) + " OUT" : juce::String(IN_NAME[index]) + " IN";
        return f;
    }
    const bool out;
    const int index;

private:
    Panel &panel;
};

/* ------------------------------------------------------------------------ the program window --- */
class Window : public juce::Component, public Panel::Live
{
public:
    explicit Window(Panel &pn) : panel(pn) {}
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(4.0f);
        g.setColour(Colour(0xff6b625b).withAlpha(0.22f));
        g.fillRoundedRectangle(r.translated(0.8f, 1.4f), 5.0f);
        g.setColour(Colour(0xfff5f0e8));
        g.fillRoundedRectangle(r, 5.0f);
        if (!nightLook) paintText(g, r);
        g.setColour(Colour(0xffaba197));
        g.drawRoundedRectangle(r, 5.0f, 1.1f);
    }
    /* the letters in crisp warm terracotta-salmon on bright cream LCD */
    void paintText(juce::Graphics &g, juce::Rectangle<float> r) const
    {
        using namespace juce;
        auto t = panel.windowText();
        g.setFont(font(Face::mono, 22.0f));
        auto tr = r.reduced(14.0f, 4.0f);
        g.setColour(Colour(0xffb8574b));
        g.drawFittedText(t, tr.toNearestInt(), Justification::centredLeft, 1, 0.8f);
    }
    void poll() override
    {
        auto t = panel.windowText();
        if (t != shown) { shown = t; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override { if (!e.mods.isPopupMenu()) panel.programMenu(getScreenBounds()); }
    swtd::Found tip() const { swtd::Found f; f.label = "PROGRAM"; return f; }

private:
    Panel &panel;
    juce::String shown;
};

/* ------------------------------------------------------------------------- small printed keys --- */
class TextKey : public juce::Component
{
public:
    TextKey(juce::String t, std::function<void()> f) : text(std::move(t)), onClick(std::move(f)) { setRepaintsOnMouseActivity(true); }
    void paint(juce::Graphics &g) override { underBulb(*this, g, [this](juce::Graphics &gg) { paintKey(gg); }); }
    void paintKey(juce::Graphics &g)
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(3.0f);
        g.setColour(Colour(0xff6b625b).withAlpha(0.20f));
        g.fillRoundedRectangle(r.translated(0.6f, 1.2f), 4.0f);
        g.setGradientFill(ColourGradient(Colour(isMouseOver() ? 0xfffaf6f1 : 0xfff1ebe3), r.getX(), r.getY(), Colour(0xffe2dad0), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(Colour(0xffaca298).withAlpha(isMouseOver() ? 0.95f : 0.78f));
        g.drawRoundedRectangle(r, 4.0f, 1.0f);
        g.setColour(Colour(0xff38312d));
        g.setFont(font(Face::label, 13.0f * LG));
        g.drawText(text, r, Justification::centred);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu() && onClick) onClick();
    }
    juce::String text, tipLabel;
    std::function<void()> onClick;
    swtd::Found tip() const { swtd::Found f; f.label = tipLabel.isNotEmpty() ? tipLabel : text; return f; }
};
} // namespace


/* ================================================================================= the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(raw);
    if (auto *l = dynamic_cast<Live *>(raw))
        live.push_back(l);
    parts.push_back(std::move(c));
    return raw;
}

Panel::HolzwegPanel(HolzwegProcessor &p) : proc(p)
{
    setOpaque(true);
    rvart::setHQ(winsize::setting("HOLZWEG", "hq", 1.0) > 0.5);
    rvui::setTheme(7);
    rvart::setTint(1.0f, 1.0f, 1.0f);
    setLookAndFeel(&look);
    build();
    startTimerHz(30);
}
Panel::~HolzwegPanel()
{
    stopTimer();
    if (dialog)
        dialog->exitModalState(0);
    delete dialog.getComponent();
    setLookAndFeel(nullptr);
}

void Panel::touch(int p)
{
    shownParam = p;
    shownAt = juce::Time::getMillisecondCounterHiRes();
}
void Panel::say(const juce::String &m)
{
    message = m;
    messageAt = juce::Time::getMillisecondCounterHiRes();
}

juce::String Panel::windowText() const
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (message.isNotEmpty() && now - messageAt < 2500.0)
        return message;
    if (shownParam >= 0 && now - shownAt < 2500.0) {
        if (shownParam == P_GROOVE)
            return "GROOVE  " + proc.grooveName(proc.value(P_GROOVE));
        char t[40];
        paramText(shownParam, proc.value(shownParam), t, sizeof t);
        return juce::String(PARAMS[shownParam].name).toUpperCase() + "  " + juce::String(t);
    }
    int pr = proc.getCurrentProgram();
    juce::String num = pr < NFACTORY ? juce::String(pr + 1).paddedLeft('0', 2) : "U" + juce::String(pr - NFACTORY + 1);
    return num + "  " + proc.programName() + (proc.edited() ? "  *" : "");
}

void Panel::stepProgram(int d)
{
    const int n = proc.programCount();
    if (n <= 0) return;
    proc.setCurrentProgram((juce::jlimit(0, n - 1, proc.getCurrentProgram()) + d + n) % n);
    shownParam = -1;
}

void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader("HOLZWEG");
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(i + 1, juce::String(i + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    m.addSectionHeader("YOUR PROGRAMS");
    swtd::presets::addGrouped(m, proc.userCategories, proc.getCurrentProgram() - NFACTORY, [this](juce::PopupMenu &t, int u) {
        int i = NFACTORY + u;
        t.addItem(i + 1, "U" + juce::String(u + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    });
    if (proc.userPrograms.empty())
        m.addItem(-1, "(SAVE keeps the sound as a program of your own)", false, false);
    m.addSeparator();
    m.addItem(-2, "Save the sound...");
    m.addItem(-3, "Graphics: " + juce::String(rvart::isHQ() ? "HQ (switch to SQ, lighter)" : "SQ (switch to HQ)"));
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(300), [self](int r) {
        if (!self) return;
        if (r > 0) { self->proc.setCurrentProgram(r - 1); self->shownParam = -1; }
        else if (r == -2) self->writeDialog();
        else if (r == -3) {
            rvart::setHQ(!rvart::isHQ());
            winsize::remember("HOLZWEG", {{"hq", rvart::isHQ() ? 1.0 : 0.0}});
            rvart::releaseRendered();
            for (auto *c : self->getChildren()) c->repaint();
            self->redrawPanel();
        }
    });
}

void Panel::writeDialog()
{
    auto *w = new juce::AlertWindow("SAVE", "Keep the sound as a program of your own:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&look);
    w->addTextEditor("name", proc.programName(), "Name");
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    pfio::addButtons(*w);
    juce::Component::SafePointer<Panel> self(this);
    dialog = w;
    pdlg::showInside(*this, w);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && pfio::handle(r, *self, HolzwegProcessor::programFolder(), ".holzweg", "program", [self] { if (self) { self->proc.rescanUser(); self->repaint(); } }))
                               return;
                           if (self && r == 1)
                               if (pdlg::checked(self->proc.writeProgram(w->getTextEditorContents("name")), *self) >= 0)
                                   self->say("Saved");
                       }),
                       true);
}

void Panel::showOverlay(int what, double ms)
{
    overlay = what;
    overlayUntil = juce::Time::getMillisecondCounterHiRes() + ms;
}

/* Swappable Groove Pack (.json) & 1-Bar MIDI Groove (.mid) import/export menu */
void Panel::grooveMenu(juce::Rectangle<int> screen)
{
    const int cur = juce::jlimit(0, NGROOVE - 1, proc.value(P_GROOVE));
    juce::PopupMenu m, slots;
    for (int i = 0; i < NGROOVE; i++)
        slots.addItem(300 + i, juce::String(i + 1).paddedLeft('0', 2) + "  " + proc.grooveName(i), true, i == cur);

    m.addSectionHeader("GROOVE PACK & MIDI TEMPLATE");
    m.addSubMenu("Slot #" + juce::String(cur + 1) + ": " + proc.grooveName(cur), slots);
    m.addSeparator();
    m.addItem(1, "Import 1-Bar MIDI Groove (.mid) into Slot #" + juce::String(cur + 1) + "...");
    m.addItem(2, "Load Groove Pack (.json)...");
    m.addItem(3, "Export Current 16 Grooves (.json)...");
    m.addSeparator();
    m.addItem(4, "Reset All 16 Grooves to Factory");

    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(340), [self, cur](int r) {
        if (!self || r <= 0) return;
        if (r >= 300 && r < 300 + NGROOVE) {
            self->proc.setValue(P_GROOVE, r - 300);
            self->touch(P_GROOVE);
            return;
        }
        if (r == 1) {
            self->fileChooser = std::make_unique<juce::FileChooser>("Import 1-Bar MIDI Groove (.mid)",
                                                                    HolzwegProcessor::programFolder(), "*.mid;*.midi");
            self->fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [self, cur](const juce::FileChooser &fc) {
                    if (!self) return;
                    auto f = fc.getResult();
                    if (f.existsAsFile()) {
                        if (self->proc.importMidiGrooveToSlot(f, cur))
                            self->say("MIDI GROOVE -> #" + juce::String(cur + 1) + " " + self->proc.grooveName(cur));
                        else
                            self->say("MIDI IMPORT FAILED (NO NOTES)");
                    }
                });
        } else if (r == 2) {
            self->fileChooser = std::make_unique<juce::FileChooser>("Load Groove Pack (.json)",
                                                                    HolzwegProcessor::programFolder(), "*.json");
            self->fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [self](const juce::FileChooser &fc) {
                    if (!self) return;
                    auto f = fc.getResult();
                    if (f.existsAsFile()) {
                        if (self->proc.loadGroovePackJson(f))
                            self->say("LOADED GROOVE PACK: " + f.getFileNameWithoutExtension());
                        else
                            self->say("INVALID GROOVE JSON");
                    }
                });
        } else if (r == 3) {
            self->fileChooser = std::make_unique<juce::FileChooser>("Export Groove Pack (.json)",
                                                                    HolzwegProcessor::programFolder().getChildFile("holzweg_grooves.json"), "*.json");
            self->fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                [self](const juce::FileChooser &fc) {
                    if (!self) return;
                    auto f = fc.getResult();
                    if (f != juce::File()) {
                        if (self->proc.exportGroovePackJson(f))
                            self->say("EXPORTED: " + f.getFileName());
                        else
                            self->say("EXPORT FAILED");
                    }
                });
        } else if (r == 4) {
            self->proc.resetFactoryGrooves();
            self->say("FACTORY GROOVES RESTORED");
        }
    });
}

/* the SETTINGS menu: what the original keeps in its button combinations and its global settings */
void Panel::settingsMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m, clk, sc, buf;
    for (int i = 0; i < NCLOCK; i++) clk.addItem(100 + i, CLOCK_NAME[i], true, proc.value(P_CLOCK) == i);
    for (int i = 0; i < NSCALE; i++) sc.addItem(200 + i, juce::String(i + 1) + "  " + SCALE_NAME[i], true, proc.value(P_QUANT) == i);
    m.addSectionHeader("SETTINGS");
    m.addSubMenu("Clock: " + juce::String(CLOCK_NAME[proc.value(P_CLOCK)]), clk);
    m.addSubMenu("Quantizer: " + juce::String(SCALE_NAME[proc.value(P_QUANT)]), sc);
    m.addItem(9, "Groove Packs / Import MIDI Groove...");
    m.addItem(1, "Keyboard plays the VCO's pitch", true, proc.value(P_KBD) != 0);
    m.addItem(2, "RESET in recalls the BUFFER", true, proc.value(P_RESET_RECALL) != 0);
    m.addItem(3, "CV outs unipolar (0..+5 V)", true, proc.value(P_UNIPOLAR) != 0);
    m.addSeparator();
    m.addItem(4, "BUFFER: save the sequences");
    m.addItem(5, "BUFFER: recall them");
    m.addItem(6, "Clear the sequences");
    m.addItem(7, "Pull all cables");
    m.addSeparator();
    m.addItem(8, "Graphics: " + juce::String(rvart::isHQ() ? "HQ (switch to SQ, lighter)" : "SQ (switch to HQ)"));
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(300), [self, screen](int r) {
        if (!self) return;
        auto &P = self->proc;
        if (r >= 100 && r < 100 + NCLOCK) { P.setValue(P_CLOCK, r - 100); self->touch(P_CLOCK); }
        else if (r >= 200 && r < 200 + NSCALE) { P.setValue(P_QUANT, r - 200); self->touch(P_QUANT); self->showOverlay(1); }
        else if (r == 9) { self->grooveMenu(screen); }
        else if (r == 1) P.setValue(P_KBD, P.value(P_KBD) ? 0 : 1);
        else if (r == 2) P.setValue(P_RESET_RECALL, P.value(P_RESET_RECALL) ? 0 : 1);
        else if (r == 3) P.setValue(P_UNIPOLAR, P.value(P_UNIPOLAR) ? 0 : 1);
        else if (r == 4) { P.button(Engine::B_BUFFER_SAVE); self->showOverlay(4, 700); self->say("BUFFER saved"); }
        else if (r == 5) { P.button(Engine::B_RECALL); self->say("BUFFER recalled"); }
        else if (r == 6) { P.button(Engine::B_CLEAR); self->say("Sequences cleared"); }
        else if (r == 7) { P.setCables({}); self->repaint(); }
        else if (r == 8) {
            rvart::setHQ(!rvart::isHQ());
            winsize::remember("HOLZWEG", {{"hq", rvart::isHQ() ? 1.0 : 0.0}});
            rvart::releaseRendered();
            for (auto *c : self->getChildren()) c->repaint();
            self->redrawPanel();
        }
    });
}

/* ---------------------------------------------------------------------------- the cables --- */
juce::Point<float> Panel::jackCentre(bool out, int index) const
{
    for (auto &j : jacks)
        if (j.out == out && j.index == index) return j.c->getBounds().toFloat().getCentre();
    return {};
}

void Panel::cableDown(bool out, int index)
{
    auto cab = proc.cables();
    dragOut = dragIn = -1;
    if (!out) {
        /* a patched input: its cable comes up again, held at its output */
        for (auto &c : cab)
            if (c.in == index) {
                dragOut = c.out;
                c = Cable{};
                proc.setCables(cab);
                break;
            }
        if (dragOut < 0) dragIn = index;
    } else
        dragOut = index;
    dragAt = jackCentre(out, index);
    repaint();
}

void Panel::cableDrag(juce::Point<float> p)
{
    if (dragOut < 0 && dragIn < 0) return;
    /* only where the cable in hand was and is now (the whole panel each mouse move would cost the GUI dearly) */
    auto area = [this](juce::Point<float> at) {
        auto a = dragOut >= 0 ? jackCentre(true, dragOut) : jackCentre(false, dragIn);
        const float sag = 50.0f + 0.28f * a.getDistanceFrom(at);
        return juce::Rectangle<float>(a, at).withBottom(juce::jmax(a.y, at.y) + sag).expanded(30.0f);
    };
    auto r = area(dragAt).getUnion(area(p));
    dragAt = p;
    repaint(r.toNearestInt());
}

void Panel::cableUp(juce::Point<float> p)
{
    if (dragOut < 0 && dragIn < 0) return;
    const JackRef *hit = nullptr;
    for (auto &j : jacks)
        if (j.c->getBounds().toFloat().expanded(6.0f).contains(p)) hit = &j;
    auto cab = proc.cables();
    int o = dragOut, i = dragIn;
    if (hit != nullptr) {
        if (dragOut >= 0 && !hit->out) i = hit->index;
        if (dragIn >= 0 && hit->out) o = hit->index;
    }
    if (o >= 0 && i >= 0 && i != I_MIDI) {
        for (auto &c : cab)
            if (c.in == i) c = Cable{};          /* (an input takes one cable: the new one) */
        for (auto &c : cab)
            if (c.out < 0) {
                c = Cable{(int8_t)o, (int8_t)i};
                break;
            }
        proc.setCables(cab);
        say(juce::String(OUT_NAME[o]) + " > " + IN_NAME[i]);
    } else if (i == I_MIDI)
        say("MIDI comes from the host");
    dragOut = dragIn = -1;
    repaint();
}

void Panel::cableMenu(bool out, int index)
{
    auto cab = proc.cables();
    juce::PopupMenu m;
    m.addSectionHeader(out ? OUT_NAME[index] : IN_NAME[index]);
    int n = 0;
    for (int k = 0; k < (int)cab.size(); k++)
        if ((out && cab[(size_t)k].out == index) || (!out && cab[(size_t)k].in == index)) {
            m.addItem(k + 1, "Pull " + juce::String(OUT_NAME[cab[(size_t)k].out]) + " > " + IN_NAME[cab[(size_t)k].in]);
            n++;
        }
    if (n == 0) m.addItem(-1, "(no cable here)", false, false);
    if (n > 1) m.addItem(1000, "Pull them all");
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options(), [self, out, index](int r) {
        if (!self || r <= 0) return;
        auto c = self->proc.cables();
        for (int k = 0; k < (int)c.size(); k++)
            if (r == k + 1 || (r == 1000 && ((out && c[(size_t)k].out == index) || (!out && c[(size_t)k].in == index))))
                c[(size_t)k] = Cable{};
        self->proc.setCables(c);
        self->repaint();
    });
}

/* a cable hanging between two points: it sags under its weight, throws a soft shadow on the panel; its plugs sit in the
 * jacks (a coloured boot, a black grip) */
void Panel::paintCable(juce::Graphics &g, juce::Point<float> a, juce::Point<float> b, juce::Colour c, int seed, bool plugA, bool plugB) const
{
    using namespace juce;
    const float dist = a.getDistanceFrom(b);
    const float sag = 34.0f + 0.28f * dist + 6.0f * (float)(seed % 3);
    auto mid = (a + b) * 0.5f;
    Point<float> ctl(mid.x + 0.08f * (b.y - a.y), mid.y + sag);
    Path p;
    p.startNewSubPath(a);
    p.quadraticTo(ctl, b);
    {
        Graphics::ScopedSaveState ss(g);
        g.setColour(Colours::black.withAlpha(0.32f));
        g.strokePath(p, PathStrokeType(9.0f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(5.0f, 11.0f));
        g.setColour(Colours::black.withAlpha(0.18f));
        g.strokePath(p, PathStrokeType(14.0f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(7.0f, 15.0f));
    }
    g.setColour(c.darker(0.55f));
    g.strokePath(p, PathStrokeType(8.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(c);
    g.strokePath(p, PathStrokeType(6.2f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(c.interpolatedWith(Colours::white, 0.55f).withAlpha(0.55f));
    g.strokePath(p, PathStrokeType(1.6f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(-1.2f, -1.6f));
    auto plug = [&](Point<float> q) {
        g.setColour(Colours::black.withAlpha(0.4f));
        g.fillEllipse(Rectangle<float>(26.0f, 26.0f).withCentre(q.translated(2.0f, 3.5f)));
        g.setGradientFill(ColourGradient(c.brighter(0.25f), q.x - 6.0f, q.y - 8.0f, c.darker(0.7f), q.x + 8.0f, q.y + 9.0f, false));
        g.fillEllipse(Rectangle<float>(24.0f, 24.0f).withCentre(q));
        g.setGradientFill(ColourGradient(Colour(0xff3a3a3c), q.x - 4.0f, q.y - 5.0f, Colour(0xff080808), q.x + 5.0f, q.y + 6.0f, false));
        g.fillEllipse(Rectangle<float>(15.0f, 15.0f).withCentre(q));
        g.setColour(Colours::white.withAlpha(0.22f));
        g.drawEllipse(Rectangle<float>(21.0f, 21.0f).withCentre(q.translated(-0.6f, -0.8f)), 1.0f);
    };
    if (plugA) plug(a);
    if (plugB) plug(b);
}

void Panel::build()
{
    int seed = 1;
    auto knob = [&](int p, float u, float v, bool big) {
        auto *k = add<Knob>(*this, p, rvart::BLACK, big ? DB : DS);
        k->setBounds(Knob::boundsAt(X(u), Y(v), big ? DB : DS).toNearestInt());
        k->seed = seed++ * 7919 + (int)(u * 1000.0f) * 3 + (int)(v * 1000.0f);
        k->accent = sectionAccent(p);
        return k;
    };
    auto led = [&](float x, float y, std::function<float()> f) {
        auto *l = add<Led>(std::move(f));
        l->setBounds(Led::boundsAt(x, y).toNearestInt());
    };
    auto cap = [&](float u, float v, float d, const juce::String &label, juce::uint32 colour, std::function<void(bool)> f) {
        auto *c = add<Cap>(std::move(f));
        c->setBounds(juce::Rectangle<float>(d + 14, d + 14).withCentre({X(u), Y(v)}).toNearestInt());
        c->label = label;
        c->colour = juce::Colour(colour);
        c->seed = 300 + seed++;
        c->big = d > 30.0f;
        return c;
    };
    for (auto &k : KNOBS) knob(k.p, k.u, k.v, k.big);
    {
        auto *s = add<Slide>(*this, P_ORDER, false, std::vector<int>{OR_VCW_VCF, OR_PARALLEL, OR_VCF_VCW});
        s->setBounds(Slide::boundsAt(X(U_ORDER), Y(V_ORDER), false).toNearestInt());
    }
    /* Transport keys (Trigger & Run/Stop) on lower-left */
    cap(0.042f, 0.580f, 40, "TRIGGER", 0xff4e5054, [this](bool down) { if (down) proc.button(Engine::B_TRIGGER); });
    cap(0.042f, 0.708f, 40, "RUN-STOP", 0xffd3302a, [this](bool down) {
        if (!down) return;
        if (proc.value(P_CLOCK) != CK_INT) { say("Host clock: the DAW's transport runs it"); return; }
        proc.setValue(P_RUN, proc.value(P_RUN) ? 0 : 1);
    });
    led(X(0.017f), Y(0.708f), [this] { return proc.led[3].load(); });
    led(X(0.145f), Y(0.556f), [this] { return proc.led[0].load(); });     /* clock LED by TEMPO */

    struct Hold : juce::Timer {
        std::function<void()> fire;
        void timerCallback() override { stopTimer(); if (fire) fire(); }
    };
    auto *hold = new Hold();
    holdTimer.reset(hold);
    hold->fire = [this] { proc.button(Engine::B_BUFFER_SAVE); showOverlay(4, 700); say("BUFFER saved"); };

    /* Helper to add a compact machined key and register it for 30Hz LED refresh */
    auto addPqKey = [&](juce::Rectangle<int> bounds, const juce::String &lbl, juce::Colour acc,
                        std::function<void()> click, std::function<bool()> litFn = nullptr,
                        std::function<juce::String()> dynTxt = nullptr) {
        auto *k = add<pq::PqMiniKey>(lbl, acc, std::move(click), std::move(litFn), std::move(dynTxt));
        k->setBounds(bounds);
        pqRefresh.push_back(k);
        return k;
    };

    /* ---- Top-half Voice Section Randomizers + STRICTLY SEPARATED Patch Bay Randomizer ---- */
    const juce::Colour colRnd(0xff92c8c8), colPatch(0xffe6c38f), colSeq(0xff92d4bc), colFx(0xffc6add4), colRed(0xffe89c90);
    addPqKey({(int)X(0.140f), 10, 68, 22}, "RND OSC", colRnd, [this] { proc.randomizeSection(RND_OSC); say("RANDOMIZED OSC"); });
    addPqKey({(int)X(0.246f), 10, 68, 22}, "RND MIX", colRnd, [this] { proc.randomizeSection(RND_MIX_FOLD); say("RANDOMIZED MIX+FOLD"); });
    addPqKey({(int)X(0.436f), 10, 74, 22}, "RND FOLD", colRnd, [this] { proc.randomizeSection(RND_MIX_FOLD); say("RANDOMIZED MIX+FOLD"); });
    addPqKey({(int)X(0.482f), 10, 72, 22}, "RND VCF", colRnd, [this] { proc.randomizeSection(RND_VCF_EG); say("RANDOMIZED VCF+EG"); });
    addPqKey({(int)X(0.715f), 10, 82, 22}, "RND VOICE", colRnd, [this] { proc.randomizeSection(RND_VOICE_ALL); say("RANDOMIZED VOICE"); });
    /* Patch Bay section: explicitly separated RND PATCH + CLEAR CABLES */
    addPqKey({(int)X(0.812f), 10, 80, 22}, "RND PATCH", colPatch, [this] { proc.randomizeSection(RND_PATCH); repaint(); say("RANDOMIZED PATCH"); });
    addPqKey({(int)X(0.935f), 10, 60, 22}, "CLR CBL", colRed, [this] { proc.setCables({}); repaint(); say("PULLED ALL CABLES"); });

    /* ---- Lower-center-left: 4x4 Illuminated Matrix + 7-Mode Function Bar (incl. Volca ACTV) ---- */
    const int mxX = (int)X(0.168f), mxY = (int)Y(0.505f);
    static const char *const FNM[7] = {"STEP", "ACTV", "LEN", "PAT", "SNAP", "REC", "SHIFT"};
    const juce::Colour FCOL[7] = {
        juce::Colour(0xff92d4bc), juce::Colour(0xff98d6b8), juce::Colour(0xff93c5cc),
        juce::Colour(0xff9ed1a8), juce::Colour(0xffe6c38f), juce::Colour(0xffe89c90), juce::Colour(0xffc6add4)
    };
    for (int f = 0; f < 7; f++) {
        addPqKey({mxX + f * 51, mxY, 49, 24}, FNM[f], FCOL[f],
                 [this, f] { pqState.matrixMode = f; pqState.saveArmed = false; },
                 [this, f] { return pqState.matrixMode == f; });
    }
    /* Sub-bar: A/B section, SEQ1/2 target, BANK cycle, SAVE latch, AB32, FRZ, REC */
    const int sbY = mxY + 28;
    addPqKey({mxX + 0, sbY, 48, 22}, "A", juce::Colour(0xff92d4bc),
             [this] { pqState.editSection ^= 1; },
             [this] { return pqState.editSection == 1; },
             [this] { return pqState.editSection ? juce::String("SEC B") : juce::String("SEC A"); });
    addPqKey({mxX + 51, sbY, 48, 22}, "SEQ1", juce::Colour(0xffeba295),
             [this] { pqState.editTrack ^= 1; proc.setRecTrack(pqState.editTrack); },
             [this] { return pqState.editTrack == 1; },
             [this] { return pqState.editTrack ? juce::String("SEQ2") : juce::String("SEQ1"); });
    addPqKey({mxX + 102, sbY, 54, 22}, "B1", juce::Colour(0xffe6c38f),
             [this] {
                 if (pqState.matrixMode == 4) proc.activeSnapBank = (proc.activeSnapBank + 1) % NSNAP_BANKS;
                 else proc.activePatBank = (proc.activePatBank + 1) % NPAT_BANKS;
             },
             [this] { return pqState.matrixMode == 3 || pqState.matrixMode == 4; },
             [this] {
                 return pqState.matrixMode == 4 ? ("SB " + juce::String(proc.activeSnapBank + 1) + "/8")
                                                : ("PB " + juce::String(proc.activePatBank + 1) + "/4");
             });
    addPqKey({mxX + 159, sbY, 52, 22}, "SAVE", colRed,
             [this] { pqState.saveArmed = !pqState.saveArmed; say(pqState.saveArmed ? "TAP PAT/SNAP PAD TO SAVE" : "SAVE CANCELLED"); },
             [this] { return pqState.saveArmed; });
    addPqKey({mxX + 214, sbY, 48, 22}, "AB32", juce::Colour(0xff9ed1a8),
             [this] { proc.setValue(P_AB_MODE, proc.value(P_AB_MODE) ? 0 : 1); touch(P_AB_MODE); },
             [this] { return proc.value(P_AB_MODE) != 0; });
    addPqKey({mxX + 265, sbY, 45, 22}, "FRZ", juce::Colour(0xff93c5cc),
             [this] { proc.setValue(P_FREEZE, proc.value(P_FREEZE) ? 0 : 1); touch(P_FREEZE); },
             [this] { return proc.value(P_FREEZE) != 0; });
    addPqKey({mxX + 313, sbY, 44, 22}, "REC", colRed,
             [this] {
                 if (proc.value(P_AB_MODE) == 0) proc.setValue(P_AB_MODE, 1);
                 proc.setValue(P_REC, proc.value(P_REC) ? 0 : 1);
                 touch(P_REC);
             },
             [this] { return proc.value(P_REC) != 0; });

    /* 4x4 LED Matrix component */
    auto *mat = add<pq::PqMatrix4x4>(proc, pqState, [this](const juce::String &m) { say(m); });
    mat->setBounds(mxX, sbY + 26, 276, 240);
    pqRefresh.push_back(mat);

    /* Utility & Sequencer Randomizer stack directly beside 4x4 Matrix */
    const int ux = mxX + 282, uy = sbY + 26;
    addPqKey({ux, uy + 0,   75, 24}, "RESET",   juce::Colour(0xffcfc6bc), [this] { proc.button(Engine::B_RESET); say("RESET"); });
    addPqKey({ux, uy + 27,  75, 24}, "CHAIN",   juce::Colour(0xff92d4bc), [this] { proc.setValue(P_CHAIN, proc.value(P_CHAIN) ? 0 : 1); touch(P_CHAIN); }, [this] { return proc.value(P_CHAIN) != 0; });
    addPqKey({ux, uy + 54,  75, 24}, "BUF SAV", juce::Colour(0xffe6c38f), [this] { proc.button(Engine::B_BUFFER_SAVE); say("BUFFER SAVED"); });
    addPqKey({ux, uy + 81,  75, 24}, "BUF RCL", juce::Colour(0xffe6c38f), [this] { proc.button(Engine::B_RECALL); say("BUFFER RECALLED"); });
    addPqKey({ux, uy + 108, 75, 24}, "RND GAT", colSeq, [this] { proc.randomizeSection(RND_SEQ_GATE); say("RANDOMIZED GATES"); });
    addPqKey({ux, uy + 135, 75, 24}, "RND PTC", colSeq, [this] { proc.randomizeSection(RND_SEQ_PITCH); say("RANDOMIZED PITCH"); });
    addPqKey({ux, uy + 162, 75, 24}, "RND XFM", colFx,  [this] { proc.randomizeSection(RND_SEQ_XFORM); say("RANDOMIZED XFORM"); });
    addPqKey({ux, uy + 189, 75, 24}, "RND SEQ", colSeq, [this] { proc.randomizeSection(RND_SEQ_ALL); say("RANDOMIZED SEQ"); });
    addPqKey({ux, uy + 216, 75, 24}, "RND ALL", colRed, [this] { proc.randomizeSection(RND_ALL); repaint(); say("RANDOMIZED ALL"); });

    /* ---- Lower-center-right: Mini 16-Step Swipeable Multi-Slider + 7-pt Switch + Volca Active/Selection Toolbar ---- */
    const int msX = (int)X(0.355f), msY = (int)Y(0.505f), msW = (int)(X(0.678f) - X(0.355f));
    auto *ms = add<pq::PqMultiSlider>(proc, pqState);
    ms->setBounds(msX, msY, msW, 118);
    pqRefresh.push_back(ms);

    const int swY = msY + 122;
    auto *g7 = add<pq::PqGroove7Switch>(proc, [this](int p) { touch(p); });
    g7->setBounds(msX, swY, 380, 24);
    pqRefresh.push_back(g7);

    const int px = msX + 386;
    addPqKey({px + 0,   swY, 66, 24}, "SCL", colFx,
             [this] { proc.setValue(P_PITCH_ATTRACT, (proc.value(P_PITCH_ATTRACT) + 1) % NATTRACT); touch(P_PITCH_ATTRACT); },
             [this] { return proc.value(P_PITCH_ATTRACT) != 0; },
             [this] {
                 static const char *const L[3] = {"AT:SCL", "AT:PLY", "AT:UNP"};
                 return juce::String(L[juce::jlimit(0, 2, proc.value(P_PITCH_ATTRACT))]);
             });
    addPqKey({px + 69,  swY, 68, 24}, "SWP", colFx,
             [this] { proc.setValue(P_SWAP_MODE, (proc.value(P_SWAP_MODE) + 1) % NSWAP); touch(P_SWAP_MODE); },
             [this] { return proc.value(P_SWAP_MODE) != 0; },
             [this] {
                 static const char *const L[3] = {"SW:OFF", "SW:RHY", "SW:P<>R"};
                 return juce::String(L[juce::jlimit(0, 2, proc.value(P_SWAP_MODE))]);
             });
    auto *cmbKey = addPqKey({px + 140, swY, 74, 24}, "COMBO", colPatch, [] {},
                            [this] { return proc.value(P_COMBO) != 0; },
                            [this] { return proc.value(P_COMBO) ? ("CMB " + juce::String(proc.value(P_COMBO))) : juce::String("COMBO"); });
    cmbKey->onClick = [this, cmbKey] {
        juce::PopupMenu m;
        m.addSectionHeader("TRANSFORM COMBO RECIPES");
        for (int i = 0; i < NCOMBO; i++)
            m.addItem(i + 1, juce::String(i) + "  " + COMBO_NAME[i], true, proc.value(P_COMBO) == i);
        juce::Component::SafePointer<Panel> self(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(cmbKey), [self](int r) {
            if (!self || r <= 0) return;
            if (self->proc.value(P_AB_MODE) == 0) self->proc.setValue(P_AB_MODE, 1);
            self->proc.applyCombo(r - 1);
            self->say("COMBO: " + juce::String(COMBO_NAME[r - 1]));
        });
    };
    addPqKey({px + 217, swY, 54, 24}, "BAKE", colSeq,
             [this] { proc.freezeTransformToSeq32(); say("BAKED XFORM TO SEQ32"); });

    /* Row 2 under MultiSlider: Volca Active Step HOLD / ALL / Selection-Only Sequence Edit / Copy / Paste / Groove IO */
    const int actY = swY + 28;
    addPqKey({msX + 0,   actY, 56, 23}, "HOLD", colPatch,
             [this] { proc.toggleActiveHold(); say(proc.isActiveHold() ? "ACTIVE STEP HOLD ON" : "ACTIVE STEP RESTORED"); },
             [this] { return proc.isActiveHold(); });
    addPqKey({msX + 60,  actY, 58, 23}, "ALL ON", colSeq,
             [this] { proc.resetAllActiveSteps(); say("ALL 32 STEPS ACTIVE"); });
    auto *selActKey = addPqKey({msX + 122, actY, 70, 23}, "SEL=ACT", colRnd,
             [this] {
                 const uint32_t secMask = pqState.editSection ? 0xFFFF0000u : 0x0000FFFFu;
                 pqState.selMask = proc.seq32Shown().activeMask & secMask;
                 say("SELECTED ACTIVE STEPS");
             });
    selActKey->onRightClick = [this] {
        pqState.selMask = pqState.editSection ? 0xFFFF0000u : 0x0000FFFFu;
        say("SELECTED ALL 16 IN SECTION");
    };
    addPqKey({msX + 196, actY, 54, 23}, "COPY", colFx,
             [this] {
                 const int n = proc.copySelectedSteps(pqState.editTrack, pqState.selMask);
                 say("COPIED " + juce::String(n) + " SEQ STEPS");
             });
    addPqKey({msX + 254, actY, 64, 23}, "PASTE", colFx,
             [this] {
                 const int n = proc.pasteSelectedSteps(pqState.editTrack, pqState.selMask);
                 say(n > 0 ? ("PASTED " + juce::String(n) + " STEPS") : "CLIPBOARD EMPTY");
             },
             [this] { return proc.clipboardCount() > 0; },
             [this] { return proc.clipboardCount() > 0 ? ("PST(" + juce::String(proc.clipboardCount()) + ")") : juce::String("PASTE"); });
    auto *pDnKey = addPqKey({msX + 322, actY, 44, 23}, "P-", colSeq,
             [this] { proc.editSelectedSteps(pqState.editTrack, pqState.selMask, SEL_PITCH_DELTA, -17); say("SEL PITCH -1"); });
    pDnKey->onRightClick = [this] { proc.editSelectedSteps(pqState.editTrack, pqState.selMask, SEL_PITCH_DELTA, -200); say("SEL PITCH -OCT"); };
    auto *pUpKey = addPqKey({msX + 370, actY, 44, 23}, "P+", colSeq,
             [this] { proc.editSelectedSteps(pqState.editTrack, pqState.selMask, SEL_PITCH_DELTA, +17); say("SEL PITCH +1"); });
    pUpKey->onRightClick = [this] { proc.editSelectedSteps(pqState.editTrack, pqState.selMask, SEL_PITCH_DELTA, +200); say("SEL PITCH +OCT"); };
    auto *uDnKey = addPqKey({msX + 418, actY, 46, 23}, juce::String::fromUTF8("\xc2\xb5-"), colRed,
             [this] { proc.editSelectedSteps(pqState.editTrack, pqState.selMask, SEL_MICRO_DELTA, -40); say("SEL MICRO -"); });
    uDnKey->onRightClick = [this] { proc.editSelectedSteps(pqState.editTrack, pqState.selMask, SEL_MICRO_DELTA, -10); say("SEL MICRO -FINE"); };
    auto *uUpKey = addPqKey({msX + 468, actY, 46, 23}, juce::String::fromUTF8("\xc2\xb5+"), colRed,
             [this] { proc.editSelectedSteps(pqState.editTrack, pqState.selMask, SEL_MICRO_DELTA, +40); say("SEL MICRO +"); });
    uUpKey->onRightClick = [this] { proc.editSelectedSteps(pqState.editTrack, pqState.selMask, SEL_MICRO_DELTA, +10); say("SEL MICRO +FINE"); };
    auto *rotKey = addPqKey({msX + 518, actY, 50, 23}, "ROT", colPatch,
             [this] { proc.editSelectedSteps(pqState.editTrack, pqState.selMask, SEL_ROTATE, +1); say("ROTATED SEL +1"); });
    rotKey->onRightClick = [this] { proc.editSelectedSteps(pqState.editTrack, pqState.selMask, SEL_ROTATE, -1); say("ROTATED SEL -1"); };
    auto *grvIoKey = addPqKey({msX + 572, actY, 84, 23}, "GRV PACK", colSeq, [] {});
    grvIoKey->onClick = [this, grvIoKey] { grooveMenu(localAreaToGlobal(grvIoKey->getBounds())); };

    led(X(0.809f), Y(0.804f), [this] { return proc.midiLed.load(); });  /* (MIDI) */
    /* the patch bay */
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 4; c++) {
            const int g = GRID[r][c];
            const bool out = g < 0;
            const int idx = out ? -1 - g : g;
            auto *j = add<PatchJack>(*this, out, idx);
            j->setBounds(PatchJack::boundsAt(X(PBU[c]), Y(PBV[r])).toNearestInt());
            jacks.push_back({j, out, idx});
        }
    /* at the bottom, where the maker's logo is: the program's window and keys, SETTINGS, PHONE */
    const float by = Y(0.955f), wx = X(0.405f) - 60.0f;   /* (60 to the left: room for EDIT) */
    auto *win = add<Window>(*this);
    win->setBounds((int)wx, (int)by - 25, 380, 50);
    auto *pv = add<TextKey>(juce::String::fromUTF8("\xe2\x97\x80"), [this] { stepProgram(-1); });
    pv->setBounds((int)wx - 44, (int)by - 20, 40, 40);
    pv->tipLabel = "PROGRAM DOWN";
    float kx = wx + 384.0f;
    auto *nx = add<TextKey>(juce::String::fromUTF8("\xe2\x96\xb6"), [this] { stepProgram(1); });
    nx->setBounds((int)kx, (int)by - 20, 40, 40);
    nx->tipLabel = "PROGRAM UP";
    auto *sv = add<TextKey>("SAVE", [this] { writeDialog(); });
    sv->setBounds((int)kx + 48, (int)by - 20, 66, 40);
    auto *ek = add<TextKey>("EDIT", [] {});
    ek->setBounds((int)kx + 122, (int)by - 20, 66, 40);
    kx += 74.0f;
    auto *st = add<TextKey>("SETTINGS", [] {});
    st->setBounds((int)kx + 122, (int)by - 20, 100, 40);
    st->onClick = [this, st] { settingsMenu(localAreaToGlobal(st->getBounds())); };
    auto *ph = add<TextKey>("PHONE", [] {});
    ph->setBounds((int)kx + 230, (int)by - 20, 80, 40);
    ph->onClick = [this, ph] { proc.remote.showPanel(*this, ph->getBounds()); };
    phoneR = ph->getBounds().toFloat();
    ek->onClick = [this, ek] {
        setView(proc.uiView.load() == 1 ? 0 : 1);
        ek->text = proc.uiView.load() == 1 ? "PANEL" : "EDIT";
        ek->repaint();
    };
    edit = std::make_unique<hwui::EditView>(proc, &pqState.selMask);
    addChildComponent(*edit);
    edit->setBounds(0, 0, hwui::EditView::W, hwui::EditView::H);
    if (proc.uiView.load() == 1) {
        setView(1);
        ek->text = "PANEL";
    }
}

void Panel::setView(int v)
{
    proc.uiView = v;
    /* the panel's parts under the EDIT view go away while it shows: their lights and meters would repaint it all the time */
    if (v == 1)
        for (auto *c : getChildren())
            if (c != edit.get() && c->isVisible() && c->getY() < hwui::EditView::H) {
                c->setVisible(false);
                hiddenForEdit.push_back(c);
            }
    edit->setVisible(v == 1);
    if (v != 1) {
        for (auto &c : hiddenForEdit)
            if (c != nullptr) c->setVisible(true);
        hiddenForEdit.clear();
    }
    if (onView) onView();
}

/* ----------------------------------------------------------------------------- the picture --- */
namespace
{
/* the layout's own check (HOLZWEG_LAYCHECK): every scale ring, legend, tab and line of the panel noted as it is
 * drawn, then measured against each other, so that nothing touches (a tick on a line, a tab on a scale) */
namespace lay {
struct Ring { juce::Point<float> c; float r, span; };
struct Box { juce::Rectangle<float> r; juce::String name; bool tab; };
struct Rec { std::vector<Ring> rings; std::vector<Box> boxes; std::vector<juce::Line<float>> lines; };
Rec *rec = nullptr;
void line(juce::Graphics &g, float x1, float y1, float x2, float y2, float lw)
{
    g.drawLine(x1, y1, x2, y2, lw);
    if (rec) rec->lines.push_back({x1, y1, x2, y2});
}
float distTo(juce::Rectangle<float> r, juce::Point<float> p, juce::Point<float> *near = nullptr)
{
    juce::Point<float> q(juce::jlimit(r.getX(), r.getRight(), p.x), juce::jlimit(r.getY(), r.getBottom(), p.y));
    if (near) *near = q;
    return p.getDistanceFrom(q);
}
bool hits(juce::Line<float> l, juce::Rectangle<float> r)
{
    for (int i = 0; i <= 40; i++)
        if (r.contains(l.getPointAlongLineProportionally((float)i / 40.0f))) return true;
    return false;
}
int report(const Rec &R)
{
    int bad = 0;
    auto say = [&](const juce::String &m) { std::fprintf(stderr, "LAYOUT: %s\n", m.toRawUTF8()); bad++; };
    auto where = [](juce::Point<float> c) { return "(" + juce::String((int)c.x) + "," + juce::String((int)c.y) + ")"; };
    for (auto &k : R.rings) {
        for (auto &l : R.lines) {
            juce::Point<float> q;
            float d = l.getDistanceFromPoint(k.c, q);
            if (d < k.r + 1.0f + 8.0f) say("scale " + where(k.c) + " r" + juce::String(k.r, 0) + " is " + juce::String(d - k.r - 1.0f, 1) + " from a line");
        }
        for (auto &b : R.boxes) {
            juce::Point<float> q;
            float d = distTo(b.r, k.c, &q);
            float ang = std::atan2(q.x - k.c.x, -(q.y - k.c.y)) * 180.0f / 3.14159f;
            if (std::fabs(ang) > k.span + 8.0f && !b.tab) continue;    /* (in the scale's open bottom: its own name) */
            if (d < k.r + (b.tab ? 8.0f : 3.0f)) say("scale " + where(k.c) + " touches '" + b.name + "' (" + juce::String(d - k.r, 1) + ")");
        }
        for (auto &o : R.rings)
            if (&o < &k && o.r > 4.0f && k.r > 4.0f && o.c.getDistanceFrom(k.c) < o.r + k.r + 6.0f)
                say("scales " + where(k.c) + " and " + where(o.c) + " too close");
    }
    for (auto &b : R.boxes) {
        if (!b.tab)
            for (auto &l : R.lines)
                if (hits(l, b.r.expanded(4.0f))) say("'" + b.name + "' " + where(b.r.getCentre()) + " on a line");
        for (auto &o : R.boxes)
            if (&o < &b && o.r.expanded(1.0f).intersects(b.r)) say("'" + b.name + "' and '" + o.name + "' overlap");
    }
    return bad;
}
} // namespace lay
/* the print: bold, legible face tuned for desktop scaling */
inline juce::Font cfont(float size) { return font(Face::title, size).withHorizontalScale(0.94f); }
void legend(juce::Graphics &g, const juce::String &t, float cx, float y, float size = 14.0f, float w = 120.0f,
            juce::Justification j = juce::Justification::centred, juce::Colour col = SILK_INK)
{
    g.setColour(col);
    g.setFont(cfont(size * LG));
    g.drawFittedText(t, juce::Rectangle<float>(cx - w * 0.5f, y, w, size * 1.38f).toNearestInt(), j, 1, 0.84f);
    if (lay::rec) {
        float tw = juce::jmin(w, textWidth(cfont(size * LG), t)), x = cx - w * 0.5f;
        if (j.testFlags(juce::Justification::horizontallyCentred)) x = cx - tw * 0.5f;
        else if (j.testFlags(juce::Justification::right)) x = cx + w * 0.5f - tw;
        lay::rec->boxes.push_back({{x, y + size * 0.18f, tw, size * 1.0f}, t, false});
    }
}
/* the scale round a knob: fine ticks over its sweep, a dot at its start (at the top for the ones with a middle) */
void scale(juce::Graphics &g, float x, float y, float capD, bool bipolar, float span = 150.0f, int n = 31)
{
    const float r0 = capD * 0.5f + 3.0f, r1 = capD * 0.5f + 9.0f;
    g.setColour(SILK_INK.withAlpha(0.86f));
    for (int i = 0; i < n; i++) {
        float a = deg(-span + 2.0f * span * (float)i / (float)(n - 1));
        bool lng = i == 0 || i == n - 1 || (bipolar && i == n / 2);
        float rr = lng ? r1 + 3.0f : r1;
        g.drawLine(x + r0 * std::sin(a), y - r0 * std::cos(a), x + rr * std::sin(a), y - rr * std::cos(a), 1.15f);
    }
    if (lay::rec && n > 2) lay::rec->rings.push_back({{x, y}, r1 + 3.6f, span});
}
/* two small names by a scale's open ends (left and right, outside the ticks) */
void endNames(juce::Graphics &g, float x, float y, float capD, const juce::String &l, const juce::String &r, float size)
{
    const float rr = capD * 0.5f + 12.6f + 15.0f, cx = 0.707f * rr, cy = 0.707f * rr;
    legend(g, l, x - cx, y + cy - 0.7f * size, size, 36);
    legend(g, r, x + cx, y + cy - 0.7f * size, size, 36);
}
/* the small waveform pictures */
void glyph(juce::Graphics &g, int kind, juce::Point<float> c, float s)
{
    juce::Path p;
    const float w = s, h = s * 0.62f, x0 = c.x - w * 0.5f, y0 = c.y - h * 0.5f;
    if (lay::rec) lay::rec->boxes.push_back({{x0, y0, w, h}, "glyph " + juce::String(kind), false});
    switch (kind) {
    case 0:   /* sine */
        for (int i = 0; i <= 20; i++) {
            float t = (float)i / 20.0f;
            juce::Point<float> q(x0 + w * t, c.y - h * 0.5f * std::sin(t * 2.0f * PI));
            if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
        }
        break;
    case 1: p.startNewSubPath(x0, y0 + h); p.lineTo(c.x, y0); p.lineTo(x0 + w, y0 + h); break;   /* triangle */
    case 2: p.startNewSubPath(x0, y0 + h); p.lineTo(x0 + w * 0.2f, y0 + h); p.lineTo(x0 + w * 0.2f, y0); p.lineTo(x0 + w * 0.6f, y0);
            p.lineTo(x0 + w * 0.6f, y0 + h); p.lineTo(x0 + w, y0 + h); p.lineTo(x0 + w, y0); break;    /* square */
    case 3: p.startNewSubPath(x0, y0 + h); p.lineTo(x0 + w, y0); p.lineTo(x0 + w, y0 + h); break;     /* saw */
    case 4: {   /* noise */
        juce::Random r(5);
        for (int i = 0; i < 9; i++) {
            float hh = h * (0.3f + 0.7f * r.nextFloat());
            p.startNewSubPath(x0 + w * (float)i / 8.0f, c.y - hh * 0.5f);
            p.lineTo(x0 + w * (float)i / 8.0f, c.y + hh * 0.5f);
        }
        break;
    }
    case 5: p.startNewSubPath(x0, y0); p.lineTo(x0 + w * 0.5f, y0 + h); p.lineTo(x0 + w, y0); p.lineTo(x0 + w, y0 + h); break;   /* saw down */
    default: break;
    }
    g.setColour(SILK_INK);
    g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
}
/* a section's tab on a frame line: a dark pill with pale italic text on silver */
void tab(juce::Graphics &g, const juce::String &t, float cx, float y, float w = 50.0f)
{
    auto r = juce::Rectangle<float>(w, 20.0f).withCentre({cx, y});
    g.setColour(SILK_INK);
    g.fillRoundedRectangle(r, 6.0f);
    if (lay::rec) lay::rec->boxes.push_back({r, "tab " + t, true});
    g.setColour(juce::Colour(0xffeef0f3));
    g.setFont(font(Face::label, 14.5f * LG).italicised());
    g.drawText(t, r, juce::Justification::centred);
}
void pill(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r)
{
    g.setColour(SILK_INK);
    g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
    if (lay::rec) lay::rec->boxes.push_back({r, "pill " + t, false});
    g.setColour(juce::Colour(0xffeef0f3));
    g.setFont(font(Face::label, 13.5f * LG));
    g.drawText(t, r, juce::Justification::centred);
}
} // namespace

namespace
{
/* a big knob's scale: a thin ring with a few ticks out of it (the oscillators, TEMPO), or a crown of fine ticks with
 * longer ones (the rest), over 300 degrees */
void bigScale(juce::Graphics &g, float x, float y, int style)
{
    const float r = DB * 0.5f;
    g.setColour(SILK_INK.withAlpha(0.9f));
    if (style == 0) {
        const float rr = r + 15.0f;
        juce::Path arc;
        arc.addCentredArc(x, y, rr, rr, 0.0f, deg(-150.0f), deg(150.0f), true);
        g.strokePath(arc, juce::PathStrokeType(1.6f));
        for (int i = 0; i < 9; i++) {
            float a = deg(-150.0f + 300.0f * (float)i / 8.0f);
            g.drawLine(x + rr * std::sin(a), y - rr * std::cos(a), x + (rr + 7.0f) * std::sin(a), y - (rr + 7.0f) * std::cos(a), 1.6f);
        }
        if (lay::rec) lay::rec->rings.push_back({{x, y}, rr + 7.6f, 150.0f});
    } else {
        const int n = 41;
        for (int i = 0; i < n; i++) {
            float a = deg(-150.0f + 300.0f * (float)i / (float)(n - 1));
            bool lng = i % 5 == 0;
            float r0 = r + 7.0f, r1 = r + (lng ? 19.0f : 13.0f);
            g.drawLine(x + r0 * std::sin(a), y - r0 * std::cos(a), x + r1 * std::sin(a), y - r1 * std::cos(a), lng ? 1.6f : 1.0f);
        }
        if (lay::rec) lay::rec->rings.push_back({{x, y}, r + 19.6f, 150.0f});
    }
}
/* an arrow: the small knob's line to the big knob it changes, and on to the next small knob */
void arrow(juce::Graphics &g, float x0, float x1, float y)
{
    g.setColour(SILK_INK.withAlpha(0.85f));
    g.drawLine(x0, y, x1, y, 1.5f);
    juce::Path h;
    h.addTriangle(x1, y, x1 + 9.0f, y - 4.0f, x1 + 9.0f, y + 4.0f);
    g.fillPath(h);
}
/* a patch point's name: inputs printed dark on brushed silver, outputs crisp silver inside a dark charcoal box */
void jackName(juce::Graphics &g, const juce::String &t, float cx, float y, bool out)
{
    auto f = cfont(15.5f * LG);
    const float w = 88.0f;
    if (out) {
        float tw = juce::jmin(w, textWidth(f, t) + 8.0f);
        auto b = juce::Rectangle<float>(tw, 19.0f).withCentre({cx, y + 9.5f});
        g.setColour(SILK_INK.withAlpha(0.92f));
        g.fillRoundedRectangle(b, 2.5f);
        g.setColour(juce::Colour(0xfff4f2ee));
        g.setFont(f);
        g.drawFittedText(t, b.toNearestInt(), juce::Justification::centred, 1, 0.82f);
        if (lay::rec) lay::rec->boxes.push_back({b, t, false});
    } else
        legend(g, t, cx, y - 1.5f, 15.5f, w);
}
/* Color-coded lower-deck section card with tinted backdrop, crisp header strip, and subtle border */
void sectionCard(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &title, juce::Colour accent)
{
    g.setColour(accent.withAlpha(0.085f));
    g.fillRoundedRectangle(r, 6.0f);
    g.setColour(accent.withAlpha(0.38f));
    g.drawRoundedRectangle(r, 6.0f, 1.2f);
    auto hdr = r.withHeight(15.5f);
    g.setColour(accent.withAlpha(0.20f));
    g.fillRoundedRectangle(hdr, 5.0f);
    g.setColour(accent.darker(0.42f));
    g.setFont(font(Face::label, 11.5f));
    g.drawFittedText(title, hdr.reduced(7.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.88f);
}
} // namespace

void Panel::paintBackground(juce::Graphics &g, float sc)
{
    using namespace juce;
    (void)sc;
    auto face = Rectangle<float>(CHEEK, 0, IW, (float)H);

    /* ---- Brushed satin pastel-silver anodized face (calm sage-mint upper + warm blush-taupe lower deck) ---- */
    {
        const float divY = Y(0.495f);
        const float pbX = X(0.806f);

        /* Base brushed neutral-warm silver (right patch bay & bottom bar) */
        ColourGradient metal(Colour(0xffdfdbd6), face.getX(), 0.0f, Colour(0xffc9c4be), face.getX(), (float)H, false);
        metal.addColour(0.50, Colour(0xffd5d0ca));
        g.setGradientFill(metal);
        g.fillRect(face);

        /* Top-half Voice zone: whisper-soft calm pastel sage-mint silver */
        ColourGradient upperTint(Colour(0xffd9e4de), face.getX(), 0.0f, Colour(0xffcdd9d2), face.getX(), divY, false);
        g.setGradientFill(upperTint);
        g.fillRect(Rectangle<float>(face.getX(), 0.0f, pbX - face.getX(), divY));

        /* Lower Sequencer/Groove/Transform deck: whisper-soft complementary warm blush-taupe silver */
        ColourGradient lowerTint(Colour(0xffe5dbd5), face.getX(), divY, Colour(0xffd7cbc4), face.getX(), Y(0.916f), false);
        g.setGradientFill(lowerTint);
        g.fillRect(Rectangle<float>(face.getX(), divY, pbX - face.getX(), Y(0.916f) - divY));

        /* Subtle horizontal brushed-aluminum hairline grain */
        juce::Random gr(2026);
        for (int y = 0; y < H; y += 2) {
            const float a = 0.012f + 0.016f * gr.nextFloat();
            g.setColour((gr.nextBool() ? Colours::white : Colour(0xff2c2623)).withAlpha(a));
            g.fillRect(face.getX(), (float)y, face.getWidth(), 1.0f);
        }
        /* Soft warm studio sheen from upper-left lamp */
        ColourGradient sheen(Colour(0xfffffbf6).withAlpha(0.20f), X(0.32f), Y(0.18f), Colours::transparentWhite, X(0.95f), Y(0.95f), true);
        g.setGradientFill(sheen);
        g.fillRect(face);

        /* Subtle machined hairline separators */
        g.setColour(SILK_SUB.withAlpha(0.42f));
        g.drawLine(X(0.012f), divY, X(0.798f), divY, 1.3f);
        g.setColour(Colour(0xfffaf5ef).withAlpha(0.55f));
        g.drawLine(X(0.012f), divY + 1.3f, X(0.798f), divY + 1.3f, 1.0f);

        g.setColour(SILK_SUB.withAlpha(0.36f));
        g.drawLine(X(0.012f), Y(0.916f), X(0.798f), Y(0.916f), 1.1f);
        g.setColour(Colour(0xfffaf5ef).withAlpha(0.48f));
        g.drawLine(X(0.012f), Y(0.916f) + 1.1f, X(0.798f), Y(0.916f) + 1.1f, 0.9f);

        g.setColour(SILK_SUB.withAlpha(0.42f));
        g.drawLine(pbX, 12.0f, pbX, Y(0.92f), 1.3f);
        g.setColour(Colour(0xfffaf5ef).withAlpha(0.55f));
        g.drawLine(pbX + 1.3f, 12.0f, pbX + 1.3f, Y(0.92f), 1.0f);

        /* ---- Color-coded lower-deck section cards (Groove, Warp, Phrase, Firework/Slice, Scale/AB, Mod/EG) ---- */
        sectionCard(g, {X(0.014f), 684.0f, X(0.163f) - X(0.014f), 101.0f}, "SCALE / AB LOOP",        Colour(0xff1e7f8c));
        sectionCard(g, {X(0.353f), 609.0f, X(0.500f) - X(0.353f),  89.0f}, "3D GROOVE  (R-CLK PACK)", Colour(0xff228c6c));
        sectionCard(g, {X(0.503f), 609.0f, X(0.678f) - X(0.503f),  89.0f}, "ELASTIC WARP",            Colour(0xffc27b26));
        sectionCard(g, {X(0.353f), 701.0f, X(0.549f) - X(0.353f),  87.0f}, "PHRASE / STORY",          Colour(0xffc7594c));
        sectionCard(g, {X(0.552f), 701.0f, X(0.678f) - X(0.552f),  87.0f}, "FIREWORK / 5v7 / SLICE",  Colour(0xff7d58a6));
        sectionCard(g, {X(0.682f), 434.0f, X(0.802f) - X(0.682f), 182.0f}, "SEQ MOD / SPACE",         Colour(0xff4a7864));
        sectionCard(g, {X(0.682f), 620.0f, X(0.802f) - X(0.682f), 168.0f}, "ENVELOPES",               Colour(0xff4a7864));
    }

    lay::Rec rec;
    static const bool check = std::getenv("HOLZWEG_LAYCHECK") != nullptr;
    if (check) lay::rec = &rec;
    /* the knobs' print: their names, scales, ends, arrows */
    std::map<int, Point<float>> at;
    for (auto &k : KNOBS) at[k.p] = {X(k.u), Y(k.v)};
    Rectangle<float> tabOsc, tabVcw, tabVcf, tabSeq, tabEg;
    for (auto &k : KNOBS) {
        const float x = X(k.u), y = Y(k.v);
        if (k.big) {
            bigScale(g, x, y, k.style);
            const float ty = y - Y(0.092f) - (k.style == 0 ? 24.0f : 20.0f);
            String nm = String::fromUTF8(k.name);
            const bool wave = k.p == P_VCO_FREQ || k.p == P_MOD_FREQ;
            const float nx = wave ? x + 28.0f : x;
            legend(g, nm, nx, ty, 22.0f, 250.0f);
            if (wave) {     /* the oscillator's wave beside its name */
                float tw = textWidth(cfont(22.0f), nm);
                Path w;
                const float gx = nx + tw * 0.5f + 8.0f, gy = ty + 14.0f;
                if (k.p == P_VCO_FREQ)
                    for (int i = 0; i <= 16; i++) {
                        Point<float> q(gx + 18.0f * (float)i / 16.0f, gy - 6.0f * std::sin((float)i / 16.0f * 2.0f * juce::MathConstants<float>::pi));
                        if (i == 0) w.startNewSubPath(q); else w.lineTo(q);
                    }
                else { w.startNewSubPath(gx, gy + 7.0f); w.lineTo(gx + 9.0f, gy - 7.0f); w.lineTo(gx + 18.0f, gy + 7.0f); }
                g.setColour(SILK_INK);
                g.strokePath(w, PathStrokeType(2.0f));
            }
            auto tr = Rectangle<float>(textWidth(cfont(22.0f), nm), 24.0f).withCentre({nx, ty + 14.0f});
            if (k.p == P_VCO_FREQ) tabOsc = tr;
            if (k.p == P_FOLD) tabVcw = tr;
            if (k.p == P_CUTOFF) tabVcf = tr;
            if (k.p == P_TEMPO) tabSeq = tr;
            const float ex = DB * 0.5f + 4.0f, ey = DB * 0.5f + 25.0f;
            if (*k.lo) legend(g, k.lo, x - ex, y + ey, 15.0f, 60);
            if (*k.hi) legend(g, k.hi, x + ex, y + ey, 15.0f, 60);
        } else {
            const bool isLowerDeck = k.v > 0.50f;
            const bool isRightCol = isLowerDeck && k.u > 0.68f;
            const float lblSz = isLowerDeck ? (isRightCol ? 15.5f : 16.5f) : 18.0f;
            const float lblDy = isLowerDeck ? (isRightCol ? 38.0f : 39.5f) : 44.0f;
            const float lblW  = isLowerDeck ? (isRightCol ? 82.0f : 92.0f) : 132.0f;
            const Colour acc = sectionAccent(k.p);
            const Colour ink = (isLowerDeck && acc.getAlpha() > 0) ? acc.darker(0.55f) : SILK_INK;
            if (k.style == 3) legend(g, String::fromUTF8(k.name), x + 48.0f, y - 12.0f, lblSz, 74.0f, Justification::centred, ink);
            else legend(g, String::fromUTF8(k.name), x, y - lblDy, lblSz, lblW, Justification::centred, ink);
            const float endY = isLowerDeck ? y + 14.5f : y + 17.5f;
            if (*k.lo) legend(g, k.lo, x - 29.0f, endY, 12.0f, 36);
            if (*k.hi) legend(g, k.hi, x + 29.0f, endY, 12.0f, 36);
            if (k.p == P_TRIGMIX) tabEg = Rectangle<float>(90.0f, 20.0f).withCentre({x, y - 30.0f});
            if (k.style == 1) {
                /* the tick at noon above it; its arrow to the big knob on its left, its line to the next one */
                g.setColour(SILK_INK.withAlpha(0.85f));
                g.drawLine(x, y - DS * 0.5f - 8.0f, x, y - DS * 0.5f - 2.0f, 1.5f);
                const int big = k.p == P_VCO_EG1 ? P_VCO_FREQ : k.p == P_MOD_EG1 ? P_MOD_FREQ : k.p == P_VCW_EG1 ? P_FOLD : P_CUTOFF;
                const int next = k.p == P_VCO_EG1 ? P_VCO_SEQ1 : k.p == P_MOD_EG1 ? P_MOD_SEQ2 : k.p == P_VCW_EG1 ? P_VCW_SEQ1 : P_VCF_SEQ2;
                const float bx = at[big].x + DB * 0.5f + (big == P_VCO_FREQ || big == P_MOD_FREQ ? 26.0f : 22.0f);
                arrow(g, x - DS * 0.5f - 5.0f, bx, y);
                g.drawLine(x + DS * 0.5f + 5.0f, y, at[next].x - DS * 0.5f - 5.0f, y, 1.5f);
            }
        }
    }
    /* ORDER: the toggle, its three positions and their brackets */
    {
        const float x = X(U_ORDER), y = Y(V_ORDER);
        legend(g, "ORDER", x, y - 69.0f, 17.5f, 84);
        legend(g, String::fromUTF8("VCW\xe2\x86\x92VCF"), x, y - 45.0f, 14.0f, 94);
        legend(g, String::fromUTF8("VCF\xe2\x86\x92VCW"), x, y + 30.0f, 14.0f, 94);
        legend(g, "PARALLEL", x + 56.0f, y - 8.0f, 14.0f, 76);
        g.setColour(SILK_INK.withAlpha(0.8f));
        g.drawLine(x + 32.0f, y - 28.0f, x + 52.0f, y - 28.0f, 1.2f);
        g.drawLine(x + 52.0f, y - 28.0f, x + 52.0f, y - 12.0f, 1.2f);
        g.drawLine(x + 32.0f, y + 28.0f, x + 52.0f, y + 28.0f, 1.2f);
        g.drawLine(x + 52.0f, y + 28.0f, x + 52.0f, y + 12.0f, 1.2f);
    }
    /* Lower-left transport legends */
    legend(g, "TRIGGER", X(0.042f), Y(0.580f) - 44.0f, 16.5f, 88);
    legend(g, "RUN / STOP", X(0.042f), Y(0.708f) - 44.0f, 16.5f, 96);

    /* the patch bay */
    {
        auto f = cfont(19.0f);
        g.setFont(f);
        g.setColour(SILK_INK);
        float cx = X(0.892f), w1 = textWidth(f, "IN / "), w2 = textWidth(f, "OUT") + 8.0f;
        float x = cx - (w1 + w2) * 0.5f, y = Y(0.036f) - 10.0f;
        g.drawText("IN / ", Rectangle<float>(x, y, w1, 22), Justification::centredLeft);
        g.fillRoundedRectangle(Rectangle<float>(x + w1, y + 1.0f, w2, 20), 2.5f);
        g.setColour(Colour(0xfff4f2ee));
        g.drawText("OUT", Rectangle<float>(x + w1, y + 1.0f, w2, 20), Justification::centred);
        szoom::record(Rectangle<float>(X(0.80f), 0, X(1.0f) - X(0.80f), (float)H), Rectangle<float>(x, y, w1 + w2, 24));
    }
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 4; c++) {
            const int gi = GRID[r][c];
            const bool out = gi < 0;
            jackName(g, out ? OUT_NAME[-1 - gi] : IN_NAME[gi], X(PBU[c]), Y(PBV[r]) - 48.0f, out);
        }
    g.setColour(SILK_INK.withAlpha(0.8f));
    g.drawLine(X(0.809f) + 9.0f, Y(0.804f), X(0.809f) + 16.0f, Y(0.804f), 1.5f);   /* (MIDI's light: "-") */
    /* the sections, for the zoom */
    szoom::record(Rectangle<float>(X(0.0f), 0, X(0.335f) - X(0.0f), Y(0.50f)), tabOsc);
    szoom::record(Rectangle<float>(X(0.325f), 0, X(0.80f) - X(0.325f), Y(0.26f)), tabVcw);
    szoom::record(Rectangle<float>(X(0.325f), Y(0.25f), X(0.80f) - X(0.325f), Y(0.50f) - Y(0.25f)), tabVcf);
    szoom::record(Rectangle<float>(X(0.0f), Y(0.50f), X(0.68f) - X(0.0f), Y(0.92f) - Y(0.50f)), tabSeq);
    szoom::record(Rectangle<float>(X(0.68f), Y(0.50f), X(0.805f) - X(0.68f), Y(0.92f) - Y(0.50f)), tabEg);
    /* the name, bottom left */
    {
        auto f = cfont(44.0f);
        g.setFont(f);
        g.setColour(SILK_INK);
        const float x = X(0.045f), y = Y(0.955f) - 22.0f;
        g.drawText("HOLZWEG pq", Rectangle<float>(x, y, 360, 46), Justification::centredLeft);
        float w = textWidth(f, "HOLZWEG pq");
        g.fillRect(Rectangle<float>(x + w + 12.0f, y + 9.0f, 2.0f, 28.0f));
        g.setFont(cfont(17.0f));
        g.drawText("GROOVE & PHRASE", Rectangle<float>(x + w + 22.0f, y + 5.0f, 240, 18), Justification::centredLeft);
        g.drawText("GENERATIVE SYNTH", Rectangle<float>(x + w + 22.0f, y + 23.0f, 240, 18), Justification::centredLeft);
    }
    /* the maker's tag: crisp dark ink under the patch bay */
    {
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation(-0.012f, X(0.89f), Y(0.955f)));
        drawTag(g, Rectangle<float>(160, 36).withCentre({X(0.89f), Y(0.955f)}), SILK_INK.withAlpha(0.82f), RectanglePlacement::centred);
    }
    for (float u : {0.012f, 0.334f, 0.650f, 0.985f}) drawScrew(g, {X(u), Y(0.022f)}, 7.0f);
    for (float u : {0.012f, 0.334f, 0.790f, 0.985f}) drawScrew(g, {X(u), Y(0.975f)}, 7.0f);
    drawPanelEdge(g, face);
    if (check) {
        lay::rec = nullptr;
        std::fprintf(stderr, "LAYOUT: %d problems\n", lay::report(rec));
    }
    /* Gentle aluminum edge bevel & studio vignette (keeps silver clean & bright) */
    {
        ColourGradient top(Colours::white.withAlpha(0.22f), 0, 0, Colours::transparentWhite, 0, 22.0f, false);
        g.setGradientFill(top);
        g.fillRect(face.withHeight(22.0f));
        ColourGradient bot(Colours::transparentBlack, 0, (float)H - 28.0f, Colours::black.withAlpha(0.14f), 0, (float)H, false);
        g.setGradientFill(bot);
        g.fillRect(face.withTop((float)H - 28.0f));
    }
    /* the walnut cheeks */
    drawWood(g, Rectangle<float>(0, 0, CHEEK, (float)H), 11);
    drawWood(g, Rectangle<float>((float)W - CHEEK, 0, CHEEK, (float)H), 23);
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    float full = sharp.full(sc);
    if (!keptTried) {   /* (a window opened again: the picture the last one drew, if it fits) */
        keptTried = true;
        if (keptFace->img.isValid() && std::abs(keptFace->scale - full) < 0.01f) { background = keptFace->img; backgroundScale = full; }
    }
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = swtd::picture(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
        keptFace->img = background; keptFace->scale = full;
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float d) { paintBackground(zg, d); });
}

void Panel::paintOverChildren(juce::Graphics &g)
{
    if (edit != nullptr && edit->isVisible()) return;   /* (no cables over the EDIT view) */
    auto cab = proc.cables();
    int n = 0;
    for (auto &c : cab)
        if (c.out >= 0 && c.in >= 0) {
            auto a = jackCentre(true, c.out), b = jackCentre(false, c.in);
            paintCable(g, a, b, juce::Colour(CABLE_COL[(c.out * 3 + c.in) % 8]), c.in, true, true);
            n++;
        }
    if (dragOut >= 0)
        paintCable(g, jackCentre(true, dragOut), dragAt, juce::Colour(CABLE_COL[(dragOut * 5) % 8]), 1, true, true);
    else if (dragIn >= 0)
        paintCable(g, dragAt, jackCentre(false, dragIn), juce::Colour(CABLE_COL[(dragIn * 5) % 8]), 1, true, true);
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
    for (auto &c : pqRefresh)
        if (c != nullptr && c->isVisible()) c->repaint();
    for (int s = 0; s < 2; s++) {
        int w = proc.lenWant[s].exchange(-1);
        if (w > 0) {
            proc.setValue(s ? P_LEN2 : P_LEN1, w);
            showOverlay(2 + s);
        }
    }
    auto cab = proc.cables();
    bool same = cab.size() == cablesShown.size();
    for (size_t i = 0; same && i < cab.size(); i++) same = cab[i].out == cablesShown[i].out && cab[i].in == cablesShown[i].in;
    if (!same) {
        cablesShown = cab;
        repaint();
    }
    if (int i = watch.poll(proc); i >= 0 && isShowing()) {
        auto *moved = proc.getParameters()[i];
        for (int p = 0; p < NPARAM; p++)
            if (proc.param(p) == moved) { touch(p); break; }
    }
}

std::vector<szoom::Section> Panel::zoomSections()
{
    auto v = szoom::collect([this](juce::Graphics &g) { paintBackground(g, 1.0f); });
    return v;
}

/* ============================================================================== the editor === */
HolzwegEditor::HolzwegEditor(HolzwegProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, HolzwegPanel::W, HolzwegPanel::H);
    auto sections = [this] {
        zoom.setSections(swtd::HelpSettings::zoom() && proc.uiView.load() != 1 ? panel.zoomSections() : std::vector<szoom::Section>());
    };
    sections();
    panel.onView = sections;
    const double W = HolzwegPanel::W, H = HolzwegPanel::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H);
    fit = juce::jlimit(0.3, 1.6, fit);
    /* the first time: at most 100 % and about 70 % of the screen (a host's own frame round it); after that as it was
       left, never larger than the screen */
    double first = juce::jmin(1.0, 0.70 * area.getWidth() / W, 0.70 * area.getHeight() / H);
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.3), (int)(H * 0.3), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = keptSet ? keptScale : winsize::last("HOLZWEG", first);
    s = juce::jlimit(0.3, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, juce::String::fromUTF8("HOLZWEG"));
    help.withZoom();
    help.onChange = sections;
    addAndMakeVisible(help);
    placeHelp();
    swtd::fitToScreen(*this);
    tips.setFinder([](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (auto *k = dynamic_cast<Knob *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Slide *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Cap *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Window *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<TextKey *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<BitLed *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<PatchJack *>(&c)) return k->tip();
        return {};
    });
    if (welcome::pending("HOLZWEG")) {
        welcome::Card::Info wi;
        wi.plugin = "HOLZWEG";
        wi.title = "HOLZWEG";
        wi.glow = rvui::col::accent;
        for (int i = 1; i < hw::NFACTORY && i <= 3; i++) {
            juce::String n(hw::FACTORY[i].name);
            wi.signature.add(n.startsWith("SIG ") ? n.substring(4) : n);
        }
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<HolzwegEditor>(this)] {
            if (sp != nullptr) sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

HolzwegEditor::~HolzwegEditor()
{
    mknob::release();
    if (sized && getWidth() > 0) {
        double s = (double)getWidth() / (double)HolzwegPanel::W;
        proc.uiScale = (float)s;
        proc.uiScaleSet = true;
        winsize::remember("HOLZWEG", s);
    }
}

void HolzwegEditor::placeHelp()
{
    /* (under the panel, right of PHONE) */
    {   /* ? + Ko-fi centred between the screw beside PHONE and the logo, level with PHONE */
        auto ph = panel.phoneArea();
        help.place(0.8014f, ph.getCentreY() / (float)HolzwegPanel::H, 0.01556f);
    }
}

void HolzwegEditor::resized()
{
    const float s = (float)getWidth() / (float)HolzwegPanel::W;
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    placeHelp();
    zoom.resized();
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("HOLZWEG", (double)s);
}
