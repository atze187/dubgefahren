#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <array>
#include <cmath>
#include <set>
#include "engine/Kit.h"
#include "engine/SlotFields.h"
#include "plugin/ParameterLayout.h"
#include "plugin/PluginProcessor.h"
#include "plugin/PadMapping.h"
#include "plugin/UserSettings.h"
#include "PadMappingTestHelpers.h"

using namespace dg;
using Catch::Matchers::WithinAbs;

namespace {
bool approxEqual(const SlotParams& a, const SlotParams& b)
{
    for (int i = 0; i < kNumSlotFields; ++i)
    {
        const auto f = static_cast<SlotField>(i);
        const float va = getSlotField(a, f);
        const float vb = getSlotField(b, f);
        if (std::abs(va - vb) > 1.0e-3f * std::max(1.0f, std::abs(va)))
            return false;
    }
    return true;
}

void setParam(DubgefahrenProcessor& p, const juce::String& id, float realValue)
{
    auto* param = p.state().getParameter(id);
    REQUIRE(param != nullptr);
    param->setValueNotifyingHost(param->convertTo0to1(realValue));
}

void processBlocks(DubgefahrenProcessor& p, int blocks, juce::MidiBuffer firstMidi = {})
{
    juce::AudioBuffer<float> buf(2, 512);
    for (int i = 0; i < blocks; ++i)
    {
        buf.clear();
        juce::MidiBuffer midi;
        if (i == 0)
            midi = firstMidi;
        p.processBlock(buf, midi);
    }
}

void prepare(DubgefahrenProcessor& p)
{
    p.setPlayConfigDetails(0, 2, 48000.0, 512);
    p.prepareToPlay(48000.0, 512);
}

juce::MidiBuffer noteMessage(int note, bool on)
{
    juce::MidiBuffer b;
    b.addEvent(on ? juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)) : juce::MidiMessage::noteOff(1, note), 0);
    return b;
}
} // namespace

TEST_CASE("the plugin exposes 491 uniquely named parameters", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    std::set<juce::String> ids;
    for (auto* param : p.getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(param))
            ids.insert(withId->paramID);
    CHECK(p.getParameters().size() == 16 * 29 + 27);
    CHECK(ids.size() == 491);
    CHECK(slotParamId(0, SlotField::Wave) == "s01_wave");
    CHECK(slotParamId(15, SlotField::FxSend) == "s16_send");
    CHECK(slotParamId(0, SlotField::Tune) == "s01_tune");
    CHECK(slotParamId(0, SlotField::SampleStart) == "s01_smpStart");
    CHECK(slotParamId(15, SlotField::LoopXfade) == "s16_xfade");
    CHECK(slotParamId(0, SlotField::StretchMode) == "s01_stretch");
    CHECK(slotParamId(15, SlotField::StretchFactor) == "s16_stretchPct");
    CHECK(slotParamId(3, SlotField::StretchGrain) == "s04_grainMs");
    CHECK(p.state().getParameter("s01_stretch")->isAutomatable());
    CHECK(slotSourceParamId(15) == "s16_source");
    CHECK_FALSE(p.state().getParameter("s01_source")->isAutomatable());
    CHECK(p.state().getParameter("s01_tune")->isAutomatable());
    auto* quant = dynamic_cast<juce::AudioParameterChoice*>(p.state().getParameter(pid::padQuantize));
    REQUIRE(quant != nullptr);
    CHECK(quant->choices.size() == 4);
    CHECK(quant->getIndex() == 0);
}

TEST_CASE("the phaser parameters default to Mix 0 so existing projects sound the same", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    CHECK_THAT(p.state().getParameter(pid::phaserMix)->convertFrom0to1(p.state().getParameter(pid::phaserMix)->getValue()), WithinAbs(0.0, 1e-6));
    CHECK_THAT(p.state().getParameter(pid::phaserRate)->convertFrom0to1(p.state().getParameter(pid::phaserRate)->getValue()), WithinAbs(0.4, 1e-3));
    CHECK_THAT(p.state().getParameter(pid::phaserDepth)->convertFrom0to1(p.state().getParameter(pid::phaserDepth)->getValue()), WithinAbs(0.5, 1e-3));

    ParamCache cache(p.state());
    EngineParams params;
    cache.read(params);
    CHECK_THAT(params.global.fx.phaserMix, WithinAbs(0.0, 1e-6));
    CHECK_THAT(params.global.fx.phaserRate, WithinAbs(0.4, 1e-3));
    CHECK_THAT(params.global.fx.phaserDepth, WithinAbs(0.5, 1e-3));
}

TEST_CASE("default program is named for VST3 hosts and validators", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    CHECK(p.getProgramName(0) == "Default");
    CHECK(p.getNumPrograms() == 1);
}

TEST_CASE("slot parameters and names default to the factory kit", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    const Kit k = makeFactoryKit();
    for (int s = 0; s < kNumSlots; ++s)
    {
        CHECK(approxEqual(readSlotFromParameters(p.state(), s), k.slots[static_cast<std::size_t>(s)]));
        CHECK(p.slotName(s) == juce::String::fromUTF8(k.names[static_cast<std::size_t>(s)].c_str()));
        CHECK(p.slotSource(s) == SourceType::Synth);
    }
}

TEST_CASE("state round-trip keeps parameters, names with umlauts and UI settings", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor a;
    a.state().getParameter("s03_pitch")->setValueNotifyingHost(0.25f);
    a.state().getParameter(pid::delayMix)->setValueNotifyingHost(0.8f);
    a.state().getParameter(pid::phaserMix)->setValueNotifyingHost(0.6f);
    a.state().getParameter(pid::space)->setValueNotifyingHost(0.4f);
    a.setLiveView(true);
    a.setAdvancedOpen(false);
    a.setSlotName(2, juce::String::fromUTF8("Größe äöü"));
    a.setUiScale(1.5f);
    a.setEditorFollowsFocus(false);

    juce::MemoryBlock mb;
    a.getStateInformation(mb);

    DubgefahrenProcessor b;
    b.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
    CHECK_THAT(b.state().getParameter("s03_pitch")->getValue(), WithinAbs(0.25, 1e-4));
    CHECK_THAT(b.state().getParameter(pid::delayMix)->getValue(), WithinAbs(0.8, 1e-4));
    CHECK_THAT(b.state().getParameter(pid::phaserMix)->getValue(), WithinAbs(0.6, 1e-4));
    CHECK_THAT(b.state().getParameter(pid::space)->getValue(), WithinAbs(0.4, 1e-4));
    CHECK(b.liveView());
    CHECK_FALSE(b.advancedOpen());
    CHECK(b.slotName(2) == juce::String::fromUTF8("Größe äöü"));
    CHECK(b.slotName(0) == "Classic");
    CHECK_THAT(b.uiScale(), WithinAbs(1.5, 1e-6));
    CHECK_FALSE(b.editorFollowsFocus());
}

TEST_CASE("invalid state data is ignored", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    p.setStateInformation("garbage", 7);
    CHECK(p.slotName(0) == "Classic");
    CHECK(approxEqual(readSlotFromParameters(p.state(), 0), makeFactoryKit().slots[0]));
}

TEST_CASE("applyKit and currentKit round-trip", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    Kit k = makeFactoryKit();
    k.slots[0].pitchHz = 1234.0f;
    k.slots[7].trigMode = TriggerMode::OneShot;
    k.names[0] = "Neu";
    p.applyKit(k);
    const Kit c = p.currentKit();
    CHECK(approxEqual(c.slots[0], k.slots[0]));
    CHECK(c.slots[7].trigMode == TriggerMode::OneShot);
    CHECK(c.names[0] == "Neu");
}

TEST_CASE("processBlock plays note 36 and treats velocity 0 as note off", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);

    juce::MidiBuffer on;
    on.addEvent(juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(100)), 0);
    juce::AudioBuffer<float> buf(2, 512);
    buf.clear();
    p.processBlock(buf, on);
    CHECK(buf.getMagnitude(0, 0, 512) > 0.0f);
    CHECK(p.activeMask() == 1u);

    juce::MidiBuffer off;
    off.addEvent(juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(0)), 0);
    processBlocks(p, 60, off); // Classic: Release 0,4 s
    CHECK(p.activeMask() == 0u);
}

TEST_CASE("each pad is triggered by its own note", "[plugin][padmapping]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    dgtest::ScopedPadMapping restore;
    PadMapping::instance().setPadNote(0, 40);
    PadMapping::instance().setPadNote(1, 50);

    DubgefahrenProcessor p;
    prepare(p);
    processBlocks(p, 1, noteMessage(40, true));
    CHECK(p.activeMask() == (1u << 0));
    processBlocks(p, 1, noteMessage(50, true));
    CHECK(p.activeMask() == ((1u << 0) | (1u << 1)));

    DubgefahrenProcessor q;
    prepare(q);
    processBlocks(q, 1, noteMessage(36, true)); // vorher Pad 1, jetzt unbelegt (Pad 5 hat Note 40)
    CHECK(q.activeMask() == 0u);
}

TEST_CASE("with the default profile nothing changes", "[plugin][padmapping]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    dgtest::ScopedPadMapping restore;
    PadMapping::instance().selectProfile("Default");
    for (int s = 0; s < kNumSlots; ++s)
        PadMapping::instance().setPadNote(s, -1);
    for (int s = 0; s < kNumSlots; ++s)
        PadMapping::instance().setPadNote(s, 36 + s);

    DubgefahrenProcessor p;
    prepare(p);
    processBlocks(p, 1, noteMessage(35, true));
    processBlocks(p, 1, noteMessage(52, true));
    CHECK(p.activeMask() == 0u);
    processBlocks(p, 1, noteMessage(36, true));
    CHECK(p.activeMask() == 1u);
    processBlocks(p, 1, noteMessage(51, true));
    CHECK((p.activeMask() & (1u << 15)) != 0u);
}

TEST_CASE("a change of the assignment takes effect for the next block", "[plugin][padmapping]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    dgtest::ScopedPadMapping restore;
    DubgefahrenProcessor p;
    prepare(p);

    PadMapping::instance().setPadNote(0, 36);
    processBlocks(p, 1, noteMessage(36, true));
    CHECK(p.activeMask() == 1u);

    PadMapping::instance().setPadNote(1, 90);
    processBlocks(p, 1, noteMessage(37, true)); // 37 gehört keinem Pad mehr
    CHECK(p.activeMask() == 1u);
    processBlocks(p, 1, noteMessage(90, true));
    CHECK(p.activeMask() == ((1u << 0) | (1u << 1)));
}

TEST_CASE("note off releases the pad the note on triggered, even after the assignment changed", "[plugin][padmapping]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    dgtest::ScopedPadMapping restore;
    PadMapping::instance().setPadNote(0, 40);
    DubgefahrenProcessor p;
    prepare(p);

    processBlocks(p, 1, noteMessage(40, true));
    CHECK(p.activeMask() == 1u);
    PadMapping::instance().setPadNote(0, -1);
    PadMapping::instance().setPadNote(4, 40);
    processBlocks(p, 60, noteMessage(40, false)); // Classic: Release 0,4 s
    CHECK(p.activeMask() == 0u);
}

TEST_CASE("note off after switching the profile releases the original pad", "[plugin][padmapping]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    dgtest::ScopedPadMapping restore;
    auto& mapping = PadMapping::instance();
    mapping.selectProfile("Default");
    for (int s = 0; s < kNumSlots; ++s)
        mapping.setPadNote(s, -1);
    mapping.setPadNote(0, 40);
    mapping.createProfile(); // wird aktiv, belegt wie Default (jetzt mit Pad 1 = Note 40)
    mapping.setPadNote(0, -1);
    mapping.setPadNote(3, 40);
    mapping.selectProfile("Default");

    DubgefahrenProcessor p;
    prepare(p);
    processBlocks(p, 1, noteMessage(40, true));
    CHECK(p.activeMask() == (1u << 0));
    mapping.selectProfile("New profile");
    processBlocks(p, 60, noteMessage(40, false));
    CHECK(p.activeMask() == 0u);
}

TEST_CASE("a note off without a note on is ignored", "[plugin][padmapping]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);
    processBlocks(p, 1, noteMessage(36, false));
    CHECK(p.activeMask() == 0u);
}

TEST_CASE("non-note MIDI and out-of-range notes are ignored", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);

    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 7, 100), 0);
    std::array<juce::uint8, 20> sysExData {};
    midi.addEvent(juce::MidiMessage::createSysExMessage(sysExData.data(), static_cast<int>(sysExData.size())), 0);
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);

    juce::AudioBuffer<float> buf(2, 512);
    buf.clear();
    p.processBlock(buf, midi);
    CHECK(p.activeMask() == 0u);
    CHECK(buf.getMagnitude(0, 0, 512) == 0.0f);

    juce::MidiBuffer on;
    on.addEvent(juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(100)), 0);
    buf.clear();
    p.processBlock(buf, on);
    CHECK(p.activeMask() == 1u);
}

TEST_CASE("panic parameter stops latched voices on its rising edge", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);
    setParam(p, slotParamId(0, SlotField::TrigMode), 1.0f); // Latch

    juce::MidiBuffer on;
    on.addEvent(juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(100)), 0);
    processBlocks(p, 1, on);
    CHECK(p.latchedMask() == 1u);

    setParam(p, pid::panic, 1.0f);
    processBlocks(p, 2);
    CHECK(p.activeMask() == 0u);
    CHECK(p.latchedMask() == 0u);
    setParam(p, pid::panic, 0.0f);
}

TEST_CASE("UI preview starts a slot and moves the focus", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);
    p.previewPress(4);
    processBlocks(p, 1);
    CHECK((p.activeMask() & (1u << 4)) != 0u);
    CHECK(p.focusSlot() == 4);
    p.previewRelease(4);
    processBlocks(p, 1);
}

TEST_CASE("preview release is never dropped", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);

    // Slot 0 ("Classic") gaten und halten, dann die FIFO mit Presses auf Slot 5
    // überfüllen, damit ein per FIFO gepushtes PreviewOff für Slot 0 verworfen würde.
    p.previewPress(0);
    for (int i = 0; i < 200; ++i)
        p.previewPress(5);
    p.previewRelease(0);

    processBlocks(p, 60);
    CHECK((p.activeMask() & 1u) == 0u);
}

TEST_CASE("cpu load is zero before processing and a sane proportion afterwards", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    CHECK(p.cpuLoad() == 0.0);

    prepare(p);
    juce::MidiBuffer on;
    on.addEvent(juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(100)), 0);
    processBlocks(p, 20, on);

    const double load = p.cpuLoad();
    CHECK(std::isfinite(load));
    CHECK(load > 0.0);
    CHECK(load < 1.0);
}

TEST_CASE("clearSlot empties a slot and resetSlotToFactory restores its siren", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    setParam(p, "s04_pitch", 1000.0f);
    p.clearSlot(3);
    CHECK(p.slotSource(3) == SourceType::Empty);
    CHECK(p.slotName(3).isEmpty());
    CHECK_THAT(readSlotFromParameters(p.state(), 3).pitchHz, WithinAbs(1000.0, 1.0)); // Synth-Werte bleiben
    CHECK(p.slotSource(2) == SourceType::Synth);

    p.resetSlotToFactory(3);
    CHECK(p.slotSource(3) == SourceType::Synth);
    CHECK(p.slotName(3) == "Laser");
    CHECK(approxEqual(readSlotFromParameters(p.state(), 3), makeFactoryKit().slots[3]));
}

TEST_CASE("setSlot copies the source, so pasting an empty slot empties the target", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    p.clearSlot(0);
    const auto copied = p.currentKit().slots[0];
    p.setSlot(5, copied, {});
    CHECK(p.slotSource(5) == SourceType::Empty);
}

TEST_CASE("empty slots survive a state round-trip", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor a;
    a.clearSlot(5);
    juce::MemoryBlock mb;
    a.getStateInformation(mb);

    DubgefahrenProcessor b;
    b.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
    CHECK(b.slotSource(5) == SourceType::Empty);
    CHECK(b.slotSource(0) == SourceType::Synth);
}

TEST_CASE("a state without source parameters loads as all synth even over empty slots", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor a;
    juce::MemoryBlock mb;
    a.getStateInformation(mb);
    auto xml = juce::AudioProcessor::getXmlFromBinary(mb.getData(), static_cast<int>(mb.getSize()));
    REQUIRE(xml != nullptr);
    for (auto* child = xml->getFirstChildElement(); child != nullptr;)
    {
        auto* next = child->getNextElement();
        if (child->getStringAttribute("id").endsWith("_source"))
            xml->removeChildElement(child, true);
        child = next;
    }
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary(*xml, old);

    DubgefahrenProcessor b;
    b.applyKit(makeEmptyKit());
    REQUIRE(b.slotSource(0) == SourceType::Empty);
    b.setStateInformation(old.getData(), static_cast<int>(old.getSize()));
    for (int s = 0; s < kNumSlots; ++s)
        CHECK(b.slotSource(s) == SourceType::Synth);
}

TEST_CASE("applyKit with an empty kit keeps the plugin silent", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    p.applyKit(makeEmptyKit());
    for (const auto& s : p.currentKit().slots)
        CHECK(s.source == SourceType::Empty);

    prepare(p);
    juce::MidiBuffer on;
    on.addEvent(juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(100)), 0);
    juce::AudioBuffer<float> buf(2, 512);
    buf.clear();
    p.processBlock(buf, on);
    CHECK(buf.getMagnitude(0, 0, 512) == 0.0f);
    CHECK(p.activeMask() == 0u);
}

TEST_CASE("the performance knobs default to zero and a fresh processor opens in Edit with Advanced", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    for (const char* id : { pid::space, pid::grit, pid::throwAmount })
    {
        auto* param = p.state().getParameter(id);
        REQUIRE(param != nullptr);
        CHECK(param->isAutomatable());
        CHECK_THAT(param->convertFrom0to1(param->getValue()), WithinAbs(0.0, 1e-6));
    }
    CHECK_FALSE(p.liveView());
    CHECK(p.advancedOpen());

    ParamCache cache(p.state());
    EngineParams params;
    cache.read(params);
    CHECK(params.global.macros.space == 0.0f);
    CHECK(params.global.macros.grit == 0.0f);
    CHECK(params.global.macros.throwAmount == 0.0f);

    p.state().getParameter(pid::throwAmount)->setValueNotifyingHost(1.0f);
    cache.read(params);
    CHECK_THAT(params.global.macros.throwAmount, WithinAbs(1.0, 1e-5));
}

TEST_CASE("loading a state without the newer parameters resets them to their defaults", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor a;
    juce::MemoryBlock saved;
    a.getStateInformation(saved);
    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE(xml != nullptr);
    const juce::StringArray removed { pid::space, pid::grit, pid::throwAmount, pid::phaserMix, "s01_stretch", "s01_stretchPct", "s01_grainMs" };
    for (auto* child = xml->getFirstChildElement(); child != nullptr;)
    {
        auto* next = child->getNextElement();
        if (child->hasTagName("PARAM") && removed.contains(child->getStringAttribute("id")))
            xml->removeChildElement(child, true);
        child = next;
    }
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary(*xml, old);

    DubgefahrenProcessor b;
    for (const char* id : { pid::space, pid::grit, pid::throwAmount })
        b.state().getParameter(id)->setValueNotifyingHost(1.0f);
    b.state().getParameter(pid::phaserMix)->setValueNotifyingHost(0.6f);
    b.state().getParameter("s01_stretch")->setValueNotifyingHost(1.0f);
    b.state().getParameter("s01_stretchPct")->setValueNotifyingHost(1.0f);
    b.state().getParameter("s01_grainMs")->setValueNotifyingHost(1.0f);
    b.setLiveView(true);
    b.setStateInformation(old.getData(), static_cast<int>(old.getSize()));

    for (const char* id : { pid::space, pid::grit, pid::throwAmount, pid::phaserMix })
        CHECK_THAT(b.state().getParameter(id)->getValue(), WithinAbs(0.0, 1e-6));
    CHECK_FALSE(b.liveView());
    CHECK_THAT(b.state().getParameter("s01_stretch")->getValue(), WithinAbs(0.0, 1e-6));
    {
        auto* pct = b.state().getParameter("s01_stretchPct");
        auto* grain = b.state().getParameter("s01_grainMs");
        CHECK_THAT(pct->convertFrom0to1(pct->getValue()), WithinAbs(100.0, 1e-3));
        CHECK_THAT(grain->convertFrom0to1(grain->getValue()), WithinAbs(20.0, 1e-3));
    }
    CHECK(b.advancedOpen());
}

TEST_CASE("slot colours default to 0, clamp and bump the state generation", "[plugin][padcolour]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    for (int s = 0; s < kNumSlots; ++s)
        CHECK(p.slotColour(s) == 0);
    const int gen = p.stateGeneration();
    p.setSlotColour(4, 6);
    CHECK(p.slotColour(4) == 6);
    CHECK(p.stateGeneration() != gen);
    p.setSlotColour(4, 42);
    CHECK(p.slotColour(4) == 0);
}

TEST_CASE("slot colours survive a state round-trip and old states load with 0", "[plugin][padcolour]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor a;
    a.setSlotColour(1, 3);
    a.setSlotColour(9, 7);
    juce::MemoryBlock mb;
    a.getStateInformation(mb);

    DubgefahrenProcessor b;
    b.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
    CHECK(b.slotColour(1) == 3);
    CHECK(b.slotColour(9) == 7);
    CHECK(b.slotColour(0) == 0);

    // Projekt aus einer älteren Version: kein SLOTCOLOURS-Knoten
    auto xml = juce::AudioProcessor::getXmlFromBinary(mb.getData(), static_cast<int>(mb.getSize()));
    REQUIRE(xml != nullptr);
    auto* coloursNode = xml->getChildByName("SLOTCOLOURS");
    REQUIRE(coloursNode != nullptr);
    xml->removeChildElement(coloursNode, true);
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary(*xml, old);
    DubgefahrenProcessor c;
    c.setStateInformation(old.getData(), static_cast<int>(old.getSize()));
    CHECK(c.slotColour(1) == 0);
    CHECK(c.slotColour(9) == 0);
}

TEST_CASE("applyKit and currentKit carry the slot colours", "[plugin][padcolour]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    Kit k = makeFactoryKit();
    k.colours[0] = 2;
    k.colours[12] = 5;
    p.applyKit(k);
    CHECK(p.slotColour(0) == 2);
    CHECK(p.slotColour(12) == 5);
    CHECK(p.currentKit().colours == k.colours);
}

TEST_CASE("clearing or resetting a slot resets its colour", "[plugin][padcolour]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    p.setSlotColour(3, 4);
    p.clearSlot(3);
    CHECK(p.slotColour(3) == 0);
    p.setSlotColour(5, 4);
    p.resetSlotToFactory(5);
    CHECK(p.slotColour(5) == 0);
}

namespace {
struct StateChangeCounter final : juce::AudioProcessorListener
{
    int nonParameterChanges = 0;
    void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& d) override
    {
        if (d.nonParameterStateChanged)
            ++nonParameterChanges;
    }
};
} // namespace

TEST_CASE("changing a pad colour or name tells the host the state changed", "[plugin][padcolour]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    StateChangeCounter counter;
    p.addListener(&counter);
    p.setSlotColour(2, 5);
    CHECK(counter.nonParameterChanges == 1);
    p.setSlotName(2, "Siren");
    CHECK(counter.nonParameterChanges == 2);
    p.removeListener(&counter);
}

TEST_CASE("an armed processor captures the next note on and does not play it", "[plugin][learn]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    dgtest::ScopedPadMapping restore;
    DubgefahrenProcessor p;
    prepare(p);

    p.armMidiLearn();
    CHECK(p.midiLearnArmed());
    processBlocks(p, 1, noteMessage(40, true)); // Note 40 gehört Pad 5
    CHECK(p.activeMask() == 0u);
    CHECK(p.takeLearnedNote() == 40);
    CHECK_FALSE(p.takeLearnedNote().has_value());
    CHECK_FALSE(p.midiLearnArmed());
}

TEST_CASE("the note off of a captured note is ignored", "[plugin][learn]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    dgtest::ScopedPadMapping restore;
    DubgefahrenProcessor p;
    prepare(p);

    p.armMidiLearn();
    processBlocks(p, 1, noteMessage(36, true));
    processBlocks(p, 1, noteMessage(36, false));
    CHECK(p.activeMask() == 0u);

    processBlocks(p, 1, noteMessage(36, true));
    CHECK(p.activeMask() == 1u);
    processBlocks(p, 60, noteMessage(36, false));
    CHECK(p.activeMask() == 0u);
}

TEST_CASE("only the first note on is captured", "[plugin][learn]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    dgtest::ScopedPadMapping restore;
    DubgefahrenProcessor p;
    prepare(p);

    auto both = noteMessage(40, true);
    both.addEvent(juce::MidiMessage::noteOn(1, 41, static_cast<juce::uint8>(100)), 0);
    p.armMidiLearn();
    processBlocks(p, 1, both);
    CHECK(p.takeLearnedNote() == 40);
    CHECK(p.activeMask() == (1u << 5)); // Note 41 löst Pad 6 aus
}

TEST_CASE("note offs and other MIDI do not satisfy learning", "[plugin][learn]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);

    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOff(1, 40), 0);
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 7, 100), 0);
    std::array<juce::uint8, 20> sysExData {};
    midi.addEvent(juce::MidiMessage::createSysExMessage(sysExData.data(), static_cast<int>(sysExData.size())), 0);
    p.armMidiLearn();
    processBlocks(p, 1, midi);
    CHECK(p.midiLearnArmed());
    CHECK_FALSE(p.takeLearnedNote().has_value());
    p.disarmMidiLearn();
}

TEST_CASE("disarm discards the pending capture", "[plugin][learn]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);

    p.armMidiLearn();
    processBlocks(p, 1, noteMessage(40, true));
    p.disarmMidiLearn();
    CHECK_FALSE(p.takeLearnedNote().has_value());
    CHECK_FALSE(p.midiLearnArmed());
}

TEST_CASE("learning is per instance", "[plugin][learn]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    dgtest::ScopedPadMapping restore;
    DubgefahrenProcessor a, b;
    prepare(a);
    prepare(b);

    a.armMidiLearn();
    processBlocks(a, 1, noteMessage(40, true));
    processBlocks(b, 1, noteMessage(40, true));
    CHECK(a.activeMask() == 0u);
    CHECK(a.takeLearnedNote() == 40);
    CHECK(b.activeMask() == (1u << 4));
    CHECK_FALSE(b.takeLearnedNote().has_value());
}

TEST_CASE("notes beyond the mapped range can be learned", "[plugin][learn]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);

    for (const int note : { 5, 127 })
    {
        p.armMidiLearn();
        processBlocks(p, 1, noteMessage(note, true));
        CHECK(p.takeLearnedNote() == note);
        CHECK(p.activeMask() == 0u);
    }
}

TEST_CASE("setKitFolder changes the kit folder and persists it in the user settings", "[plugin][kitfolder]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File::createTempFile("dgkits");
    dir.createDirectory();
    DubgefahrenProcessor p;

    p.setKitFolder(dir);
    CHECK(p.kitFolder().folder == dir);
    CHECK(p.kitFolder().warning.isEmpty());
    CHECK(UserSettings::instance().kitFolder() == dir.getFullPathName());
    p.useDefaultKitFolder();
    dir.deleteRecursively();
}

TEST_CASE("useDefaultKitFolder returns to the default folder", "[plugin][kitfolder]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File::createTempFile("dgkits");
    dir.createDirectory();
    DubgefahrenProcessor p;
    p.setKitFolder(dir);

    p.useDefaultKitFolder();
    CHECK(p.kitFolder().folder == defaultKitFolder());
    CHECK(UserSettings::instance().kitFolder() == "");
    dir.deleteRecursively();
}

TEST_CASE("setKitFolder with a missing folder keeps the previous one and sets a warning", "[plugin][kitfolder]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    const auto before = p.kitFolder().folder;
    p.setKitFolder(juce::File::createTempFile("dgmissing"));
    CHECK(p.kitFolder().folder == before);
    CHECK(p.kitFolder().warning.isNotEmpty());
    CHECK(UserSettings::instance().kitFolder() == "");
}

TEST_CASE("the kit folder setting reaches every instance", "[plugin][kitfolder]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File::createTempFile("dgkits");
    dir.createDirectory();
    DubgefahrenProcessor a, b;

    a.setKitFolder(dir);
    CHECK(b.kitFolder().folder == dir);
    b.useDefaultKitFolder();
    CHECK(a.kitFolder().folder == defaultKitFolder());
    dir.deleteRecursively();
}

// --- Pad-Quantisierung ---------------------------------------------------------------------------

namespace {
// Host mit festem Tempo (120 BPM, 48 kHz): ein 512er-Block entspricht 512/48000*2 Vierteln.
struct TestHead final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setIsPlaying(playing);
        i.setPpqPosition(ppq);
        i.setBpm(120.0);
        i.setTimeSignature(juce::AudioPlayHead::TimeSignature { 4, 4 });
        i.setPpqPositionOfLastBarStart(0.0);
        return i;
    }
    double ppq = 0.5;
    bool playing = true;
};

constexpr double kBlockBeats = 512.0 / 48000.0 * 2.0;

void runBlock(DubgefahrenProcessor& p, TestHead& head, const juce::MidiBuffer& midi = {})
{
    juce::AudioBuffer<float> buf(2, 512);
    buf.clear();
    juce::MidiBuffer m = midi;
    p.processBlock(buf, m);
    head.ppq += kBlockBeats;
}
} // namespace

TEST_CASE("a pad press is delayed to the next grid point", "[plugin][quantize]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);
    TestHead head;
    p.setPlayHead(&head);
    setParam(p, pid::padQuantize, 1.0f); // 1/4: ab ppq 0,5 sind es 0,5 Schläge = 12000 Samples = Block 23

    runBlock(p, head, noteMessage(36, true));
    for (int i = 1; i < 23; ++i)
        runBlock(p, head);
    CHECK(p.activeMask() == 0u);
    runBlock(p, head);
    CHECK(p.activeMask() == 1u);
}

TEST_CASE("a note off keeps the delay of its press even after the parameter changed", "[plugin][quantize]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);
    TestHead head;
    p.setPlayHead(&head);
    setParam(p, pid::padQuantize, 1.0f);

    runBlock(p, head, noteMessage(36, true));
    runBlock(p, head);
    setParam(p, pid::padQuantize, 0.0f);
    runBlock(p, head, noteMessage(36, false)); // Block 2 -> Note-Off wird mit verschoben
    for (int i = 3; i < 50; ++i)
        runBlock(p, head);
    CHECK(p.activeMask() == 1u); // ohne Verschiebung wäre die Stimme nach ca. Block 40 aus
    for (int i = 50; i < 70; ++i)
        runBlock(p, head);
    CHECK(p.activeMask() == 0u);
}

TEST_CASE("without a usable grid a press plays immediately", "[plugin][quantize]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    SECTION("quantize off")
    {
        DubgefahrenProcessor p;
        prepare(p);
        TestHead head;
        p.setPlayHead(&head);
        runBlock(p, head, noteMessage(36, true));
        CHECK(p.activeMask() == 1u);
    }
    SECTION("transport stopped")
    {
        DubgefahrenProcessor p;
        prepare(p);
        TestHead head;
        head.playing = false;
        p.setPlayHead(&head);
        setParam(p, pid::padQuantize, 3.0f);
        runBlock(p, head, noteMessage(36, true));
        CHECK(p.activeMask() == 1u);
    }
    SECTION("no play head")
    {
        DubgefahrenProcessor p;
        prepare(p);
        setParam(p, pid::padQuantize, 3.0f);
        processBlocks(p, 1, noteMessage(36, true));
        CHECK(p.activeMask() == 1u);
    }
    SECTION("press exactly on the grid")
    {
        DubgefahrenProcessor p;
        prepare(p);
        TestHead head;
        head.ppq = 1.0;
        p.setPlayHead(&head);
        setParam(p, pid::padQuantize, 1.0f);
        runBlock(p, head, noteMessage(36, true));
        CHECK(p.activeMask() == 1u);
    }
}

TEST_CASE("panic discards pending delayed presses", "[plugin][quantize]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);
    TestHead head;
    p.setPlayHead(&head);
    setParam(p, pid::padQuantize, 1.0f);

    runBlock(p, head, noteMessage(36, true));
    setParam(p, pid::panic, 1.0f);
    for (int i = 1; i < 40; ++i)
        runBlock(p, head);
    CHECK(p.activeMask() == 0u);
}

TEST_CASE("a full delay queue never leaves a pad hanging", "[plugin][quantize]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);
    TestHead head;
    p.setPlayHead(&head);
    setParam(p, pid::padQuantize, 1.0f);

    juce::MidiBuffer burst; // 40 Drücke mit Loslassen in einem Block: mehr als die Warteschlange fasst
    for (int i = 0; i < 40; ++i)
    {
        burst.addEvent(juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(100)), 2 * i);
        burst.addEvent(juce::MidiMessage::noteOff(1, 36), 2 * i + 1);
    }
    runBlock(p, head, burst);
    for (int i = 1; i < 120; ++i)
        runBlock(p, head);
    CHECK(p.activeMask() == 0u);
}

TEST_CASE("a second press of a note before the first delayed press fired never hangs the pad", "[plugin][quantize]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);
    TestHead head;
    p.setPlayHead(&head);
    setParam(p, pid::padQuantize, 3.0f); // 1 Bar: das erste Note-On wartet bis ppq 4,0

    runBlock(p, head, noteMessage(36, true));
    setParam(p, pid::padQuantize, 0.0f);
    runBlock(p, head, noteMessage(36, true)); // zweites Note-On derselben Note, jetzt ohne Quantisierung
    runBlock(p, head, noteMessage(36, false));
    for (int i = 3; i < 300; ++i)
        runBlock(p, head);
    CHECK(p.activeMask() == 0u);
}

TEST_CASE("pending presses are dropped when the transport stops", "[plugin][quantize]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    DubgefahrenProcessor p;
    prepare(p);
    TestHead head;
    p.setPlayHead(&head);
    setParam(p, pid::padQuantize, 3.0f);

    runBlock(p, head, noteMessage(36, true)); // wartet bis ppq 4,0
    head.playing = false;
    for (int i = 1; i < 200; ++i)
        runBlock(p, head);
    CHECK(p.activeMask() == 0u); // das wartende Note-On startet nach dem Stopp nicht mehr
}
