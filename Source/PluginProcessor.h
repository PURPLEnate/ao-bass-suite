#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "AODSP.h"
#include "PostFX.h"
#include "PitchShift.h"

namespace ParamID
{
    // Pedal
    inline constexpr auto blend = "blend", level = "level", drive = "drive", mod = "mod",
                          growl = "growl", bite = "bite", active = "active",
                          inTrim = "inTrim", outTrim = "outTrim";
    // Gate
    inline constexpr auto gateOn = "gateOn", gateThresh = "gateThresh", gateRelease = "gateRelease";
    // Transpose and low-end crossover
    inline constexpr auto transpose = "transpose",
                          xoverOn = "xoverOn", xoverFreq = "xoverFreq", xoverComp = "xoverComp", xoverLevel = "xoverLevel", cleanTone = "cleanTone";
    // Cab
    inline constexpr auto cabOn = "cabOn", cabLevel = "cabLevel", cabBright = "cabBright";
    // EQ
    inline constexpr auto eqOn = "eqOn", hpOn = "hpOn", hpFreq = "hpFreq", lpOn = "lpOn", lpFreq = "lpFreq",
                          lsFreq = "lsFreq", lsGain = "lsGain",
                          p1Freq = "p1Freq", p1Gain = "p1Gain", p1Q = "p1Q",
                          p2Freq = "p2Freq", p2Gain = "p2Gain", p2Q = "p2Q",
                          hsFreq = "hsFreq", hsGain = "hsGain";
}

//==============================================================================
// Cab impulse responses bundled in the plug-in (irs/*.wav at build time) plus user files.
struct StockIR
{
    juce::String name;
    const char* data = nullptr;
    int size = 0;
};

class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessor&, juce::AudioProcessorValueTreeState&);

    struct Entry { juce::String name; bool factory = true; juce::File file; int resourceIndex = -1; };

    void refresh();
    const juce::Array<Entry>& entries() const { return list; }
    int numFactory() const;
    bool load (int index);
    bool save (const juce::String& name);
    bool remove (int index);
    int currentIndex() const;
    juce::String currentName() const;
    void step (int delta);
    static juce::File userFolder();
    void fillMissingParams (juce::ValueTree&) const;

    std::function<void (const juce::ValueTree&)> onStateLoaded;

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::Array<Entry> list;
};

//==============================================================================
class AOBassDriveProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    AOBassDriveProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.25; }

    // Factory presets are also offered to the host as programs (Logic's preset menu).
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Cab IR selection. Ids are "stock:<name>" or "file:<full path>".
    const juce::Array<StockIR>& stockIRs() const { return stock; }
    void selectIR (const juce::String& id);
    juce::String currentIRId() const { return apvts.state.getProperty ("ir", defaultIRId()).toString(); }
    juce::String currentIRName() const;
    static juce::String defaultIRId() { return "stock:Nolly All The Mids"; }

    // EQ settings as currently set, for the editor's response graph.
    ao::EqSettings eqSettings() const;

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;

    std::atomic<bool> gateOpen { true };

    // When locked, loading a preset keeps the current Input Trim.
    bool isInputLocked() const { return (bool) apvts.state.getProperty ("inputLock", false); }
    void setInputLocked (bool b) { apvts.state.setProperty ("inputLock", b, nullptr); }
    bool isTransposeLocked() const { return (bool) apvts.state.getProperty ("transposeLock", false); }
    void setTransposeLocked (bool b) { apvts.state.setProperty ("transposeLock", b, nullptr); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleAsyncUpdate() override;
    int computeLatency() const;
    void applyLoadedState();
    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    std::array<ao::Circuit, 2> circuits;
    std::array<ao::LiveShifter, 2> liveShift;
    int lastSemis = 0;
    ao::Crossover xover;
    ao::LowCompressor lowComp;
    juce::SmoothedValue<float> lowGain;
    juce::AudioBuffer<float> lowBand;
    std::array<std::vector<float>, 2> lowDelay;
    int lowDelayPos = 0;
    ao::NoiseGate gate;
    juce::dsp::Convolution cab;
    ao::ParametricEq eq;
    ao::Brightener bright;
    juce::Array<StockIR> stock;
    juce::String loadedIR;
    bool cabWasOn = true;
    juce::SmoothedValue<float> inGain, outGain, cabGain;
    double sr = 48000;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AOBassDriveProcessor)
};
