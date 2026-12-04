#include "PluginEditor.h"

using namespace vintage;

namespace { juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); } }

//==============================================================================
DopplerAudioProcessorEditor::DopplerAudioProcessorEditor (DopplerAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    addKnob ("copy",      "KOPIEN-PEGEL", true, u8 ("\xe2\x88\x92" "24|\xe2\x88\x92" "15|\xe2\x88\x92" "6|+3"));
    addKnob ("out",       "AUSGANG (DB)", true, u8 ("\xe2\x88\x92" "12|\xe2\x88\x92" "6|0|+6|+12"));
    addKnob ("mode",      "MODUS", false, "ADT|DOPPEL|GRUPPE");
    addKnob ("voices",    "KOPIEN", false, "1|2|3");
    addKnob ("offset",    "VERSATZ (MS)", false, "5||||80");
    addKnob ("variation", "SCHWANKUNG", false, "0||||100");
    addKnob ("detune",    "VERSTIMMUNG (CENT)", false, "0|5|10|15|20|25");
    addKnob ("width",     "BREITE", false, "MONO||||WEIT");
    addKnob ("tone",      "TON", false, "DUMPF||||HELL");
    knobs[2]->slider.setMouseDragSensitivity (110);
    knobs[3]->slider.setMouseDragSensitivity (110);

    setupSwitch (sideSwitch, "side", "SEITLICH", "MITTE", lampAmber);
    setupSwitch (onSwitch, "on", "AN", "AUS", lampRed);
    view.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (view);

    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    rack::styleToggle (sideSwitch);
    rack::styleToggle (onSwitch);
    setSize (rackW, rackH);
    startTimerHz (30);
}

DopplerAudioProcessorEditor::~DopplerAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

DopplerAudioProcessorEditor::Knob& DopplerAudioProcessorEditor::addKnob (const juce::String& paramID, const juce::String& name, bool big, const juce::String& steps)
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

void DopplerAudioProcessorEditor::setupSwitch (juce::ToggleButton& b, const juce::String& paramID,
                                              const juce::String& onText, const juce::String& offText, juce::Colour lamp)
{
    b.setButtonText ("x");
    b.getProperties().set ("onText", onText);
    b.getProperties().set ("offText", offText);
    b.getProperties().set ("lamp", (int) lamp.getARGB());
    addAndMakeVisible (b);
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (proc.apvts, paramID, b));
}

void DopplerAudioProcessorEditor::timerCallback()
{
    view.voices = proc.numVoices.load();
    view.origPan = proc.originalPan.load();
    for (size_t v = 0; v < 3; ++v)
    {
        view.pan[v] = proc.voicePan[v].load();
        view.delay[v] = proc.voiceDelay[v].load();
        view.cents[v] = proc.voiceCents[v].load();
    }
    view.push();
    view.repaint();

    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

//==============================================================================
void DopplerAudioProcessorEditor::StereoView::push()
{
    head = (head + 1) % (int) trail[0].size();
    for (size_t v = 0; v < 3; ++v)
        trail[v][(size_t) head] = { pan[v], delay[v] };
}

void DopplerAudioProcessorEditor::StereoView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff10161b), 0, 0, juce::Colour (0xff090c0f), 0, b.getBottom(), false));
    g.fillRoundedRectangle (b, 6.0f);

    auto plot = b.reduced (18.0f, 14.0f).withTrimmedTop (14.0f).withTrimmedBottom (14.0f);
    const float maxMs = 100.0f;
    auto toPt = [&] (float pn, float ms)
    {
        return juce::Point<float> (plot.getCentreX() + pn * plot.getWidth() * 0.46f,
                                   plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, ms / maxMs));
    };
    const juce::Colour grid (0x22e8dcc0), txt (0x99e8dcc0), gold (0xffe0b85c), blue (0xff8cc4ec);

    g.setFont (juce::FontOptions (10.0f).withStyle ("Bold"));
    for (float msL : { 0.0f, 25.0f, 50.0f, 75.0f, 100.0f })
    {
        const float y = toPt (0, msL).y;
        g.setColour (grid);
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (txt);
        g.drawText (juce::String ((int) msL) + " ms", juce::Rectangle<float> (plot.getX() - 14.0f, y - 12.0f, 50.0f, 11.0f), juce::Justification::centredLeft);
    }
    for (float pn : { -1.0f, -0.5f, 0.0f, 0.5f, 1.0f })
    {
        const float x = toPt (pn, 0).x;
        g.setColour (grid);
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
    }
    g.setColour (txt);
    g.drawText ("LINKS", b.withHeight (14.0f).translated (0, 4.0f).reduced (14.0f, 0), juce::Justification::centredLeft);
    g.drawText ("MITTE", b.withHeight (14.0f).translated (0, 4.0f), juce::Justification::centred);
    g.drawText ("RECHTS", b.withHeight (14.0f).translated (0, 4.0f).reduced (14.0f, 0), juce::Justification::centredRight);

    const auto o = toPt (origPan, 0);
    g.setColour (gold.withAlpha (0.25f)); g.fillEllipse (juce::Rectangle<float> (26.0f, 26.0f).withCentre (o));
    g.setColour (gold); g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (o));
    g.setColour (txt);
    g.drawText ("ORIGINAL", juce::Rectangle<float> (80.0f, 12.0f).withCentre (o.translated (0, 16.0f)), juce::Justification::centred);

    for (int v = 0; v < voices; ++v)
    {
        const size_t vi = (size_t) v;
        const int n = (int) trail[vi].size();
        for (int k = 1; k < n; ++k)
        {
            const auto& p0 = trail[vi][(size_t) ((head + k) % n)];
            const auto& p1 = trail[vi][(size_t) ((head + k + 1) % n)];
            if (p0.y <= 0 || p1.y <= 0) continue;
            g.setColour (blue.withAlpha (0.05f + 0.45f * (float) k / (float) n));
            g.drawLine ({ toPt (p0.x, p0.y), toPt (p1.x, p1.y) }, 2.0f);
        }
        const auto c = toPt (pan[vi], delay[vi]);
        g.setColour (blue.withAlpha (0.25f)); g.fillEllipse (juce::Rectangle<float> (24.0f, 24.0f).withCentre (c));
        g.setColour (blue); g.fillEllipse (juce::Rectangle<float> (11.0f, 11.0f).withCentre (c));
        g.setColour (txt);
        const auto label = juce::String (delay[vi], 1).replaceCharacter ('.', ',') + " ms  " + (cents[vi] >= 0 ? "+" : "") + juce::String (cents[vi], 1).replaceCharacter ('.', ',') + " ct";
        g.drawText (label, juce::Rectangle<float> (130.0f, 12.0f).withCentre (c.translated (0, 16.0f)), juce::Justification::centred);
    }
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);
}

//==============================================================================
void DopplerAudioProcessorEditor::renderPanel()
{
    panelImage = rack::renderPanel (rackW, rackH, 31);
    juce::Graphics g (panelImage);
    const char* titles[] = { "KOPIEN", "STEREOBILD", "AUSGANG", "ART", "ZEIT & TONH\xc3\x96HE", "KLANG" };
    for (size_t i = 0; i < sections.size(); ++i)
        rack::drawSection (g, sections[i], u8 (titles[i]), lnf);
    rack::drawBezel (g, viewBezel, 8.0f);
    for (auto& k : knobs)
        rack::drawKnobLabel (g, k->slider, k->name, lnf, k->big ? 14.0f : 12.0f);
    const juce::String names[] = { "ORIGINAL", "DOPPLER" };
    for (size_t i = 0; i < 2; ++i)
        rack::drawLabel (g, names[i], switchLabels[i].toFloat(), lnf, 11.0f, juce::Justification::centredLeft);
    rack::drawNameplate (g, nameplate, "DOPPLER", rack::u8 ("ADT \xc2\xb7 DOPPELSPUR"), lnf);
    rack::drawLabel (g, "PROGRAMM", presetBox.getBounds().toFloat().withY ((float) presetBox.getY() - 16.0f).withHeight (14.0f), lnf, 11.0f, juce::Justification::centredLeft);
    rack::drawTypeTag (g, rack::u8 ("TYP KB-66  \xc2\xb7  NR. 1113"), tagArea, lnf);
}

void DopplerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.drawImageAt (panelImage, 0, 0);
}

void DopplerAudioProcessorEditor::resized()
{
    const int top = 30, bottom = rackH - 34;
    sections[0] = { 72, top, 240, 262 };
    sections[1] = { 324, top, 460, 262 };
    sections[2] = { 796, top, 234, 262 };
    const int ry = top + 282, rh = bottom - ry;
    sections[3] = { 72, ry, 260, rh };
    sections[4] = { 344, ry, 400, rh };
    sections[5] = { 756, ry, 274, rh };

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
    place (3, 2, 2);
    place (4, 4, 3);
    place (5, 7, 2);

    const int colX = 1046, colW = rackW - 56 - 16 - colX;
    nameplate = { colX, top - 8, colW, 88 };
    presetBox.setBounds (colX, top + 112, colW, 28);
    juce::ToggleButton* sws[] = { &sideSwitch, &onSwitch };
    for (int i = 0; i < 2; ++i)
    {
        const int y = top + 168 + i * 84;
        switchLabels[(size_t) i] = { colX + 4, y, colW, 14 };
        sws[i]->setBounds (colX + 4, y + 18, 150, 40);
    }
    tagArea = { colX - 60, rackH - 28, colW + 60, 16 };
    renderPanel();
}
