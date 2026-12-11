#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
//  Parametry (automatyzowalne w FL Studio)
//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout GranularRiftAudioProcessor::createLayout()
{
    using Range = juce::NormalisableRange<float>;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addF = [&] (const juce::String& id, const juce::String& name, Range r, float def, const juce::String& unit = {})
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, r, def,
            juce::AudioParameterFloatAttributes().withLabel (unit)));
    };

    // --- Grain ---
    addF ("speed",   "Speed",      Range (-2.0f, 2.0f, 0.001f),         1.0f);
    addF ("offset",  "Position",   Range (0.0f, 2000.0f, 0.1f, 0.6f),   300.0f, "ms");
    addF ("density", "Density",    Range (0.5f, 120.0f, 0.01f, 0.45f),  20.0f,  "/s");
    addF ("size",    "Size",       Range (5.0f, 500.0f, 0.1f, 0.45f),   120.0f, "ms");
    addF ("pitch",   "Pitch",      Range (-24.0f, 24.0f, 0.01f),        0.0f,   "st");
    addF ("pan",     "Pan",        Range (-1.0f, 1.0f, 0.001f),         0.0f);
    addF ("spread",  "Spread",     Range (0.0f, 1.0f, 0.001f),          0.5f);
    addF ("spray",   "Spray",      Range (0.0f, 1.0f, 0.001f),          0.2f);
    addF ("shape",   "Shape",      Range (0.0f, 1.0f, 0.001f),          0.0f);
    addF ("retrig",  "Retrigger",  Range (0.0f, 1.0f, 0.001f),          0.5f);
    addF ("reverse", "Reverse",    Range (0.0f, 1.0f, 0.001f),          0.0f);
    addF ("scatter", "Scatter",    Range (0.0f, 12.0f, 0.01f),          0.0f,   "st");
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "scale", 1 }, "Scale",
        juce::StringArray { "Off", "Major", "Minor", "Penta", "Fifths" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "root", 1 }, "Root",
        juce::StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "freeze", 1 }, "Freeze", false));

    // --- Grain Delay ---
    addF ("dlyTime", "Delay Time", Range (1.0f, 1500.0f, 0.1f, 0.4f),    250.0f, "ms");
    addF ("dlyFb",   "Delay Fdbk", Range (0.0f, 0.95f, 0.001f),          0.4f);
    addF ("dlyTone", "Delay Tone", Range (200.0f, 18000.0f, 1.0f, 0.3f), 6000.0f, "Hz");
    addF ("dlyMix",  "Delay Mix",  Range (0.0f, 1.0f, 0.001f),           0.0f);

    // --- Modulacja: 2 x krzywa rysowana w GUI ---
    for (int i = 1; i <= 2; ++i)
    {
        const auto n = juce::String (i);
        addF ("mod" + n + "Rate",  "Mod" + n + " Rate",  Range (0.02f, 8.0f, 0.001f, 0.4f), i == 1 ? 0.25f : 0.6f, "Hz");
        addF ("mod" + n + "Depth", "Mod" + n + " Depth", Range (0.0f, 1.0f, 0.001f), 0.0f);
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { "mod" + n + "Target", 1 }, "Mod" + n + " Target",
            juce::StringArray { "Off", "Speed", "Position", "Density", "Size", "Pitch", "Spray",
                                "Spread", "Space", "Delay Mix", "Tone", "Deep FX" },
            i == 1 ? 2 : 6));
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { "mod" + n + "Sync", 1 }, "Mod" + n + " Sync",
            juce::StringArray { "Hz", "1 beat", "2 beats", "1 bar", "2 bars", "4 bars" }, 0));
    }

    // --- Makro / wyjście ---
    addF ("granMix", "Granulation", Range (0.0f, 1.0f, 0.001f),  1.0f);
    addF ("space",   "Space",       Range (0.0f, 1.0f, 0.001f),  0.25f);
    addF ("deep",    "Deep FX",     Range (0.0f, 1.0f, 0.001f),  0.0f);
    addF ("tone",    "Tone",        Range (-1.0f, 1.0f, 0.001f), 0.0f);
    addF ("master",  "Master Mix",  Range (0.0f, 1.0f, 0.001f),  1.0f);
    addF ("outGain", "Output",      Range (-24.0f, 12.0f, 0.1f), 0.0f, "dB");

    return layout;
}

//==============================================================================
GranularRiftAudioProcessor::GranularRiftAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto g = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };

    pSpeed = g ("speed");   pOffset = g ("offset"); pDensity = g ("density"); pSize = g ("size");
    pPitch = g ("pitch");   pPan = g ("pan");       pSpread = g ("spread");   pSpray = g ("spray");
    pShape = g ("shape");   pRetrig = g ("retrig"); pFreeze = g ("freeze");
    pReverse = g ("reverse"); pScatter = g ("scatter"); pScale = g ("scale"); pRoot = g ("root");
    pOutGain = g ("outGain");
    pDlyTime = g ("dlyTime"); pDlyFb = g ("dlyFb"); pDlyTone = g ("dlyTone"); pDlyMix = g ("dlyMix");
    pGranMix = g ("granMix"); pSpace = g ("space"); pDeep = g ("deep"); pTone = g ("tone"); pMaster = g ("master");

    for (int i = 0; i < 2; ++i)
    {
        const auto n = juce::String (i + 1);
        pModRate[i]   = g ("mod" + n + "Rate");
        pModDepth[i]  = g ("mod" + n + "Depth");
        pModTarget[i] = g ("mod" + n + "Target");
        pModSync[i]   = g ("mod" + n + "Sync");
    }
}

bool GranularRiftAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

void GranularRiftAudioProcessor::prepareToPlay (double sr, int)
{
    currentSR = sr;
    engine.prepare (sr);
    delay.prepare (sr);
    reverb.setSampleRate (sr);
    reverb.reset();

    juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxSub, 2 };
    toneLP.prepare (spec); toneLP.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    toneHP.prepare (spec); toneHP.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    toneLP.setCutoffFrequency (20000.0f);
    toneHP.setCutoffFrequency (20.0f);

    granMixSm.reset (sr, 0.03); granMixSm.setCurrentAndTargetValue (pGranMix->load());
    masterSm.reset  (sr, 0.03); masterSm.setCurrentAndTargetValue  (pMaster->load());
    outGainSm.reset (sr, 0.03); outGainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOutGain->load()));
}

//==============================================================================
//  Modulacja: wartości efektywne = baza + krzywa * depth * zakres
//==============================================================================
namespace
{
    struct Eff
    {
        GrainParams g;
        float dlyMix = 0.0f, space = 0.0f, tone = 0.0f, deep = 0.0f;
    };

    void applyMod (Eff& e, int target, float v)   // v w zakresie -1..1
    {
        auto add = [v] (float& x, float lo, float hi)
        {
            x = juce::jlimit (lo, hi, x + v * (hi - lo) * 0.5f);
        };

        switch (target)
        {
            case 1:  add (e.g.speed,      -2.0f, 2.0f);    break;
            case 2:  add (e.g.offsetMs,    0.0f, 2000.0f); break;
            case 3:  add (e.g.density,     0.5f, 120.0f);  break;
            case 4:  add (e.g.sizeMs,      5.0f, 500.0f);  break;
            case 5:  add (e.g.pitchSemi, -24.0f, 24.0f);   break;
            case 6:  add (e.g.spray,       0.0f, 1.0f);    break;
            case 7:  add (e.g.panSpread,   0.0f, 1.0f);    break;
            case 8:  add (e.space,         0.0f, 1.0f);    break;
            case 9:  add (e.dlyMix,        0.0f, 1.0f);    break;
            case 10: add (e.tone,         -1.0f, 1.0f);    break;
            case 11: add (e.deep,          0.0f, 1.0f);    break;
            default: break;
        }
    }
}

void GranularRiftAudioProcessor::updateControl (int chunk)
{
    Eff e;
    e.g.speed = *pSpeed;  e.g.offsetMs = *pOffset; e.g.density = *pDensity; e.g.sizeMs = *pSize;
    e.g.pitchSemi = *pPitch; e.g.pan = *pPan; e.g.panSpread = *pSpread; e.g.spray = *pSpray;
    e.g.shape = *pShape;  e.g.regularity = *pRetrig; e.g.freeze = pFreeze->load() > 0.5f;
    e.dlyMix = *pDlyMix;  e.space = *pSpace; e.tone = *pTone; e.deep = *pDeep;
    e.g.reverse = *pReverse; e.g.scatter = *pScatter;
    e.g.scale = (int) pScale->load(); e.g.root = (int) pRoot->load();

    for (int i = 0; i < 2; ++i)
    {
        float rate = *pModRate[i];
        const int sync = (int) pModSync[i]->load();
        if (sync > 0)   // synchronizacja z tempem hosta (FL Studio)
        {
            static constexpr float beats[] { 0.0f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f };
            rate = (float) (hostBpm / 60.0 / (double) beats[juce::jlimit (1, 5, sync)]);
        }

        const float c = mods[i].advance (rate, chunk, currentSR) * 2.0f - 1.0f;   // -1..1
        const float depth = *pModDepth[i];
        if (depth > 0.0f)
            applyMod (e, (int) pModTarget[i]->load(), c * depth);
    }

    e.g.speed     = juce::jlimit (-2.0f, 2.0f, e.g.speed);
    e.g.offsetMs  = juce::jlimit (0.0f, 2000.0f, e.g.offsetMs);
    e.g.density   = juce::jlimit (0.5f, 120.0f, e.g.density);
    e.g.sizeMs    = juce::jlimit (5.0f, 500.0f, e.g.sizeMs);
    e.g.pitchSemi = juce::jlimit (-24.0f, 24.0f, e.g.pitchSemi);
    e.g.pan       = juce::jlimit (-1.0f, 1.0f, e.g.pan);
    e.g.spray     = juce::jlimit (0.0f, 1.0f, e.g.spray);
    engine.setParams (e.g);

    delay.setParams (*pDlyTime, *pDlyFb, *pDlyTone, e.dlyMix);

    toneLP.setCutoffFrequency (e.tone < 0.0f ? 20000.0f * std::pow (400.0f / 20000.0f, -e.tone) : 20000.0f);
    toneHP.setCutoffFrequency (e.tone > 0.0f ? 20.0f * std::pow (1000.0f / 20.0f, e.tone) : 20.0f);

    deepAmt  = e.deep;
    spaceAmt = e.space;
    granMixSm.setTargetValue (*pGranMix);
    masterSm.setTargetValue  (*pMaster);
    outGainSm.setTargetValue (juce::Decibels::decibelsToGain (pOutGain->load()));

    vizEffOffsetMs.store (e.g.offsetMs, std::memory_order_relaxed);
    vizEffSpray.store    (e.g.spray,    std::memory_order_relaxed);
}

void GranularRiftAudioProcessor::applyDeep (float& l, float& r)
{
    if (deepAmt > 0.001f)   // "Deep FX": saturacja
    {
        const float dg = 1.0f + deepAmt * 8.0f, comp = 1.0f / std::sqrt (dg);
        l = std::tanh (l * dg) * comp;
        r = std::tanh (r * dg) * comp;
    }
    l = toneHP.processSample (0, toneLP.processSample (0, l));
    r = toneHP.processSample (1, toneLP.processSample (1, r));
}

//==============================================================================
void GranularRiftAudioProcessor::processSub (float* L, float* R, int n)
{
    int done = 0;
    while (done < n)
    {
        const int chunk = juce::jmin (32, n - done);
        updateControl (chunk);

        for (int i = 0; i < chunk; ++i)
        {
            const int k = done + i;
            const float inL = L[k], inR = R[k];
            dryL[(size_t) k] = inL; dryR[(size_t) k] = inR;

            float gl, gr;
            engine.process (inL, inR, gl, gr);
            delay.process (gl, gr);

            const float gm = granMixSm.getNextValue();
            float wl = inL * (1.0f - gm) + gl * gm;
            float wr = inR * (1.0f - gm) + gr * gm;
            applyDeep (wl, wr);
            wetL[(size_t) k] = wl; wetR[(size_t) k] = wr;
        }
        done += chunk;
    }

    juce::Reverb::Parameters rp;
    rp.roomSize = 0.5f + 0.45f * spaceAmt;
    rp.damping  = 0.5f;
    rp.width    = 1.0f;
    rp.dryLevel = 0.5f;
    rp.wetLevel = 0.3f * spaceAmt;
    reverb.setParameters (rp);
    reverb.processStereo (wetL.data(), wetR.data(), n);

    float peak = 0.0f, pkL = 0.0f, pkR = 0.0f;
    for (int k = 0; k < n; ++k)
    {
        const float m = masterSm.getNextValue();
        const float og = outGainSm.getNextValue();
        L[k] = (dryL[(size_t) k] * (1.0f - m) + wetL[(size_t) k] * m) * og;
        R[k] = (dryR[(size_t) k] * (1.0f - m) + wetR[(size_t) k] * m) * og;
        pkL = juce::jmax (pkL, std::abs (L[k]));
        pkR = juce::jmax (pkR, std::abs (R[k]));
        peak = juce::jmax (peak, pkL, pkR);
    }

    int nActive = 0;
    const auto& grains = engine.getGrains();
    for (size_t i = 0; i < grains.size(); ++i)
    {
        const auto& g = grains[i];
        viz[i].active.store (g.active, std::memory_order_relaxed);
        if (g.active)
        {
            ++nActive;
            viz[i].lag01.store (g.lag01, std::memory_order_relaxed);
            viz[i].age01.store ((float) g.age / (float) g.len, std::memory_order_relaxed);
            viz[i].pan.store   (g.pan,   std::memory_order_relaxed);
            viz[i].pitch.store (g.pitch, std::memory_order_relaxed);
        }
    }
    vizScan.store ((float) (engine.getLag() / ((double) GranularEngine::vizSeconds * currentSR)));
    vizLevel.store (juce::jmax (peak, vizLevel.load() * 0.9f));
    vizOutL.store (juce::jmax (pkL, vizOutL.load() * 0.9f));
    vizOutR.store (juce::jmax (pkR, vizOutR.load() * 0.9f));

    // siła efektu = granulacja x master x "zagęszczenie" ziaren (steruje kolorem GUI)
    const float target = pGranMix->load() * pMaster->load() * (0.3f + 0.7f * juce::jmin (1.0f, (float) nActive / 48.0f));
    vizIntensity.store (vizIntensity.load() + 0.15f * (target - vizIntensity.load()));
}

void GranularRiftAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
    if (buffer.getNumChannels() < 2) return;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                hostBpm = *bpm;

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    const int total = buffer.getNumSamples();

    for (int off = 0; off < total; off += maxSub)
        processSub (L + off, R + off, juce::jmin (maxSub, total - off));
}

//==============================================================================
//  Presety, losowanie, kształty krzywych
//==============================================================================
namespace
{
    using PV = std::vector<std::pair<const char*, float>>;
    struct Preset { const char* name; PV values; };

    const std::vector<Preset>& getPresets()
    {
        static const std::vector<Preset> p = {
            { "Init", {
                { "speed", 1.0f }, { "offset", 300.0f }, { "density", 20.0f }, { "size", 120.0f },
                { "pitch", 0.0f }, { "pan", 0.0f }, { "spread", 0.5f }, { "spray", 0.2f },
                { "shape", 0.0f }, { "retrig", 0.5f }, { "reverse", 0.0f }, { "scatter", 0.0f },
                { "scale", 0.0f }, { "root", 0.0f }, { "dlyMix", 0.0f }, { "dlyFb", 0.4f },
                { "space", 0.25f }, { "deep", 0.0f }, { "tone", 0.0f }, { "granMix", 1.0f },
                { "master", 1.0f }, { "outGain", 0.0f }, { "mod1Depth", 0.0f }, { "mod2Depth", 0.0f },
                { "freeze", 0.0f } } },
            { "Atmosphere", {
                { "speed", 0.08f }, { "density", 40.0f }, { "size", 320.0f }, { "spread", 0.9f },
                { "spray", 0.6f }, { "retrig", 0.1f }, { "dlyMix", 0.35f }, { "dlyFb", 0.55f },
                { "space", 0.6f }, { "mod1Depth", 0.3f }, { "mod1Target", 2.0f } } },
            { "Rhythm", {
                { "density", 8.0f }, { "size", 90.0f }, { "spray", 0.05f }, { "spread", 0.3f },
                { "shape", 0.8f }, { "retrig", 1.0f }, { "dlyMix", 0.25f }, { "space", 0.15f } } },
            { "Frozen", {
                { "speed", 0.0f }, { "density", 55.0f }, { "size", 70.0f }, { "pitch", 12.0f },
                { "spray", 0.35f }, { "spread", 1.0f }, { "shape", 0.2f }, { "retrig", 0.2f },
                { "dlyMix", 0.3f }, { "dlyFb", 0.6f }, { "space", 0.5f } } },
            { "Glass", {
                { "speed", 0.3f }, { "density", 70.0f }, { "size", 45.0f }, { "pitch", 12.0f },
                { "scatter", 5.0f }, { "scale", 3.0f }, { "spray", 0.5f }, { "spread", 1.0f },
                { "shape", 0.3f }, { "retrig", 0.2f }, { "dlyMix", 0.3f }, { "dlyFb", 0.55f },
                { "space", 0.55f }, { "tone", 0.2f } } },
            { "Tide", {
                { "speed", -0.4f }, { "density", 30.0f }, { "size", 260.0f }, { "spray", 0.7f },
                { "spread", 0.8f }, { "reverse", 0.35f }, { "space", 0.65f }, { "dlyMix", 0.25f },
                { "tone", -0.25f }, { "mod1Depth", 0.35f }, { "mod1Target", 2.0f } } },
            { "Stutter", {
                { "speed", 0.0f }, { "density", 12.0f }, { "size", 80.0f }, { "retrig", 1.0f },
                { "shape", 0.9f }, { "reverse", 0.4f }, { "spray", 0.02f }, { "dlyMix", 0.2f },
                { "deep", 0.25f } } },
            { "Cosmos", {
                { "speed", 0.15f }, { "density", 90.0f }, { "size", 380.0f }, { "pitch", -12.0f },
                { "scatter", 7.0f }, { "scale", 2.0f }, { "spray", 0.8f }, { "spread", 1.0f },
                { "reverse", 0.2f }, { "space", 0.85f }, { "dlyMix", 0.4f }, { "dlyFb", 0.65f },
                { "tone", -0.35f }, { "mod1Depth", 0.4f }, { "mod1Target", 2.0f } } }
        };
        return p;
    }
}

int GranularRiftAudioProcessor::getNumPrograms() { return (int) getPresets().size(); }

const juce::String GranularRiftAudioProcessor::getProgramName (int index)
{
    const auto& p = getPresets();
    return (index >= 0 && index < (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void GranularRiftAudioProcessor::setParam (const juce::String& id, float plain)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
}

void GranularRiftAudioProcessor::setCurrentProgram (int index)
{
    const auto& p = getPresets();
    if (index < 0 || index >= (int) p.size()) return;
    currentProgram = index;

    for (auto& kv : p[0].values) setParam (kv.first, kv.second);                 // zawsze od "Init"
    if (index > 0)
        for (auto& kv : p[(size_t) index].values) setParam (kv.first, kv.second);
}

void GranularRiftAudioProcessor::randomise()
{
    juce::Random r;
    auto rf = [&r] (float a, float b) { return a + r.nextFloat() * (b - a); };

    setParam ("speed", rf (-0.3f, 1.2f));   setParam ("offset", rf (0.0f, 2000.0f));
    setParam ("density", rf (6.0f, 70.0f)); setParam ("size", rf (40.0f, 380.0f));
    setParam ("pitch", (float) (r.nextInt (25) - 12));
    setParam ("spray", rf (0.0f, 1.0f));    setParam ("spread", rf (0.0f, 1.0f));
    setParam ("shape", rf (0.0f, 1.0f));    setParam ("retrig", rf (0.0f, 1.0f));
    setParam ("dlyMix", rf (0.0f, 0.5f));   setParam ("dlyFb", rf (0.2f, 0.7f));
    setParam ("space", rf (0.1f, 0.7f));    setParam ("deep", rf (0.0f, 0.4f));
    setParam ("tone", rf (-0.5f, 0.5f));
    setParam ("reverse", rf (0.0f, 0.5f));  setParam ("scatter", rf (0.0f, 6.0f));
    setParam ("scale", (float) r.nextInt (5));
}

void GranularRiftAudioProcessor::setCurveShape (int m, int shape)
{
    juce::Random r;
    static constexpr float steps[4] { 0.1f, 0.9f, 0.4f, 0.7f };

    for (int j = 0; j < CurveMod::N; ++j)
    {
        float v = 0.0f;
        switch (shape)
        {
            case 0:  v = 0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * (float) j / (float) CurveMod::N); break;
            case 1:  v = (float) j / (float) (CurveMod::N - 1); break;
            case 2:  v = steps[j / 8]; break;
            case 3:  v = r.nextFloat(); break;
            default: v = j < 8 ? 1.0f : 0.0f; break;
        }
        mods[m].curve[(size_t) j].store (v);
    }
}

//==============================================================================
juce::AudioProcessorEditor* GranularRiftAudioProcessor::createEditor()
{
    return new GranularRiftAudioProcessorEditor (*this);
}

void GranularRiftAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    // krzywe modulacji zapisujemy jako właściwości stanu
    for (int m = 0; m < 2; ++m)
    {
        juce::StringArray s;
        for (int i = 0; i < CurveMod::N; ++i)
            s.add (juce::String (mods[m].curve[(size_t) i].load(), 3));
        apvts.state.setProperty ("curve" + juce::String (m + 1), s.joinIntoString (","), nullptr);
    }

    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void GranularRiftAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));

            for (int m = 0; m < 2; ++m)
            {
                const auto str = apvts.state.getProperty ("curve" + juce::String (m + 1)).toString();
                if (str.isEmpty()) continue;
                auto tok = juce::StringArray::fromTokens (str, ",", "");
                for (int i = 0; i < CurveMod::N && i < tok.size(); ++i)
                    mods[m].curve[(size_t) i].store (juce::jlimit (0.0f, 1.0f, tok[i].getFloatValue()));
            }
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GranularRiftAudioProcessor();
}
