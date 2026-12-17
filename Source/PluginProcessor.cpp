#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

namespace
{
    String hzText (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (v)) + " Hz"; }
    String dbText (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; }

    NormalisableRange<float> freqRange (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }
}

//==============================================================================
AOBassDriveProcessor::AOBassDriveProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AOBassDrive", createLayout()),
      presets (*this, apvts),
      cab (dsp::Convolution::NonUniform { 256 })
{
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const String file = BinaryData::originalFilenames[i];
        if (! file.endsWithIgnoreCase (".wav")) continue;
        int size = 0;
        const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
        stock.add ({ file.upToLastOccurrenceOf (".", false, false), data, size });
    }
    std::sort (stock.begin(), stock.end(), [] (const StockIR& a, const StockIR& b) { return a.name.compareNatural (b.name) < 0; });

    presets.onStateLoaded = [this] (const ValueTree&) { applyLoadedState(); };
    selectIR (defaultIRId());
}

AudioProcessorValueTreeState::ParameterLayout AOBassDriveProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto knob = [] (const char* id, const char* name, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f), def,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v * 10.0f, 1); }));
    };
    auto toggle = [] (const char* id, const char* name, bool def)
    {
        return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def);
    };
    auto db = [] (const char* id, const char* name, float lo, float hi, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText));
    };
    auto hz = [] (const char* id, const char* name, float lo, float hi, float centre, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, freqRange (lo, hi, centre), def,
                                                      AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hzText));
    };
    auto q = [] (const char* id, const char* name)
    {
        NormalisableRange<float> r (0.3f, 8.0f);
        r.setSkewForCentre (1.0f);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, 1.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return "Q " + String (v, 2); }));
    };

    // Pedal (version hint 1)
    layout.add (knob (ParamID::blend, "Blend", 0.5f), knob (ParamID::level, "Level", 0.5f),
                knob (ParamID::drive, "Drive", 0.5f), knob (ParamID::mod, "Mod", 0.5f));
    layout.add (toggle (ParamID::growl, "Growl", false), toggle (ParamID::bite, "Bite", false), toggle (ParamID::active, "Footswitch", true));
    layout.add (db (ParamID::inTrim, "Input Trim", -24, 24, 0), db (ParamID::outTrim, "Output Trim", -24, 24, 0));

    // Gate, cab, EQ (version hint 2)
    auto v2 = [] (auto p) { return p; };
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::gateOn, 2 }, "Gate", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::gateThresh, 2 }, "Gate Threshold", NormalisableRange<float> (-90.0f, -20.0f, 0.1f), -60.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));
    {
        NormalisableRange<float> r (5.0f, 1000.0f, 1.0f);
        r.setSkewForCentre (100.0f);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::gateRelease, 2 }, "Gate Release", r, 80.0f,
                                                           AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));
    }
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamID::transpose, 2 }, "Transpose", -12, 12, 0,
                                                     AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return v == 0 ? String ("0 st") : (v > 0 ? "+" : "") + String (v) + " st"; })));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::xoverOn, 2 }, "X-Over", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::xoverFreq, 2 }, "X-Over Freq", freqRange (40, 400, 120), 120.0f,
                                                       AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hzText)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::xoverComp, 2 }, "Low Comp", NormalisableRange<float> (0.0f, 1.0f), 0.3f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v * 10.0f, 1); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::xoverLevel, 3 }, "Low Level", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::cleanTone, 4 }, "Clean Tone", NormalisableRange<float> (0.0f, 1.0f), 1.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v * 10.0f, 1); })));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::cabOn, 2 }, "Cab", true));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::cabBright, 3 }, "Brighten", NormalisableRange<float> (0.0f, 1.0f), 0.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v * 10.0f, 1); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::cabLevel, 2 }, "Cab Level", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));

    auto hz2 = [&] (const char* id, const char* name, float lo, float hi, float centre, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 2 }, name, freqRange (lo, hi, centre), def,
                                                      AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hzText));
    };
    auto db2 = [&] (const char* id, const char* name)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 2 }, name, NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f,
                                                      AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText));
    };
    auto q2 = [&] (const char* id, const char* name)
    {
        NormalisableRange<float> r (0.3f, 8.0f);
        r.setSkewForCentre (1.0f);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 2 }, name, r, 1.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return "Q " + String (v, 2); }));
    };
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::eqOn, 2 }, "EQ", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::hpOn, 2 }, "High-Pass", true));
    layout.add (hz2 (ParamID::hpFreq, "High-Pass Freq", 20, 400, 60, 35));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::lpOn, 2 }, "Low-Pass", true));
    layout.add (hz2 (ParamID::lpFreq, "Low-Pass Freq", 1500, 20000, 6000, 9000));
    layout.add (hz2 (ParamID::lsFreq, "Low Shelf Freq", 30, 500, 100, 100), db2 (ParamID::lsGain, "Low Shelf Gain"));
    layout.add (hz2 (ParamID::p1Freq, "Mid 1 Freq", 60, 4000, 400, 400), db2 (ParamID::p1Gain, "Mid 1 Gain"), q2 (ParamID::p1Q, "Mid 1 Q"));
    layout.add (hz2 (ParamID::p2Freq, "Mid 2 Freq", 200, 10000, 1500, 1500), db2 (ParamID::p2Gain, "Mid 2 Gain"), q2 (ParamID::p2Q, "Mid 2 Q"));
    layout.add (hz2 (ParamID::hsFreq, "High Shelf Freq", 1000, 16000, 4000, 4000), db2 (ParamID::hsGain, "High Shelf Gain"));
    ignoreUnused (hz, q, v2);
    return layout;
}

bool AOBassDriveProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    if (in != AudioChannelSet::mono() && in != AudioChannelSet::stereo()) return false;
    return in.size() <= out.size();
}

void AOBassDriveProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    for (auto& c : circuits) c.prepare (sampleRate);
    for (auto& l : liveShift) l.prepare (sampleRate);
    xover.prepare (sampleRate);
    lowComp.prepare (sampleRate);
    lowBand.setSize (2, jmax (1, samplesPerBlock));
    for (auto& d : lowDelay) d.assign ((size_t) circuits[0].latencySamples() + 1, 0.0f);
    lowDelayPos = 0;
    lastSemis = (int) param (ParamID::transpose);
    gate.prepare (sampleRate);
    eq.prepare (sampleRate);
    bright.prepare (sampleRate);
    cab.prepare ({ sampleRate, (uint32) jmax (1, samplesPerBlock), (uint32) jmax (1, getTotalNumOutputChannels()) });
    cab.reset();
    for (auto* s : { &inGain, &outGain, &cabGain, &lowGain })
        s->reset (sampleRate, 0.03);
    inGain.setCurrentAndTargetValue (Decibels::decibelsToGain (param (ParamID::inTrim)));
    outGain.setCurrentAndTargetValue (Decibels::decibelsToGain (param (ParamID::outTrim)));
    cabGain.setCurrentAndTargetValue (Decibels::decibelsToGain (param (ParamID::cabLevel)));
    lowGain.setCurrentAndTargetValue (Decibels::decibelsToGain (param (ParamID::xoverLevel)));
    setLatencySamples (computeLatency());
}

int AOBassDriveProcessor::computeLatency() const
{
    int lat = circuits[0].latencySamples() + cab.getLatency();
    if (lastSemis != 0)
        lat += liveShift[0].latencyFor (std::pow (2.0, lastSemis / 12.0));
    return lat;
}

void AOBassDriveProcessor::handleAsyncUpdate() { setLatencySamples (computeLatency()); }

ao::EqSettings AOBassDriveProcessor::eqSettings() const
{
    ao::EqSettings s;
    s.hpOn = param (ParamID::hpOn) > 0.5f;  s.hpFreq = param (ParamID::hpFreq);
    s.lpOn = param (ParamID::lpOn) > 0.5f;  s.lpFreq = param (ParamID::lpFreq);
    s.lsFreq = param (ParamID::lsFreq);     s.lsGain = param (ParamID::lsGain);
    s.p1Freq = param (ParamID::p1Freq);     s.p1Gain = param (ParamID::p1Gain); s.p1Q = param (ParamID::p1Q);
    s.p2Freq = param (ParamID::p2Freq);     s.p2Gain = param (ParamID::p2Gain); s.p2Q = param (ParamID::p2Q);
    s.hsFreq = param (ParamID::hsFreq);     s.hsGain = param (ParamID::hsGain);
    return s;
}

void AOBassDriveProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels(), n = buffer.getNumSamples();
    const int numProc = std::min (numIn, 2);
    for (int ch = numIn; ch < numOut; ++ch) buffer.clear (ch, 0, n);
    if (numProc == 0) return;
    if (lowBand.getNumSamples() < n) lowBand.setSize (2, n, false, false, true);

    // 1. Input trim
    inGain.setTargetValue (Decibels::decibelsToGain (param (ParamID::inTrim)));
    for (int i = 0; i < n; ++i)
    {
        const float g = inGain.getNextValue();
        for (int ch = 0; ch < numProc; ++ch) buffer.getWritePointer (ch)[i] *= g;
    }

    // 2. Transpose
    {
        const int semis = (int) std::lround (param (ParamID::transpose));
        if (semis != lastSemis)
        {
            if (lastSemis == 0) for (auto& l : liveShift) l.reset();
            lastSemis = semis;
            triggerAsyncUpdate();   // latency changes with the amount; tell the host from the message thread
        }
        if (semis != 0)
            for (int ch = 0; ch < numProc; ++ch)
            {
                auto& ls = liveShift[(size_t) ch];
                ls.setRatio (std::pow (2.0, semis / 12.0));
                auto* d = buffer.getWritePointer (ch);
                for (int i = 0; i < n; ++i) d[i] = ls.process (d[i]);
            }
    }

    // 3. Noise gate (before the pedal, like a gate at the front of the chain)
    if (param (ParamID::gateOn) > 0.5f)
    {
        gate.setParameters (param (ParamID::gateThresh), param (ParamID::gateRelease));
        for (int i = 0; i < n; ++i)
        {
            float level = 0;
            for (int ch = 0; ch < numProc; ++ch) level = std::max (level, std::abs (buffer.getReadPointer (ch)[i]));
            const float g = (float) gate.process (level);
            for (int ch = 0; ch < numProc; ++ch) buffer.getWritePointer (ch)[i] *= g;
        }
        gateOpen = gate.isOpen();
    }
    else
        gateOpen = true;

    // 4. Pedal, optionally with the lows split off below the x-over frequency (clean + compressed)
    const bool split = param (ParamID::xoverOn) > 0.5f;
    if (split)
    {
        xover.setFrequency (param (ParamID::xoverFreq));
        lowComp.setAmount (param (ParamID::xoverComp));
        for (int ch = 0; ch < numProc; ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            auto* lo = lowBand.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
            {
                double l, h;
                xover.split (d[i], ch, l, h);
                lo[i] = (float) l;
                d[i] = (float) h;
            }
        }
    }
    ao::Controls c;
    c.blend = param (ParamID::blend); c.level = param (ParamID::level); c.drive = param (ParamID::drive); c.mod = param (ParamID::mod);
    c.growl = param (ParamID::growl) > 0.5f; c.bite = param (ParamID::bite) > 0.5f; c.bypass = param (ParamID::active) < 0.5f;
    c.cleanTone = param (ParamID::cleanTone);
    for (int ch = 0; ch < numProc; ++ch)
    {
        circuits[(size_t) ch].setControls (c);
        circuits[(size_t) ch].process (buffer.getWritePointer (ch), n);
    }
    if (split)
    {
        // Delay the clean lows by the pedal's latency so the bands line up, compress, then add back.
        lowGain.setTargetValue (Decibels::decibelsToGain (param (ParamID::xoverLevel)));
        const int len = (int) lowDelay[0].size();
        int pos = lowDelayPos;
        for (int i = 0; i < n; ++i)
        {
            pos = (pos + 1) % len;
            const int rd = (pos + 1) % len;
            float level = 0;
            float delayed[2] {};
            for (int ch = 0; ch < numProc; ++ch)
            {
                lowDelay[(size_t) ch][(size_t) pos] = lowBand.getReadPointer (ch)[i];
                delayed[ch] = lowDelay[(size_t) ch][(size_t) rd];
                level = std::max (level, std::abs (delayed[ch]));
            }
            const float g = (float) lowComp.gainFor (level) * lowGain.getNextValue();
            for (int ch = 0; ch < numProc; ++ch) buffer.getWritePointer (ch)[i] += delayed[ch] * g;
        }
        lowDelayPos = pos;
    }

    // Mono in, stereo out: copy before the cab so both sides get the same chain.
    for (int ch = numProc; ch < numOut; ++ch) buffer.copyFrom (ch, 0, buffer, 0, 0, n);
    const int numChains = numOut;

    // 5. Cab IR
    const bool cabOn = param (ParamID::cabOn) > 0.5f;
    if (cabOn)
    {
        if (! cabWasOn) cab.reset();
        dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numChains, (size_t) n);
        cab.process (dsp::ProcessContextReplacing<float> (block));
        cabGain.setTargetValue (Decibels::decibelsToGain (param (ParamID::cabLevel)));
        cabGain.applyGain (buffer, n);

        bright.setAmount (param (ParamID::cabBright));
        if (bright.active())
            for (int ch = 0; ch < std::min (numChains, 2); ++ch)
                bright.process (buffer.getWritePointer (ch), n, ch);
    }
    cabWasOn = cabOn;

    // 6. Post-cab EQ
    if (param (ParamID::eqOn) > 0.5f)
    {
        eq.setSettings (eqSettings());
        for (int ch = 0; ch < std::min (numChains, 2); ++ch)
            eq.process (buffer.getWritePointer (ch), n, ch);
    }

    // 7. Output trim
    outGain.setTargetValue (Decibels::decibelsToGain (param (ParamID::outTrim)));
    outGain.applyGain (buffer, n);
}

//==============================================================================
// Decode an IR and level it so every cab sits at about the same loudness as the cab-off sound:
// the average power response over the bass range (50 Hz - 4 kHz, log spaced) is set to 0 dB.
static bool loadLevelledIR (dsp::Convolution& conv, std::unique_ptr<InputStream> stream)
{
    AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> reader (fm.createReaderFor (std::move (stream)));
    if (reader == nullptr || reader->lengthInSamples <= 0) return false;
    const int len = (int) std::min<int64> (reader->lengthInSamples, (int64) (reader->sampleRate * 2.0));
    AudioBuffer<float> ir (1, len);
    reader->read (&ir, 0, len, 0, true, false);

    const double fs = reader->sampleRate;
    const float* h = ir.getReadPointer (0);
    double sumDb = 0; int count = 0;
    for (double f = 50.0; f <= 4000.0; f *= 1.12)
    {
        double re = 0, im = 0;
        const double w = 2.0 * MathConstants<double>::pi * f / fs;
        for (int n = 0; n < len; ++n) { re += h[n] * std::cos (w * n); im -= h[n] * std::sin (w * n); }
        sumDb += 10.0 * std::log10 (re * re + im * im + 1e-20);
        ++count;
    }
    const double avgDb = sumDb / count;
    ir.applyGain ((float) Decibels::decibelsToGain (-avgDb));
    conv.loadImpulseResponse (std::move (ir), fs, dsp::Convolution::Stereo::no, dsp::Convolution::Trim::yes, dsp::Convolution::Normalise::no);
    return true;
}

String AOBassDriveProcessor::currentIRName() const
{
    const auto id = currentIRId();
    if (id.startsWith ("file:")) return File (id.fromFirstOccurrenceOf ("file:", false, false)).getFileNameWithoutExtension();
    return id.fromFirstOccurrenceOf ("stock:", false, false);
}

void AOBassDriveProcessor::selectIR (const String& requested)
{
    String id = requested.isEmpty() ? defaultIRId() : requested;
    bool ok = false;

    if (id.startsWith ("file:"))
    {
        const File f (id.fromFirstOccurrenceOf ("file:", false, false));
        if (f.existsAsFile())
            ok = loadLevelledIR (cab, f.createInputStream());
    }
    else
    {
        const auto name = id.fromFirstOccurrenceOf ("stock:", false, false);
        for (auto& ir : stock)
            if (ir.name == name)
            {
                ok = loadLevelledIR (cab, std::make_unique<MemoryInputStream> (ir.data, (size_t) ir.size, false));
                break;
            }
    }

    if (! ok && id != defaultIRId() && ! stock.isEmpty())
        return selectIR (defaultIRId());   // missing file or unknown name: fall back to the default cab
    if (! ok && ! stock.isEmpty())
    {
        loadLevelledIR (cab, std::make_unique<MemoryInputStream> (stock[0].data, (size_t) stock[0].size, false));
        id = "stock:" + stock[0].name;
    }
    loadedIR = id;
    apvts.state.setProperty ("ir", id, nullptr);
}

void AOBassDriveProcessor::applyLoadedState()
{
    selectIR (apvts.state.getProperty ("ir", defaultIRId()).toString());
}

//==============================================================================
int AOBassDriveProcessor::getNumPrograms() { return jmax (1, presets.numFactory()); }
int AOBassDriveProcessor::getCurrentProgram() { return jmax (0, std::min (presets.currentIndex(), presets.numFactory() - 1)); }
void AOBassDriveProcessor::setCurrentProgram (int index) { if (index < presets.numFactory()) presets.load (index); }
const String AOBassDriveProcessor::getProgramName (int index)
{
    return index < presets.numFactory() ? presets.entries()[index].name : String ("Default");
}

juce::AudioProcessorEditor* AOBassDriveProcessor::createEditor() { return new AOBassDriveEditor (*this); }

void AOBassDriveProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void AOBassDriveProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = ValueTree::fromXml (*xml);
            presets.fillMissingParams (tree);
            apvts.replaceState (tree);
            applyLoadedState();
        }
}

//==============================================================================
PresetManager::PresetManager (AudioProcessor&, AudioProcessorValueTreeState& s) : apvts (s) { refresh(); }

// Presets saved by an older version (or a control that was never touched since a preset
// loaded) can lack a parameter or store it with no value. Give those their default.
void PresetManager::fillMissingParams (ValueTree& tree) const
{
    for (auto* p : apvts.processor.getParameters())
    {
        auto* rp = dynamic_cast<RangedAudioParameter*> (p);
        if (rp == nullptr) continue;
        auto child = tree.getChildWithProperty ("id", rp->getParameterID());
        if (! child.isValid())
        {
            child = ValueTree ("PARAM");
            child.setProperty ("id", rp->getParameterID(), nullptr);
            tree.appendChild (child, nullptr);
        }
        if (! child.hasProperty ("value") || child["value"].toString().isEmpty())
            child.setProperty ("value", rp->convertFrom0to1 (rp->getDefaultValue()), nullptr);
    }
}

File PresetManager::userFolder()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory)
        .getChildFile ("Audio").getChildFile ("Presets").getChildFile ("Personal").getChildFile ("AO Bass Drive");
}

void PresetManager::refresh()
{
    list.clear();
    Array<Entry> factory;
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const String file = BinaryData::originalFilenames[i];
        if (file.endsWithIgnoreCase (".aopreset"))
            factory.add ({ file.upToLastOccurrenceOf (".", false, false), true, {}, i });
    }
    // "Default" first, the rest alphabetically.
    std::sort (factory.begin(), factory.end(), [] (const Entry& a, const Entry& b)
    {
        if (a.name == "Default" || b.name == "Default") return a.name == "Default" && b.name != "Default";
        return a.name.compareNatural (b.name) < 0;
    });
    list.addArray (factory);

    auto files = userFolder().findChildFiles (File::findFiles, false, "*.aopreset");
    files.sort();
    for (auto& f : files)
        list.add ({ f.getFileNameWithoutExtension(), false, f, -1 });
}

int PresetManager::numFactory() const
{
    int n = 0;
    for (auto& e : list) n += e.factory ? 1 : 0;
    return n;
}

bool PresetManager::load (int index)
{
    if (! isPositiveAndBelow (index, list.size())) return false;
    const auto& e = list.getReference (index);

    std::unique_ptr<XmlElement> xml;
    if (e.factory)
    {
        int size = 0;
        const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[e.resourceIndex], size);
        xml = parseXML (String::fromUTF8 (data, size));
    }
    else
        xml = parseXML (e.file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;

    const bool locked = (bool) apvts.state.getProperty ("inputLock", false);
    const float lockedInput = apvts.getParameter (ParamID::inTrim)->getValue();
    const bool transLocked = (bool) apvts.state.getProperty ("transposeLock", false);
    const float lockedTranspose = apvts.getParameter (ParamID::transpose)->getValue();

    auto tree = ValueTree::fromXml (*xml);
    fillMissingParams (tree);
    tree.setProperty ("inputLock", locked, nullptr);
    tree.setProperty ("transposeLock", transLocked, nullptr);
    tree.setProperty ("presetName", e.name, nullptr);
    apvts.replaceState (tree);
    if (locked)
        apvts.getParameter (ParamID::inTrim)->setValueNotifyingHost (lockedInput);
    if (transLocked)
        apvts.getParameter (ParamID::transpose)->setValueNotifyingHost (lockedTranspose);

    if (onStateLoaded) onStateLoaded (apvts.state);
    return true;
}

bool PresetManager::save (const String& rawName)
{
    const auto name = File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    auto folder = userFolder();
    if (! folder.createDirectory()) return false;

    auto state = apvts.copyState();
    fillMissingParams (state);
    for (auto* p : apvts.processor.getParameters())      // write what the controls actually show
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
            state.getChildWithProperty ("id", rp->getParameterID()).setProperty ("value", rp->convertFrom0to1 (rp->getValue()), nullptr);
    state.setProperty ("presetName", name, nullptr);
    state.removeProperty ("inputLock", nullptr);
    state.removeProperty ("transposeLock", nullptr);
    auto xml = state.createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (name + ".aopreset"))) return false;

    apvts.state.setProperty ("presetName", name, nullptr);
    refresh();
    return true;
}

bool PresetManager::remove (int index)
{
    if (! isPositiveAndBelow (index, list.size()) || list[index].factory) return false;
    const bool ok = list[index].file.moveToTrash();
    refresh();
    return ok;
}

String PresetManager::currentName() const { return apvts.state.getProperty ("presetName", "Default").toString(); }

int PresetManager::currentIndex() const
{
    const auto name = currentName();
    // Prefer a user preset with this name (it's what was last saved), then a factory one.
    for (int i = list.size(); --i >= 0;)
        if (list[i].name == name) return i;
    return -1;
}

void PresetManager::step (int delta)
{
    if (list.isEmpty()) return;
    const int cur = currentIndex();
    const int next = cur < 0 ? 0 : (cur + delta + list.size()) % list.size();
    load (next);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AOBassDriveProcessor(); }
