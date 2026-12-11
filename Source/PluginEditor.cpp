#include "PluginEditor.h"

GranularRiftAudioProcessorEditor::GranularRiftAudioProcessorEditor (GranularRiftAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), visualizer (p), bufferStrip (p),
      mod1 (p, 1), mod2 (p, 2),
      meterL (p.vizOutL, p.vizIntensity), meterR (p.vizOutR, p.vizIntensity)
{
    laf.intensity = &proc.vizIntensity;
    setLookAndFeel (&laf);
    addAndMakeVisible (content);

    auto hover = [this] (const juce::String& s)
    {
        if (hintText != s) { hintText = s; content.repaint (footerRect); }
    };
    auto add = [this, hover] (std::vector<std::unique_ptr<Knob>>& v, const char* id, const char* name, const char* hint)
    {
        v.push_back (std::make_unique<Knob> (proc.apvts, id, name, hint));
        v.back()->onHover = hover;
        content.addAndMakeVisible (*v.back());
    };

    // GRAIN (6 x 2)
    add (grainKnobs, "speed",   "Speed",     "Scan speed: 1 = live, 0 = frozen, negative = backwards");
    add (grainKnobs, "offset",  "Position",  "Where the scan window starts, measured back from now");
    add (grainKnobs, "density", "Density",   "Grains per second");
    add (grainKnobs, "size",    "Size",      "Length of each grain");
    add (grainKnobs, "pitch",   "Pitch",     "Pitch of every grain in semitones");
    add (grainKnobs, "pan",     "Pan",       "Stereo centre of the grain cloud");
    add (grainKnobs, "spread",  "Spread",    "Random stereo position of each grain");
    add (grainKnobs, "spray",   "Spray",     "Random scatter of grain start positions");
    add (grainKnobs, "shape",   "Shape",     "Grain window: soft (0) to percussive (1)");
    add (grainKnobs, "retrig",  "Retrigger", "Grain timing: random (0) to perfectly regular (1)");
    add (grainKnobs, "reverse", "Reverse",   "Chance that a grain plays backwards");
    add (grainKnobs, "scatter", "Scatter",   "Random pitch variation per grain, in semitones");

    // GRAIN DELAY (2 x 2)
    add (delayKnobs, "dlyTime", "Time",     "Echo time");
    add (delayKnobs, "dlyFb",   "Feedback", "How much of the echo returns to its input");
    add (delayKnobs, "dlyTone", "Filter",   "Low-pass filter inside the echo loop");
    add (delayKnobs, "dlyMix",  "Mix",      "Echo level");

    // OUTPUT
    add (macroKnobs, "granMix", "Granulation", "Blend between the dry signal and the grains");
    add (macroKnobs, "space",   "Space",       "Reverb amount");
    add (macroKnobs, "deep",    "Deep FX",     "Saturation: more harmonics and grit");
    add (macroKnobs, "tone",    "Tone",        "Filter: low-pass to the left, high-pass to the right");
    outKnob = std::make_unique<Knob> (proc.apvts, "outGain", "Gain", "Final output level in dB");
    outKnob->onHover = hover;
    content.addAndMakeVisible (*outKnob);

    masterSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    masterSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    masterSlider.setDoubleClickReturnValue (true, 1.0);
    content.addAndMakeVisible (masterSlider);
    masterAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "master", masterSlider);

    mod1.setHover (hover);
    mod2.setHover (hover);

    // skala i tonacja (kwantyzacja wysokosci ziaren)
    auto fillChoice = [this] (juce::ComboBox& box, const char* id)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
            box.addItemList (c->choices, 1);
        content.addAndMakeVisible (box);
    };
    fillChoice (scaleBox, "scale");
    fillChoice (rootBox,  "root");
    scaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "scale", scaleBox);
    rootAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "root",  rootBox);

    content.addAndMakeVisible (visualizer);
    content.addAndMakeVisible (bufferStrip);
    content.addAndMakeVisible (mod1);
    content.addAndMakeVisible (mod2);
    content.addAndMakeVisible (meterL);
    content.addAndMakeVisible (meterR);

    // presety
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedItemIndex()); };
    content.addAndMakeVisible (presetBox);

    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (+1); };
    content.addAndMakeVisible (prevButton);
    content.addAndMakeVisible (nextButton);

    randButton.onClick = [this] { proc.randomise(); };
    content.addAndMakeVisible (randButton);

    freezeButton.setClickingTogglesState (true);
    content.addAndMakeVisible (freezeButton);
    freezeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "freeze", freezeButton);

    // okno skalowalne, stale proporcje
    constrainer.setFixedAspectRatio ((double) baseW / (double) baseH);
    constrainer.setSizeLimits (640, 360, 2560, 1440);
    setConstrainer (&constrainer);
    setResizable (true, true);
    setSize (baseW, baseH);
    startTimerHz (15);
}

void GranularRiftAudioProcessorEditor::stepPreset (int delta)
{
    const int n = presetBox.getNumItems();
    if (n <= 0) return;
    const int idx = (presetBox.getSelectedItemIndex() + delta + n) % n;
    presetBox.setSelectedItemIndex (idx, juce::sendNotification);
}

// kolor akcentu zalezy od sily efektu - odswiezamy interfejs przy zmianie
void GranularRiftAudioProcessorEditor::timerCallback()
{
    const float t = proc.vizIntensity.load();
    if (std::abs (t - lastIntensity) > 0.01f)
    {
        lastIntensity = t;
        repaint();
    }
}

void GranularRiftAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (Rift::bg);
}

void GranularRiftAudioProcessorEditor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    content.setTransform (juce::AffineTransform::scale (s));
    content.setBounds (0, 0, baseW, baseH);
}

//==============================================================================
static void paintPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, juce::Colour accent)
{
    g.setColour (Rift::panel);
    g.fillRoundedRectangle (r.toFloat(), 10.0f);
    g.setColour (Rift::edge);
    g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);

    g.setColour (accent);
    g.fillRoundedRectangle ((float) r.getX() + 13.0f, (float) r.getY() + 13.0f, 4.0f, 4.0f, 1.0f);
    Rift::caps (g, title, r.withTrimmedLeft (24).removeFromTop (26), Rift::dim, 9.5f);
}

void GranularRiftAudioProcessorEditor::paintContent (juce::Graphics& g)
{
    g.fillAll (Rift::bg);
    const auto acc = Rift::heat (proc.vizIntensity.load());

    g.setColour (Rift::text);
    g.setFont (Rift::font (14.0f, true, 0.16f));
    g.drawText ("GRANULAR RIFT", 16, 12, 200, 40, juce::Justification::centredLeft);

    paintPanel (g, grainRect,  "Grain",       acc);
    paintPanel (g, bufferRect, "Buffer",      acc);
    paintPanel (g, delayRect,  "Grain delay", acc);
    paintPanel (g, mod1Rect,   "Mod 1",       acc);
    paintPanel (g, mod2Rect,   "Mod 2",       acc);
    paintPanel (g, macroRect,  "Output",      acc);

    Rift::caps (g, "Scale", scaleLabelRect, Rift::dim, 9.5f);
    Rift::caps (g, "Root",  rootLabelRect,  Rift::dim, 9.5f);
    Rift::caps (g, "Dry", masterLabelRect, Rift::dim, 9.0f, juce::Justification::centredLeft);
    Rift::caps (g, "Wet", masterLabelRect, Rift::dim, 9.0f, juce::Justification::centredRight);
    Rift::caps (g, "Out", meterL.getBounds().getUnion (meterR.getBounds()).translated (0, meterL.getHeight() + 2).withHeight (14),
                Rift::dim, 9.0f, juce::Justification::centred);

    // stopka z podpowiedzia
    g.setColour (hintText.isEmpty() ? Rift::faint : acc);
    g.fillEllipse ((float) footerRect.getX() + 4.0f, (float) footerRect.getCentreY() - 2.0f, 4.0f, 4.0f);
    g.setColour (hintText.isEmpty() ? Rift::faint : Rift::dim);
    g.setFont (Rift::font (11.5f));
    g.drawText (hintText.isEmpty() ? juce::String ("Hover a control to see what it does. Double-click a knob to reset it.") : hintText,
                footerRect.withTrimmedLeft (16), juce::Justification::centredLeft);
}

void GranularRiftAudioProcessorEditor::layoutContent()
{
    auto area = juce::Rectangle<int> (0, 0, baseW, baseH).reduced (12);

    // naglowek
    auto header = area.removeFromTop (40);
    footerRect = area.removeFromBottom (22);
    area.removeFromBottom (6);

    freezeButton.setBounds (header.removeFromRight (96).reduced (0, 5));
    header.removeFromRight (8);
    randButton.setBounds (header.removeFromRight (96).reduced (0, 5));
    header.removeFromLeft (200);
    prevButton.setBounds (header.removeFromLeft (30).reduced (0, 5));
    header.removeFromLeft (4);
    presetBox.setBounds (header.removeFromLeft (200).reduced (0, 5));
    header.removeFromLeft (4);
    nextButton.setBounds (header.removeFromLeft (30).reduced (0, 5));

    macroRect = area.removeFromRight (172);
    area.removeFromRight (10);

    auto rowA = area.removeFromTop (372);
    area.removeFromTop (8);
    auto rowB = area;

    visualizer.setBounds (rowA.removeFromLeft (520));
    rowA.removeFromLeft (10);
    grainRect = rowA.removeFromTop (256);
    rowA.removeFromTop (8);
    bufferRect = rowA;

    {
        auto r = grainRect.withTrimmedTop (26).reduced (6, 0);
        auto strip = r.removeFromBottom (42);
        const int cw = r.getWidth() / 6, ch = r.getHeight() / 2;
        for (size_t i = 0; i < grainKnobs.size(); ++i)
            grainKnobs[i]->setBounds (r.getX() + (int) (i % 6) * cw, r.getY() + (int) (i / 6) * ch, cw, ch);

        strip = strip.reduced (6, 7);
        scaleLabelRect = strip.removeFromLeft (46);
        scaleBox.setBounds (strip.removeFromLeft (112));
        strip.removeFromLeft (18);
        rootLabelRect = strip.removeFromLeft (40);
        rootBox.setBounds (strip.removeFromLeft (66));
    }
    bufferStrip.setBounds (bufferRect.withTrimmedTop (26).reduced (10, 8));

    delayRect = rowB.removeFromLeft (300);
    rowB.removeFromLeft (8);
    const int modW = (rowB.getWidth() - 8) / 2;
    mod1Rect = rowB.removeFromLeft (modW);
    rowB.removeFromLeft (8);
    mod2Rect = rowB;

    {
        auto r = delayRect.withTrimmedTop (26).reduced (6, 2);
        const int cw = r.getWidth() / 2, ch = r.getHeight() / 2;
        for (size_t i = 0; i < delayKnobs.size(); ++i)
            delayKnobs[i]->setBounds (r.getX() + (int) (i % 2) * cw, r.getY() + (int) (i / 2) * ch, cw, ch);
    }
    mod1.setBounds (mod1Rect.withTrimmedTop (26).reduced (8, 2));
    mod2.setBounds (mod2Rect.withTrimmedTop (26).reduced (8, 2));

    {
        auto r = macroRect.withTrimmedTop (26).reduced (12, 4);
        macroKnobs[0]->setBounds (r.removeFromTop (124));
        macroKnobs[1]->setBounds (r.removeFromTop (124));
        auto small = r.removeFromTop (92);
        macroKnobs[2]->setBounds (small.removeFromLeft (small.getWidth() / 2));
        macroKnobs[3]->setBounds (small);
        r.removeFromTop (8);
        masterLabelRect = r.removeFromTop (14);
        masterSlider.setBounds (r.removeFromTop (24));
        r.removeFromTop (10);

        auto left = r.removeFromLeft (r.getWidth() / 2);
        outKnob->setBounds (left.removeFromTop (96));
        r.removeFromBottom (16);                                // podpis "OUT"
        auto meters = r.withSizeKeepingCentre (36, r.getHeight());
        meterL.setBounds (meters.removeFromLeft (14));
        meters.removeFromLeft (8);
        meterR.setBounds (meters);
    }
}
