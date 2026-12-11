#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>
#include <cmath>

//==============================================================================
//  GranularEngine – serce efektu.
//
//  Zasada działania:
//   1. Wejście jest ciągle zapisywane do bufora kołowego (6 s, stereo).
//   2. "Głowica skanująca" (lag = odległość za głowicą zapisu) przesuwa się
//      z prędkością zależną od SPEED:  lag += (1 - speed)
//        speed = 1  -> lag stały  (granulacja "na żywo")
//        speed = 0  -> lag rośnie (zamrożony fragment materiału)
//        speed < 0  -> skan do tyłu / speed > 1 -> skan do przodu
//      Lag zawija się w oknie [Offset, Offset + scanRange].
//   3. Scheduler tworzy ziarna z gęstością DENSITY (ziarna/s).
//      RETRIG (regularity) 0 = losowo (Poisson), 1 = idealnie rytmicznie.
//   4. Każde ziarno: pozycja startowa = lag + SPRAY*losowość, długość = SIZE,
//      prędkość odczytu = 2^(PITCH/12), panorama = PAN +/- SPREAD,
//      okno = morph Hann -> perkusyjne (SHAPE).
//==============================================================================

struct GrainParams
{
    float speed      = 1.0f;     // -2 .. 2
    float offsetMs   = 300.0f;   // 0 .. 2000 ms
    float density    = 20.0f;    // ziarna / s
    float sizeMs     = 120.0f;   // 5 .. 500 ms
    float pitchSemi  = 0.0f;     // -24 .. 24 st
    float pan        = 0.0f;     // -1 .. 1
    float panSpread  = 0.5f;     // 0 .. 1
    float spray      = 0.2f;     // 0 .. 1
    float shape      = 0.0f;     // 0 = Hann, 1 = perkusyjne
    float regularity = 0.5f;     // 0 = losowo, 1 = rytmicznie
    bool  freeze     = false;
    float reverse    = 0.0f;     // 0..1 prawdopodobienstwo odwrocenia ziarna
    float scatter    = 0.0f;     // 0..12 st losowy rozrzut wysokosci
    int   scale      = 0;        // 0 = off, 1 major, 2 minor, 3 pentatonic, 4 fifths
    int   root       = 0;        // 0..11 (C..B)
};

class GranularEngine
{
public:
    static constexpr int   maxGrains     = 128;
    static constexpr float bufferSeconds = 6.0f;
    static constexpr float vizSeconds    = 4.0f;     // skala wizualizacji
    static constexpr float scanRangeMs   = 1500.0f;
    static constexpr float sprayMaxMs    = 500.0f;

    struct Grain
    {
        bool   active = false;
        double pos = 0.0, inc = 1.0;
        int    age = 0, len = 1;
        float  gL = 1.0f, gR = 1.0f;
        float  lag01 = 0.0f, pan = 0.0f, pitch = 0.0f;   // dane dla wizualizacji
    };

    void prepare (double sr)
    {
        sampleRate = sr;
        bufSize = (int) (sr * bufferSeconds);
        for (auto& b : buffer) b.assign ((size_t) bufSize, 0.0f);
        rebuildWindow (0.0f);
        lastShape = 0.0f;
        reset();
    }

    void reset()
    {
        for (auto& b : buffer) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& g : grains) g.active = false;
        writePos = 0; lag = 0.0; countdown = 0.0;
    }

    void setParams (const GrainParams& p)
    {
        params = p;
        offsetSamples = (double) p.offsetMs * 0.001 * sampleRate;
        scanRange     = (double) scanRangeMs * 0.001 * sampleRate;
        const float overlap = p.density * p.sizeMs * 0.001f * 0.5f;   // Hann ~0.5
        norm = 1.0f / std::sqrt (juce::jmax (1.0f, overlap));
        if (std::abs (p.shape - lastShape) > 0.002f)
        {
            rebuildWindow (p.shape);
            lastShape = p.shape;
        }
    }

    void process (float inL, float inR, float& outL, float& outR)
    {
        // 1) zapis do bufora (chyba że FREEZE)
        if (! params.freeze)
        {
            buffer[0][(size_t) writePos] = inL;
            buffer[1][(size_t) writePos] = inR;
            if (++writePos >= bufSize) writePos = 0;
        }

        // 2) głowica skanująca
        lag += params.freeze ? (double) -params.speed : (1.0 - (double) params.speed);
        const double lo = offsetSamples, hi = lo + scanRange;
        if      (lag > hi) lag = lo + std::fmod (lag - lo, scanRange);
        else if (lag < lo) lag = hi - std::fmod (lo - lag, scanRange);

        // 3) scheduler ziaren
        countdown -= 1.0;
        if (countdown <= 0.0)
        {
            spawnGrain();
            countdown += nextInterval();
        }

        // 4) odtwarzanie ziaren
        float sumL = 0.0f, sumR = 0.0f;
        for (auto& g : grains)
        {
            if (! g.active) continue;

            const int   i0 = (int) g.pos;
            const float fr = (float) (g.pos - (double) i0);
            int i1 = i0 + 1; if (i1 >= bufSize) i1 -= bufSize;

            // interpolacja liniowa (dla jakości zamień na Hermite / sinc)
            const float sL = buffer[0][(size_t) i0] + fr * (buffer[0][(size_t) i1] - buffer[0][(size_t) i0]);
            const float sR = buffer[1][(size_t) i0] + fr * (buffer[1][(size_t) i1] - buffer[1][(size_t) i0]);

            const int   wi = juce::jmin (1023, (int) ((double) g.age * 1024.0 / (double) g.len));
            const float w  = window[(size_t) wi];

            sumL += sL * w * g.gL;
            sumR += sR * w * g.gR;

            g.pos += g.inc;
            if (g.pos >= (double) bufSize) g.pos -= (double) bufSize;
            else if (g.pos < 0.0)          g.pos += (double) bufSize;
            if (++g.age >= g.len) g.active = false;
        }

        outL = sumL * norm;
        outR = sumR * norm;
    }

    const std::array<Grain, maxGrains>& getGrains() const { return grains; }
    double getLag() const                                  { return lag; }
    int    getBufferSize() const                           { return bufSize; }

private:
    void spawnGrain()
    {
        Grain* g = nullptr;
        for (auto& x : grains) if (! x.active) { g = &x; break; }
        if (g == nullptr) return;

        const int    len   = juce::jmax (64, (int) ((double) params.sizeMs * 0.001 * sampleRate));
        // pitch: baza + losowy rozrzut, opcjonalnie kwantyzowany do skali
        float semis = params.pitchSemi + (rng.nextFloat() * 2.0f - 1.0f) * params.scatter;
        if (params.scale > 0) semis = quantise (semis, params.scale, params.root);
        const double ratio = std::pow (2.0, (double) semis / 12.0);
        const bool   reversed = rng.nextFloat() < params.reverse;

        double startLag = lag + (double) rng.nextFloat() * (double) params.spray
                                * (double) sprayMaxMs * 0.001 * sampleRate;
        const double minLag = (double) len * juce::jmax (1.0, ratio) + 4.0;  // nie wyprzedzaj głowicy zapisu
        const double maxLag = (double) bufSize - (double) len * ratio - 4.0;
        startLag = juce::jlimit (minLag, juce::jmax (minLag, maxLag), startLag);

        double pos = (double) writePos - startLag;
        if (pos < 0.0) pos += (double) bufSize;

        const float p     = juce::jlimit (-1.0f, 1.0f, params.pan + (rng.nextFloat() * 2.0f - 1.0f) * params.panSpread);
        const float angle = (p + 1.0f) * juce::MathConstants<float>::pi * 0.25f;   // równa moc

        if (reversed)   // czytaj ziarno od konca do poczatku (nadal za glowica zapisu)
        {
            pos += (double) len * ratio;
            if (pos >= (double) bufSize) pos -= (double) bufSize;
        }

        g->active = true;
        g->pos    = pos;
        g->inc    = reversed ? -ratio : ratio;
        g->age    = 0;
        g->len    = len;
        g->gL     = std::cos (angle) * 1.41421356f;
        g->gR     = std::sin (angle) * 1.41421356f;
        g->lag01  = (float) juce::jlimit (0.0, 1.0, startLag / ((double) vizSeconds * sampleRate));
        g->pan    = p;
        g->pitch  = juce::jlimit (-1.0f, 1.0f, semis / 24.0f);
    }

    double nextInterval()
    {
        const double mean = sampleRate / (double) juce::jmax (0.1f, params.density);
        const double u    = (double) rng.nextFloat() * 0.9999;
        const double expo = -std::log (1.0 - u);                        // rozkład wykładniczy, średnia 1
        const double f    = (double) params.regularity + (1.0 - (double) params.regularity) * expo;
        return juce::jmax (1.0, mean * f);
    }

    // Kwantyzacja do najblizszego dzwieku skali (wzgledem tonacji "root")
    static float quantise (float semis, int scale, int root)
    {
        static const int major[]  { 0, 2, 4, 5, 7, 9, 11 };
        static const int minor[]  { 0, 2, 3, 5, 7, 8, 10 };
        static const int penta[]  { 0, 2, 4, 7, 9 };
        static const int fifths[] { 0, 7 };
        const int* notes = major; int count = 7;
        switch (scale) { case 2: notes = minor; break;
                         case 3: notes = penta; count = 5; break;
                         case 4: notes = fifths; count = 2; break;
                         default: break; }

        const int base = (int) std::lround (semis);
        float best = semis, bestD = 1.0e9f;
        for (int n = base - 12; n <= base + 12; ++n)
        {
            const int pc = ((n - root) % 12 + 12) % 12;
            for (int k = 0; k < count; ++k)
                if (notes[k] == pc)
                {
                    const float d = std::abs ((float) n - semis);
                    if (d < bestD) { bestD = d; best = (float) n; }
                }
        }
        return best;
    }

    void rebuildWindow (float shape)
    {
        for (int i = 0; i <= 1024; ++i)
        {
            const float p    = (float) i / 1024.0f;
            const float hann = 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi * p));
            const float att  = juce::jmin (1.0f, p / 0.03f);
            const float perc = att * std::pow (1.0f - p, 2.5f) * 1.07f;   // szybki atak, wykładniczy zanik
            window[(size_t) i] = (1.0f - shape) * hann + shape * perc;
        }
    }

    double sampleRate = 44100.0;
    int    bufSize = 1, writePos = 0;
    std::array<std::vector<float>, 2> buffer;
    std::array<Grain, maxGrains>      grains;
    std::array<float, 1025>           window {};

    GrainParams params;
    double offsetSamples = 0.0, scanRange = 1.0;
    double lag = 0.0, countdown = 0.0;
    float  norm = 1.0f, lastShape = 0.0f;
    juce::Random rng;
};
