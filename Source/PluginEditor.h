#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
//  Granular Rift – interfejs (oryginalny projekt)
//
//  Zasady:
//   * grafitowe tło, jeden akcent "heat": im silniejszy efekt, tym cieplejszy
//     kolor (żółty -> pomarańczowy -> gorący pomarańcz),
//   * cienkie, półprzezroczyste obramowania zamiast cieni,
//   * etykiety wersalikami z rozstrzeleniem, liczby czcionką monospace,
//   * siatka odstępów 4/8 px.
//==============================================================================
namespace Rift
{
    const juce::Colour bg     { 0xff0c0d10 };
    const juce::Colour panel  { 0xff13151a };
    const juce::Colour raised { 0xff1a1d23 };
    const juce::Colour edge   { 0x1affffff };   // 1px, ~10% bieli
    const juce::Colour text   { 0xffd6d9de };
    const juce::Colour dim    { 0xff8b919c };

    // 0 = słaby efekt (żółty), 1 = mocny efekt (gorący pomarańcz)
    inline juce::Colour heat (float t)
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        const juce::Colour yellow { 0xfff6c945 }, orange { 0xfff28a1e }, hot { 0xffe8461f };
        return t < 0.5f ? yellow.interpolatedWith (orange, t * 2.0f)
                        : orange.interpolatedWith (hot, (t - 0.5f) * 2.0f);
    }

    inline juce::Font font (float size, bool bold = false, float kerning = 0.0f)
    {
        juce::Font f (juce::FontOptions ("Inter", size, bold ? juce::Font::bold : juce::Font::plain));
        return kerning > 0.0f ? f.withExtraKerningFactor (kerning) : f;
    }

    inline juce::Font mono (float size)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::plain));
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
        setDefaultSansSerifTypefaceName ("Inter");   // jeśli brak fontu, JUCE użyje domyślnego
        setColour (juce::Slider::textBoxTextColourId,       Rift::dim);
        setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::backgroundColourId,      Rift::raised);
        setColour (juce::ComboBox::textColourId,            Rift::text);
        setColour (juce::ComboBox::outlineColourId,         Rift::edge);
        setColour (juce::ComboBox::arrowColourId,           Rift::dim);
        setColour (juce::PopupMenu::backgroundColourId,     Rift::raised);
        setColour (juce::PopupMenu::textColourId,           Rift::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Rift::edge.withAlpha (0.18f));
        setColour (juce::TextButton::buttonColourId,        Rift::raised);
        setColour (juce::TextButton::textColourOffId,       Rift::text);
        setColour (juce::TextButton::textColourOnId,        Rift::bg);
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (Rift::mono (11.0f));
        l->setJustificationType (juce::Justification::centred);
        return l;
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return Rift::font (12.5f, true); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float r  = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto  c  = b.getCentre();
        const float tw = juce::jmax (2.5f, r * 0.07f);
        const float a  = startAngle + pos * (endAngle - startAngle);
        const auto  acc = accent();

        juce::Path track;
        track.addCentredArc (c.x, c.y, r - tw, r - tw, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0x22ffffff));
        g.strokePath (track, juce::PathStrokeType (tw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // pokrętła dwubiegunowe (Speed, Pitch, Pan, Tone) wypełniają się od środka
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float from = bipolar ? startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle)
                                   : startAngle;
        juce::Path val;
        val.addCentredArc (c.x, c.y, r - tw, r - tw, 0.0f, juce::jmin (from, a), juce::jmax (from, a), true);
        g.setColour (acc);
        g.strokePath (val, juce::PathStrokeType (tw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float br = r - tw * 2.6f;
        g.setColour (Rift::raised);
        g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
        g.setColour (Rift::edge);
        g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.0f);

        juce::Path p;
        p.addRoundedRectangle (-1.1f, -br * 0.92f, 2.2f, br * 0.5f, 1.0f);
        g.setColour (Rift::text);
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
        g.setColour (juce::Colour (0x22ffffff));
        g.fillRoundedRectangle ((float) x, cy - 2.0f, (float) w, 4.0f, 2.0f);
        g.setColour (accent());
        g.fillRoundedRectangle ((float) x, cy - 2.0f, sliderPos - (float) x, 4.0f, 2.0f);
        g.setColour (Rift::text);
        g.fillRoundedRectangle (sliderPos - 4.0f, cy - 10.0f, 8.0f, 20.0f, 3.0f);
        g.setColour (Rift::bg);
        g.drawRoundedRectangle (sliderPos - 4.0f, cy - 10.0f, 8.0f, 20.0f, 3.0f, 1.0f);
    }
};

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, const juce::String& name)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 14);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                    juce::MathConstants<float>::pi * 2.75f, true);
        if (auto* p = apvts.getParameter (id))
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));

        label.setText (name.toUpperCase(), juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (Rift::font (10.0f, true, 0.08f));
        label.setColour (juce::Label::textColourId, Rift::dim);

        addAndMakeVisible (slider);
        addAndMakeVisible (label);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, slider);
    }

    void resized() override
    {
        auto b = getLocalBounds();
        label.setBounds (b.removeFromBottom (16));
        slider.setBounds (b);
    }

private:
    juce::Slider slider;
    juce::Label  label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
//  Edytor krzywej modulacji (32 słupki, rysowanie myszką/palcem, znacznik fazy)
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

        g.setColour (Rift::raised);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (Rift::edge);
        g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);

        for (int k = 1; k < 4; ++k)   // delikatna siatka
            g.fillRect (b.getX(), b.getY() + b.getHeight() * (float) k / 4.0f, b.getWidth(), 1.0f);

        const bool live = depthParam->load() > 0.0f;
        const float bw = b.getWidth() / (float) CurveMod::N;
        for (int j = 0; j < CurveMod::N; ++j)
        {
            const float v = proc.mods[m].curve[(size_t) j].load (std::memory_order_relaxed);
            const float x = b.getX() + (float) j * bw + 1.0f, hgt = b.getHeight() * v;
            g.setColour (live ? acc.withAlpha (0.45f) : juce::Colour (0x33ffffff));
            g.fillRect (x, b.getBottom() - hgt, bw - 2.0f, hgt);
            g.setColour (live ? acc : juce::Colour (0x55ffffff));
            g.fillRect (x, b.getBottom() - hgt, bw - 2.0f, 2.0f);
        }

        g.setColour (Rift::text);
        g.fillRect (b.getX() + proc.mods[m].phaseViz.load (std::memory_order_relaxed) * b.getWidth() - 0.75f,
                    b.getY(), 1.5f, b.getHeight());
    }

    void mouseDown (const juce::MouseEvent& e) override { last = -1; edit (e); }
    void mouseDrag (const juce::MouseEvent& e) override { edit (e); }

private:
    void edit (const juce::MouseEvent& e)
    {
        const float x = juce::jlimit (0.0f, 0.999f, (float) e.x / (float) getWidth());
        const float y = juce::jlimit (0.0f, 1.0f, 1.0f - (float) e.y / (float) getHeight());
        const int k = (int) (x * (float) CurveMod::N);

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
          rate  (p.apvts, "mod" + juce::String (index) + "Rate",  "Rate"),
          depth (p.apvts, "mod" + juce::String (index) + "Depth", "Depth")
    {
        setupCombo (p.apvts, target, "mod" + juce::String (index) + "Target", targetAtt);
        setupCombo (p.apvts, sync,   "mod" + juce::String (index) + "Sync",   syncAtt);

        shapeBox.addItemList ({ "Sine", "Ramp", "Steps", "Random", "Pulse" }, 1);
        shapeBox.setTextWhenNothingSelected ("Kształt krzywej");
        shapeBox.onChange = [this] { proc.setCurveShape (m, shapeBox.getSelectedItemIndex()); };

        addAndMakeVisible (curve);
        addAndMakeVisible (rate);
        addAndMakeVisible (depth);
        addAndMakeVisible (shapeBox);
    }

    void resized() override
    {
        auto b = getLocalBounds();
        curve.setBounds (b.removeFromTop (88));
        b.removeFromTop (4);
        rate.setBounds  (b.removeFromLeft (80));
        depth.setBounds (b.removeFromLeft (80));
        b.reduce (8, 8);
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
//  "Orbita" – oryginalny wizualizator ziaren:
//     kąt łuku     = pozycja w buforze,
//     promień orbity = pitch (+ rozrzut panoramy),
//     długość łuku = faza życia ziarna, kolor = heat (siła efektu i pitch).
//  Całość jest też padem XY: X = Position, Y = Spray.
//==============================================================================
class OrbitVisualizer : public juce::Component, private juce::Timer
{
public:
    explicit OrbitVisualizer (GranularRiftAudioProcessor& p) : proc (p) { startTimerHz (60); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const auto c = b.getCentre();
        const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 26.0f;
        const float twoPi = juce::MathConstants<float>::twoPi;
        const float inten = proc.vizIntensity.load();
        const auto  acc = Rift::heat (inten);
        const float level = juce::jlimit (0.0f, 1.0f, juce::jmax (proc.vizOutL.load(), proc.vizOutR.load()));

        g.setColour (Rift::panel);
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (Rift::edge);
        g.drawRoundedRectangle (b.reduced (0.5f), 12.0f, 1.0f);

        // podziałka na obwodzie
        for (int i = 0; i < 72; ++i)
        {
            const float a = (float) i * twoPi / 72.0f - juce::MathConstants<float>::halfPi;
            const float r2 = R + (i % 6 == 0 ? 12.0f : 8.0f);
            g.setColour (i % 6 == 0 ? juce::Colour (0x40ffffff) : juce::Colour (0x1affffff));
            g.drawLine (c.x + std::cos (a) * (R + 4.0f), c.y + std::sin (a) * (R + 4.0f),
                        c.x + std::cos (a) * r2,         c.y + std::sin (a) * r2, 1.0f);
        }

        // orbity
        g.setColour (Rift::edge);
        for (float k : { 0.3f, 0.5f, 0.7f, 0.9f })
            g.drawEllipse (c.x - R * k, c.y - R * k, R * k * 2.0f, R * k * 2.0f, 1.0f);

        // jądro: poświata rośnie z siłą efektu
        const float cr = R * (0.30f + 0.12f * inten);
        g.setGradientFill (juce::ColourGradient (acc.withAlpha (0.14f + 0.30f * inten + level * 0.2f), c.x, c.y,
                                                 acc.withAlpha (0.0f), c.x + cr, c.y, true));
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
        const float dr = R * (0.035f + 0.03f * level);
        g.setColour (acc);
        g.fillEllipse (c.x - dr, c.y - dr, dr * 2.0f, dr * 2.0f);

        // głowica skanująca
        const float sa = proc.vizScan.load() * twoPi - juce::MathConstants<float>::halfPi;
        g.setColour (Rift::text.withAlpha (0.5f));
        g.drawLine (c.x + std::cos (sa) * R * 0.12f, c.y + std::sin (sa) * R * 0.12f,
                    c.x + std::cos (sa) * R,         c.y + std::sin (sa) * R, 1.2f);

        // ziarna jako łuki na orbitach
        for (auto& v : proc.viz)
        {
            if (! v.active.load (std::memory_order_relaxed)) continue;

            const float lag01 = v.lag01.load (std::memory_order_relaxed);
            const float age   = v.age01.load (std::memory_order_relaxed);
            const float pitch = v.pitch.load (std::memory_order_relaxed);   // -1..1
            const float pan   = v.pan.load (std::memory_order_relaxed);

            const float life = std::sin (juce::MathConstants<float>::pi * age);
            const float rad  = juce::jmax (R * 0.12f, R * (0.52f + 0.36f * pitch) + pan * R * 0.08f);
            const float mid  = lag01 * twoPi;                                  // od godziny 12, zgodnie z zegarem
            const float half = 0.015f + 0.11f * life;

            juce::Path arc;
            arc.addCentredArc (c.x, c.y, rad, rad, 0.0f, mid - half, mid + half, true);
            g.setColour (Rift::heat (inten + pitch * 0.25f).withAlpha (juce::jlimit (0.0f, 1.0f, life)));
            g.strokePath (arc, juce::PathStrokeType (1.5f + 3.0f * (1.0f - age), juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }

        // pad XY: baza (obwódka) i wartość po modulacji (kropka)
        const float hx = b.getX() + getNorm ("offset") * b.getWidth();
        const float hy = b.getBottom() - getNorm ("spray") * b.getHeight();
        float mx = hx;
        if (auto* po = proc.apvts.getParameter ("offset"))
            mx = b.getX() + po->convertTo0to1 (proc.vizEffOffsetMs.load()) * b.getWidth();
        const float my = b.getBottom() - juce::jlimit (0.0f, 1.0f, proc.vizEffSpray.load()) * b.getHeight();

        g.setColour (juce::Colour (0x12ffffff));
        g.drawLine (hx, b.getY(), hx, b.getBottom());
        g.drawLine (b.getX(), hy, b.getRight(), hy);
        g.setColour (Rift::text.withAlpha (0.9f));
        g.drawEllipse (hx - 6.0f, hy - 6.0f, 12.0f, 12.0f, 1.5f);
        g.setColour (acc);
        g.fillEllipse (mx - 3.5f, my - 3.5f, 7.0f, 7.0f);

        // opisy osi
        Rift::caps (g, "Position", getLocalBounds().withTrimmedBottom (8), Rift::dim, 10.0f,
                    juce::Justification::centredBottom);
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, 14.0f, b.getCentreY()));
        Rift::caps (g, "Spray", juce::Rectangle<int> (14 - 60, (int) b.getCentreY() - 8, 120, 16), Rift::dim, 10.0f,
                    juce::Justification::centred);
        g.restoreState();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (auto* id : { "offset", "spray" })
            if (auto* p = proc.apvts.getParameter (id)) p->beginChangeGesture();
        setFromMouse (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { setFromMouse (e); }
    void mouseUp (const juce::MouseEvent&) override
    {
        for (auto* id : { "offset", "spray" })
            if (auto* p = proc.apvts.getParameter (id)) p->endChangeGesture();
    }

private:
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

    void timerCallback() override { repaint(); }

    GranularRiftAudioProcessor& proc;
};

//==============================================================================
//  Pasek bufora: ostatnie 4 s materiału (prawa strona = "teraz"),
//  okno skanowania, głowica i ziarna w czasie rzeczywistym.
//==============================================================================
class BufferStrip : public juce::Component, private juce::Timer
{
public:
    explicit BufferStrip (GranularRiftAudioProcessor& p) : proc (p) { startTimerHz (30); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const auto acc = Rift::heat (proc.vizIntensity.load());

        g.setColour (Rift::raised);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (Rift::edge);
        g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);

        const float total = GranularEngine::vizSeconds;
        const float offS  = proc.vizEffOffsetMs.load() * 0.001f;
        const float xHi = b.getX() + (1.0f - juce::jlimit (0.0f, 1.0f, offS / total)) * b.getWidth();
        const float xLo = b.getX() + (1.0f - juce::jlimit (0.0f, 1.0f, (offS + GranularEngine::scanRangeMs * 0.001f) / total)) * b.getWidth();
        g.setColour (acc.withAlpha (0.10f));
        g.fillRect (xLo, b.getY(), xHi - xLo, b.getHeight());
        g.setColour (acc.withAlpha (0.35f));
        g.fillRect (xLo, b.getY(), 1.0f, b.getHeight());
        g.fillRect (xHi - 1.0f, b.getY(), 1.0f, b.getHeight());

        for (auto& v : proc.viz)
        {
            if (! v.active.load (std::memory_order_relaxed)) continue;
            const float x = b.getX() + (1.0f - v.lag01.load (std::memory_order_relaxed)) * b.getWidth();
            const float life = std::sin (juce::MathConstants<float>::pi * v.age01.load (std::memory_order_relaxed));
            g.setColour (acc.withAlpha (juce::jlimit (0.0f, 1.0f, life) * 0.8f));
            g.fillRect (x - 1.0f, b.getCentreY() - b.getHeight() * 0.28f, 2.0f, b.getHeight() * 0.56f);
        }

        const float sx = b.getX() + (1.0f - juce::jlimit (0.0f, 1.0f, proc.vizScan.load())) * b.getWidth();
        g.setColour (Rift::text);
        g.fillRect (sx - 0.75f, b.getY(), 1.5f, b.getHeight());

        Rift::caps (g, "-4 s", getLocalBounds().reduced (8, 4), Rift::dim, 9.0f, juce::Justification::topLeft);
        Rift::caps (g, "teraz", getLocalBounds().reduced (8, 4), Rift::dim, 9.0f, juce::Justification::topRight);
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
        g.setColour (juce::Colour (0x1affffff));
        g.fillRoundedRectangle (b, 2.0f);

        const float db = juce::Decibels::gainToDecibels (level.load(), -60.0f);
        const float n  = juce::jlimit (0.0f, 1.0f, juce::jmap (db, -60.0f, 0.0f, 0.0f, 1.0f));
        g.setColour (Rift::heat (intensity.load()));
        g.fillRoundedRectangle (b.withTrimmedTop (b.getHeight() * (1.0f - n)), 2.0f);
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

private:
    void timerCallback() override;

    GranularRiftAudioProcessor& proc;
    RiftLookAndFeel laf;
    OrbitVisualizer visualizer;
    BufferStrip bufferStrip;

    std::vector<std::unique_ptr<Knob>> grainKnobs, delayKnobs, macroKnobs;
    ModPanel mod1, mod2;
    juce::Slider masterSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterAtt;
    MeterBar meterL, meterR;

    juce::ComboBox presetBox;
    juce::TextButton randButton { "LOSUJ" };
    juce::TextButton freezeButton { "FREEZE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAtt;

    juce::Rectangle<int> grainRect, bufferRect, delayRect, mod1Rect, mod2Rect, macroRect;
    float lastIntensity = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GranularRiftAudioProcessorEditor)
};
