#pragma once
#include <array>
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include "engine/Engine.h"
#include "engine/Kit.h"
#include "engine/PadQuantize.h"
#include "engine/SlotFields.h"

namespace dg::pid {
inline constexpr const char* drive = "drive";
inline constexpr const char* cutoff = "fltCutoff";
inline constexpr const char* resonance = "fltRes";
inline constexpr const char* filterType = "fltType";
inline constexpr const char* delayTime = "dlyTime";
inline constexpr const char* delayFeedback = "dlyFeedback";
inline constexpr const char* delayTone = "dlyTone";
inline constexpr const char* delayWow = "dlyWow";
inline constexpr const char* delayMix = "dlyMix";
inline constexpr const char* reverbDecay = "revDecay";
inline constexpr const char* reverbTone = "revTone";
inline constexpr const char* reverbMix = "revMix";
inline constexpr const char* phaserRate = "phsRate";
inline constexpr const char* phaserDepth = "phsDepth";
inline constexpr const char* phaserMix = "phsMix";
inline constexpr const char* space = "fxSpace";
inline constexpr const char* grit = "fxGrit";
inline constexpr const char* throwAmount = "fxThrow";
inline constexpr const char* masterVol = "masterVol";
inline constexpr const char* perfPitch = "perfPitch";
inline constexpr const char* perfRate = "perfRate";
inline constexpr const char* perfDepth = "perfDepth";
inline constexpr const char* perfSweep = "perfSweep";
inline constexpr const char* perfTarget = "perfTarget";
inline constexpr const char* latchStop = "latchStop";
inline constexpr const char* padQuantize = "padQuant";
inline constexpr const char* panic = "panic";
} // namespace dg::pid

namespace dg {

constexpr int kParameterVersion = 1;
// Versionshinweis für Parameter, die mit dem leeren Slot (#7) hinzugekommen sind.
constexpr int kSourceParameterVersion = 2;
// Versionshinweis für die Phaser-Parameter (Teilprojekt 3 der Effekt-Überarbeitung).
constexpr int kPhaserParameterVersion = 3;
// Versionshinweis für die Performance-Knobs Space, Grit und Throw.
constexpr int kMacroParameterVersion = 5;
// Versionshinweis für die Pad-Quantisierung.
constexpr int kPadQuantizeParameterVersion = 6;

juce::String slotParamId(int slot, SlotField f);
juce::String slotSourceParamId(int slot);

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout(const Kit& defaults);

// Nur im Message-Thread aufrufen.
SlotParams readSlotFromParameters(juce::AudioProcessorValueTreeState& apvts, int slot);
void writeSlotToParameters(juce::AudioProcessorValueTreeState& apvts, int slot, const SlotParams& p);

// Hält die rohen Parameterzeiger für den Audio-Thread.
class ParamCache
{
public:
    explicit ParamCache(juce::AudioProcessorValueTreeState& apvts);
    void read(EngineParams& out) const;
    bool panicPressed() const;
    PadQuantize padQuantize() const;

private:
    using Ptr = std::atomic<float>*;
    std::array<std::array<Ptr, kNumSlotFields>, kNumSlots> slots_ {};
    std::array<Ptr, kNumSlots> sources_ {};
    Ptr drive_, cutoff_, resonance_, filterType_;
    Ptr delayTime_, delayFeedback_, delayTone_, delayWow_, delayMix_;
    Ptr reverbDecay_, reverbTone_, reverbMix_, masterVol_;
    Ptr phaserRate_, phaserDepth_, phaserMix_;
    Ptr macroSpace_, macroGrit_, macroThrow_;
    Ptr perfPitch_, perfRate_, perfDepth_, perfSweep_, perfTarget_, latchStop_, padQuantize_, panic_;
};

} // namespace dg
