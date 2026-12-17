#include "PluginEditor.h"

using namespace juce;

namespace
{
    const Colour panelTop { 62, 73, 89 }, panelBottom { 46, 57, 72 };
    const Colour lineArt { 205, 210, 216 }, printWhite { 236, 239, 242 };

    constexpr float knobStart = MathConstants<float>::twoPi - MathConstants<float>::pi * 5.0f / 6.0f; // 7 o'clock
    constexpr float knobEnd = MathConstants<float>::twoPi + MathConstants<float>::pi * 5.0f / 6.0f;   // 5 o'clock

    Font panelFont (float h, bool bold = true)
    {
        return Font (FontOptions (h, bold ? Font::bold : Font::plain)).withExtraKerningFactor (0.06f);
    }

    // Letter-spaced text leaves extra space after the last glyph, so centre on the glyphs' real bounds.
    void drawCentredSpaced (Graphics& g, const String& text, const Font& font, float cx, float cy)
    {
        GlyphArrangement ga;
        ga.addLineOfText (font, text, 0, 0);
        Rectangle<float> bb;
        for (int i = 0; i < ga.getNumGlyphs(); ++i)
        {
            Path p;
            ga.getGlyph (i).createPath (p);
            if (! p.isEmpty()) bb = bb.isEmpty() ? p.getBounds() : bb.getUnion (p.getBounds());
        }
        ga.moveRangeOfGlyphs (0, -1, cx - bb.getCentreX(), cy - bb.getCentreY());
        ga.draw (g);
    }

    void softShadow (Graphics& g, Point<float> c, float r, float dy, float strength)
    {
        for (int i = 6; i >= 1; --i)
        {
            const float grow = (float) i * r * 0.035f;
            g.setColour (Colours::black.withAlpha (strength / 6.0f));
            g.fillEllipse (c.x - r - grow + dy * 0.4f, c.y - r - grow + dy, 2 * (r + grow), 2 * (r + grow));
        }
    }
}

//==============================================================================
PedalKnob::PedalKnob()
{
    setSliderStyle (RotaryVerticalDrag);
    setTextBoxStyle (NoTextBox, false, 0, 0);
    setRotaryParameters (knobStart, knobEnd, true);
    setMouseDragSensitivity (220);
    setVelocityBasedMode (false);
    setPopupDisplayEnabled (true, true, nullptr, 900);
    setDoubleClickReturnValue (true, 0.5);
}

void PedalKnob::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float R = b.getWidth() * 0.5f * 0.76f;
    const auto c = b.getCentre().translated (0, -R * 0.03f);
    const float angle = knobStart + (float) valueToProportionOfLength (getValue()) * (knobEnd - knobStart);

    softShadow (g, c, R, R * 0.10f, 0.55f);

    // Skirt
    g.setGradientFill (ColourGradient (Colour (40, 40, 43), c.x - R * 0.5f, c.y - R * 0.6f, Colour (6, 6, 7), c.x + R * 0.6f, c.y + R * 0.8f, true));
    g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
    g.setColour (Colours::white.withAlpha (0.10f));
    g.drawEllipse (c.x - R + 1, c.y - R + 1, 2 * R - 2, 2 * R - 2, 1.2f);

    // Cap
    const float r2 = R * 0.80f;
    g.setGradientFill (ColourGradient (Colour (58, 58, 62), c.x - r2 * 0.6f, c.y - r2 * 0.7f, Colour (8, 8, 9), c.x + r2 * 0.5f, c.y + r2 * 0.7f, false));
    g.fillEllipse (c.x - r2, c.y - r2, 2 * r2, 2 * r2);

    // Raised grip bar across the cap, rotating with the knob
    const auto rot = AffineTransform::rotation (angle, c.x, c.y);
    Path bar;
    bar.addRoundedRectangle (c.x - R * 0.26f, c.y - R * 0.98f, R * 0.52f, R * 1.96f, R * 0.20f);
    g.setGradientFill (ColourGradient (Colour (30, 30, 33), c.x - R * 0.3f, c.y, Colour (3, 3, 4), c.x + R * 0.3f, c.y, false));
    g.fillPath (bar, rot);
    Path edge;
    edge.startNewSubPath (c.x - R * 0.24f, c.y - R * 0.80f);
    edge.lineTo (c.x - R * 0.24f, c.y + R * 0.80f);
    g.setColour (Colours::white.withAlpha (0.18f));
    g.strokePath (edge, PathStrokeType (R * 0.025f), rot);

    // White pointer line
    Path ptr;
    ptr.addRoundedRectangle (c.x - R * 0.035f, c.y - R * 0.93f, R * 0.07f, R * 0.50f, R * 0.03f);
    g.setColour (Colour (245, 245, 245));
    g.fillPath (ptr, rot);
}

//==============================================================================
void MiniSwitch::paintButton (Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat();
    const float R = b.getWidth() * 0.5f * 0.82f;
    const auto c = b.getCentre();
    const bool on = getToggleState();
    const float press = (on ? 0.94f : 1.0f) * (down ? 0.97f : 1.0f);

    softShadow (g, c, R, R * (on ? 0.05f : 0.14f), 0.6f);
    g.setColour (Colour (12, 12, 13));
    g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
    const float r = R * press;
    g.setGradientFill (ColourGradient (Colour (on ? 40 : 70, on ? 40 : 70, on ? 44 : 75), c.x - r * 0.5f, c.y - r * 0.6f, Colour (4, 4, 5), c.x + r * 0.5f, c.y + r * 0.7f, true));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    if (on)
    {
        g.setColour (Colour (255, 236, 200).withAlpha (0.55f));
        g.drawEllipse (c.x - R * 1.06f, c.y - R * 1.06f, R * 2.12f, R * 2.12f, R * 0.08f);
    }
    if (highlighted)
    {
        g.setColour (Colours::white.withAlpha (0.08f));
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    }
}

//==============================================================================
void Footswitch::paintButton (Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat();
    const float R = b.getWidth() * 0.5f * 0.80f;
    const auto c = b.getCentre();

    softShadow (g, c, R, R * 0.08f, 0.6f);
    // Outer nut
    g.setGradientFill (ColourGradient (Colour (238, 238, 240), c.x - R, c.y - R, Colour (120, 122, 128), c.x + R, c.y + R, false));
    g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
    g.setColour (Colour (90, 92, 98));
    g.drawEllipse (c.x - R, c.y - R, 2 * R, 2 * R, 1.5f);
    // Inner ring and cap
    const float r1 = R * 0.80f;
    g.setGradientFill (ColourGradient (Colour (140, 142, 148), c.x - r1, c.y - r1, Colour (250, 250, 252), c.x + r1, c.y + r1, false));
    g.fillEllipse (c.x - r1, c.y - r1, 2 * r1, 2 * r1);
    const float r2 = R * (down ? 0.62f : 0.66f);
    g.setGradientFill (ColourGradient (Colour (252, 252, 253), c.x - r2 * 0.4f, c.y - r2 * 0.6f, Colour (165, 167, 172), c.x + r2 * 0.6f, c.y + r2 * 0.8f, true));
    g.fillEllipse (c.x - r2, c.y - r2, 2 * r2, 2 * r2);
    g.setColour (Colours::black.withAlpha (0.25f));
    g.drawEllipse (c.x - r2, c.y - r2, 2 * r2, 2 * r2, 1.0f);
    if (highlighted)
    {
        g.setColour (Colours::white.withAlpha (0.10f));
        g.fillEllipse (c.x - r2, c.y - r2, 2 * r2, 2 * r2);
    }
}

//==============================================================================
SmallKnob::SmallKnob (String labelText, double defaultValue) : label (std::move (labelText))
{
    setSliderStyle (RotaryVerticalDrag);
    setTextBoxStyle (NoTextBox, false, 0, 0);
    setRotaryParameters (knobStart, knobEnd, true);
    setMouseDragSensitivity (240);
    setDoubleClickReturnValue (true, defaultValue);
}

void SmallKnob::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float h = b.getHeight();
    const float labelH = h * 0.20f, valueH = h * 0.20f;
    const auto knobArea = b.withTrimmedTop (labelH).withTrimmedBottom (valueH);
    const float R = std::min (knobArea.getWidth(), knobArea.getHeight()) * 0.42f;
    const auto c = knobArea.getCentre();
    const float angle = knobStart + (float) valueToProportionOfLength (getValue()) * (knobEnd - knobStart);
    const float alpha = isEnabled() ? 1.0f : 0.4f;

    g.setColour (Colour (200, 204, 210).withAlpha (alpha));
    g.setFont (panelFont (labelH * 0.78f));
    g.drawFittedText (label, b.withHeight (labelH).toNearestInt(), Justification::centred, 1, 0.6f);

    // Arc showing the setting
    Path track, value;
    track.addCentredArc (c.x, c.y, R * 1.18f, R * 1.18f, 0, knobStart, knobEnd, true);
    value.addCentredArc (c.x, c.y, R * 1.18f, R * 1.18f, 0, knobStart, angle, true);
    g.setColour (Colours::white.withAlpha (0.12f * alpha));
    g.strokePath (track, PathStrokeType (R * 0.09f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colour (235, 238, 242).withAlpha (0.85f * alpha));
    g.strokePath (value, PathStrokeType (R * 0.09f, PathStrokeType::curved, PathStrokeType::rounded));

    g.setGradientFill (ColourGradient (Colour (64, 64, 68), c.x - R * 0.5f, c.y - R * 0.6f, Colour (8, 8, 9), c.x + R * 0.6f, c.y + R * 0.8f, true));
    g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
    Path ptr;
    ptr.addRoundedRectangle (c.x - R * 0.06f, c.y - R * 0.92f, R * 0.12f, R * 0.5f, R * 0.05f);
    g.setColour (Colours::white.withAlpha (alpha));
    g.fillPath (ptr, AffineTransform::rotation (angle, c.x, c.y));

    g.setColour (Colour (170, 175, 182).withAlpha (alpha));
    g.setFont (panelFont (valueH * 0.72f, false));
    g.drawText (getTextFromValue (getValue()), b.withTop (b.getBottom() - valueH), Justification::centred);
}

//==============================================================================
void PillToggle::paintButton (Graphics& g, bool highlighted, bool)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();
    const float r = b.getHeight() * 0.5f;
    g.setColour (Colour (14, 14, 16));
    g.fillRoundedRectangle (b, r);
    g.setColour (Colours::white.withAlpha (on ? 0.9f : (highlighted ? 0.55f : 0.35f)));
    g.drawRoundedRectangle (b, r, std::max (1.0f, b.getHeight() * 0.05f));
    const float d = b.getHeight() * 0.30f;
    const Rectangle<float> led (b.getX() + r * 0.75f, b.getCentreY() - d / 2, d, d);
    if (on)
    {
        g.setColour (Colour (255, 70, 55).withAlpha (0.35f));
        g.fillEllipse (led.expanded (d * 0.5f));
    }
    g.setColour (on ? Colour (255, 90, 70) : Colour (70, 60, 60));
    g.fillEllipse (led);
    g.setColour (Colours::white.withAlpha (on ? 1.0f : 0.6f));
    g.setFont (panelFont (b.getHeight() * 0.44f));
    g.drawText (getButtonText(), b.withTrimmedLeft (r * 0.75f + d), Justification::centred);
}

void LockToggle::paintButton (Graphics& g, bool highlighted, bool)
{
    const auto b = getLocalBounds().toFloat().reduced (2.0f);
    const bool on = getToggleState();
    const float s = std::min (b.getWidth(), b.getHeight());
    const auto c = b.getCentre();
    const Rectangle<float> body (c.x - s * 0.32f, c.y - s * 0.05f, s * 0.64f, s * 0.45f);
    Path shackle;
    const float sx = s * 0.20f, top = c.y - s * 0.38f;
    shackle.startNewSubPath (c.x - sx, body.getY());
    shackle.lineTo (c.x - sx, top + sx);
    shackle.addCentredArc (c.x, top + sx, sx, sx, 0, -MathConstants<float>::halfPi, MathConstants<float>::halfPi);
    shackle.lineTo (c.x + sx, on ? body.getY() : top + sx * 1.4f);
    const auto col = on ? Colour (255, 236, 200) : Colours::white.withAlpha (highlighted ? 0.7f : 0.45f);
    g.setColour (col);
    g.strokePath (shackle, PathStrokeType (s * 0.08f, PathStrokeType::curved, PathStrokeType::rounded),
                  on ? AffineTransform() : AffineTransform::translation (0, -s * 0.06f));
    if (on) g.fillRoundedRectangle (body, s * 0.06f);
    else g.drawRoundedRectangle (body, s * 0.06f, s * 0.07f);
}

void FlatButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (down ? Colour (40, 40, 44) : Colour (12, 12, 14));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (Colours::white.withAlpha (! isEnabled() ? 0.15f : (highlighted ? 0.8f : 0.45f)));
    g.drawRoundedRectangle (b, 5.0f, 1.2f);
    g.setColour (Colours::white.withAlpha (isEnabled() ? 1.0f : 0.3f));
    g.setFont (panelFont (std::min (b.getHeight() * 0.5f, b.getWidth() * 0.45f)));
    g.drawFittedText (getButtonText(), b.reduced (4.0f, 0.0f).toNearestInt(), Justification::centred, 1, 0.7f);
}

void TabButton::paintButton (Graphics& g, bool highlighted, bool)
{
    const auto b = getLocalBounds().toFloat().reduced (2.0f);
    const bool sel = getToggleState();
    g.setColour (Colours::black);
    g.fillRoundedRectangle (b, b.getHeight() * 0.12f);
    g.setColour (Colours::white.withAlpha (sel ? 0.95f : (highlighted ? 0.45f : 0.18f)));
    g.drawRoundedRectangle (b, b.getHeight() * 0.12f, sel ? 2.0f : 1.0f);

    const auto a = b.reduced (b.getWidth() * 0.2f);
    const float lw = std::max (1.2f, b.getWidth() * 0.025f);
    g.setColour (Colours::white.withAlpha (sel || highlighted ? 1.0f : 0.7f));
    if (icon == Icon::pedal)
    {
        const auto box = a.withSizeKeepingCentre (a.getWidth() * 0.66f, a.getHeight());
        g.drawRoundedRectangle (box, box.getWidth() * 0.12f, lw);
        const float kr = box.getWidth() * 0.13f;
        for (float fx : { 0.3f, 0.7f })
            for (float fy : { 0.18f, 0.38f })
                g.drawEllipse (box.getX() + box.getWidth() * fx - kr, box.getY() + box.getHeight() * fy - kr, kr * 2, kr * 2, lw);
        const float fr = box.getWidth() * 0.15f;
        g.drawEllipse (box.getCentreX() - fr, box.getY() + box.getHeight() * 0.76f - fr, fr * 2, fr * 2, lw);
    }
    else if (icon == Icon::cab)
    {
        const auto box = a.withSizeKeepingCentre (a.getWidth() * 0.92f, a.getHeight() * 0.92f);
        g.drawRoundedRectangle (box, box.getWidth() * 0.06f, lw);
        const float sr = box.getWidth() * 0.19f;
        for (float fx : { 0.29f, 0.71f })
            for (float fy : { 0.29f, 0.71f })
            {
                const float cx = box.getX() + box.getWidth() * fx, cy = box.getY() + box.getHeight() * fy;
                g.drawEllipse (cx - sr, cy - sr, sr * 2, sr * 2, lw);
                g.fillEllipse (cx - sr * 0.25f, cy - sr * 0.25f, sr * 0.5f, sr * 0.5f);
            }
    }
    else
    {
        g.setFont (Font (FontOptions (a.getHeight() * 0.62f, Font::bold)));
        g.drawText ("EQ", a, Justification::centred);
    }
}

//==============================================================================
Rectangle<int> Page::place (float cx, float cy, float w, float h) const
{
    const float k = scale();
    return Rectangle<float> ((cx - w / 2) * k, (cy - h / 2) * k, w * k, h * k).toNearestInt();
}

//==============================================================================
PedalPage::PedalPage (AOBassDriveProcessor& p) : proc (p)
{
    for (Component* c : std::initializer_list<Component*> { &blend, &mod, &level, &drive, &growl, &bite, &footswitch, &gateOn, &xoverOn,
                                                            &gateThresh, &gateRelease, &xoverFreq, &xoverComp, &xoverLevel, &outTrim, &inTrim, &inputLock, &cleanTone })
        addAndMakeVisible (c);

    blend.setTooltip ("Blend: clean (left) to distorted (right)");
    mod.setTooltip ("Mod: Alpha (left) to Omega (right) voicing");
    level.setTooltip ("Level of the distorted signal (before Blend)");
    drive.setTooltip ("Drive: gain into the distortion stage");
    growl.setTooltip ("Growl: lets more low end into the distortion");
    bite.setTooltip ("Bite: 2.8 kHz presence boost before the distortion");
    footswitch.setTooltip ("Footswitch: effect on / bypass");
    gateOn.setTooltip ("Noise gate before the pedal");
    xoverOn.setTooltip ("X-Over: lows below FREQ skip the distortion and get a light compressor (COMP)");
    cleanTone.setTooltip ("Clean Tone: turn down to roll the treble off the clean (Blend) signal only");
    inputLock.setTooltip ("Lock input: keep this Input level when you change presets");

    auto& s = proc.apvts;
    auto sl = [&] (const char* id, Slider& k) { sliders.push_back (std::make_unique<APVTS::SliderAttachment> (s, id, k)); };
    auto bt = [&] (const char* id, Button& b) { buttons.push_back (std::make_unique<APVTS::ButtonAttachment> (s, id, b)); };
    sl (ParamID::blend, blend); sl (ParamID::mod, mod); sl (ParamID::level, level); sl (ParamID::drive, drive);
    sl (ParamID::gateThresh, gateThresh); sl (ParamID::gateRelease, gateRelease);
    sl (ParamID::xoverFreq, xoverFreq); sl (ParamID::xoverComp, xoverComp); sl (ParamID::xoverLevel, xoverLevel);
    sl (ParamID::outTrim, outTrim); sl (ParamID::inTrim, inTrim); sl (ParamID::cleanTone, cleanTone);
    bt (ParamID::growl, growl); bt (ParamID::bite, bite); bt (ParamID::active, footswitch);
    bt (ParamID::gateOn, gateOn); bt (ParamID::xoverOn, xoverOn);

    inputLock.setClickingTogglesState (true);
    inputLock.setToggleState (proc.isInputLocked(), dontSendNotification);
    inputLock.onClick = [this] { proc.setInputLocked (inputLock.getToggleState()); };

    for (auto* id : { ParamID::growl, ParamID::bite, ParamID::active, ParamID::gateOn, ParamID::xoverOn })
        s.addParameterListener (id, this);
    parameterChanged ({}, 0);
}

PedalPage::~PedalPage()
{
    for (auto* id : { ParamID::growl, ParamID::bite, ParamID::active, ParamID::gateOn, ParamID::xoverOn })
        proc.apvts.removeParameterListener (id, this);
}

void PedalPage::parameterChanged (const String&, float)
{
    MessageManager::callAsync ([safe = Component::SafePointer<PedalPage> (this)]
    {
        if (safe == nullptr) return;
        safe->gateThresh.setEnabled (safe->gateOn.getToggleState());
        safe->gateRelease.setEnabled (safe->gateOn.getToggleState());
        safe->xoverFreq.setEnabled (safe->xoverOn.getToggleState());
        safe->xoverComp.setEnabled (safe->xoverOn.getToggleState());
        safe->xoverLevel.setEnabled (safe->xoverOn.getToggleState());
        safe->inputLock.setToggleState (safe->proc.isInputLocked(), dontSendNotification);
        safe->repaint();
    });
}

void PedalPage::resized()
{
    constexpr float knobSize = 236.0f;
    blend.setBounds (place (205, 182, knobSize, knobSize));
    mod.setBounds (place (556, 182, knobSize, knobSize));
    level.setBounds (place (209, 377, knobSize, knobSize));
    drive.setBounds (place (556, 377, knobSize, knobSize));
    growl.setBounds (place (205, 549, 76, 76));
    bite.setBounds (place (553, 549, 76, 76));
    footswitch.setBounds (place (380, 936, 180, 180));

    // Panel below the pedal: gate and x-over on the first row, output/input trims on the second.
    gateOn.setBounds (place (76, 1140, 104, 40));
    gateThresh.setBounds (place (178, 1140, 90, 96));
    gateRelease.setBounds (place (266, 1140, 90, 96));
    xoverOn.setBounds (place (386, 1140, 116, 40));
    xoverFreq.setBounds (place (498, 1140, 90, 96));
    xoverComp.setBounds (place (590, 1140, 90, 96));
    xoverLevel.setBounds (place (682, 1140, 90, 96));
    inTrim.setBounds (place (120, 1234, 100, 90));
    inputLock.setBounds (place (196, 1240, 40, 40));
    cleanTone.setBounds (place (380, 1234, 110, 90));
    outTrim.setBounds (place (640, 1234, 100, 90));
}

void PedalPage::paint (Graphics& g)
{
    const float k = scale();
    g.fillAll (Colour (22, 23, 26));
    Graphics::ScopedSaveState save (g);
    g.addTransform (AffineTransform::scale (k));

    // Lower control panel
    g.setColour (Colour (30, 32, 36));
    g.fillRoundedRectangle (16, 1092, 728, 180, 14.0f);
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawLine (320, 1104, 320, 1180, 1.0f);
    g.drawLine (32, 1188, 728, 1188, 1.0f);
    g.setColour (Colour (120, 125, 132));
    g.setFont (panelFont (14, false));
    g.setFont (panelFont (12, false));
    g.drawText ("LOW END BYPASS", Rectangle<float> (322, 1170, 128, 18), Justification::centred);
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawLine (260, 1200, 260, 1264, 1.0f);
    g.drawLine (500, 1200, 500, 1264, 1.0f);

// Jacks on the sides (behind the enclosure)
    auto jack = [&g] (Rectangle<float> r)
    {
        g.setGradientFill (ColourGradient (Colour (45, 45, 48), r.getX(), r.getY(), Colour (5, 5, 6), r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (r.reduced (2), 9.0f, 1.5f);
    };
    jack ({ 14, 668, 70, 162 });
    jack ({ 676, 672, 66, 156 });

    // Enclosure
    const Rectangle<float> box { 72, 6, 616, 1068 };
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (box.translated (0, 4), 34.0f);
    g.setGradientFill (ColourGradient (panelTop, 0, box.getY(), panelBottom, 0, box.getBottom(), false));
    g.fillRoundedRectangle (box, 34.0f);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.07f), 0, box.getY(), Colours::transparentWhite, 0, box.getY() + 140, false));
    g.fillRoundedRectangle (box, 34.0f);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawRoundedRectangle (box, 34.0f, 2.0f);

    // Line art: circle (open at the bottom where the arch sits) and a double-lined triangle with an arch in its base
    g.setColour (lineArt.withAlpha (0.85f));
    const Point<float> cc { 380, 468 };
    for (float r : { 262.0f, 254.0f })
    {
        Path arc;
        arc.addCentredArc (cc.x, cc.y, r, r, 0.0f, MathConstants<float>::pi + 0.42f, MathConstants<float>::twoPi + MathConstants<float>::pi - 0.42f, true);
        g.strokePath (arc, PathStrokeType (2.0f));
    }
    auto triangle = [] (float inset)
    {
        const float apexY = 168 + inset * 2.0f, baseY = 720 - inset;
        const float halfBase = 286 - inset * 1.75f;
        const float archR = 90 - inset;
        Path t;
        t.startNewSubPath (377, apexY);
        t.lineTo (377 + halfBase, baseY);
        t.lineTo (380 + archR, baseY);
        t.addCentredArc (380, baseY, archR, archR, 0.0f, MathConstants<float>::halfPi, -MathConstants<float>::halfPi, false);
        t.lineTo (377 - halfBase, baseY);
        t.closeSubPath();
        return t;
    };
    g.strokePath (triangle (0.0f), PathStrokeType (2.0f, PathStrokeType::mitered));
    g.strokePath (triangle (9.0f), PathStrokeType (2.0f, PathStrokeType::mitered));

    // Printed labels
    g.setColour (printWhite);
    g.setFont (panelFont (30));
    g.drawText ("BLEND", Rectangle<float> (105, 50, 200, 36), Justification::centred);
    g.drawText ("MOD", Rectangle<float> (455, 50, 200, 36), Justification::centred);
    g.drawText ("LEVEL", Rectangle<float> (105, 474, 200, 36), Justification::centred);
    g.drawText ("DRIVE", Rectangle<float> (453, 474, 200, 36), Justification::centred);
    g.setFont (Font (FontOptions ("Times New Roman", 38.0f, Font::bold | Font::italic)));
    g.drawText (String::charToString ((juce_wchar) 0x03B1), Rectangle<float> (452, 254, 40, 44), Justification::centred);
    g.setFont (Font (FontOptions ("Times New Roman", 34.0f, Font::bold)));
    g.drawText (String::charToString ((juce_wchar) 0x03A9), Rectangle<float> (612, 258, 40, 44), Justification::centred);
    g.fillEllipse (476, 250, 6, 6);
    g.fillEllipse (618, 252, 6, 6);

    g.setFont (panelFont (19));
    g.drawText ("GROWL", Rectangle<float> (150, 602, 110, 26), Justification::centred);
    g.drawText ("BITE", Rectangle<float> (500, 602, 110, 26), Justification::centred);
    auto statusDot = [&g] (float x, float y, bool on)
    {
        if (on)
        {
            g.setColour (Colour (255, 210, 140).withAlpha (0.35f));
            g.fillEllipse (x - 7, y - 7, 14, 14);
            g.setColour (Colour (255, 236, 200));
        }
        else
            g.setColour (printWhite);
        g.fillEllipse (x - 3, y - 3, 6, 6);
    };
    statusDot (201, 598, proc.apvts.getRawParameterValue (ParamID::growl)->load() > 0.5f);
    statusDot (549, 598, proc.apvts.getRawParameterValue (ParamID::bite)->load() > 0.5f);

    g.setColour (printWhite);
    g.setFont (panelFont (22, false));
    g.drawText ("OUTPUT", Rectangle<float> (90, 768, 120, 30), Justification::centred);
    g.drawText ("INPUT", Rectangle<float> (552, 768, 120, 30), Justification::centred);
    g.setFont (panelFont (18, false));
    g.drawText ("9VDC", Rectangle<float> (565, 896, 80, 24), Justification::centred);
    g.drawEllipse (571, 932, 14, 14, 1.6f);
    g.drawEllipse (598, 932, 14, 14, 1.6f);
    g.fillEllipse (602, 936, 6, 6);
    g.drawEllipse (625, 932, 14, 14, 1.6f);
    g.drawLine (585, 939, 598, 939, 1.6f);
    g.drawLine (612, 939, 625, 939, 1.6f);
    g.drawLine (574, 939, 582, 939, 1.6f);
    g.drawLine (628, 939, 636, 939, 1.6f);
    g.drawLine (632, 935, 632, 943, 1.6f);

    drawCentredSpaced (g, String (CharPointer_UTF8 ("ALPHA\xc2\xb7OMICRON")), panelFont (42, false).withExtraKerningFactor (0.42f), 380.0f, 1028.0f);
    drawCentredSpaced (g, "BASS DRIVE  -  CIRCUIT MODEL PLUG-IN", panelFont (14, true).withExtraKerningFactor (0.18f), 380.0f, 1057.0f);

    // Status LED
    const bool active = proc.apvts.getRawParameterValue (ParamID::active)->load() > 0.5f;
    const Point<float> led { 378, 493 };
    g.setGradientFill (ColourGradient (Colour (230, 230, 232), led.x - 10, led.y - 10, Colour (90, 92, 96), led.x + 10, led.y + 10, false));
    g.fillEllipse (led.x - 11, led.y - 11, 22, 22);
    if (active)
    {
        g.setGradientFill (ColourGradient (Colour (255, 60, 50).withAlpha (0.55f), led.x, led.y, Colours::transparentBlack, led.x, led.y + 40, true));
        g.fillEllipse (led.x - 40, led.y - 40, 80, 80);
        g.setGradientFill (ColourGradient (Colour (255, 200, 190), led.x - 2, led.y - 2, Colour (220, 20, 20), led.x + 7, led.y + 7, true));
    }
    else
        g.setGradientFill (ColourGradient (Colour (120, 110, 110), led.x - 2, led.y - 2, Colour (50, 40, 40), led.x + 7, led.y + 7, true));
    g.fillEllipse (led.x - 7, led.y - 7, 14, 14);

}

//==============================================================================
CabPage::CabPage (AOBassDriveProcessor& p) : proc (p)
{
    for (Component* c : std::initializer_list<Component*> { &power, &irBox, &loadButton, &levelKnob, &brightKnob, &prevIR, &nextIR })
        addAndMakeVisible (c);
    aPower = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, ParamID::cabOn, power);
    aLevel = std::make_unique<APVTS::SliderAttachment> (proc.apvts, ParamID::cabLevel, levelKnob);
    aBright = std::make_unique<APVTS::SliderAttachment> (proc.apvts, ParamID::cabBright, brightKnob);
    brightKnob.setTooltip ("Brighten: dynamic presence and air lift for darker cabs. Lifts quiet top end most, so it stays smooth.");
    power.onStateChange = [this] { repaint(); };

    irBox.setColour (ComboBox::backgroundColourId, Colour (12, 12, 14));
    irBox.setColour (ComboBox::outlineColourId, Colours::white.withAlpha (0.4f));
    irBox.setColour (ComboBox::textColourId, Colours::white);
    irBox.setColour (ComboBox::arrowColourId, Colours::white);
    irBox.setJustificationType (Justification::centred);
    irBox.onChange = [this]
    {
        const int id = irBox.getSelectedId();
        if (id > 0 && id <= proc.stockIRs().size())
            proc.selectIR ("stock:" + proc.stockIRs()[id - 1].name);
    };
    loadButton.onClick = [this] { chooseFile(); };
    loadButton.setTooltip ("Load your own impulse response (.wav or .aiff)");
    prevIR.onClick = [this] { stepIR (-1); };
    nextIR.onClick = [this] { stepIR (1); };
    prevIR.setTooltip ("Previous cab");
    nextIR.setTooltip ("Next cab");
    refresh();
}

void CabPage::stepIR (int delta)
{
    const auto& stock = proc.stockIRs();
    if (stock.isEmpty()) return;
    int cur = irBox.getSelectedId() - 1;
    if (cur < 0 || cur >= stock.size()) cur = delta > 0 ? -1 : 0;
    const int next = (cur + delta + stock.size()) % stock.size();
    proc.selectIR ("stock:" + stock[next].name);
    refresh();
}

void CabPage::refresh()
{
    irBox.clear (dontSendNotification);
    const auto& stock = proc.stockIRs();
    for (int i = 0; i < stock.size(); ++i)
        irBox.addItem (stock[i].name, i + 1);
    const auto id = proc.currentIRId();
    if (id.startsWith ("stock:"))
    {
        for (int i = 0; i < stock.size(); ++i)
            if ("stock:" + stock[i].name == id) irBox.setSelectedId (i + 1, dontSendNotification);
    }
    else
    {
        irBox.addSeparator();
        irBox.addItem ("User: " + proc.currentIRName(), 1000);
        irBox.setSelectedId (1000, dontSendNotification);
    }
    repaint();
}

void CabPage::chooseFile()
{
    chooser = std::make_unique<FileChooser> ("Load impulse response", File::getSpecialLocation (File::userMusicDirectory), "*.wav;*.aif;*.aiff");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f.existsAsFile())
        {
            proc.selectIR ("file:" + f.getFullPathName());
            refresh();
        }
    });
}

void CabPage::resized()
{
    power.setBounds (place (100, 62, 132, 46));
    prevIR.setBounds (place (148, 868, 52, 56));
    irBox.setBounds (place (380, 868, 380, 56));
    nextIR.setBounds (place (612, 868, 52, 56));
    loadButton.setBounds (place (380, 950, 300, 50));
    levelKnob.setBounds (place (290, 1100, 130, 130));
    brightKnob.setBounds (place (470, 1100, 130, 130));
}

namespace
{
    void drawSpeaker (Graphics& g, Point<float> c, float r)
    {
        // Basket rim
        g.setGradientFill (ColourGradient (Colour (70, 70, 74), c.x - r, c.y - r, Colour (16, 16, 18), c.x + r, c.y + r, false));
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        // Surround
        const float rs = r * 0.90f;
        g.setGradientFill (ColourGradient (Colour (36, 36, 38), c.x, c.y - rs, Colour (8, 8, 9), c.x, c.y + rs, false));
        g.fillEllipse (c.x - rs, c.y - rs, 2 * rs, 2 * rs);
        // Cone
        const float rc = r * 0.80f;
        g.setGradientFill (ColourGradient (Colour (12, 12, 13), c.x, c.y, Colour (44, 44, 47), c.x, c.y - rc, true));
        g.fillEllipse (c.x - rc, c.y - rc, 2 * rc, 2 * rc);
        // Dust cap
        const float rd = r * 0.26f;
        g.setGradientFill (ColourGradient (Colour (95, 96, 100), c.x - rd * 0.4f, c.y - rd * 0.5f, Colour (14, 14, 15), c.x + rd * 0.6f, c.y + rd * 0.8f, true));
        g.fillEllipse (c.x - rd, c.y - rd, 2 * rd, 2 * rd);
    }
}

void CabPage::paint (Graphics& g)
{
    const float k = scale();
    g.fillAll (Colour (22, 23, 26));
    Graphics::ScopedSaveState save (g);
    g.addTransform (AffineTransform::scale (k));
    const bool on = power.getToggleState();

    g.setColour (Colours::white.withAlpha (0.9f));
    g.setFont (panelFont (30));
    g.drawText ("CABINET", Rectangle<float> (0, 44, 760, 40), Justification::centred);

    // ---- Cabinet ----
    const Rectangle<float> cab (190, 120, 380, 640);
    for (int i = 6; i >= 1; --i)
    {
        g.setColour (Colours::black.withAlpha (0.10f));
        g.fillRoundedRectangle (cab.expanded ((float) i * 3).translated (0, 10), 16.0f + i);
    }
    // Tolex
    g.setGradientFill (ColourGradient (Colour (40, 40, 43), cab.getX(), cab.getY(), Colour (16, 16, 18), cab.getRight(), cab.getBottom(), false));
    g.fillRoundedRectangle (cab, 16.0f);
    Random rng (1234);
    for (int i = 0; i < 2600; ++i)
    {
        const float x = cab.getX() + rng.nextFloat() * cab.getWidth(), y = cab.getY() + rng.nextFloat() * cab.getHeight();
        g.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (0.05f));
        g.fillRect (x, y, 1.6f, 1.6f);
    }
    g.setColour (Colours::white.withAlpha (0.18f));
    g.drawRoundedRectangle (cab.reduced (12), 10.0f, 1.4f);   // piping

    // Speakers behind a perforated metal grille
    const auto grille = cab.reduced (34).withTrimmedBottom (50);
    g.setColour (Colour (10, 10, 11));
    g.fillRoundedRectangle (grille, 6.0f);
    const float sr = grille.getWidth() * 0.215f;
    for (float fx : { 0.27f, 0.73f })
        for (float fy : { 0.26f, 0.74f })
            drawSpeaker (g, { grille.getX() + grille.getWidth() * fx, grille.getY() + grille.getHeight() * fy }, sr);
    {
        Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (grille.toNearestInt());
        g.setGradientFill (ColourGradient (Colour (150, 152, 158).withAlpha (0.22f), grille.getX(), grille.getY(),
                                           Colour (60, 62, 66).withAlpha (0.30f), grille.getRight(), grille.getBottom(), false));
        g.fillRect (grille);
        g.setColour (Colours::black.withAlpha (0.55f));
        const float step = 8.0f;
        int row = 0;
        for (float y = grille.getY() + 3; y < grille.getBottom(); y += step * 0.866f, ++row)
            for (float x = grille.getX() + 3 + (row % 2) * step * 0.5f; x < grille.getRight(); x += step)
                g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
    }
    g.setColour (Colour (120, 122, 128));
    g.drawRoundedRectangle (grille, 6.0f, 2.0f);

    // Metal corners
    auto corner = [&g] (float x, float y, float sx, float sy)
    {
        Path p;
        p.startNewSubPath (x, y);
        p.lineTo (x + sx * 54, y);
        p.lineTo (x + sx * 54, y + sy * 16);
        p.lineTo (x + sx * 16, y + sy * 16);
        p.lineTo (x + sx * 16, y + sy * 54);
        p.lineTo (x, y + sy * 54);
        p.closeSubPath();
        g.setGradientFill (ColourGradient (Colour (225, 226, 230), x, y, Colour (110, 112, 118), x + sx * 54, y + sy * 54, false));
        g.fillPath (p);
        g.setColour (Colours::black.withAlpha (0.4f));
        g.strokePath (p, PathStrokeType (1.0f));
        g.setColour (Colour (60, 60, 64));
        g.fillEllipse (x + sx * 8 - 3, y + sy * 8 - 3, 6, 6);
    };
    corner (cab.getX() - 2, cab.getY() - 2, 1, 1);
    corner (cab.getRight() + 2, cab.getY() - 2, -1, 1);
    corner (cab.getX() - 2, cab.getBottom() + 2, 1, -1);
    corner (cab.getRight() + 2, cab.getBottom() + 2, -1, -1);

    // Badge
    const Rectangle<float> badge (cab.getCentreX() - 46, cab.getBottom() - 58, 92, 26);
    g.setGradientFill (ColourGradient (Colour (230, 231, 234), badge.getX(), badge.getY(), Colour (130, 132, 138), badge.getRight(), badge.getBottom(), false));
    g.fillRoundedRectangle (badge, 4.0f);
    g.setColour (Colour (30, 32, 36));
    g.setFont (panelFont (15).withExtraKerningFactor (0.3f));
    g.drawText (String (CharPointer_UTF8 ("A\xc2\xb7O")), badge, Justification::centred);

    if (! on)
    {
        g.setColour (Colour (22, 23, 26).withAlpha (0.65f));
        g.fillRoundedRectangle (cab.expanded (4), 18.0f);
        g.setColour (Colours::white.withAlpha (0.8f));
        g.setFont (panelFont (20, false));
        g.drawText ("Cab off (no CPU used)", cab, Justification::centred);
    }

    // ---- Controls panel ----
    g.setColour (Colour (30, 32, 36));
    g.fillRoundedRectangle (60, 800, 640, 450, 16.0f);
    g.setColour (Colour (150, 155, 162));
    g.setFont (panelFont (15));
    g.drawText ("IMPULSE RESPONSE", Rectangle<float> (60, 812, 640, 22), Justification::centred);
}

//==============================================================================
const EqGraph::Node EqGraph::nodes[6] = {
    { ParamID::hpFreq, nullptr, nullptr, Colour (120, 200, 255) },
    { ParamID::lsFreq, ParamID::lsGain, nullptr, Colour (255, 200, 90) },
    { ParamID::p1Freq, ParamID::p1Gain, ParamID::p1Q, Colour (255, 120, 110) },
    { ParamID::p2Freq, ParamID::p2Gain, ParamID::p2Q, Colour (180, 140, 255) },
    { ParamID::hsFreq, ParamID::hsGain, nullptr, Colour (110, 230, 160) },
    { ParamID::lpFreq, nullptr, nullptr, Colour (120, 200, 255) },
};

float EqGraph::xForFreq (double f) const { return (float) (std::log (f / 20.0) / std::log (1000.0)) * (float) getWidth(); }
double EqGraph::freqForX (float x) const { return 20.0 * std::pow (1000.0, jlimit (0.0, 1.0, (double) x / getWidth())); }
float EqGraph::yForDb (double db) const { return (float) (0.5 - db / 48.0) * (float) getHeight(); }
double EqGraph::dbForY (float y) const { return jlimit (-18.0, 18.0, (0.5 - (double) y / getHeight()) * 48.0); }

Point<float> EqGraph::nodePos (int i) const
{
    const auto& n = nodes[i];
    const double f = proc.apvts.getRawParameterValue (n.freq)->load();
    const double db = n.gain != nullptr ? proc.apvts.getRawParameterValue (n.gain)->load() : 0.0;
    return { xForFreq (f), yForDb (db) };
}

int EqGraph::hitNode (Point<float> p) const
{
    const float radius = (float) getHeight() * 0.06f;
    int best = -1;
    float bestD = radius;
    for (int i = 0; i < 6; ++i)
    {
        const float d = nodePos (i).getDistanceFrom (p);
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

void EqGraph::setParam (const char* id, float value)
{
    if (auto* p = proc.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void EqGraph::mouseDown (const MouseEvent& e)
{
    dragging = hitNode (e.position);
    if (dragging >= 0)
    {
        const auto& n = nodes[dragging];
        proc.apvts.getParameter (n.freq)->beginChangeGesture();
        if (n.gain) proc.apvts.getParameter (n.gain)->beginChangeGesture();
        // Dragging a filter node switches that filter on.
        if (dragging == 0) setParam (ParamID::hpOn, 1.0f);
        if (dragging == 5) setParam (ParamID::lpOn, 1.0f);
    }
}

void EqGraph::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    const auto& n = nodes[dragging];
    setParam (n.freq, (float) freqForX (e.position.x));
    if (n.gain) setParam (n.gain, (float) dbForY (e.position.y));
    repaint();
}

void EqGraph::mouseUp (const MouseEvent&)
{
    if (dragging < 0) return;
    const auto& n = nodes[dragging];
    proc.apvts.getParameter (n.freq)->endChangeGesture();
    if (n.gain) proc.apvts.getParameter (n.gain)->endChangeGesture();
    dragging = -1;
}

void EqGraph::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const int i = hitNode (e.position);
    if (i < 0 || nodes[i].q == nullptr) return;
    const float q = proc.apvts.getRawParameterValue (nodes[i].q)->load();
    setParam (nodes[i].q, jlimit (0.3f, 8.0f, q * std::pow (1.25f, w.deltaY * 4.0f)));
    repaint();
}

void EqGraph::mouseDoubleClick (const MouseEvent& e)
{
    const int i = hitNode (e.position);
    if (i >= 0 && nodes[i].gain) setParam (nodes[i].gain, 0.0f);
    repaint();
}

void EqGraph::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const bool on = proc.apvts.getRawParameterValue (ParamID::eqOn)->load() > 0.5f;
    g.setColour (Colour (10, 10, 12));
    g.fillRoundedRectangle (b, 8.0f);

    g.setFont (panelFont (b.getHeight() * 0.035f, false));
    for (double f : { 30.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = xForFreq (f);
        g.setColour (Colours::white.withAlpha (0.07f));
        g.drawVerticalLine ((int) x, 0, b.getHeight());
        g.setColour (Colours::white.withAlpha (0.35f));
        g.drawText (f >= 1000 ? String (f / 1000.0, 0) + "k" : String ((int) f), Rectangle<float> (x + 3, b.getHeight() - 20, 40, 18), Justification::centredLeft);
    }
    for (double db : { -12.0, -6.0, 0.0, 6.0, 12.0 })
    {
        const float y = yForDb (db);
        g.setColour (Colours::white.withAlpha (db == 0 ? 0.2f : 0.07f));
        g.drawHorizontalLine ((int) y, 0, b.getWidth());
        g.setColour (Colours::white.withAlpha (0.35f));
        g.drawText ((db > 0 ? "+" : "") + String ((int) db), Rectangle<float> (4, y - 16, 40, 16), Justification::centredLeft);
    }

    // Response curve
    std::array<bool, 6> active {};
    const double fs = 48000.0;
    const auto coeffs = ao::designEq (proc.eqSettings(), fs, active);
    Path curve;
    for (int x = 0; x <= getWidth(); x += 2)
    {
        const double f = freqForX ((float) x);
        double mag = 1.0;
        for (size_t k = 0; k < 6; ++k)
            if (active[k]) mag *= coeffs[k].magnitude (std::min (f, fs * 0.45), fs);
        const float y = jlimit (0.0f, b.getHeight(), yForDb (20.0 * std::log10 (mag)));
        if (x == 0) curve.startNewSubPath ((float) x, y); else curve.lineTo ((float) x, y);
    }
    Path fill (curve);
    fill.lineTo (b.getWidth(), yForDb (0)); fill.lineTo (0, yForDb (0)); fill.closeSubPath();
    g.setColour (Colours::white.withAlpha (on ? 0.08f : 0.03f));
    g.fillPath (fill);
    g.setColour (Colours::white.withAlpha (on ? 0.95f : 0.3f));
    g.strokePath (curve, PathStrokeType (2.5f));

    const float nr = b.getHeight() * 0.034f;
    const char* tags[6] = { "HP", "LS", "M1", "M2", "HS", "LP" };
    for (int i = 0; i < 6; ++i)
    {
        const bool enabled = (i == 0) ? proc.apvts.getRawParameterValue (ParamID::hpOn)->load() > 0.5f
                           : (i == 5) ? proc.apvts.getRawParameterValue (ParamID::lpOn)->load() > 0.5f : true;
        const auto p = nodePos (i);
        g.setColour (nodes[i].colour.withAlpha (on && enabled ? 1.0f : 0.35f));
        g.fillEllipse (p.x - nr, p.y - nr, nr * 2, nr * 2);
        g.setColour (Colours::black);
        g.setFont (panelFont (nr * 0.85f));
        g.drawText (tags[i], Rectangle<float> (p.x - nr, p.y - nr, nr * 2, nr * 2), Justification::centred);
    }
    if (! on)
    {
        g.setColour (Colours::white.withAlpha (0.6f));
        g.setFont (panelFont (b.getHeight() * 0.05f, false));
        g.drawText ("EQ is off (no CPU used)", b, Justification::centred);
    }
}

//==============================================================================
EqPage::EqPage (AOBassDriveProcessor& p) : proc (p), graph (p)
{
    for (Component* c : std::initializer_list<Component*> { &power, &hpOn, &lpOn, &graph, &hpFreq, &lsFreq, &lsGain, &p1Freq, &p1Gain, &p1Q,
                                                            &p2Freq, &p2Gain, &p2Q, &hsFreq, &hsGain, &lpFreq })
        addAndMakeVisible (c);
    auto& s = proc.apvts;
    auto sl = [&] (const char* id, Slider& k) { sliders.push_back (std::make_unique<APVTS::SliderAttachment> (s, id, k)); };
    auto bt = [&] (const char* id, Button& b) { buttons.push_back (std::make_unique<APVTS::ButtonAttachment> (s, id, b)); };
    sl (ParamID::hpFreq, hpFreq); sl (ParamID::lpFreq, lpFreq);
    sl (ParamID::lsFreq, lsFreq); sl (ParamID::lsGain, lsGain);
    sl (ParamID::p1Freq, p1Freq); sl (ParamID::p1Gain, p1Gain); sl (ParamID::p1Q, p1Q);
    sl (ParamID::p2Freq, p2Freq); sl (ParamID::p2Gain, p2Gain); sl (ParamID::p2Q, p2Q);
    sl (ParamID::hsFreq, hsFreq); sl (ParamID::hsGain, hsGain);
    bt (ParamID::eqOn, power); bt (ParamID::hpOn, hpOn); bt (ParamID::lpOn, lpOn);
    graph.setTooltip ("Drag the dots to set frequency and gain. Scroll on a mid dot to change its width (Q). Double-click to reset gain.");
    startTimerHz (20);
}

void EqPage::resized()
{
    power.setBounds (place (100, 70, 120, 48));
    graph.setBounds (place (380, 380, 712, 500));
    // Six columns: HP, low shelf, mid 1, mid 2, high shelf, LP
    const float colX[6] = { 75, 197, 319, 441, 563, 685 };
    hpOn.setBounds (place (colX[0], 700, 92, 36));
    hpFreq.setBounds (place (colX[0], 800, 112, 104));
    lsFreq.setBounds (place (colX[1], 800, 112, 104));
    lsGain.setBounds (place (colX[1], 920, 112, 104));
    p1Freq.setBounds (place (colX[2], 800, 112, 104));
    p1Gain.setBounds (place (colX[2], 920, 112, 104));
    p1Q.setBounds (place (colX[2], 1040, 112, 104));
    p2Freq.setBounds (place (colX[3], 800, 112, 104));
    p2Gain.setBounds (place (colX[3], 920, 112, 104));
    p2Q.setBounds (place (colX[3], 1040, 112, 104));
    hsFreq.setBounds (place (colX[4], 800, 112, 104));
    hsGain.setBounds (place (colX[4], 920, 112, 104));
    lpOn.setBounds (place (colX[5], 700, 92, 36));
    lpFreq.setBounds (place (colX[5], 800, 112, 104));
}

void EqPage::paint (Graphics& g)
{
    const float k = scale();
    g.fillAll (Colour (22, 23, 26));
    Graphics::ScopedSaveState save (g);
    g.addTransform (AffineTransform::scale (k));
    g.setColour (Colours::white.withAlpha (0.9f));
    g.setFont (panelFont (30));
    g.drawText ("POST-CAB EQ", Rectangle<float> (0, 50, 760, 40), Justification::centred);
    g.setColour (Colour (150, 155, 162));
    g.setFont (panelFont (17));
    const float colX[6] = { 75, 197, 319, 441, 563, 685 };
    const char* names[6] = { "HIGH-PASS", "LOW SHELF", "MID 1", "MID 2", "HIGH SHELF", "LOW-PASS" };
    for (int i = 0; i < 6; ++i)
        if (i != 0 && i != 5)
            g.drawText (names[i], Rectangle<float> (colX[i] - 60, 686, 120, 28), Justification::centred);
}

//==============================================================================
TopBar::TopBar (AOBassDriveProcessor& p, std::function<void (int)> tabCallback) : proc (p), onTab (std::move (tabCallback))
{
    for (Component* c : std::initializer_list<Component*> { &tabPedal, &tabCab, &tabEq, &transpose, &transposeLock, &prev, &next, &save, &del, &presetBox })
        addAndMakeVisible (c);
    tabPedal.setTooltip ("Pedal");
    tabCab.setTooltip ("Cabinet (IR loader)");
    tabEq.setTooltip ("Post-cab EQ");
    tabPedal.onClick = [this] { onTab (0); };
    tabCab.onClick = [this] { onTab (1); };
    tabEq.onClick = [this] { onTab (2); };

    transpose.setTooltip ("Transpose: -12 to +12 semitones. Double-click to reset.");
    aTranspose = std::make_unique<APVTS::SliderAttachment> (proc.apvts, ParamID::transpose, transpose);
    transposeLock.setTooltip ("Lock transpose: keep this Transpose setting when you change presets");
    transposeLock.setClickingTogglesState (true);
    transposeLock.setToggleState (proc.isTransposeLocked(), dontSendNotification);
    transposeLock.onClick = [this] { proc.setTransposeLocked (transposeLock.getToggleState()); };

    presetBox.setColour (ComboBox::backgroundColourId, Colour (12, 12, 14));
    presetBox.setColour (ComboBox::outlineColourId, Colours::white.withAlpha (0.4f));
    presetBox.setColour (ComboBox::textColourId, Colours::white);
    presetBox.setColour (ComboBox::arrowColourId, Colours::white);
    presetBox.setTextWhenNothingSelected ("Preset");
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) { proc.presets.load (id - 1); shownPreset = proc.presets.currentName(); del.setEnabled (! proc.presets.entries()[id - 1].factory); }
    };
    prev.onClick = [this] { proc.presets.step (-1); refreshPresets(); };
    next.onClick = [this] { proc.presets.step (1); refreshPresets(); };
    save.onClick = [this] { savePreset(); };
    save.setTooltip ("Save the current settings as a preset");
    del.onClick = [this] { deletePreset(); };
    del.setTooltip ("Delete the selected user preset (moves it to the Trash). Factory presets can't be deleted.");
    refreshPresets();
    setTab (0);
}

Rectangle<int> TopBar::place (float x, float y, float w, float h) const
{
    const float k = scale();
    return Rectangle<float> (x * k, y * k, w * k, h * k).toNearestInt();
}

void TopBar::setTab (int t)
{
    currentTab = t;
    tabPedal.setToggleState (t == 0, dontSendNotification);
    tabCab.setToggleState (t == 1, dontSendNotification);
    tabEq.setToggleState (t == 2, dontSendNotification);
}

void TopBar::refreshPresets()
{
    proc.presets.refresh();
    presetBox.clear (dontSendNotification);
    const auto& list = proc.presets.entries();
    bool userHeader = false;
    presetBox.addSectionHeading ("Factory");
    for (int i = 0; i < list.size(); ++i)
    {
        if (! list[i].factory && ! userHeader) { presetBox.addSeparator(); presetBox.addSectionHeading ("User"); userHeader = true; }
        presetBox.addItem (list[i].name, i + 1);
    }
    const int cur = proc.presets.currentIndex();
    if (cur >= 0) presetBox.setSelectedId (cur + 1, dontSendNotification);
    else presetBox.setText (proc.presets.currentName(), dontSendNotification);
    shownPreset = proc.presets.currentName();
    transposeLock.setToggleState (proc.isTransposeLocked(), dontSendNotification);
    const int sel = proc.presets.currentIndex();
    del.setEnabled (sel >= 0 && ! list[sel].factory);
}

void TopBar::deletePreset()
{
    const int index = proc.presets.currentIndex();
    const auto& list = proc.presets.entries();
    if (index < 0 || list[index].factory) return;
    const auto name = list[index].name;
    auto* w = new AlertWindow ("Delete preset", "Delete \"" + name + "\"? It will be moved to the Trash.", MessageBoxIconType::QuestionIcon);
    w->addButton ("Delete", 1);
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([this, index, name] (int result)
    {
        if (result != 1) return;
        if (! proc.presets.remove (index))
            AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Preset not deleted", "Couldn't move \"" + name + "\" to the Trash.");
        proc.apvts.state.setProperty ("presetName", "Default", nullptr);
        if (proc.presets.numFactory() > 0) proc.presets.load (0);
        refreshPresets();
    }), true);
}

void TopBar::savePreset()
{
    auto* w = new AlertWindow ("Save preset", "Name this preset:", MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", proc.presets.currentName());
    w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int result)
    {
        if (result == 1)
        {
            const auto name = w->getTextEditorContents ("name");
            if (! proc.presets.save (name))
                AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Preset not saved", "Couldn't write the preset file.");
            refreshPresets();
        }
    }), true);
}

void TopBar::resized()
{
    tabPedal.setBounds (place (16, 30, 88, 88));
    tabCab.setBounds (place (110, 30, 88, 88));
    tabEq.setBounds (place (204, 30, 88, 88));
    transpose.setBounds (place (334, 14, 104, 122));
    transposeLock.setBounds (place (440, 52, 36, 36));
    presetBox.setBounds (place (512, 40, 232, 40));
    prev.setBounds (place (512, 90, 36, 36));
    next.setBounds (place (552, 90, 36, 36));
    del.setBounds (place (594, 90, 80, 36));
    save.setBounds (place (680, 90, 64, 36));
}

void TopBar::paint (Graphics& g)
{
    const float k = scale();
    g.fillAll (Colour (8, 8, 10));
    Graphics::ScopedSaveState s (g);
    g.addTransform (AffineTransform::scale (k));
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawHorizontalLine ((int) Design::topBar - 1, 0, Design::width);
    g.drawVerticalLine (312, 26, 124);
    g.drawVerticalLine (488, 26, 124);
    g.setColour (Colour (140, 145, 152));
    g.setFont (panelFont (13));
    g.drawText ("PRESET", Rectangle<float> (512, 16, 200, 20), Justification::centredLeft);
}

//==============================================================================
AOBassDriveEditor::AOBassDriveEditor (AOBassDriveProcessor& p)
    : AudioProcessorEditor (p), proc (p), topBar (p, [this] (int t) { showTab (t); }), pedal (p), cabPage (p), eqPage (p)
{
    addAndMakeVisible (topBar);
    addChildComponent (pedal);
    addChildComponent (cabPage);
    addChildComponent (eqPage);
    showTab ((int) proc.apvts.state.getProperty ("uiTab", 0));
    lastIR = proc.currentIRId();

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (Design::width / Design::height);
    setResizeLimits (360, (int) (360 * Design::height / Design::width), 1000, (int) (1000 * Design::height / Design::width));
    setSize (430, (int) std::round (430 * Design::height / Design::width));
    startTimerHz (10);
}

AOBassDriveEditor::~AOBassDriveEditor() = default;

void AOBassDriveEditor::showTab (int t)
{
    t = jlimit (0, 2, t);
    pedal.setVisible (t == 0);
    cabPage.setVisible (t == 1);
    eqPage.setVisible (t == 2);
    topBar.setTab (t);
    proc.apvts.state.setProperty ("uiTab", t, nullptr);
}

void AOBassDriveEditor::timerCallback()
{
    // Keep the bar and cab page in step with presets / automation / session recall.
    if (proc.presets.currentName() != topBar.shownPreset) topBar.refreshPresets();
    if (proc.currentIRId() != lastIR) { lastIR = proc.currentIRId(); cabPage.refresh(); }
}

void AOBassDriveEditor::paint (Graphics& g) { g.fillAll (Colour (22, 23, 26)); }

void AOBassDriveEditor::resized()
{
    const float k = (float) getWidth() / Design::width;
    const int top = roundToInt (Design::topBar * k);
    topBar.setBounds (0, 0, getWidth(), top);
    for (Component* c : std::initializer_list<Component*> { &pedal, &cabPage, &eqPage })
        c->setBounds (0, top, getWidth(), getHeight() - top);
}
