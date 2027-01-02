/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HOLZWEG) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "SwtdPresets.h"
#include <algorithm>
#include <cmath>
#include "PanelDialog.h"
#include "SwtdWelcome.h"
#include "WindowSize.h"
#include "PluginEditor.h"
#include "BinaryData.h"
#include "SwtdFolder.h"
#include "../common/SwtdReachXml.h"
#include "../dsp/EnvReach.h"

/* the ENV AMOUNT knobs: a project or a preset from before their longer reach is converted when it is read */
static bool isEnvAmount(const juce::String &id) { return id == "vcf_eg1"; }

using namespace hw;

/* ------------------------------------------------------------------------------- parameters --- */
juce::AudioProcessorValueTreeState::ParameterLayout HolzwegProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < NPARAM; p++) {
        const ParamDef &d = PARAMS[p];
        layout.add(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID{d.id, 1}, d.name, d.lo, d.hi, d.def,
            juce::AudioParameterIntAttributes().withStringFromValueFunction([p](int v, int) {
                char t[32];
                paramText(p, v, t, sizeof t);
                return juce::String(t);
            })));
    }
    /* FINISH: the console at the end (on unless switched off) */
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"finish", 1}, "Finish", true));
    return layout;
}

HolzwegProcessor::HolzwegProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "HOLZWEG", createLayout())
{
    for (int p = 0; p < NPARAM; p++)
        params[p] = apvts.getParameter(PARAMS[p].id);
    welcome::firstRun("HOLZWEG", winsize::file("HOLZWEG").existsAsFile());
    loadUserPrograms();
    grooveBank.loadFactory();
    pendingGrooveBank = grooveBank;
    live = FACTORY[0];
    seqSnap = FACTORY[0].seq;
    bufSnap = FACTORY[0].buf;
    seq32Snap = FACTORY[0].seq32;
    buf32Snap = FACTORY[0].buf32;
    applyProgram(FACTORY[0], true);
    setupRemote();
}

void HolzwegProcessor::loadSound(const Program &p)
{
    compare = false;
    applyProgram(p, true);
    setProgramName(juce::String(p.name));
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

static juce::String nameOf(const char *id)
{
    for (auto &d : PARAMS)
        if (juce::String(d.id) == id) return d.name;
    return id;
}

/* the phone remote: the knobs that change a patch the most, TRIGGER, RUN, the programs */
void HolzwegProcessor::setupRemote()
{
    for (auto id : {"fold", "bias", "cutoff", "res", "fmode", "blend"}) remote.addParam(id, nameOf(id), "VOICE");
    for (auto id : {"tempo", "corrupt1", "corrupt2", "range1", "range2", "eg1_dec", "eg2_dec"}) remote.addParam(id, nameOf(id), "SEQ");
    remote.addAction("trigger", "Trigger", "SEQ", [this] { button(Engine::B_TRIGGER); }, swtd::remote::Kind::pad);
    remote.addAction("run", "Run / Stop", "SEQ", [this] { setValue(P_RUN, value(P_RUN) ? 0 : 1); }, swtd::remote::Kind::pad);
    remote.setPresetHooks([this](int d) {
                              const int n = programCount();
                              if (n > 0)
                                  setCurrentProgram((juce::jlimit(0, n - 1, getCurrentProgram()) + d + n) % n);
                          },
                          [this] { return programName(); });
    remote.start();
}

int HolzwegProcessor::value(int p) const { return (int)std::lround(params[p]->convertFrom0to1(params[p]->getValue())); }
void HolzwegProcessor::setValue(int p, int v)
{
    auto *q = params[p];
    v = juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, v);
    swtd::gestureBegin(q);
    q->setValueNotifyingHost(q->convertTo0to1((float)v));
    swtd::gestureEnd(q);
}

void HolzwegProcessor::command(Cmd c, int v, int a, int b, uint32_t m)
{
    int s1, n1, s2, n2;
    fifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 > 0)
        cmds[(size_t)s1] = {(int)c, v, a, b, m};
    else if (n2 > 0)
        cmds[(size_t)s2] = {(int)c, v, a, b, m};
    fifo.finishedWrite(n1 + n2);
}

void HolzwegProcessor::setGrooveDepthPreset(int idx)
{
    if (idx < 0 || idx >= NGROOVE_PRESET) return;
    setValue(P_GROOVE_DEPTH, GROOVE_DEPTH_PRESETS[idx]);
}

void HolzwegProcessor::applyCombo(int comboIdx)
{
    if (comboIdx < 0 || comboIdx >= NCOMBO) return;
    const ComboRecipe &c = COMBOS[comboIdx];
    setValue(P_COMBO, comboIdx);
    setValue(P_TIME_WARP, c.timeWarp);
    setValue(P_TIME_CURVE, c.timeCurve);
    setValue(P_PITCH_WARP, c.pitchWarp);
    setValue(P_PITCH_ATTRACT, c.attract);
    setValue(P_SPLIT_MODE, c.split);
    setValue(P_SWAP_MODE, c.swap);
    setValue(P_STORY_MODE, c.story);
    setValue(P_STORY_AMT, c.storyAmt);
    setValue(P_BASS_MELODY, c.bassMel);
    setValue(P_SCATTER, c.scatter);
    setValue(P_TORSION, c.torsion);
    setValue(P_SLICE, c.slice);
}

void HolzwegProcessor::freezeTransformToSeq32()
{
    command(C_FREEZE_BAKE);
    applyCombo(0);
}

void HolzwegProcessor::setActiveStep(int step, bool on)
{
    if (value(P_AB_MODE) == 0) setValue(P_AB_MODE, 1);
    setCell32(Engine::CELL_ACTIVE, 0, step & 31, on ? 1 : 0);
}

void HolzwegProcessor::setActiveMask(uint32_t mask)
{
    if (value(P_AB_MODE) == 0) setValue(P_AB_MODE, 1);
    command(C_ACTIVE_MASK, 0, 0, 0, mask);
}

void HolzwegProcessor::toggleActiveHold()
{
    if (!activeHoldOn) {
        heldActiveBackup = seq32Shown().activeMask;
        activeHoldOn = true;
    } else {
        activeHoldOn = false;
        setActiveMask(heldActiveBackup);
    }
}

void HolzwegProcessor::resetAllActiveSteps()
{
    activeHoldOn = false;
    heldActiveBackup = 0xFFFFFFFFu;
    setActiveMask(0xFFFFFFFFu);
}

void HolzwegProcessor::editSelectedSteps(int track, uint32_t selMask, int op, int arg)
{
    if (selMask == 0u) return;
    if (value(P_AB_MODE) == 0) setValue(P_AB_MODE, 1);
    command(C_SEL_EDIT, arg, track ? 1 : 0, op, selMask);
}

int HolzwegProcessor::copySelectedSteps(int track, uint32_t selMask)
{
    const Seq32 m = seq32Shown();
    return hw::copySelectedSteps(m, track ? 1 : 0, selMask, stepClip);
}

int HolzwegProcessor::pasteSelectedSteps(int track, uint32_t dstMask)
{
    if (stepClip.count <= 0 || dstMask == 0u) return 0;
    if (value(P_AB_MODE) == 0) setValue(P_AB_MODE, 1);
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        pendingClip = stepClip;
    }
    command(C_SEL_PASTE, 0, track ? 1 : 0, 0, dstMask);
    int dstCnt = 0;
    for (int i = 0; i < NSTEP32; i++) if ((dstMask >> i) & 1u) dstCnt++;
    return dstCnt;
}

hw::GrooveBank HolzwegProcessor::grooveBankShown() const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    return grooveBank;
}

juce::String HolzwegProcessor::grooveName(int idx) const
{
    idx = juce::jlimit(0, NGROOVE - 1, idx);
    juce::SpinLock::ScopedLockType lock(progLock);
    return juce::String(grooveBank.slot[idx].name);
}

bool HolzwegProcessor::loadGroovePackJson(const juce::File &file)
{
    const juce::var root = juce::JSON::parse(file);
    if (!root.isArray() && !root.isObject()) return false;
    const juce::var arr = root.isArray() ? root : root.getProperty("grooves", juce::var());
    if (!arr.isArray() || arr.size() <= 0) return false;
    GrooveBank next = grooveBankShown();
    int loaded = 0;
    for (int i = 0; i < arr.size() && i < NGROOVE; i++) {
        const auto &item = arr[i];
        if (!item.isObject()) continue;
        const int slotIdx = item.hasProperty("slot") ? juce::jlimit(0, NGROOVE - 1, (int)item["slot"]) : i;
        auto &sl = next.slot[slotIdx];
        if (item.hasProperty("name")) {
            juce::String nm = item["name"].toString().substring(0, 23);
            std::memset(sl.name, 0, sizeof sl.name);
            std::strncpy(sl.name, nm.toRawUTF8(), sizeof(sl.name) - 1);
        }
        auto readArr = [](const juce::var &v, auto assign) {
            if (!v.isArray()) return;
            for (int k = 0; k < 16 && k < v.size(); k++) assign(k, (int)v[k]);
        };
        readArr(item["timing"], [&](int k, int val) { sl.timing[k] = (int8_t)juce::jlimit(-50, 50, val); });
        readArr(item["accent"], [&](int k, int val) { sl.accent[k] = (uint8_t)juce::jlimit(30, 127, val); });
        readArr(item["gate"],   [&](int k, int val) { sl.gate[k]   = (uint8_t)juce::jlimit(30, 140, val); });
        next.custom[slotIdx] = true;
        loaded++;
    }
    if (loaded == 0) return false;
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        grooveBank = next;
        pendingGrooveBank = next;
    }
    grooveSet.store(true);
    return true;
}

bool HolzwegProcessor::exportGroovePackJson(const juce::File &file) const
{
    const GrooveBank gb = grooveBankShown();
    juce::Array<juce::var> list;
    for (int i = 0; i < NGROOVE; i++) {
        auto *obj = new juce::DynamicObject();
        obj->setProperty("slot", i);
        obj->setProperty("name", juce::String(gb.slot[i].name));
        juce::Array<juce::var> tim, acc, gat;
        for (int k = 0; k < 16; k++) {
            tim.add((int)gb.slot[i].timing[k]);
            acc.add((int)gb.slot[i].accent[k]);
            gat.add((int)gb.slot[i].gate[k]);
        }
        obj->setProperty("timing", tim);
        obj->setProperty("accent", acc);
        obj->setProperty("gate", gat);
        list.add(juce::var(obj));
    }
    auto *root = new juce::DynamicObject();
    root->setProperty("format", "HOLZWEGpq-grooves-v1");
    root->setProperty("grooves", list);
    return file.replaceWithText(juce::JSON::toString(juce::var(root), false));
}

bool HolzwegProcessor::importMidiGrooveToSlot(const juce::File &file, int slotIdx)
{
    if (slotIdx <= 0 || slotIdx >= NGROOVE) return false;
    juce::FileInputStream in(file);
    if (!in.openedOk()) return false;
    juce::MidiFile mf;
    if (!mf.readFrom(in)) return false;
    const short tpqRaw = mf.getTimeFormat();
    if (tpqRaw <= 0) return false;
    const double tpq = (double)tpqRaw;
    const double stepTicks = tpq * 0.25; /* 16th-note step in MIDI ticks */
    const double barTicks = stepTicks * 16.0;

    double sumTim[16] = {}, sumVel[16] = {}, sumDur[16] = {};
    int cnt[16] = {};
    for (int t = 0; t < mf.getNumTracks(); t++) {
        const auto *tr = mf.getTrack(t);
        if (tr == nullptr) continue;
        juce::MidiMessageSequence seq(*tr);
        seq.updateMatchedPairs();
        for (int i = 0; i < seq.getNumEvents(); i++) {
            auto *ev = seq.getEventPointer(i);
            if (!ev->message.isNoteOn()) continue;
            const double ts = ev->message.getTimeStamp();
            if (ts >= barTicks * 4.0) continue; /* sample up to 4 bars */
            const double inBar = std::fmod(ts, barTicks);
            const double exactStep = inBar / stepTicks;
            const int nearest = ((int)std::floor(exactStep + 0.5)) & 15;
            double delta = exactStep - std::floor(exactStep + 0.5);
            if (delta > 0.5) delta -= 1.0;
            if (delta < -0.5) delta += 1.0;
            sumTim[nearest] += delta * 100.0; /* % of 16th-note step */
            sumVel[nearest] += (double)ev->message.getVelocity() * (100.0 / 96.0);
            double durPct = 100.0;
            if (ev->noteOffObject != nullptr) {
                const double dTicks = ev->noteOffObject->message.getTimeStamp() - ts;
                if (dTicks > 0.0) durPct = juce::jlimit(40.0, 130.0, (dTicks / stepTicks) * 100.0);
            }
            sumDur[nearest] += durPct;
            cnt[nearest]++;
        }
    }
    int totalHits = 0;
    for (int k = 0; k < 16; k++) totalHits += cnt[k];
    if (totalHits == 0) return false;

    GrooveBank next = grooveBankShown();
    auto &sl = next.slot[slotIdx];
    juce::String nm = file.getFileNameWithoutExtension().substring(0, 23);
    std::memset(sl.name, 0, sizeof sl.name);
    std::strncpy(sl.name, nm.toRawUTF8(), sizeof(sl.name) - 1);
    for (int k = 0; k < 16; k++) {
        if (cnt[k] > 0) {
            sl.timing[k] = (int8_t)juce::jlimit(-45, 45, (int)std::lround(sumTim[k] / cnt[k]));
            sl.accent[k] = (uint8_t)juce::jlimit(45, 125, (int)std::lround(sumVel[k] / cnt[k]));
            sl.gate[k]   = (uint8_t)juce::jlimit(40, 130, (int)std::lround(sumDur[k] / cnt[k]));
        } else {
            sl.timing[k] = 0;
            sl.accent[k] = 100;
            sl.gate[k]   = 100;
        }
    }
    next.custom[slotIdx] = true;
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        grooveBank = next;
        pendingGrooveBank = next;
    }
    grooveSet.store(true);
    return true;
}

void HolzwegProcessor::resetFactoryGrooves()
{
    GrooveBank next;
    next.loadFactory();
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        grooveBank = next;
        pendingGrooveBank = next;
    }
    grooveSet.store(true);
}

void HolzwegProcessor::savePattern(int bank, int slot)
{
    Program cur = currentProgram();
    banks.savePattern(bank, slot, cur);
    activePatBank = juce::jlimit(0, NPAT_BANKS - 1, bank);
    activePatSlot = juce::jlimit(0, NPAT_SLOTS - 1, slot);
}

bool HolzwegProcessor::loadPattern(int bank, int slot)
{
    Program cur = currentProgram();
    if (!banks.loadPattern(bank, slot, cur)) return false;
    activePatBank = juce::jlimit(0, NPAT_BANKS - 1, bank);
    activePatSlot = juce::jlimit(0, NPAT_SLOTS - 1, slot);
    applyProgram(cur, true);
    return true;
}

void HolzwegProcessor::saveSnapshot(int bank, int slot)
{
    Program cur = currentProgram();
    banks.saveSnapshot(bank, slot, cur);
    activeSnapBank = juce::jlimit(0, NSNAP_BANKS - 1, bank);
    activeSnapSlot = juce::jlimit(0, NSNAP_SLOTS - 1, slot);
}

bool HolzwegProcessor::loadSnapshot(int bank, int slot)
{
    Program cur = currentProgram();
    if (!banks.loadSnapshot(bank, slot, cur)) return false;
    activeSnapBank = juce::jlimit(0, NSNAP_BANKS - 1, bank);
    activeSnapSlot = juce::jlimit(0, NSNAP_SLOTS - 1, slot);
    applyProgram(cur, true);
    return true;
}

bool HolzwegProcessor::patternUsed(int bank, int slot) const { return banks.patternUsed(bank, slot); }
bool HolzwegProcessor::snapshotUsed(int bank, int slot) const { return banks.snapshotUsed(bank, slot); }

void HolzwegProcessor::randomizeSection(hw::RndSection sec)
{
    Program cur = currentProgram();
    randomizeProgram(cur, sec, uiRng);
    if (sec == RND_PATCH) {
        std::vector<Cable> c(cur.cab, cur.cab + NCABLE);
        setCables(c);
        return;
    }
    applyProgram(cur, true);
}

/* ------------------------------------------------------------------------------- programs --- */
void HolzwegProcessor::applyProgram(const Program &p, bool toHost)
{
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        pending = p;
        live = p;
    }
    {
        juce::SpinLock::ScopedLockType lock(seqLock);
        seqSnap = p.seq;
        bufSnap = p.buf;
        seq32Snap = p.seq32;
        buf32Snap = p.buf32;
    }
    if (toHost)
        for (int i = 0; i < NPARAM; i++)
            params[i]->setValueNotifyingHost(params[i]->convertTo0to1((float)p.p[i]));
    /* (the parameters first, the flag last: no block takes the new program with the old values) */
    pendingSet.store(true);
}

const Program &HolzwegProcessor::storedProgram() const
{
    return program < NFACTORY ? FACTORY[program] : userPrograms[(size_t)(program - NFACTORY)];
}

void HolzwegProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= programCount())
        return;
    program = index;
    compare = false;
    applyProgram(storedProgram(), true);
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String HolzwegProcessor::getProgramName(int index)
{
    if (index >= 0 && index < NFACTORY)
        return juce::String(FACTORY[index].name);
    if (index >= NFACTORY && index < programCount())
        return juce::String(userPrograms[(size_t)(index - NFACTORY)].name);
    return {};
}

juce::String HolzwegProcessor::programName() const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    return juce::String(live.name);
}
void HolzwegProcessor::setProgramName(const juce::String &n)
{
    juce::SpinLock::ScopedLockType lock(progLock);
    std::snprintf(live.name, NAME_LEN, "%s", n.substring(0, NAME_LEN - 1).toRawUTF8());
}

Program HolzwegProcessor::currentProgram() const
{
    Program p;
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        p = live;
    }
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)value(i);
    {
        juce::SpinLock::ScopedLockType lock(seqLock);
        p.seq = seqSnap;
        p.buf = bufSnap;
        p.seq32 = seq32Snap;
        p.buf32 = buf32Snap;
    }
    return p;
}

hw::SeqMem HolzwegProcessor::seqShown() const
{
    juce::SpinLock::ScopedLockType lock(seqLock);
    return seqSnap;
}

hw::Seq32 HolzwegProcessor::seq32Shown() const
{
    juce::SpinLock::ScopedLockType lock(seqLock);
    return seq32Snap;
}

hw::TransformedTrack HolzwegProcessor::xformShown(int s) const
{
    juce::SpinLock::ScopedLockType lock(seqLock);
    return xformSnap[s ? 1 : 0];
}

std::vector<Cable> HolzwegProcessor::cables() const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    return std::vector<Cable>(live.cab, live.cab + NCABLE);
}

void HolzwegProcessor::setCables(const std::vector<Cable> &c)
{
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        for (int i = 0; i < NCABLE; i++) live.cab[i] = i < (int)c.size() ? c[(size_t)i] : Cable{};
        pending.cab[0] = live.cab[0];
        std::copy(live.cab, live.cab + NCABLE, pending.cab);
    }
    cablesSet.store(true);
}

bool HolzwegProcessor::edited() const
{
    if (program < 0 || program >= programCount())
        return false;
    const Program &s = storedProgram();
    for (int i = 0; i < NPARAM; i++)
        if (value(i) != s.p[i])
            return true;
    return false;
}

void HolzwegProcessor::setCompare(bool on)
{
    if (on == compare)
        return;
    if (on) {
        editKept = currentProgram();
        compare = true;
        applyProgram(storedProgram(), true);
    } else {
        compare = false;
        applyProgram(editKept, true);
    }
}

juce::File HolzwegProcessor::programFolder() { return swtd::folder::of("HOLZWEG").getChildFile("Programs"); }

static juce::String memText(const SeqMem &m)
{
    juce::StringArray s;
    for (int q = 0; q < 2; q++) {
        s.add(juce::String(m.bits[q]));
        s.add(juce::String(m.writeOfs[q]));
        for (int i = 0; i < 8; i++) s.add(juce::String(m.cv[q][i]));
    }
    /* (the EDIT view's per cell: after the first 20, older versions read only those) */
    for (int q = 0; q < 2; q++) {
        s.add(juce::String(m.lock[q]));
        for (int i = 0; i < 8; i++) s.add(juce::String(m.skip[q][i]));
        for (int i = 0; i < 8; i++) s.add(juce::String(m.rat[q][i]));
    }
    return s.joinIntoString(" ");
}
static void memFrom(const juce::String &t, SeqMem &m)
{
    auto s = juce::StringArray::fromTokens(t, " ", "");
    if (s.size() < 20) return;
    int k = 0;
    for (int q = 0; q < 2; q++) {
        m.bits[q] = (uint8_t)juce::jlimit(0, 255, s[k++].getIntValue());
        m.writeOfs[q] = (int8_t)juce::jlimit(0, 7, s[k++].getIntValue());
        for (int i = 0; i < 8; i++) m.cv[q][i] = (int16_t)juce::jlimit(-1000, 1000, s[k++].getIntValue());
    }
    for (int q = 0; q < 2; q++) {
        m.lock[q] = 0;
        for (int i = 0; i < 8; i++) m.skip[q][i] = m.rat[q][i] = 0;
    }
    if (s.size() < 20 + 34) return;
    for (int q = 0; q < 2; q++) {
        m.lock[q] = (uint8_t)juce::jlimit(0, 255, s[k++].getIntValue());
        for (int i = 0; i < 8; i++) m.skip[q][i] = (uint8_t)juce::jlimit(0, 100, s[k++].getIntValue());
        for (int i = 0; i < 8; i++) m.rat[q][i] = (uint8_t)juce::jlimit(0, 3, s[k++].getIntValue());
    }
}

static juce::String seq32Text(const Seq32 &m)
{
    juce::StringArray s;
    for (int q = 0; q < 2; q++) {
        s.add(juce::String((juce::int64)m.gate[q]));
        s.add(juce::String((juce::int64)m.lock[q]));
        for (int i = 0; i < NSTEP32; i++) s.add(juce::String(m.cv[q][i]));
        for (int i = 0; i < NSTEP32; i++) s.add(juce::String(m.micro[q][i]));
        for (int i = 0; i < NSTEP32; i++) s.add(juce::String(m.gateLen[q][i]));
        for (int i = 0; i < NSTEP32; i++) s.add(juce::String(m.vel[q][i]));
        for (int i = 0; i < NSTEP32; i++) s.add(juce::String(m.skip[q][i]));
        for (int i = 0; i < NSTEP32; i++) s.add(juce::String(m.rat[q][i]));
    }
    s.add(juce::String((juce::int64)m.activeMask));
    return s.joinIntoString(" ");
}
static void seq32From(const juce::String &t, Seq32 &m)
{
    auto s = juce::StringArray::fromTokens(t, " ", "");
    const int need = 2 * (2 + 6 * NSTEP32);
    if (s.size() < need) return;
    int k = 0;
    for (int q = 0; q < 2; q++) {
        m.gate[q] = (uint32_t)s[k++].getLargeIntValue();
        m.lock[q] = (uint32_t)s[k++].getLargeIntValue();
        for (int i = 0; i < NSTEP32; i++) m.cv[q][i] = (int16_t)juce::jlimit(-1000, 1000, s[k++].getIntValue());
        for (int i = 0; i < NSTEP32; i++) m.micro[q][i] = (int16_t)juce::jlimit(-500, 500, s[k++].getIntValue());
        for (int i = 0; i < NSTEP32; i++) m.gateLen[q][i] = (uint8_t)juce::jlimit(0, 200, s[k++].getIntValue());
        for (int i = 0; i < NSTEP32; i++) m.vel[q][i] = (uint8_t)juce::jlimit(0, 127, s[k++].getIntValue());
        for (int i = 0; i < NSTEP32; i++) m.skip[q][i] = (uint8_t)juce::jlimit(0, 100, s[k++].getIntValue());
        for (int i = 0; i < NSTEP32; i++) m.rat[q][i] = (uint8_t)juce::jlimit(0, 3, s[k++].getIntValue());
    }
    m.activeMask = (k < s.size()) ? (uint32_t)s[k++].getLargeIntValue() : 0xFFFFFFFFu;
}

void HolzwegProcessor::programToXml(const Program &p, juce::XmlElement &x)
{
    x.setAttribute("name", juce::String(p.name));
    x.setAttribute("version", 2);
    swtd::reach::mark(x);
    for (int i = 0; i < NPARAM; i++)
        x.setAttribute(PARAMS[i].id, (int)p.p[i]);
    x.setAttribute("seq", memText(p.seq));
    x.setAttribute("buffer", memText(p.buf));
    x.setAttribute("seq32", seq32Text(p.seq32));
    x.setAttribute("buf32", seq32Text(p.buf32));
    juce::StringArray c;
    for (auto &k : p.cab)
        if (k.out >= 0 && k.in >= 0) c.add(juce::String(OUT_NAME[k.out]) + ">" + IN_NAME[k.in]);
    x.setAttribute("cables", c.joinIntoString("|"));
}

bool HolzwegProcessor::programFromXml(const juce::XmlElement &x, Program &p)
{
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", x.getStringAttribute("name", "Program").substring(0, NAME_LEN - 1).toRawUTF8());
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)juce::jlimit(PARAMS[i].lo, PARAMS[i].hi, x.getIntAttribute(PARAMS[i].id, PARAMS[i].def));
    memFrom(x.getStringAttribute("seq"), p.seq);
    p.buf = p.seq;
    memFrom(x.getStringAttribute("buffer"), p.buf);
    if (x.hasAttribute("seq32")) {
        seq32From(x.getStringAttribute("seq32"), p.seq32);
        p.buf32 = p.seq32;
        if (x.hasAttribute("buf32")) seq32From(x.getStringAttribute("buf32"), p.buf32);
    }
    int n = 0;
    for (auto &c : juce::StringArray::fromTokens(x.getStringAttribute("cables"), "|", "")) {
        int o = -1, i = -1;
        for (int k = 0; k < NOUT; k++) if (c.upToFirstOccurrenceOf(">", false, false) == OUT_NAME[k]) o = k;
        for (int k = 0; k < NIN; k++) if (c.fromFirstOccurrenceOf(">", false, false) == IN_NAME[k]) i = k;
        if (o >= 0 && i >= 0 && n < NCABLE) p.cab[n++] = Cable{(int8_t)o, (int8_t)i};
    }
    return true;
}

void HolzwegProcessor::loadUserPrograms()
{
    userPrograms.clear();
    userFiles.clear();
    userCategories.clear();
    for (auto &e : swtd::presets::scan(programFolder(), "*.holzweg"))
        if (auto &f = e.file; auto xml = swtd::reach::upgraded(juce::XmlDocument::parse(f), ENV_REACH, isEnvAmount))
            if (xml->hasTagName("HOLZWEGPROGRAM")) {
                Program p;
                if (programFromXml(*xml, p)) {
                    userPrograms.push_back(p);
                    userFiles.push_back(f);
                    userCategories.push_back(e.category);
                }
            }
}

int HolzwegProcessor::writeProgram(const juce::String &name)
{
    auto clean = name.trim().substring(0, NAME_LEN - 1);
    if (clean.isEmpty())
        return -1;
    Program p = currentProgram();
    std::snprintf(p.name, NAME_LEN, "%s", clean.toRawUTF8());
    juce::XmlElement xml("HOLZWEGPROGRAM");
    programToXml(p, xml);
    auto folder = programFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".holzweg")))
        return -1;
    setProgramName(clean);
    loadUserPrograms();
    for (size_t i = 0; i < userPrograms.size(); i++)
        if (juce::String(userPrograms[i].name) == clean) {
            program = NFACTORY + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

/* ------------------------------------------------------------------------------- the block --- */
bool HolzwegProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void HolzwegProcessor::prepareToPlay(double sampleRate, int)
{
    uiMidi.reset(sampleRate);
    engine.prepare(sampleRate);
    Program cur = currentProgram();
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        cur.cab[0] = live.cab[0];
        std::copy(live.cab, live.cab + NCABLE, cur.cab);
        pending = cur;
    }
    pendingSet.store(true);
}

void HolzwegProcessor::handleMidi(const juce::MidiMessage &m)
{
    /* a learned CC comes first (the fixed CCs below skip it); an MPE note's own CCs stay the note's */
    if (midiLearn.handle(m, *this, false))
        return;
    if (m.isNoteOn()) {
        engine.noteOn(m.getNoteNumber(), m.getFloatVelocity());
        midiLed.store(1.0f, std::memory_order_relaxed);
    }
    else if (m.isNoteOff())
        engine.noteOff(m.getNoteNumber());
    else if (m.isController()) {
        const int cc = m.getControllerNumber();
        const float v = (float)m.getControllerValue() / 127.0f;
        switch (cc) {
        case 74: engine.cutoffCC(v); break;   /* (the cutoff moved round its knob, never held) */
        case 120: engine.panic(); break;
        case 121: engine.cutoffCC(0.5f); break;
        case 123: engine.allOff(); break;
        default: break;
        }
    } else if (m.isAllNotesOff() || m.isAllSoundOff())
        engine.allOff();
}

void HolzwegProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    float *L = buffer.getWritePointer(0), *R = buffer.getWritePointer(buffer.getNumChannels() > 1 ? 1 : 0);

    if (pendingSet.exchange(false)) {
        Program p;
        bool got = false;
        {
            juce::SpinLock::ScopedTryLockType lock(progLock);   /* (never wait for the message thread here) */
            if (lock.isLocked()) {
                p = pending;
                got = true;
            }
        }
        if (!got)
            pendingSet.store(true);                              /* busy: the next block */
        else {
            engine.setProgram(p);
            for (int i = 0; i < NPARAM; i++)
                sent[i] = p.p[i];
            cablesSet.store(false);
        }
    }
    if (cablesSet.exchange(false)) {
        Cable c[NCABLE];
        bool got = false;
        {
            juce::SpinLock::ScopedTryLockType lock(progLock);   /* (never wait for the message thread here) */
            if (lock.isLocked()) {
                std::copy(pending.cab, pending.cab + NCABLE, c);
                got = true;
            }
        }
        if (got)
            engine.setCables(c);
        else
            cablesSet.store(true);                              /* busy: the next block */
    }
    if (grooveSet.exchange(false)) {
        GrooveBank gb;
        bool got = false;
        {
            juce::SpinLock::ScopedTryLockType lock(progLock);
            if (lock.isLocked()) {
                gb = pendingGrooveBank;
                got = true;
            }
        }
        if (got) engine.setGrooveBank(gb);
        else grooveSet.store(true);
    }
    for (int i = 0; i < NPARAM; i++) {
        int v = (int)std::lround(params[i]->convertFrom0to1(params[i]->getValue()));
        if (v != sent[i]) {
            engine.setParam(i, v);
            sent[i] = (int16_t)v;
        }
    }
    engine.setFinish(apvts.getRawParameterValue("finish")->load() > 0.5f);
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead(fifo.getNumReady(), s1, n1, s2, n2);
        auto run = [&](const Command &c) {
            switch (c.c) {
            case C_BUTTON: engine.button((Engine::Button)(c.v >> 1), c.v & 1); break;
            case C_TOGGLE: engine.toggleBit(c.v); break;
            case C_CELL: engine.setCell((c.v >> 16) & 7, (c.v >> 15) & 1, (c.v >> 12) & 7, (c.v & 0xfff) - 1000); break;
            case C_CELL32: engine.setCell32(c.a & 15, (c.a >> 4) & 1, c.b & 31, c.v); break;
            case C_SHIFT32: engine.shiftSeq32(c.a, c.v); break;
            case C_FREEZE_BAKE: engine.freezeTransformToSeq32(); break;
            case C_REC_TRACK: engine.setRecTrack(c.v); break;
            case C_ACTIVE_MASK: engine.setActiveMask(c.m); break;
            case C_SEL_EDIT: engine.editSelectedSteps(c.a, c.m, c.b, c.v); break;
            case C_SEL_PASTE: {
                StepClipboard cp;
                bool got = false;
                {
                    juce::SpinLock::ScopedTryLockType lock(progLock);
                    if (lock.isLocked()) { cp = pendingClip; got = true; }
                }
                if (got) {
                    Seq32 s32 = engine.seq32Mem();
                    hw::pasteSelectedSteps(s32, c.a, c.m, cp);
                    engine.setSeq32(s32);
                }
                break;
            }
            case C_PANIC: engine.panic(); break;
            default: break;
            }
        };
        for (int i = 0; i < n1; i++) run(cmds[(size_t)(s1 + i)]);
        for (int i = 0; i < n2; i++) run(cmds[(size_t)(s2 + i)]);
        fifo.finishedRead(n1 + n2);
    }
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying() && wrapperType != wrapperType_Standalone;
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    engine.host(playing, ppq, bpm);
    uiMidi.removeNextBlockOfMessages(midi, n);
    int done = 0;
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > done) {
            engine.render(L + done, R + done, at - done);
            done = at;
        }
        handleMidi(meta.getMessage());
    }
    if (n > done)
        engine.render(L + done, R + done, n - done);
    if (buffer.getNumChannels() > 1 && R == L)
        buffer.copyFrom(1, 0, L, n);

    for (int s = 0; s < 2; s++) {
        playHead[s].store(engine.playHead(s), std::memory_order_relaxed);
        writeHead[s].store(engine.writeHead(s), std::memory_order_relaxed);
        playHead32[s].store(engine.playHead32(s), std::memory_order_relaxed);
        int lr = engine.lenRequest(s);
        if (lr > 0) lenWant[s].store(lr);
    }
    activeSection.store(engine.activeSection(), std::memory_order_relaxed);
    sectionPhase.store(engine.sectionPhase(), std::memory_order_relaxed);
    for (int i = 0; i < 6; i++) led[i].store(engine.led(i), std::memory_order_relaxed);
    for (int i = 0; i < NOUT; i++) jack[i].store(engine.jackLevel(i), std::memory_order_relaxed);
    {
        juce::SpinLock::ScopedTryLockType lock(seqLock);
        if (lock.isLocked()) {
            seqSnap = engine.seqMem();
            bufSnap = engine.bufMem();
            seq32Snap = engine.seq32Mem();
            buf32Snap = engine.buf32Mem();
            xformSnap[0] = engine.transformedTrack(0);
            xformSnap[1] = engine.transformedTrack(1);
        }
    }
    midiLed.store(midiLed.load(std::memory_order_relaxed) * 0.85f, std::memory_order_relaxed);
    meter.store(juce::jmax(buffer.getMagnitude(0, 0, n), meter.load() * 0.8f), std::memory_order_relaxed);
}

/* ------------------------------------------------------------------------------ state --- */
void HolzwegProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    state.setProperty("program", program, nullptr);
    state.setProperty("programName", getProgramName(program), nullptr);   /* (found by name if the list changed) */
    state.setProperty("uiScale", (double)uiScale.load(), nullptr);
    state.setProperty("uiScaleSet", uiScaleSet.load(), nullptr);
    state.setProperty("uiView", uiView.load(), nullptr);
    midiLearn.save(state, *this);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    auto *pg = xml->createNewChildElement("HOLZWEGPROGRAM");
    Program cur = currentProgram();
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        std::copy(live.cab, live.cab + NCABLE, cur.cab);
    }
    programToXml(cur, *pg);

    /* Persist occupied 64 sequence patterns & 128 voice snapshots in DAW state */
    auto *bk = xml->createNewChildElement("PQBANKS");
    for (int i = 0; i < NPAT_TOTAL; i++) {
        if (!banks.patterns[i].used) continue;
        auto *pe = bk->createNewChildElement("PAT");
        pe->setAttribute("i", i);
        pe->setAttribute("s32", seq32Text(banks.patterns[i].seq32));
        pe->setAttribute("s8", memText(banks.patterns[i].seq8));
        juce::StringArray sp;
        for (int k = 0; k < 32; k++) sp.add(juce::String(banks.patterns[i].seqP[k]));
        pe->setAttribute("p", sp.joinIntoString(" "));
    }
    for (int i = 0; i < NSNAP_TOTAL; i++) {
        if (!banks.snapshots[i].used) continue;
        auto *se = bk->createNewChildElement("SNAP");
        se->setAttribute("i", i);
        juce::StringArray vp;
        for (int k = 0; k < 36; k++) vp.add(juce::String(banks.snapshots[i].voiceP[k]));
        se->setAttribute("p", vp.joinIntoString(" "));
        juce::StringArray c;
        for (auto &k : banks.snapshots[i].cab)
            if (k.out >= 0 && k.in >= 0) c.add(juce::String(OUT_NAME[k.out]) + ">" + IN_NAME[k.in]);
        se->setAttribute("c", c.joinIntoString("|"));
    }

    /* Persist any user-loaded custom Groove slots */
    {
        const GrooveBank gb = grooveBankShown();
        bool anyCustom = false;
        for (int i = 0; i < NGROOVE; i++) anyCustom = anyCustom || gb.custom[i];
        if (anyCustom) {
            auto *gx = xml->createNewChildElement("PQGROOVES");
            for (int i = 0; i < NGROOVE; i++) {
                if (!gb.custom[i]) continue;
                auto *ge = gx->createNewChildElement("G");
                ge->setAttribute("i", i);
                ge->setAttribute("name", juce::String(gb.slot[i].name));
                juce::StringArray arr;
                for (int k = 0; k < 16; k++) arr.add(juce::String((int)gb.slot[i].timing[k]));
                for (int k = 0; k < 16; k++) arr.add(juce::String((int)gb.slot[i].accent[k]));
                for (int k = 0; k < 16; k++) arr.add(juce::String((int)gb.slot[i].gate[k]));
                ge->setAttribute("d", arr.joinIntoString(" "));
            }
        }
    }

    swtd::reach::mark(*xml);
    copyXmlToBinary(*xml, destData);
}

void HolzwegProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(swtd::reach::upgraded(getXmlFromBinary(data, sizeInBytes), ENV_REACH, isEnvAmount));
    if (!xml || !xml->hasTagName(apvts.state.getType()))
        return;
    Program p;
    bool hasProg = false;
    if (auto *pg = xml->getChildByName("HOLZWEGPROGRAM")) {
        hasProg = programFromXml(*pg, p);
        xml->removeChildElement(pg, true);
    }
    if (auto *bk = xml->getChildByName("PQBANKS")) {
        banks = BankMemory{};
        for (auto *ch : bk->getChildIterator()) {
            const int idx = ch->getIntAttribute("i", -1);
            if (ch->hasTagName("PAT") && idx >= 0 && idx < NPAT_TOTAL) {
                auto &ps = banks.patterns[idx];
                ps.used = 1;
                seq32From(ch->getStringAttribute("s32"), ps.seq32);
                memFrom(ch->getStringAttribute("s8"), ps.seq8);
                auto toks = juce::StringArray::fromTokens(ch->getStringAttribute("p"), " ", "");
                for (int k = 0; k < 32 && k < toks.size(); k++) ps.seqP[k] = (int16_t)toks[k].getIntValue();
            } else if (ch->hasTagName("SNAP") && idx >= 0 && idx < NSNAP_TOTAL) {
                auto &ss = banks.snapshots[idx];
                ss.used = 1;
                auto toks = juce::StringArray::fromTokens(ch->getStringAttribute("p"), " ", "");
                for (int k = 0; k < 36 && k < toks.size(); k++) ss.voiceP[k] = (int16_t)toks[k].getIntValue();
                int nc = 0;
                for (auto &c : juce::StringArray::fromTokens(ch->getStringAttribute("c"), "|", "")) {
                    int o = -1, in = -1;
                    for (int k = 0; k < NOUT; k++) if (c.upToFirstOccurrenceOf(">", false, false) == OUT_NAME[k]) o = k;
                    for (int k = 0; k < NIN; k++) if (c.fromFirstOccurrenceOf(">", false, false) == IN_NAME[k]) in = k;
                    if (o >= 0 && in >= 0 && nc < NCABLE) ss.cab[nc++] = Cable{(int8_t)o, (int8_t)in};
                }
            }
        }
        xml->removeChildElement(bk, true);
    }
    if (auto *gx = xml->getChildByName("PQGROOVES")) {
        GrooveBank next;
        next.loadFactory();
        for (auto *ch : gx->getChildIterator()) {
            const int idx = ch->getIntAttribute("i", -1);
            if (!ch->hasTagName("G") || idx < 0 || idx >= NGROOVE) continue;
            auto &sl = next.slot[idx];
            juce::String nm = ch->getStringAttribute("name").substring(0, 23);
            if (nm.isNotEmpty()) {
                std::memset(sl.name, 0, sizeof sl.name);
                std::strncpy(sl.name, nm.toRawUTF8(), sizeof(sl.name) - 1);
            }
            auto toks = juce::StringArray::fromTokens(ch->getStringAttribute("d"), " ", "");
            if (toks.size() >= 48) {
                for (int k = 0; k < 16; k++) sl.timing[k] = (int8_t)juce::jlimit(-50, 50, toks[k].getIntValue());
                for (int k = 0; k < 16; k++) sl.accent[k] = (uint8_t)juce::jlimit(30, 127, toks[16 + k].getIntValue());
                for (int k = 0; k < 16; k++) sl.gate[k]   = (uint8_t)juce::jlimit(30, 140, toks[32 + k].getIntValue());
                next.custom[idx] = true;
            }
        }
        {
            juce::SpinLock::ScopedLockType lock(progLock);
            grooveBank = next;
            pendingGrooveBank = next;
        }
        grooveSet.store(true);
        xml->removeChildElement(gx, true);
    }
    auto state = juce::ValueTree::fromXml(*xml);
    program = juce::jlimit(0, juce::jmax(0, programCount() - 1), (int)state.getProperty("program", 0));
    if (state.hasProperty("programName")) {   /* (a preset added or removed keeps the right one) */
        const auto want = state.getProperty("programName").toString();
        if (getProgramName(program) != want)
            for (int i = 0; i < programCount(); i++)
                if (getProgramName(i) == want) {
                    program = i;
                    break;
                }
    }
    state.removeProperty("programName", nullptr);
    program = juce::jlimit(0, juce::jmax(0, programCount() - 1), program);   /* (never past the list: COMPARE reads it) */
    uiScale = (float)(double)state.getProperty("uiScale", 0.9);
    uiScaleSet = (bool)state.getProperty("uiScaleSet", false);
    uiView = (int)state.getProperty("uiView", 0);
    midiLearn.load(state, *this);
    apvts.replaceState(state);
    if (hasProg) {
        for (int i = 0; i < NPARAM; i++)
            p.p[i] = (int16_t)value(i);
        applyProgram(p, false);
    }
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<swtdkeep::Face> r0;
    juce::SharedResourcePointer<rvui::UiResources> r1;
};

} // namespace

juce::AudioProcessorEditor *HolzwegProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new HolzwegEditor(*this); }
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new HolzwegProcessor(); }
