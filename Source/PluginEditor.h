#pragma once
#include <JuceHeader.h>
#include "BinaryData.h"
#include "PluginProcessor.h"

//==============================================================================
//  Granular Rift - interfejs (oryginalny projekt)
//
//   * grafitowe tlo, jeden akcent "heat": im silniejszy efekt, tym cieplejszy
//     kolor (zolty -> pomaranczowy -> goracy pomarancz),
//   * cienkie, polprzezroczyste obramowania zamiast cieni,
//   * Inter + JetBrains Mono wbudowane w plik wtyczki,
//   * caly interfejs ma staly uklad 1280x720 i skaluje sie z oknem.
//   Uwaga: w kodzie uzywamy tylko ASCII (bez polskich znakow w literalach).
//==============================================================================
namespace Rift
{
    const juce::Colour bg     { 0xff0b0c0f };
    const juce::Colour panel  { 0xff12141a };
    const juce::Colour raised { 0xff191c22 };
    const juce::Colour edge   { 0x17ffffff };
    const juce::Colour edge2  { 0x2effffff };
    const juce::Colour text   { 0xffdfe2e7 };
    const juce::Colour dim    { 0xff8a909b };
    const juce::Colour faint  { 0xff5c626d };

    // 0 = slaby efekt (zolty), 1 = mocny efekt (goracy pomarancz)
    inline juce::Colour heat (float t)
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        const juce::Colour yellow { 0xfff6c945 }, orange { 0xfff28a1e }, hot { 0xffe8461f };
        return t < 0.5f ? yellow.interpolatedWith (orange, t * 2.0f)
                        : orange.interpolatedWith (hot, (t - 0.5f) * 2.0f);
    }

    struct Fonts
    {
        juce::Typeface::Ptr regular, semi, mono;
        Fonts()
        {
            regular = juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf,    (size_t) BinaryData::InterRegular_ttfSize);
            semi    = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf,   (size_t) BinaryData::InterSemiBold_ttfSize);
            mono    = juce::Typeface::createSystemTypefaceFor (BinaryData::JetBrainsMono_ttf,   (size_t) BinaryData::JetBrainsMono_ttfSize);
        }
    };
    inline Fonts& fonts() { static Fonts f; return f; }

    inline juce::Font font (float size, bool bold = false, float kerning = 0.0f)
    {
        juce::Font f (juce::FontOptions (bold ? fonts().semi : fonts().regular).withHeight (size));
        return kerning > 0.0f ? f.withExtraKerningFactor (kerning) : f;
    }

    inline juce::Font mono (float size)
    {
        return juce::Font (juce::FontOptions (fonts().mono).withHeight (size));
    }

    inline void caps (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> r,
                      juce::Colour c = dim, float size = 10.0f,
                      juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (c);
        g.setFont (font (size, true, 0.1f));
        g.drawText (s.toUpperCase(), r, j);
    }
}

//==============================================================================
class RiftLookAndFeel : public juce::LookAndFeel_V4
{
public:
    const std::atomic<float>* intensity = nullptr;
    juce::Colour accent() const { return Rift::heat (intensity != nullptr ? intensity->load() : 0.0f); }

    RiftLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId,       Rift::dim);
        setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::textColourId,            Rift::text);
        setColour (juce::PopupMenu::backgroundColourId,     Rift::raised);
        setColour (juce::PopupMenu::textColourId,           Rift::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0x22ffffff));
        setColour (juce::PopupMenu::highlightedTextColourId, Rift::text);
    }

    // pole z liczba: bez ramki, czcionka mono
    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setColour (juce::Label::outlineColourId,    juce::Colours::transparentBlack);
        l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::textColourId,       Rift::dim);
        l->setFont (Rift::mono (10.5f));
        l->setJustificationType (juce::Justification::centred);
        return l;
    }

    //--- przyciski ---
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        auto fill = on ? accent() : Rift::raised.brighter (hover ? 0.10f : 0.0f);
        if (down) fill = fill.darker (0.15f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (on ? accent() : (hover ? juce::Colour (0x44ffffff) : Rift::edge2));
        g.drawRoundedRectangle (r, 7.0f, 1.0f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setFont (Rift::font (10.5f, true, 0.12f));
        g.setColour (b.getToggleState() ? Rift::bg : Rift::text);
        g.drawText (b.getButtonText().toUpperCase(), b.getLocalBounds(), juce::Justification::centred);
    }

    //--- listy rozwijane ---
    void drawComboBox (juce::Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
        g.setColour (Rift::raised.brighter (box.isMouseOver() || down ? 0.08f : 0.0f));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (Rift::edge2);
        g.drawRoundedRectangle (r, 7.0f, 1.0f);

        juce::Path chev;
        const float cx = (float) w - 14.0f, cy = (float) h * 0.5f;
        chev.startNewSubPath (cx - 3.5f, cy - 1.5f);
        chev.lineTo (cx, cy + 2.0f);
        chev.lineTo (cx + 3.5f, cy - 1.5f);
        g.setColour (Rift::dim);
        g.strokePath (chev, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return Rift::font (12.0f, true); }
    juce::Font getPopupMenuFont() override { return Rift::font (12.0f); }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (10, 1, box.getWidth() - 30, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    //--- pokretla ---
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float r  = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto  c  = b.getCentre();
        const float tw = juce::jmax (2.0f, r * 0.075f);
        const float arcR = r - tw * 0.5f;
        const float a  = startAngle + pos * (endAngle - startAngle);
        const bool  hot = s.isMouseOverOrDragging();
        const auto  acc = accent();

        juce::Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0x1fffffff));
        g.strokePath (track, juce::PathStrokeType (tw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // pokretla dwubiegunowe (Speed, Pitch, Pan, Tone) wypelniaja sie od srodka
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float from = bipolar ? startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle)
                                   : startAngle;
        juce::Path val;
        val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, a), juce::jmax (from, a), true);
        g.setColour (hot ? acc.brighter (0.25f) : acc);
        g.strokePath (val, juce::PathStrokeType (tw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float br = r - tw * 2.4f;
        g.setColour (Rift::raised.brighter (hot ? 0.07f : 0.0f));
        g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
        g.setColour (juce::Colour (0x1affffff));
        g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.0f);
        g.setColour (juce::Colour (0x0fffffff));
        g.drawEllipse (c.x - br * 0.62f, c.y - br * 0.62f, br * 1.24f, br * 1.24f, 1.0f);

        juce::Path p;
        p.addRoundedRectangle (-1.2f, -br * 0.88f, 2.4f, br * 0.42f, 1.2f);
        g.setColour (hot ? juce::Colours::white : Rift::text);
        g.fillPath (p, juce::AffineTransform::rotation (a).translated (c.x, c.y));
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos,
                           float minPos, float maxPos, juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style != juce::Slider::LinearHorizontal)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, sliderPos, minPos, maxPos, style, s);
            return;
        }
        const float cy = (float) y + (float) h * 0.5f;
        g.setColour (juce::Colour (0x1fffffff));
        g.fillRoundedRectangle ((float) x, cy - 2.0f, (float) w, 4.0f, 2.0f);
        g.setColour (accent());
        g.fillRoundedRectangle ((float) x, cy - 2.0f, sliderPos - (float) x, 4.0f, 2.0f);
        const bool hot = s.isMouseOverOrDragging();
        g.setColour (hot ? juce::Colours::white : Rift::text);
        g.fillRoundedRectangle (sliderPos - 4.0f, cy - 9.0f, 8.0f, 18.0f, 3.0f);
    }
};

//==============================================================================
//  Pokretlo: nazwa, wartosc (mono, bez ramki), podpowiedz w stopce po najechaniu
//==============================================================================
class Knob : public juce::Component
{
public:
    std::function<void (const juce::String&)> onHover;

    Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& id,
          const juce::String& name, const juce::String& hintText = {})
        : hint (hintText)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                    juce::MathConstants<float>::pi * 2.75f, true);
        if (auto* p = apvts.getParameter (id))
        {
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
            unit = p->getLabel();
        }
        slider.onValueChange = [this] { repaint (valueRect); };

        label.setText (name.toUpperCase(), juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (Rift::font (9.5f, true, 0.1f));
        label.setColour (juce::Label::textColourId, Rift::dim);
        label.setInterceptsMouseClicks (false, false);

        addAndMakeVisible (slider);
        addAndMakeVisible (label);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, slider);
        addMouseListener (this, true);
    }

    void resized() override
    {
        auto b = getLocalBounds();
        label.setBounds (b.removeFromBottom (13));
        valueRect = b.removeFromBottom (13);
        slider.setBounds (b);
    }

    void paint (juce::Graphics& g) override
    {
        g.setFont (Rift::mono (10.5f));
        g.setColour (slider.isMouseOverOrDragging() ? Rift::text : Rift::dim);
        g.drawText (valueText(), valueRect, juce::Justification::centred);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint (valueRect); if (onHover) onHover (hint); }
    void mouseExit  (const juce::MouseEvent&) override { repaint (valueRect); if (onHover) onHover ({}); }

private:
    juce::String valueText() const
    {
        const double iv = slider.getInterval();
        const int dec = iv >= 1.0 ? 0 : iv >= 0.1 ? 1 : iv >= 0.01 ? 2 : 3;
        auto s = juce::String (slider.getValue(), dec);
        if (unit.isNotEmpty()) s += " " + unit;
        return s;
    }

    juce::Slider slider;
    juce::Label  label;
    juce::String hint, unit;
    juce::Rectangle<int> valueRect;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
//  Edytor krzywej modulacji: punkty polaczone liniami (tak jak liczy to DSP)
//==============================================================================
class CurveEditor : public juce::Component, private juce::Timer
{
public:
    CurveEditor (GranularRiftAudioProcessor& p, int modIndex) : proc (p), m (modIndex)
    {
        depthParam = proc.apvts.getRawParameterValue ("mod" + juce::String (m + 1) + "Depth");
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const auto acc = Rift::heat (proc.vizIntensity.load());
        const bool live = depthParam->load() > 0.0f;

        g.setColour (Rift::bg);
        g.fillRoundedRectangle (b, 7.0f);
        g.setColour (Rift::edge);
        g.drawRoundedRectangle (b.reduced (0.5f), 7.0f, 1.0f);

        for (int k = 1; k < 4; ++k)
            g.fillRect (b.getX(), b.getY() + b.getHeight() * (float) k / 4.0f, b.getWidth(), 1.0f);
        for (int k = 1; k < 8; ++k)
            g.fillRect (b.getX() + b.getWidth() * (float) k / 8.0f, b.getY(), 1.0f, b.getHeight());

        const auto pad = b.reduced (0.0f, 8.0f);
        auto pt = [&] (int j) -> juce::Point<float>
        {
            const float v = proc.mods[m].curve[(size_t) (j % CurveMod::N)].load (std::memory_order_relaxed);
            return { pad.getX() + pad.getWidth() * (float) j / (float) CurveMod::N,
                     pad.getBottom() - pad.getHeight() * v };
        };

        juce::Path line, area;
        for (int j = 0; j <= CurveMod::N; ++j)
        {
            const auto p = pt (j);
            if (j == 0) { line.startNewSubPath (p); area.startNewSubPath (p.x, b.getBottom()); area.lineTo (p); }
            else        { line.lineTo (p); area.lineTo (p); }
        }
        area.lineTo (b.getRight(), b.getBottom());
        area.closeSubPath();

        g.setColour (live ? acc.withAlpha (0.16f) : juce::Colour (0x0dffffff));
        g.fillPath (area);
        g.setColour (live ? acc : juce::Colour (0x66ffffff));
        g.strokePath (line, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        for (int j = 0; j < CurveMod::N; ++j)
        {
            const auto p = pt (j);
            g.setColour (live ? acc : juce::Colour (0x88ffffff));
            g.fillEllipse (p.x - 2.0f, p.y - 2.0f, 4.0f, 4.0f);
        }

        // znacznik fazy
        const float ph = proc.mods[m].phaseViz.load (std::memory_order_relaxed);
        const float f = ph * (float) CurveMod::N;
        const int   i = juce::jmin (CurveMod::N - 1, (int) f);
        const auto  p0 = pt (i), p1 = pt (i + 1);
        const float y = p0.y + (p1.y - p0.y) * (f - (float) i);
        g.setColour (juce::Colour (0x55ffffff));
        g.fillRect (b.getX() + ph * b.getWidth() - 0.5f, b.getY(), 1.0f, b.getHeight());
        g.setColour (juce::Colours::white);
        g.fillEllipse (b.getX() + ph * b.getWidth() - 3.5f, y - 3.5f, 7.0f, 7.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override { last = -1; edit (e); }
    void mouseDrag (const juce::MouseEvent& e) override { edit (e); }

private:
    void edit (const juce::MouseEvent& e)
    {
        const float x = juce::jlimit (0.0f, 1.0f, (float) e.x / (float) getWidth());
        const float y = juce::jlimit (0.0f, 1.0f, 1.0f - ((float) e.y - 8.0f) / ((float) getHeight() - 16.0f));
        const int k = juce::jlimit (0, CurveMod::N - 1, (int) std::lround (x * (float) CurveMod::N)) % CurveMod::N;

        if (last >= 0 && std::abs (k - last) > 1)
            for (int j = juce::jmin (k, last); j <= juce::jmax (k, last); ++j) proc.setCurvePoint (m, j, y);
        else
            proc.setCurvePoint (m, k, y);
        last = k;
        repaint();
    }

    void timerCallback() override { repaint(); }

    GranularRiftAudioProcessor& proc;
    int m, last = -1;
    std::atomic<float>* depthParam = nullptr;
};

//==============================================================================
class ModPanel : public juce::Component
{
public:
    ModPanel (GranularRiftAudioProcessor& p, int index)
        : proc (p), m (index - 1), curve (p, index - 1),
          rate  (p.apvts, "mod" + juce::String (index) + "Rate",  "Rate",  "Speed of the curve in Hz, or in beats when Sync is on"),
          depth (p.apvts, "mod" + juce::String (index) + "Depth", "Depth", "How strongly the curve moves the target")
    {
        setupCombo (p.apvts, target, "mod" + juce::String (index) + "Target", targetAtt);
        setupCombo (p.apvts, sync,   "mod" + juce::String (index) + "Sync",   syncAtt);

        shapeBox.addItemList ({ "Sine", "Ramp", "Steps", "Random", "Pulse" }, 1);
        shapeBox.setTextWhenNothingSelected ("Curve shape");
        shapeBox.onChange = [this] { proc.setCurveShape (m, shapeBox.getSelectedItemIndex()); };

        addAndMakeVisible (curve);
        addAndMakeVisible (rate);
        addAndMakeVisible (depth);
        addAndMakeVisible (shapeBox);
    }

    void setHover (const std::function<void (const juce::String&)>& f) { rate.onHover = f; depth.onHover = f; }

    void resized() override
    {
        auto b = getLocalBounds();
        curve.setBounds (b.removeFromTop (96));
        b.removeFromTop (6);
        rate.setBounds  (b.removeFromLeft (78));
        depth.setBounds (b.removeFromLeft (78));
        b.reduce (8, 6);
        target.setBounds   (b.removeFromTop (28)); b.removeFromTop (6);
        sync.setBounds     (b.removeFromTop (28)); b.removeFromTop (6);
        shapeBox.setBounds (b.removeFromTop (28));
    }

private:
    void setupCombo (juce::AudioProcessorValueTreeState& apvts, juce::ComboBox& box, const juce::String& id,
                     std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& att)
    {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id)))
            box.addItemList (p->choices, 1);
        addAndMakeVisible (box);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id, box);
    }

    GranularRiftAudioProcessor& proc;
    int m;
    CurveEditor curve;
    Knob rate, depth;
    juce::ComboBox target, sync, shapeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> targetAtt, syncAtt;
};

//==============================================================================
//  Wizualizator + pad XY (X = Position, Y = Spray). Trzy tryby:
//     BURST - ziarna wystrzeliwuja czastki od srodka na zewnatrz (kat = pozycja w buforze)
//     HEAT  - warstwice "mapy ciepla", ktore wybrzuszaja sie tam, gdzie graja ziarna
//     ORBIT - luki na orbitach (promien = pitch)
//==============================================================================
class OrbitVisualizer : public juce::Component, private juce::Timer
{
public:
    explicit OrbitVisualizer (GranularRiftAudioProcessor& p) : proc (p)
    {
        lastMs = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (60);
    }

    void setMode (int m) { mode = juce::jlimit (0, 2, m); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const auto c = b.getCentre();
        const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 34.0f;
        const float twoPi = juce::MathConstants<float>::twoPi;
        const float inten = juce::jlimit (0.0f, 1.0f, proc.vizIntensity.load());
        const auto  acc = Rift::heat (inten);
        const float level = juce::jlimit (0.0f, 1.0f, juce::jmax (proc.vizOutL.load(), proc.vizOutR.load()));

        g.setColour (Rift::panel);
        g.fillRoundedRectangle (b, 12.0f);
        g.setGradientFill (juce::ColourGradient (Rift::raised.withAlpha (0.8f), c.x, c.y,
                                                 Rift::panel.withAlpha (0.0f), c.x + R * 1.5f, c.y, true));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (Rift::edge);
        g.drawRoundedRectangle (b.reduced (0.5f), 12.0f, 1.0f);

        // podzialka na obwodzie
        for (int i = 0; i < 72; ++i)
        {
            const float a = (float) i * twoPi / 72.0f - juce::MathConstants<float>::halfPi;
            const float r2 = R + (i % 6 == 0 ? 13.0f : 9.0f);
            g.setColour (i % 6 == 0 ? juce::Colour (0x40ffffff) : juce::Colour (0x18ffffff));
            g.drawLine (c.x + std::cos (a) * (R + 5.0f), c.y + std::sin (a) * (R + 5.0f),
                        c.x + std::cos (a) * r2,         c.y + std::sin (a) * r2, 1.0f);
        }

        if      (mode == 1) drawHeat  (g, c, R, inten, level);
        else if (mode == 2) drawOrbit (g, c, R, inten, level);
        else                drawBurst (g, c, R, inten, level);

        // pierscien z gradientem "heat" i poswiata
        juce::Path ring;
        ring.addEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);
        g.setColour (acc.withAlpha (0.10f + 0.10f * level));
        g.strokePath (ring, juce::PathStrokeType (7.0f));
        g.setGradientFill (juce::ColourGradient (Rift::heat (inten - 0.25f), c.x - R, c.y,
                                                 Rift::heat (inten + 0.25f), c.x + R, c.y, false));
        g.strokePath (ring, juce::PathStrokeType (1.6f));

        // glowica skanujaca
        const float sa = proc.vizScan.load() * twoPi - juce::MathConstants<float>::halfPi;
        g.setColour (Rift::text.withAlpha (0.55f));
        g.drawLine (c.x + std::cos (sa) * R * 0.20f, c.y + std::sin (sa) * R * 0.20f,
                    c.x + std::cos (sa) * R,         c.y + std::sin (sa) * R, 1.2f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (c.x + std::cos (sa) * R - 3.0f, c.y + std::sin (sa) * R - 3.0f, 6.0f, 6.0f);

        // pad XY: baza (obwodka) i wartosc po modulacji (kropka)
        const float hx = b.getX() + getNorm ("offset") * b.getWidth();
        const float hy = b.getBottom() - getNorm ("spray") * b.getHeight();
        float mx = hx;
        if (auto* po = proc.apvts.getParameter ("offset"))
            mx = b.getX() + po->convertTo0to1 (proc.vizEffOffsetMs.load()) * b.getWidth();
        const float my = b.getBottom() - juce::jlimit (0.0f, 1.0f, proc.vizEffSpray.load()) * b.getHeight();

        g.setColour (juce::Colour (0x10ffffff));
        g.drawLine (hx, b.getY() + 6.0f, hx, b.getBottom() - 6.0f);
        g.drawLine (b.getX() + 6.0f, hy, b.getRight() - 6.0f, hy);
        g.setColour (Rift::text.withAlpha (0.9f));
        g.drawEllipse (hx - 6.0f, hy - 6.0f, 12.0f, 12.0f, 1.5f);
        g.setColour (acc);
        g.fillEllipse (mx - 3.5f, my - 3.5f, 7.0f, 7.0f);

        // opisy osi i wybor trybu
        Rift::caps (g, "Position", getLocalBounds().withTrimmedBottom (9), Rift::dim, 9.5f,
                    juce::Justification::centredBottom);
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, 15.0f, b.getCentreY()));
        Rift::caps (g, "Spray", juce::Rectangle<int> (15 - 60, (int) b.getCentreY() - 8, 120, 16), Rift::dim, 9.5f,
                    juce::Justification::centred);
        g.restoreState();

        static const char* names[] { "Burst", "Heat", "Orbit" };
        for (int i = 0; i < 3; ++i)
        {
            const auto r = modeRect (i);
            Rift::caps (g, names[i], r, i == mode ? acc : Rift::faint, 9.5f, juce::Justification::centred);
            if (i == mode) { g.setColour (acc); g.fillRect (r.getX() + 8, r.getBottom() - 1, r.getWidth() - 16, 1); }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < 3; ++i)
            if (modeRect (i).contains (e.getPosition())) { mode = i; overMode = true; return; }
        overMode = false;
        for (auto* id : { "offset", "spray" })
            if (auto* p = proc.apvts.getParameter (id)) p->beginChangeGesture();
        setFromMouse (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! overMode) setFromMouse (e); }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (overMode) { overMode = false; return; }
        for (auto* id : { "offset", "spray" })
            if (auto* p = proc.apvts.getParameter (id)) p->endChangeGesture();
    }

private:
    struct Particle { float ang = 0, r = 0, speed = 0, len = 0, hue = 0; bool alive = false; };

    juce::Rectangle<int> modeRect (int i) const
    {
        return { getWidth() - 12 - (3 - i) * 52, 10, 52, 18 };
    }

    //--- BURST ---
    void drawBurst (juce::Graphics& g, juce::Point<float> c, float R, float inten, float level)
    {
        g.setColour (Rift::edge);
        for (float k : { 0.3f, 0.5f, 0.7f, 0.9f })
            g.drawEllipse (c.x - R * k, c.y - R * k, R * k * 2.0f, R * k * 2.0f, 1.0f);

        const float cr = R * (0.28f + 0.14f * inten);
        g.setGradientFill (juce::ColourGradient (Rift::heat (inten).withAlpha (0.10f + 0.34f * inten + level * 0.2f), c.x, c.y,
                                                 Rift::heat (inten).withAlpha (0.0f), c.x + cr, c.y, true));
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);

        for (auto& p : parts)
        {
            if (! p.alive) continue;
            const float fadeIn  = juce::jlimit (0.0f, 1.0f, (p.r - 0.10f) * 10.0f);
            const float fadeOut = juce::jlimit (0.0f, 1.0f, (1.0f - p.r) * 6.0f);
            const float a = fadeIn * fadeOut;
            const auto  col = Rift::heat (inten * 0.65f + p.hue * 0.35f).withAlpha (a);
            const float r1 = p.r * R, r0 = juce::jmax (0.10f * R, r1 - p.len * R);
            const float ca = std::cos (p.ang), sa = std::sin (p.ang);
            g.setColour (col.withMultipliedAlpha (0.55f));
            g.drawLine (c.x + ca * r0, c.y + sa * r0, c.x + ca * r1, c.y + sa * r1, 1.0f);
            g.setColour (col);
            const float s = 1.6f + 1.6f * p.hue;
            g.fillEllipse (c.x + ca * r1 - s * 0.5f, c.y + sa * r1 - s * 0.5f, s, s);
        }

        const float dr = R * (0.03f + 0.03f * level);
        g.setColour (Rift::heat (inten));
        g.fillEllipse (c.x - dr, c.y - dr, dr * 2.0f, dr * 2.0f);
    }

    //--- HEAT ---
    void drawHeat (juce::Graphics& g, juce::Point<float> c, float R, float inten, float level)
    {
        constexpr int N = 96;
        std::array<float, N> bump {};
        for (auto& v : proc.viz)
        {
            if (! v.active.load (std::memory_order_relaxed)) continue;
            const float life = std::sin (juce::MathConstants<float>::pi * v.age01.load (std::memory_order_relaxed));
            const float idx  = v.lag01.load (std::memory_order_relaxed) * (float) N;
            for (int k = -7; k <= 7; ++k)
            {
                const int bi = ((int) idx + k + N * 2) % N;
                bump[(size_t) bi] += 0.35f * life * 0.5f * (1.0f + std::cos (juce::MathConstants<float>::pi * (float) k / 8.0f));
            }
        }
        for (size_t i = 0; i < (size_t) N; ++i)
            bumpSmooth[i] += 0.18f * (juce::jmin (bump[i], 1.6f) - bumpSmooth[i]);

        const float t = (float) (juce::Time::getMillisecondCounterHiRes() * 0.001);
        constexpr int layers = 7;
        for (int k = 0; k < layers; ++k)
        {
            juce::Path p;
            const float base = R * (0.93f - 0.105f * (float) k) * (0.80f + 0.20f * (0.4f + 0.6f * inten));
            for (int i = 0; i <= N; ++i)
            {
                const int ii = i % N;
                const float th = juce::MathConstants<float>::twoPi * (float) ii / (float) N;
                const float wob = 0.50f * std::sin (3.0f * th + t * 0.55f + (float) k * 0.9f)
                                + 0.35f * std::sin (5.0f * th - t * 0.40f + (float) k * 1.7f)
                                + 0.25f * std::sin (2.0f * th + t * 0.30f);
                float r = base + R * (0.012f + 0.03f * level) * wob * (1.0f + 0.2f * (float) k)
                               + R * 0.15f * bumpSmooth[(size_t) ii] * (1.0f - 0.09f * (float) k);
                r = juce::jlimit (R * 0.05f, R * 0.985f, r);
                const float a = th - juce::MathConstants<float>::halfPi;
                const juce::Point<float> pt { c.x + std::cos (a) * r, c.y + std::sin (a) * r };
                if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
            }
            p.closeSubPath();
            const auto col = Rift::heat (inten * 0.6f + 0.4f * (float) k / (float) (layers - 1));
            g.setColour (col.withAlpha (0.10f + 0.72f * inten));
            g.fillPath (p);
            g.setColour (col.brighter (0.2f).withAlpha (0.30f));
            g.strokePath (p, juce::PathStrokeType (1.0f));
        }

        const float hole = R * (0.17f - 0.05f * inten);
        g.setColour (Rift::bg.withAlpha (0.96f));
        g.fillEllipse (c.x - hole, c.y - hole, hole * 2.0f, hole * 2.0f);
        const float dr = R * (0.03f + 0.03f * level);
        g.setColour (Rift::heat (inten + 0.2f));
        g.fillEllipse (c.x - dr, c.y - dr, dr * 2.0f, dr * 2.0f);
    }

    //--- ORBIT ---
    void drawOrbit (juce::Graphics& g, juce::Point<float> c, float R, float inten, float level)
    {
        g.setColour (Rift::edge);
        for (float k : { 0.3f, 0.5f, 0.7f, 0.9f })
            g.drawEllipse (c.x - R * k, c.y - R * k, R * k * 2.0f, R * k * 2.0f, 1.0f);

        const float cr = R * (0.30f + 0.12f * inten);
        g.setGradientFill (juce::ColourGradient (Rift::heat (inten).withAlpha (0.14f + 0.30f * inten + level * 0.2f), c.x, c.y,
                                                 Rift::heat (inten).withAlpha (0.0f), c.x + cr, c.y, true));
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);

        const float twoPi = juce::MathConstants<float>::twoPi;
        for (auto& v : proc.viz)
        {
            if (! v.active.load (std::memory_order_relaxed)) continue;
            const float lag01 = v.lag01.load (std::memory_order_relaxed);
            const float age   = v.age01.load (std::memory_order_relaxed);
            const float pitch = v.pitch.load (std::memory_order_relaxed);
            const float pan   = v.pan.load (std::memory_order_relaxed);

            const float life = std::sin (juce::MathConstants<float>::pi * age);
            const float rad  = juce::jmax (R * 0.12f, R * (0.52f + 0.36f * pitch) + pan * R * 0.08f);
            const float mid  = lag01 * twoPi;
            const float half = 0.015f + 0.11f * life;

            juce::Path arc;
            arc.addCentredArc (c.x, c.y, rad, rad, 0.0f, mid - half, mid + half, true);
            g.setColour (Rift::heat (inten + pitch * 0.25f).withAlpha (juce::jlimit (0.0f, 1.0f, life)));
            g.strokePath (arc, juce::PathStrokeType (1.5f + 3.0f * (1.0f - age), juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }

        const float dr = R * (0.035f + 0.03f * level);
        g.setColour (Rift::heat (inten));
        g.fillEllipse (c.x - dr, c.y - dr, dr * 2.0f, dr * 2.0f);
    }

    //--- czastki ---
    void updateParticles (float dt)
    {
        const float halfPi = juce::MathConstants<float>::halfPi, twoPi = juce::MathConstants<float>::twoPi;
        for (size_t i = 0; i < proc.viz.size(); ++i)
        {
            const bool act = proc.viz[i].active.load (std::memory_order_relaxed);
            const float age = proc.viz[i].age01.load (std::memory_order_relaxed);
            const bool fresh = act && (! wasActive[i] || age + 0.3f < lastAge[i]);
            if (fresh)
            {
                const float lag01 = proc.viz[i].lag01.load (std::memory_order_relaxed);
                const float pitch = proc.viz[i].pitch.load (std::memory_order_relaxed);
                const int n = 3 + rng.nextInt (3);
                for (int k = 0; k < n; ++k)
                {
                    auto& p = parts[nextPart];
                    nextPart = (nextPart + 1) % parts.size();
                    p.alive = true;
                    p.ang   = lag01 * twoPi - halfPi + (rng.nextFloat() - 0.5f) * 0.14f;
                    p.r     = 0.12f;
                    p.speed = (0.30f + rng.nextFloat() * 0.75f) * (1.0f + 0.5f * pitch);
                    p.len   = 0.03f + 0.07f * p.speed;
                    p.hue   = rng.nextFloat();
                }
            }
            wasActive[i] = act;
            lastAge[i]   = age;
        }
        for (auto& p : parts)
            if (p.alive) { p.r += p.speed * dt; if (p.r > 1.03f) p.alive = false; }
    }

    float getNorm (const char* id) const
    {
        auto* p = proc.apvts.getParameter (id);
        return p != nullptr ? p->getValue() : 0.0f;
    }

    void setFromMouse (const juce::MouseEvent& e)
    {
        const float x = juce::jlimit (0.0f, 1.0f, (float) e.x / (float) getWidth());
        const float y = juce::jlimit (0.0f, 1.0f, 1.0f - (float) e.y / (float) getHeight());
        if (auto* p = proc.apvts.getParameter ("offset")) p->setValueNotifyingHost (x);
        if (auto* p = proc.apvts.getParameter ("spray"))  p->setValueNotifyingHost (y);
    }

    void timerCallback() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const float dt = juce::jlimit (0.0f, 0.1f, (float) ((now - lastMs) * 0.001));
        lastMs = now;
        updateParticles (dt);
        repaint();
    }

    GranularRiftAudioProcessor& proc;
    int  mode = 0;
    bool overMode = false;
    double lastMs = 0.0;
    juce::Random rng;
    std::array<Particle, 640> parts;
    size_t nextPart = 0;
    std::array<bool, GranularEngine::maxGrains>  wasActive {};
    std::array<float, GranularEngine::maxGrains> lastAge {};
    std::array<float, 96> bumpSmooth {};
};

//==============================================================================
//  Pasek bufora: ostatnie 4 s materialu (prawa strona = "teraz")
//==============================================================================
class BufferStrip : public juce::Component, private juce::Timer
{
public:
    explicit BufferStrip (GranularRiftAudioProcessor& p) : proc (p) { startTimerHz (30); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const auto acc = Rift::heat (proc.vizIntensity.load());

        g.setColour (Rift::bg);
        g.fillRoundedRectangle (b, 7.0f);
        g.setColour (Rift::edge);
        g.drawRoundedRectangle (b.reduced (0.5f), 7.0f, 1.0f);
        for (int k = 1; k < 8; ++k)
            g.fillRect (b.getX() + b.getWidth() * (float) k / 8.0f, b.getY() + 14.0f, 1.0f, b.getHeight() - 28.0f);

        const float total = GranularEngine::vizSeconds;
        const float offS  = proc.vizEffOffsetMs.load() * 0.001f;
        const float xHi = b.getX() + (1.0f - juce::jlimit (0.0f, 1.0f, offS / total)) * b.getWidth();
        const float xLo = b.getX() + (1.0f - juce::jlimit (0.0f, 1.0f, (offS + GranularEngine::scanRangeMs * 0.001f) / total)) * b.getWidth();
        g.setColour (acc.withAlpha (0.10f));
        g.fillRect (xLo, b.getY(), xHi - xLo, b.getHeight());
        g.setColour (acc.withAlpha (0.4f));
        g.fillRect (xLo, b.getY(), 1.0f, b.getHeight());
        g.fillRect (xHi - 1.0f, b.getY(), 1.0f, b.getHeight());

        for (auto& v : proc.viz)
        {
            if (! v.active.load (std::memory_order_relaxed)) continue;
            const float x = b.getX() + (1.0f - v.lag01.load (std::memory_order_relaxed)) * b.getWidth();
            const float life = std::sin (juce::MathConstants<float>::pi * v.age01.load (std::memory_order_relaxed));
            g.setColour (acc.withAlpha (juce::jlimit (0.0f, 1.0f, life) * 0.85f));
            g.fillRect (x - 1.0f, b.getCentreY() - b.getHeight() * 0.26f, 2.0f, b.getHeight() * 0.52f);
        }

        const float sx = b.getX() + (1.0f - juce::jlimit (0.0f, 1.0f, proc.vizScan.load())) * b.getWidth();
        g.setColour (Rift::text);
        g.fillRect (sx - 0.75f, b.getY(), 1.5f, b.getHeight());

        Rift::caps (g, "-4 s", getLocalBounds().reduced (8, 3), Rift::faint, 9.0f, juce::Justification::topLeft);
        Rift::caps (g, "now", getLocalBounds().reduced (8, 3), Rift::faint, 9.0f, juce::Justification::topRight);
    }

private:
    void timerCallback() override { repaint(); }
    GranularRiftAudioProcessor& proc;
};

//==============================================================================
class MeterBar : public juce::Component, private juce::Timer
{
public:
    MeterBar (const std::atomic<float>& levelSrc, const std::atomic<float>& intensitySrc)
        : level (levelSrc), intensity (intensitySrc) { startTimerHz (30); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0x14ffffff));
        g.fillRoundedRectangle (b, 2.0f);

        const float db = juce::Decibels::gainToDecibels (level.load(), -60.0f);
        const float n  = juce::jlimit (0.0f, 1.0f, juce::jmap (db, -60.0f, 0.0f, 0.0f, 1.0f));
        g.setColour (Rift::heat (intensity.load()));
        g.fillRoundedRectangle (b.withTrimmedTop (b.getHeight() * (1.0f - n)), 2.0f);
        for (int k = 1; k < 6; ++k)   // podzialka co 10 dB
        {
            g.setColour (Rift::panel);
            g.fillRect (b.getX(), b.getY() + b.getHeight() * (float) k / 6.0f, b.getWidth(), 1.0f);
        }
    }

private:
    void timerCallback() override { repaint(); }
    const std::atomic<float>& level;
    const std::atomic<float>& intensity;
};

//==============================================================================
class GranularRiftAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GranularRiftAudioProcessorEditor (GranularRiftAudioProcessor&);
    ~GranularRiftAudioProcessorEditor() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void setVizMode (int m) { visualizer.setMode (m); }

private:
    static constexpr int baseW = 1280, baseH = 720;

    // staly uklad 1280x720 - skalowany transformacja wraz z oknem
    struct Content : public juce::Component
    {
        explicit Content (GranularRiftAudioProcessorEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintContent (g); }
        void resized() override { ed.layoutContent(); }
        GranularRiftAudioProcessorEditor& ed;
    };

    void paintContent (juce::Graphics&);
    void layoutContent();
    void timerCallback() override;
    void stepPreset (int delta);

    GranularRiftAudioProcessor& proc;
    RiftLookAndFeel laf;
    juce::ComponentBoundsConstrainer constrainer;

    Content content { *this };
    OrbitVisualizer visualizer;
    BufferStrip bufferStrip;

    std::vector<std::unique_ptr<Knob>> grainKnobs, delayKnobs, macroKnobs;
    std::unique_ptr<Knob> outKnob;
    ModPanel mod1, mod2;
    juce::Slider masterSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterAtt;
    MeterBar meterL, meterR;

    juce::ComboBox presetBox, scaleBox, rootBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> scaleAtt, rootAtt;
    juce::TextButton prevButton { "<" }, nextButton { ">" };
    juce::TextButton randButton { "Random" };
    juce::TextButton freezeButton { "Freeze" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAtt;

    juce::Rectangle<int> grainRect, bufferRect, delayRect, mod1Rect, mod2Rect, macroRect, footerRect,
                         scaleLabelRect, rootLabelRect, masterLabelRect;
    juce::String hintText;
    float lastIntensity = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GranularRiftAudioProcessorEditor)
};
