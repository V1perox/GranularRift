#include "PluginEditor.h"

GranularRiftAudioProcessorEditor::GranularRiftAudioProcessorEditor (GranularRiftAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), visualizer (p), bufferStrip (p),
      mod1 (p, 1), mod2 (p, 2),
      meterL (p.vizOutL, p.vizIntensity), meterR (p.vizOutR, p.vizIntensity)
{
    laf.intensity = &proc.vizIntensity;
    setLookAndFeel (&laf);

    auto add = [this] (std::vector<std::unique_ptr<Knob>>& v, const char* id, const char* name)
    {
        v.push_back (std::make_unique<Knob> (proc.apvts, id, name));
        addAndMakeVisible (*v.back());
    };

    // GRAIN (2 rzędy x 5)
    add (grainKnobs, "speed",   "Speed");   add (grainKnobs, "offset", "Position");
    add (grainKnobs, "density", "Density"); add (grainKnobs, "size",   "Size");
    add (grainKnobs, "pitch",   "Pitch");   add (grainKnobs, "pan",    "Pan");
    add (grainKnobs, "spread",  "Spread");  add (grainKnobs, "spray",  "Spray");
    add (grainKnobs, "shape",   "Shape");   add (grainKnobs, "retrig", "Retrigger");

    // GRAIN DELAY (siatka 2 x 2)
    add (delayKnobs, "dlyTime", "Time");   add (delayKnobs, "dlyFb",  "Feedback");
    add (delayKnobs, "dlyTone", "Filter"); add (delayKnobs, "dlyMix", "Mix");

    // OUTPUT: [0] Granulation, [1] Space, [2] Deep FX, [3] Tone
    add (macroKnobs, "granMix", "Granulation"); add (macroKnobs, "space", "Space");
    add (macroKnobs, "deep",    "Deep FX");     add (macroKnobs, "tone",  "Tone");

    masterSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    masterSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    masterSlider.setDoubleClickReturnValue (true, 1.0);
    addAndMakeVisible (masterSlider);
    masterAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "master", masterSlider);

    addAndMakeVisible (visualizer);
    addAndMakeVisible (bufferStrip);
    addAndMakeVisible (mod1);
    addAndMakeVisible (mod2);
    addAndMakeVisible (meterL);
    addAndMakeVisible (meterR);

    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedItemIndex()); };
    addAndMakeVisible (presetBox);

    randButton.onClick = [this] { proc.randomise(); };
    addAndMakeVisible (randButton);

    freezeButton.setClickingTogglesState (true);
    freezeButton.setColour (juce::TextButton::buttonOnColourId, Rift::heat (0.2f));
    addAndMakeVisible (freezeButton);
    freezeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "freeze", freezeButton);

    setSize (1280, 720);
    startTimerHz (15);
}

// Kolor akcentu zależy od siły efektu: przy zmianie odświeżamy cały interfejs
void GranularRiftAudioProcessorEditor::timerCallback()
{
    const float t = proc.vizIntensity.load();
    if (std::abs (t - lastIntensity) > 0.01f)
    {
        lastIntensity = t;
        freezeButton.setColour (juce::TextButton::buttonOnColourId, Rift::heat (t));
        repaint();
    }
}

static void paintPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, juce::Colour accent)
{
    g.setColour (Rift::panel);
    g.fillRoundedRectangle (r.toFloat(), 10.0f);
    g.setColour (Rift::edge);
    g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);

    g.setColour (accent);
    g.fillRoundedRectangle ((float) r.getX() + 12.0f, (float) r.getY() + 12.0f, 4.0f, 4.0f, 1.0f);
    Rift::caps (g, title, r.withTrimmedLeft (22).removeFromTop (24));
}

void GranularRiftAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (Rift::bg);

    const auto acc = Rift::heat (proc.vizIntensity.load());

    g.setColour (Rift::text);
    g.setFont (Rift::font (15.0f, true, 0.06f));
    g.drawText ("GRANULAR RIFT", 14, 12, 190, 36, juce::Justification::centredLeft);

    paintPanel (g, grainRect,  "Grain",       acc);
    paintPanel (g, bufferRect, "Bufor",       acc);
    paintPanel (g, delayRect,  "Grain delay", acc);
    paintPanel (g, mod1Rect,   "Mod 1",       acc);
    paintPanel (g, mod2Rect,   "Mod 2",       acc);
    paintPanel (g, macroRect,  "Output",      acc);

    // opisy suwaka Master Mix
    auto s = masterSlider.getBounds();
    Rift::caps (g, "Dry", s.translated (0, -14).withHeight (12), Rift::dim, 9.0f, juce::Justification::centredLeft);
    Rift::caps (g, "Wet", s.translated (0, -14).withHeight (12), Rift::dim, 9.0f, juce::Justification::centredRight);
    Rift::caps (g, "Out", meterL.getBounds().getUnion (meterR.getBounds()).translated (0, meterL.getHeight() + 2).withHeight (12),
                Rift::dim, 9.0f, juce::Justification::centred);
}

void GranularRiftAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (12);

    // --- nagłówek ---
    auto header = area.removeFromTop (40);
    freezeButton.setBounds (header.removeFromRight (96).reduced (0, 5));
    header.removeFromRight (8);
    randButton.setBounds (header.removeFromRight (88).reduced (0, 5));
    header.removeFromLeft (190);
    presetBox.setBounds (header.removeFromLeft (210).reduced (0, 5));

    // --- pasek OUTPUT po prawej ---
    macroRect = area.removeFromRight (168);
    area.removeFromRight (10);

    // --- rząd A: wizualizator + grain + bufor ---
    auto rowA = area.removeFromTop (400);
    area.removeFromTop (8);
    visualizer.setBounds (rowA.removeFromLeft (560));
    rowA.removeFromLeft (10);

    grainRect  = rowA.removeFromTop (256);
    rowA.removeFromTop (8);
    bufferRect = rowA;

    {
        auto r = grainRect.withTrimmedTop (24).reduced (6, 2);
        const int cw = r.getWidth() / 5, ch = r.getHeight() / 2;
        for (size_t i = 0; i < grainKnobs.size(); ++i)
            grainKnobs[i]->setBounds (r.getX() + (int) (i % 5) * cw, r.getY() + (int) (i / 5) * ch, cw, ch);
    }
    bufferStrip.setBounds (bufferRect.withTrimmedTop (24).reduced (10, 6));

    // --- rząd B: delay + mod 1 + mod 2 ---
    auto rowB = area;
    delayRect = rowB.removeFromLeft (300);
    rowB.removeFromLeft (8);
    const int modW = (rowB.getWidth() - 8) / 2;
    mod1Rect = rowB.removeFromLeft (modW);
    rowB.removeFromLeft (8);
    mod2Rect = rowB;

    {
        auto r = delayRect.withTrimmedTop (24).reduced (6, 2);
        const int cw = r.getWidth() / 2, ch = r.getHeight() / 2;
        for (size_t i = 0; i < delayKnobs.size(); ++i)
            delayKnobs[i]->setBounds (r.getX() + (int) (i % 2) * cw, r.getY() + (int) (i / 2) * ch, cw, ch);
    }
    mod1.setBounds (mod1Rect.withTrimmedTop (24).reduced (8, 4));
    mod2.setBounds (mod2Rect.withTrimmedTop (24).reduced (8, 4));

    // --- pasek OUTPUT ---
    {
        auto r = macroRect.withTrimmedTop (24).reduced (10, 4);
        macroKnobs[0]->setBounds (r.removeFromTop (160));          // Granulation
        macroKnobs[1]->setBounds (r.removeFromTop (160));          // Space
        auto small = r.removeFromTop (104);                        // Deep FX + Tone
        macroKnobs[2]->setBounds (small.removeFromLeft (small.getWidth() / 2));
        macroKnobs[3]->setBounds (small);
        r.removeFromTop (22);                                      // miejsce na opisy DRY / WET
        masterSlider.setBounds (r.removeFromTop (24));
        r.removeFromTop (10);
        r.removeFromBottom (14);                                   // opis "OUT"
        auto meters = r.withSizeKeepingCentre (40, r.getHeight());
        meterL.setBounds (meters.removeFromLeft (14));
        meters.removeFromLeft (12);
        meterR.setBounds (meters);
    }
}
