#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <vector>

// Pitch shifter na linii opóźniającej: dwie głowice odczytu przesunięte o pół okna,
// przenikanie sin^2 (suma = 1). Ratio może zmieniać się co próbkę (używane przez Auto-Tune).
class PitchShifter
{
public:
    void prepare (double sampleRate, float windowMs)
    {
        window = (float) sampleRate * windowMs * 0.001f;
        len = (int) (window * 2.0f) + 8;
        for (auto& b : buf) b.assign ((size_t) len, 0.0f);
        reset();
    }

    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
        write = 0;
        phase = 0.0f;
    }

    // dla każdego kanału: process(), potem raz na próbkę: advance()
    float process (int ch, float x)
    {
        auto& b = buf[(size_t) ch];
        b[(size_t) write] = x;
        float out = 0.0f;
        for (int h = 0; h < 2; ++h)
        {
            float p = phase + 0.5f * (float) h;
            p -= std::floor (p);
            float rp = (float) write - (1.0f + p * window);
            if (rp < 0.0f) rp += (float) len;
            const int i0 = (int) rp;
            const int i1 = (i0 + 1) % len;
            const float fr = rp - (float) i0;
            const float s = b[(size_t) i0] + fr * (b[(size_t) i1] - b[(size_t) i0]);
            const float w = std::sin (juce::MathConstants<float>::pi * p);
            out += s * w * w;
        }
        return out;
    }

    void advance (float ratio)
    {
        phase += (1.0f - ratio) / window;
        phase -= std::floor (phase);
        if (++write >= len) write = 0;
    }

private:
    std::array<std::vector<float>, 2> buf;
    float window = 2000.0f, phase = 0.0f;
    int len = 4008, write = 0;
};

// Detektor wysokości dźwięku YIN (na sygnale zdecymowanym 2x, nowy wynik co ~10 ms).
class YinDetector
{
public:
    void prepare (double sampleRate)
    {
        dsr = (float) sampleRate * 0.5f;
        tauMin = juce::jmax (2, (int) (dsr / 1000.0f));   // do 1 kHz
        tauMax = (int) (dsr / 70.0f);                     // od 70 Hz
        W = 512;
        size = W + tauMax + 2;
        ring.assign ((size_t) size * 2, 0.0f);
        frame.assign ((size_t) size, 0.0f);
        diff.assign ((size_t) tauMax + 2, 0.0f);
        pos = 0; hopCount = 0; decim = 0; acc = 0.0f;
        lp1 = lp2 = 0.0f;
        freq = 0.0f; voiced = false;
    }

    // zwraca true, gdy jest nowy wynik
    bool push (float x)
    {
        // prosty filtr dolnoprzepustowy + decymacja 2x
        lp1 += 0.45f * (x - lp1);
        lp2 += 0.45f * (lp1 - lp2);
        if (++decim < 2) return false;
        decim = 0;

        ring[(size_t) pos] = lp2;
        ring[(size_t) (pos + size)] = lp2;   // podwójny bufor = ciągły odczyt bez modulo
        if (++pos >= size) pos = 0;

        if (++hopCount < 240) return false;
        hopCount = 0;
        analyse();
        return true;
    }

    float getFrequency() const noexcept { return freq; }
    bool isVoiced() const noexcept      { return voiced; }
    float getLevelDb() const noexcept   { return levelDb; }

private:
    void analyse()
    {
        const float* x = ring.data() + pos;   // najstarsza próbka -> najnowsza
        double energy = 0.0;
        for (int j = 0; j < W; ++j) energy += (double) x[j] * x[j];
        levelDb = (float) (10.0 * std::log10 (energy / W + 1e-12));
        if (levelDb < -55.0f) { voiced = false; return; }

        float running = 0.0f;
        int best = -1;
        diff[0] = 1.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float d = 0.0f;
            for (int j = 0; j < W; ++j)
            {
                const float e = x[j] - x[j + tau];
                d += e * e;
            }
            running += d;
            diff[(size_t) tau] = running > 0.0f ? d * (float) tau / running : 1.0f;   // CMND
        }
        for (int tau = tauMin; tau < tauMax; ++tau)
        {
            if (diff[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < tauMax && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
                best = tau;
                break;
            }
        }
        if (best < 0) { voiced = false; return; }

        // interpolacja paraboliczna
        const float a = diff[(size_t) best - 1], b = diff[(size_t) best], c = diff[(size_t) best + 1];
        const float den = a - 2.0f * b + c;
        const float shift = std::abs (den) > 1e-9f ? 0.5f * (a - c) / den : 0.0f;
        freq = dsr / ((float) best + juce::jlimit (-1.0f, 1.0f, shift));
        voiced = freq > 70.0f && freq < 1000.0f;
    }

    float dsr = 24000.0f;
    int tauMin = 24, tauMax = 342, W = 512, size = 856;
    std::vector<float> ring, frame, diff;
    int pos = 0, hopCount = 0, decim = 0;
    float acc = 0.0f, lp1 = 0.0f, lp2 = 0.0f;
    float freq = 0.0f, levelDb = -100.0f;
    bool voiced = false;
};
