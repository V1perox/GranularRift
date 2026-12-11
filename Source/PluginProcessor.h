#pragma once
#include <JuceHeader.h>
#include "GranularEngine.h"

//==============================================================================
//  Modulator z rysowaną krzywą (32 punkty 0..1, interpolacja liniowa).
//  Krzywa jest edytowana z GUI (atomics, relaxed) i czytana w wątku audio.
//==============================================================================
struct CurveMod
{
    static constexpr int N = 32;
    std::array<std::atomic<float>, N> curve;
    std::atomic<float> phaseViz { 0.0f };
    float phase = 0.0f;

    CurveMod()
    {
        for (int i = 0; i < N; ++i)
            curve[(size_t) i].store (0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * (float) i / (float) N));
    }

    // zwraca 0..1
    float advance (float rateHz, int numSamples, double sr)
    {
        phase += rateHz * (float) numSamples / (float) sr;
        phase -= std::floor (phase);
        phaseViz.store (phase, std::memory_order_relaxed);

        const float f = phase * (float) N;
        const int   i = juce::jmin (N - 1, (int) f);
        const int   j = (i + 1) % N;
        const float a = curve[(size_t) i].load (std::memory_order_relaxed);
        const float b = curve[(size_t) j].load (std::memory_order_relaxed);
        return a + (b - a) * (f - (float) i);
    }
};

//==============================================================================
//  Stereo ping-pong delay z filtrem w pętli sprzężenia ("Grain Delay")
//==============================================================================
struct GrainDelay
{
    void prepare (double sr)
    {
        sampleRate = sr;
        size = (int) (sr * 2.0) + 4;
        for (auto& b : buf) b.assign ((size_t) size, 0.0f);
        w = 0; lp[0] = lp[1] = 0.0f;
        timeSm.reset (sr, 0.05);
        timeSm.setCurrentAndTargetValue (0.25f * (float) sr);
    }

    void setParams (float timeMs, float fb, float toneHz, float mixAmount)
    {
        timeSm.setTargetValue (juce::jlimit (1.0f, (float) (size - 3), timeMs * 0.001f * (float) sampleRate));
        feedback = juce::jlimit (0.0f, 0.95f, fb);
        mix      = mixAmount;
        lpCoef   = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * toneHz / (float) sampleRate);
    }

    void process (float& l, float& r)
    {
        const float d = timeSm.getNextValue();
        float rp = (float) w - d; if (rp < 0.0f) rp += (float) size;
        const int   i0 = (int) rp; const float fr = rp - (float) i0;
        const int   i1 = (i0 + 1) % size;

        const float dl = buf[0][(size_t) i0] + fr * (buf[0][(size_t) i1] - buf[0][(size_t) i0]);
        const float dr = buf[1][(size_t) i0] + fr * (buf[1][(size_t) i1] - buf[1][(size_t) i0]);

        lp[0] += lpCoef * (dl - lp[0]);
        lp[1] += lpCoef * (dr - lp[1]);

        buf[0][(size_t) w] = std::tanh (l + lp[1] * feedback);   // ping-pong
        buf[1][(size_t) w] = std::tanh (r + lp[0] * feedback);
        if (++w >= size) w = 0;

        l += dl * mix;
        r += dr * mix;
    }

    double sampleRate = 44100.0;
    int size = 1, w = 0;
    std::array<std::vector<float>, 2> buf;
    float lp[2] { 0.0f, 0.0f };
    float feedback = 0.4f, mix = 0.0f, lpCoef = 0.5f;
    juce::SmoothedValue<float> timeSm;
};

//==============================================================================
class GranularRiftAudioProcessor : public juce::AudioProcessor
{
public:
    GranularRiftAudioProcessor();
    ~GranularRiftAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    // Presety fabryczne (widoczne też w liście programów hosta)
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //--------------------------------------------------------------------------
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // --- API dla GUI (wątek komunikatów) ---
    void setParam (const juce::String& id, float plainValue);
    void randomise();
    void setCurveShape (int mod, int shape);   // 0 sine, 1 ramp, 2 steps, 3 random, 4 pulse
    void setCurvePoint (int mod, int idx, float v01)
    {
        mods[mod].curve[(size_t) juce::jlimit (0, CurveMod::N - 1, idx)].store (juce::jlimit (0.0f, 1.0f, v01));
    }

    CurveMod mods[2];

    // Dane dla wizualizatora (zapis: wątek audio, odczyt: GUI)
    struct VizGrain
    {
        std::atomic<float> lag01 { 0.0f }, age01 { 0.0f }, pan { 0.0f }, pitch { 0.0f };
        std::atomic<bool>  active { false };
    };
    std::array<VizGrain, GranularEngine::maxGrains> viz;
    std::atomic<float> vizScan { 0.0f }, vizLevel { 0.0f };
    std::atomic<float> vizEffOffsetMs { 300.0f }, vizEffSpray { 0.2f };   // wartości po modulacji
    std::atomic<float> vizIntensity { 0.0f }, vizOutL { 0.0f }, vizOutR { 0.0f };   // siła efektu 0..1 i mierniki

private:
    static constexpr int maxSub = 512;

    void processSub (float* L, float* R, int n);
    void updateControl (int chunk);
    void applyDeep (float& l, float& r);

    GranularEngine engine;
    GrainDelay     delay;
    juce::Reverb   reverb;

    juce::dsp::StateVariableTPTFilter<float> toneLP, toneHP;
    juce::SmoothedValue<float> granMixSm, masterSm, outGainSm;
    float deepAmt = 0.0f, spaceAmt = 0.0f;
    double currentSR = 44100.0, hostBpm = 120.0;
    int currentProgram = 0;

    std::array<float, maxSub> dryL, dryR, wetL, wetR;

    std::atomic<float> *pSpeed, *pOffset, *pDensity, *pSize, *pPitch, *pPan, *pSpread,
                       *pSpray, *pShape, *pRetrig, *pFreeze,
                       *pDlyTime, *pDlyFb, *pDlyTone, *pDlyMix,
                       *pGranMix, *pSpace, *pDeep, *pTone, *pMaster,
                       *pReverse, *pScatter, *pScale, *pRoot, *pOutGain;
    std::atomic<float> *pModRate[2], *pModDepth[2], *pModTarget[2], *pModSync[2];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GranularRiftAudioProcessor)
};
