#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

// Everything is laid out in a fixed "design space" (760 wide) and scaled to the window.
// The pedal itself uses the photo's coordinates at 2x (760 x 1080).
namespace Design
{
    inline constexpr float width = 760.0f;
    inline constexpr float topBar = 150.0f;
    inline constexpr float pageHeight = 1280.0f;
    inline constexpr float height = topBar + pageHeight;
}

using APVTS = juce::AudioProcessorValueTreeState;

//==============================================================================
class PedalKnob : public juce::Slider
{
public:
    PedalKnob();
    void paint (juce::Graphics&) override;
};

// Small knob with its label above and value below.
class SmallKnob : public juce::Slider
{
public:
    explicit SmallKnob (juce::String labelText, double defaultValue);
    void paint (juce::Graphics&) override;
private:
    juce::String label;
};

// Rounded on/off button with an indicator light.
class PillToggle : public juce::ToggleButton
{
public:
    explicit PillToggle (juce::String t) { setButtonText (t); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

class LockToggle : public juce::ToggleButton
{
public:
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

class MiniSwitch : public juce::ToggleButton
{
public:
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

class Footswitch : public juce::ToggleButton
{
public:
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

class TabButton : public juce::Button
{
public:
    enum class Icon { pedal, cab, eq };
    explicit TabButton (Icon i) : juce::Button ({}), icon (i) { setClickingTogglesState (false); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
private:
    Icon icon;
};

class FlatButton : public juce::TextButton
{
public:
    explicit FlatButton (juce::String t) : juce::TextButton (t) {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

//==============================================================================
class Page : public juce::Component
{
public:
    float scale() const { return (float) getWidth() / Design::width; }
    juce::Rectangle<int> place (float cx, float cy, float w, float h) const;
};

class PedalPage : public Page, private APVTS::Listener
{
public:
    explicit PedalPage (AOBassDriveProcessor&);
    ~PedalPage() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void parameterChanged (const juce::String&, float) override;

    AOBassDriveProcessor& proc;
    PedalKnob blend, mod, level, drive;
    MiniSwitch growl, bite;
    Footswitch footswitch;
    PillToggle gateOn { "GATE" }, xoverOn { "X-OVER" };
    SmallKnob gateThresh { "THRESH", -60 }, gateRelease { "RELEASE", 80 }, xoverFreq { "FREQ", 120 }, xoverComp { "COMP", 0.3 }, xoverLevel { "LEVEL", 0 },
              outTrim { "OUTPUT", 0 }, inTrim { "INPUT", 0 }, cleanTone { "CLEAN TONE", 1.0 };
    LockToggle inputLock;

    std::vector<std::unique_ptr<APVTS::SliderAttachment>> sliders;
    std::vector<std::unique_ptr<APVTS::ButtonAttachment>> buttons;
};

class CabPage : public Page
{
public:
    explicit CabPage (AOBassDriveProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    void chooseFile();

    AOBassDriveProcessor& proc;
    PillToggle power { "CAB" };
    juce::ComboBox irBox;
    FlatButton loadButton { "LOAD IR FILE..." }, prevIR { "<" }, nextIR { ">" };
    void stepIR (int delta);
    SmallKnob levelKnob { "LEVEL", 0 }, brightKnob { "BRIGHTEN", 0 };
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<APVTS::SliderAttachment> aLevel, aBright;
    std::unique_ptr<APVTS::ButtonAttachment> aPower;
};

class EqGraph : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit EqGraph (AOBassDriveProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    struct Node { const char* freq; const char* gain; const char* q; juce::Colour colour; };
    juce::Point<float> nodePos (int i) const;
    float xForFreq (double f) const;
    double freqForX (float x) const;
    float yForDb (double db) const;
    double dbForY (float y) const;
    int hitNode (juce::Point<float>) const;
    void setParam (const char* id, float value);

    AOBassDriveProcessor& proc;
    int dragging = -1;
    static const Node nodes[6];
};

class EqPage : public Page, private juce::Timer
{
public:
    explicit EqPage (AOBassDriveProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { graph.repaint(); }

    AOBassDriveProcessor& proc;
    PillToggle power { "EQ" }, hpOn { "HP" }, lpOn { "LP" };
    EqGraph graph;
    SmallKnob hpFreq { "FREQ", 35 }, lsFreq { "FREQ", 100 }, lsGain { "GAIN", 0 },
              p1Freq { "FREQ", 400 }, p1Gain { "GAIN", 0 }, p1Q { "Q", 1 },
              p2Freq { "FREQ", 1500 }, p2Gain { "GAIN", 0 }, p2Q { "Q", 1 },
              hsFreq { "FREQ", 4000 }, hsGain { "GAIN", 0 }, lpFreq { "FREQ", 9000 };
    std::vector<std::unique_ptr<APVTS::SliderAttachment>> sliders;
    std::vector<std::unique_ptr<APVTS::ButtonAttachment>> buttons;
};

//==============================================================================
class TopBar : public juce::Component
{
public:
    explicit TopBar (AOBassDriveProcessor&, std::function<void (int)> onTab);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setTab (int);
    void refreshPresets();

private:
    void savePreset();
    void deletePreset();
    float scale() const { return (float) getWidth() / Design::width; }
    juce::Rectangle<int> place (float x, float y, float w, float h) const;

    AOBassDriveProcessor& proc;
    std::function<void (int)> onTab;
    TabButton tabPedal { TabButton::Icon::pedal }, tabCab { TabButton::Icon::cab }, tabEq { TabButton::Icon::eq };
    FlatButton prev { "<" }, next { ">" }, save { "SAVE" }, del { "DELETE" };
    SmallKnob transpose { "TRANSPOSE", 0 };
    LockToggle transposeLock;
    std::unique_ptr<APVTS::SliderAttachment> aTranspose;
    juce::ComboBox presetBox;
    int currentTab = 0;
    juce::String shownPreset;
    friend class AOBassDriveEditor;
};

class AOBassDriveEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AOBassDriveEditor (AOBassDriveProcessor&);
    ~AOBassDriveEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showTab (int);

    AOBassDriveProcessor& proc;
    juce::TooltipWindow tooltips { this, 600 };
    TopBar topBar;
    PedalPage pedal;
    CabPage cabPage;
    EqPage eqPage;
    juce::String lastIR;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AOBassDriveEditor)
};
