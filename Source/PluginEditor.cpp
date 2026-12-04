#include "PluginEditor.h"

using namespace vintage;

namespace { juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); } }

//==============================================================================
AnschlagAudioProcessorEditor::AnschlagAudioProcessorEditor (AnschlagAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    addKnob ("attack",  "ANSCHLAG", true, u8 ("\xe2\x88\x92" "100|\xe2\x88\x92" "50|0|+50|+100"));
    addKnob ("sustain", "AUSKLANG", true, u8 ("\xe2\x88\x92" "100|\xe2\x88\x92" "50|0|+50|+100"));
    addKnob ("time",    "ZEIT", false, "KURZ||||LANG");
    addKnob ("mix",     "MIX (%)", false, "0|25|50|75|100");
    addKnob ("out",     "AUSGANG (DB)", false, u8 ("\xe2\x88\x92" "12|\xe2\x88\x92" "6|0|+6|+12"));

    setupSwitch (limitSwitch, "limit", "AN", "AUS", lampAmber);
    setupSwitch (onSwitch, "on", "AN", "AUS", lampRed);
    view.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (view);

    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    rack::styleToggle (limitSwitch);
    rack::styleToggle (onSwitch);
    setSize (rackW, rackH);
    startTimerHz (30);
}

AnschlagAudioProcessorEditor::~AnschlagAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

AnschlagAudioProcessorEditor::Knob& AnschlagAudioProcessorEditor::addKnob (const juce::String& paramID, const juce::String& name, bool big, const juce::String& steps)
{
    auto k = std::make_unique<Knob>();
    k->name = name;
    k->big = big;
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    k->slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    k->slider.setMouseDragSensitivity (big ? 320 : (steps.isNotEmpty() ? 140 : 220));
    if (steps.isNotEmpty())
        k->slider.getProperties().set ("stepLabels", steps);
    addAndMakeVisible (k->slider);
    k->attachment = std::make_unique<SliderAttachment> (proc.apvts, paramID, k->slider);
    if (auto* rp = proc.apvts.getParameter (paramID))
    {
        k->slider.setDoubleClickReturnValue (true, rp->convertFrom0to1 (rp->getDefaultValue()));
        k->slider.setTooltip (rp->getName (64));
    }
    knobs.push_back (std::move (k));
    return *knobs.back();
}

void AnschlagAudioProcessorEditor::setupSwitch (juce::ToggleButton& b, const juce::String& paramID,
                                              const juce::String& onText, const juce::String& offText, juce::Colour lamp)
{
    b.setButtonText ("x");
    b.getProperties().set ("onText", onText);
    b.getProperties().set ("offText", offText);
    b.getProperties().set ("lamp", (int) lamp.getARGB());
    addAndMakeVisible (b);
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (proc.apvts, paramID, b));
}

void AnschlagAudioProcessorEditor::timerCallback()
{
    view.push (proc.inPeakDb.load(), proc.gainMaxDb.load(), proc.gainMinDb.load());
    view.repaint();
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void AnschlagAudioProcessorEditor::HistoryView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff10161b), 0, 0, juce::Colour (0xff090c0f), 0, b.getBottom(), false));
    g.fillRoundedRectangle (b, 6.0f);
    const juce::Colour txt (0x99e8dcc0), grid (0x22e8dcc0), up (0xffe7b45a), down (0xff8cc4ec);
    auto plot = b.reduced (14.0f, 12.0f).withTrimmedTop (16.0f).withTrimmedLeft (30.0f);
    g.setFont (juce::FontOptions (10.0f).withStyle ("Bold"));
    g.setColour (txt);
    g.drawText ("VERLAUF", b.reduced (14.0f, 6.0f).withHeight (14.0f), juce::Justification::centredLeft);
    g.drawText ("LAUTER", b.reduced (14.0f, 6.0f).withHeight (14.0f), juce::Justification::centredRight);
    // Eingangspegel als graue Fläche (unten, 0 … −60 dBFS)
    const float w = plot.getWidth() / (float) (len - 1);
    juce::Path lev;
    lev.startNewSubPath (plot.getX(), plot.getBottom());
    for (int k = 0; k < len; ++k)
    {
        const float v = level[(size_t) ((head + 1 + k) % len)];
        const float f = juce::jlimit (0.0f, 1.0f, (v + 60.0f) / 60.0f);
        lev.lineTo (plot.getX() + w * (float) k, plot.getBottom() - f * plot.getHeight() * 0.9f);
    }
    lev.lineTo (plot.getRight(), plot.getBottom());
    lev.closeSubPath();
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillPath (lev);
    // Verstärkung: Mittellinie = 0 dB, ±15 dB
    auto yOf = [&] (float dbv) { return plot.getCentreY() - juce::jlimit (-1.0f, 1.0f, dbv / 15.0f) * plot.getHeight() * 0.48f; };
    for (float dbv : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
    {
        g.setColour (juce::exactlyEqual (dbv, 0.0f) ? juce::Colour (0x55e8dcc0) : grid);
        g.drawHorizontalLine ((int) yOf (dbv), plot.getX(), plot.getRight());
        g.setColour (txt);
        g.drawText ((dbv > 0 ? "+" : "") + juce::String ((int) dbv), juce::Rectangle<float> (plot.getX() - 32.0f, yOf (dbv) - 6.0f, 28.0f, 12.0f), juce::Justification::centredRight);
    }
    for (int k = 0; k < len; ++k)
    {
        const size_t i = (size_t) ((head + 1 + k) % len);
        const float x = plot.getX() + w * (float) k;
        if (gMax[i] > 0.05f) { g.setColour (up); g.fillRect (juce::Rectangle<float> (x, yOf (gMax[i]), juce::jmax (1.5f, w - 0.5f), yOf (0) - yOf (gMax[i]))); }
        if (gMin[i] < -0.05f) { g.setColour (down); g.fillRect (juce::Rectangle<float> (x, yOf (0), juce::jmax (1.5f, w - 0.5f), yOf (gMin[i]) - yOf (0))); }
    }
    g.setColour (txt);
    g.drawText ("LEISER", juce::Rectangle<float> (b.getRight() - 80.0f, b.getBottom() - 18.0f, 66.0f, 12.0f), juce::Justification::centredRight);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);
}

//==============================================================================
void AnschlagAudioProcessorEditor::renderPanel()
{
    panelImage = rack::renderPanel (rackW, rackH, 31);
    juce::Graphics g (panelImage);
    const char* titles[] = { "ANSCHLAG", "VERLAUF", "AUSKLANG", "ZEIT", "MISCHUNG", "AUSGANG" };
    for (size_t i = 0; i < sections.size(); ++i)
        rack::drawSection (g, sections[i], u8 (titles[i]), lnf);
    rack::drawBezel (g, viewBezel, 8.0f);
    for (auto& k : knobs)
        rack::drawKnobLabel (g, k->slider, k->name, lnf, k->big ? 14.0f : 12.0f);
    const juce::String names[] = { "BEGRENZER", "ANSCHLAG" };
    for (size_t i = 0; i < 2; ++i)
        rack::drawLabel (g, names[i], switchLabels[i].toFloat(), lnf, 11.0f, juce::Justification::centredLeft);
    rack::drawNameplate (g, nameplate, "ANSCHLAG", rack::u8 ("TRANSIENT-DESIGNER"), lnf);
    rack::drawLabel (g, "PROGRAMM", presetBox.getBounds().toFloat().withY ((float) presetBox.getY() - 16.0f).withHeight (14.0f), lnf, 11.0f, juce::Justification::centredLeft);
    rack::drawTypeTag (g, rack::u8 ("TYP KB-84  \xc2\xb7  NR. 1204"), tagArea, lnf);
}

void AnschlagAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.drawImageAt (panelImage, 0, 0);
}

void AnschlagAudioProcessorEditor::resized()
{
    const int top = 30, bottom = rackH - 34;
    sections[0] = { 72, top, 240, 262 };
    sections[1] = { 324, top, 460, 262 };
    sections[2] = { 796, top, 234, 262 };
    const int ry = top + 282, rh = bottom - ry;
    sections[3] = { 72, ry, 312, rh };
    sections[4] = { 396, ry, 312, rh };
    sections[5] = { 720, ry, 310, rh };

    knobs[0]->slider.setBounds (juce::Rectangle<int> (220, 220).withCentre ({ sections[0].getCentreX(), top + 132 }));
    knobs[1]->slider.setBounds (juce::Rectangle<int> (220, 220).withCentre ({ sections[2].getCentreX(), top + 132 }));
    viewBezel = juce::Rectangle<int> (430, 236).withCentre ({ sections[1].getCentreX(), top + 134 });
    view.setBounds (viewBezel.reduced (8));

    auto place = [&] (int section, int first, int count)
    {
        const int tw = sections[(size_t) section].getWidth() / count;
        for (int i = 0; i < count; ++i)
            knobs[(size_t) (first + i)]->slider.setBounds (juce::Rectangle<int> (112, 112).withCentre ({ sections[(size_t) section].getX() + tw * i + tw / 2, ry + 18 + 64 }));
    };
    place (3, 2, 1);
    place (4, 3, 1);
    place (5, 4, 1);

    const int colX = 1046, colW = rackW - 56 - 16 - colX;
    nameplate = { colX, top - 8, colW, 88 };
    presetBox.setBounds (colX, top + 112, colW, 28);
    juce::ToggleButton* sws[] = { &limitSwitch, &onSwitch };
    for (int i = 0; i < 2; ++i)
    {
        const int y = top + 168 + i * 84;
        switchLabels[(size_t) i] = { colX + 4, y, colW, 14 };
        sws[i]->setBounds (colX + 4, y + 18, 150, 40);
    }
    tagArea = { colX - 60, rackH - 28, colW + 60, 16 };
    renderPanel();
}
