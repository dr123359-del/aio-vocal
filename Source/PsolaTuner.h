#pragma once
#include "PitchTools.h"
#include <array>
#include <cstdlib>
#include <cmath>
#include <vector>

// Auto-Tune na silniku TD-PSOLA (pitch-synchronous overlap-add).
// - wysokość: wykrywanie YIN -> znaczniki okresów (pitch marks) -> ziarna 2 okresów z oknem Hanna
//   składane z odstępem okres/ratio. Formanty zostają (brak efektu "chipmunka").
// - formant: ziarno jest przeskalowane w czasie przed złożeniem (barwa w górę / w dół).
// - stałe opóźnienie (getLatency), zgłaszane do hosta.
class PsolaTuner
{
public:
    struct Settings
    {
        float amount = 0;        // 0..1 siła korekcji
        float speed = 0;         // 0 = twardy/robotyczny .. 1 = bardzo wolny
        float humanize = 0;      // 0..1: krótkie nuty łagodniej, długie twardo
        float flex = 0;          // 0..1: koryguj tylko, gdy blisko nuty (ekspresja zostaje)
        float vibDepth = 0;      // 0..1 -> 0..0.6 półtonu
        float vibRate = 5.5f;    // Hz
        float formantSt = 0;     // przesunięcie formantów w półtonach
        float transposeSt = 0;   // transpozycja z zachowaniem formantów
        int key = 0, scale = 1;  // scale: 0 major, 1 minor, 2 chromatic, 3 harmonic minor, 4 minor pent., 5 major pent.
        int midiNote = -1;       // >=0: śpiewaj dokładnie tę nutę (wejście MIDI)
        bool midiExact = false;  // true: nuta MIDI dokładnie (bez dopasowania oktawy) - harmonie z akordów
        int scaleSteps = 0;      // harmonia: przesuń nutę docelową o tyle stopni skali (np. +2 = tercja w górę)
        bool collectHistogram = false;
    };

    // latencySeconds: 0.045 = pełny zakres (od ~70 Hz); mniejsze = tryb nagrywania (niższe głosy omijane)
    void prepare (double sampleRate, double latencySeconds = 0.045)
    {
        sr = sampleRate;
        latency = (int) std::ceil (sr * latencySeconds);
        int sz = 1;
        while (sz < latency * 4 + (int) (sr * 0.05)) sz <<= 1;
        size = sz;
        mask = size - 1;
        for (auto* v : { &in[0], &in[1], &acc[0], &acc[1] }) v->assign ((size_t) size, 0.0f);
        win.assign ((size_t) size, 0.0f);
        monoBuf.assign ((size_t) size, 0.0f);
        yin.prepare (sr);
        unvoicedPeriod = juce::jmin ((float) sr * 0.008f, (float) latency / 2.8f);
        reset();
    }

    void reset()
    {
        for (auto* v : { &in[0], &in[1], &acc[0], &acc[1], &win, &monoBuf }) std::fill (v->begin(), v->end(), 0.0f);
        n = 0;
        lastMark = 0;
        nextSynth = 0.0;
        markCount = markHead = 0;
        period = unvoicedPeriod;
        voiced = false;
        corr = target = 0.0f;
        heldSamples = 0;
        lastNote = -1000;
        vibPhase = 0.0f;
        engineMix = 0.0f;
        detectedMidi = -1.0f;
        appliedShift = 0.0f;
        hist.fill (0.0f);
    }

    int getLatency() const noexcept { return latency; }
    std::array<float, 12>& histogram() noexcept { return hist; }
    float getDetectedMidi() const noexcept { return detectedMidi; }   // -1 = brak tonu
    float getAppliedShift() const noexcept { return appliedShift; }   // aktualne przesunięcie w półtonach

    // x: numCh próbek (we/wy). Wynik opóźniony o getLatency().
    void process (float* x, int numCh, const Settings& s)
    {
        const auto wi = (size_t) (n & mask);
        float mono = 0.0f;
        for (int c = 0; c < numCh; ++c) { in[(size_t) c][wi] = x[c]; mono += x[c]; }
        mono /= (float) numCh;
        monoBuf[wi] = mono;

        // ---- detekcja + wybór nuty docelowej ----
        if (yin.push (mono))
        {
            const float formantNow = std::pow (2.0f, juce::jlimit (-5.0f, 5.0f, s.formantSt) / 12.0f);
            voiced = yin.isVoiced()
                     // ziarna muszą zmieścić się w opóźnieniu - zbyt niskie dźwięki przechodzą bez zmian
                     && (float) sr / yin.getFrequency() * (1.7f + 1.0f / formantNow) <= (float) latency;
            detectedMidi = yin.isVoiced() ? 69.0f + 12.0f * std::log2 (yin.getFrequency() / 440.0f) : -1.0f;
            if (voiced)
            {
                const float f = yin.getFrequency();
                period = (float) sr / f;
                const float midi = 69.0f + 12.0f * std::log2 (f / 440.0f);

                int note;
                if (s.midiNote >= 0)
                {
                    note = s.midiNote;
                    if (! s.midiExact)
                    {
                        while (note - midi > 6.0f) note -= 12;   // ta sama klasa dźwięku, najbliższa oktawa
                        while (midi - note > 6.0f) note += 12;
                    }
                }
                else
                {
                    note = nearestInScale (midi, s.key, s.scale);
                    if (s.scaleSteps != 0) note = stepInScale (note, s.scaleSteps, s.key, s.scale);
                }

                const float dev = (float) note - midi;
                float weight = 1.0f;
                if (s.flex > 0.0f && s.midiNote < 0)
                {
                    const float window = 0.5f * (1.0f - 0.8f * s.flex);
                    weight = juce::jlimit (0.0f, 1.0f, 1.0f - (std::abs (dev) - window) / 0.12f);
                }
                target = juce::jlimit (-24.0f, 24.0f, dev * s.amount * weight);
                if (note != lastNote) { lastNote = note; heldSamples = 0; }

                if (s.collectHistogram)
                    hist[(size_t) (((int) std::round (midi) % 12 + 12) % 12)] += juce::Decibels::decibelsToGain (yin.getLevelDb() * 0.5f);
            }
            else
            {
                period = unvoicedPeriod;
                target = 0.0f;
            }
        }

        // ---- wygładzanie (retune speed + humanize) i vibrato ----
        float tauMs = 0.5f + s.speed * s.speed * 250.0f;
        if (s.humanize > 0.0f && heldSamples < (int) (s.humanize * 0.30 * sr))
            tauMs = juce::jmax (tauMs, s.humanize * 140.0f);
        const float coef = std::exp (-1.0f / (tauMs * 0.001f * (float) sr));
        corr = coef * corr + (1.0f - coef) * target;
        ++heldSamples;

        vibPhase += juce::MathConstants<float>::twoPi * s.vibRate / (float) sr;
        if (vibPhase > juce::MathConstants<float>::twoPi) vibPhase -= juce::MathConstants<float>::twoPi;
        const float vib = voiced ? s.vibDepth * 0.6f * std::sin (vibPhase) : 0.0f;
        appliedShift = corr + vib + s.transposeSt;
        const float ratio = std::pow (2.0f, appliedShift / 12.0f);
        const float formantF = std::pow (2.0f, juce::jlimit (-5.0f, 5.0f, s.formantSt) / 12.0f);

        // ---- znaczniki okresów na wejściu ----
        const int P = juce::jmax (16, (int) period);
        if (lastMark < n - 6 * (int64_t) P) lastMark = n - 2 * (int64_t) P;
        while (lastMark + P + P / 2 <= n)
        {
            int64_t cand = lastMark + P;
            if (voiced)
            {
                const int r = P / 4;
                int64_t best = cand;
                float bestV = -1.0f;
                for (int64_t k = cand - r; k <= cand + r; ++k)
                {
                    if (k <= lastMark + P / 2 || k >= n) continue;
                    const float v = std::abs (monoBuf[(size_t) (k & mask)]);
                    if (v > bestV) { bestV = v; best = k; }
                }
                cand = best;
            }
            addMark (cand, (float) P, voiced);
            lastMark = cand;
        }

        // ---- synteza: składanie ziaren ----
        while (markCount > 0 && nextSynth + 1.6 * (double) P <= (double) n)
        {
            const int64_t sPos = (int64_t) std::llround (nextSynth);
            const Mark& m = nearestMark (sPos);
            const bool v = m.voiced;
            const float r = v ? ratio : 1.0f;
            const float F = v ? formantF : 1.0f;
            const float T = m.period;
            const int half = juce::jmax (8, (int) (T / F));
            for (int k = -half; k <= half; ++k)
            {
                const float w = 0.5f * (1.0f + std::cos (juce::MathConstants<float>::pi * (float) k / (float) half));
                const double src = (double) m.pos + (double) k * F;
                const auto i0 = (int64_t) std::floor (src);
                const float fr = (float) (src - (double) i0);
                const auto o = (size_t) ((sPos + k) & mask);
                for (int c = 0; c < numCh; ++c)
                {
                    const auto& b = in[(size_t) c];
                    const float a0 = b[(size_t) (i0 & mask)], a1 = b[(size_t) ((i0 + 1) & mask)];
                    acc[(size_t) c][o] += w * (a0 + fr * (a1 - a0));
                }
                win[o] += w;
            }
            nextSynth += (double) T / (double) r;
        }

        // ---- wyjście (opóźnione o latency) ----
        const bool active = s.amount > 0.001f || std::abs (s.transposeSt) > 0.01f || std::abs (s.formantSt) > 0.01f
                            || s.vibDepth > 0.001f;
        engineMix += ((active ? 1.0f : 0.0f) - engineMix) * 0.0015f;
        const int64_t t = n - latency;
        const auto to = (size_t) (t & mask);
        const float norm = 1.0f / juce::jmax (win[to], 0.35f);
        for (int c = 0; c < numCh; ++c)
        {
            const float dry = t >= 0 ? in[(size_t) c][to] : 0.0f;
            const float wet = acc[(size_t) c][to] * norm;
            x[c] = dry + engineMix * (wet - dry);
            acc[(size_t) c][to] = 0.0f;
        }
        win[to] = 0.0f;
        ++n;
    }

private:
    struct Mark { int64_t pos = 0; float period = 400.0f; bool voiced = false; };

    static int nearestInScale (float midi, int key, int scale)
    {
        static constexpr int masks[6][12] = { { 1,0,1,0,1,1,0,1,0,1,0,1 }, { 1,0,1,1,0,1,0,1,1,0,1,0 }, { 1,1,1,1,1,1,1,1,1,1,1,1 },
                                              { 1,0,1,1,0,1,0,1,1,0,0,1 }, { 1,0,0,1,0,1,0,1,0,0,1,0 }, { 1,0,1,0,1,0,0,1,0,1,0,0 } };
        const int base = (int) std::floor (midi);
        int best = base;
        float bestD = 100.0f;
        for (int cand = base - 3; cand <= base + 4; ++cand)
        {
            const int pc = ((cand - key) % 12 + 12) % 12;
            if (! masks[juce::jlimit (0, 5, scale)][pc]) continue;
            const float d = std::abs ((float) cand - midi);
            if (d < bestD) { bestD = d; best = cand; }
        }
        return best;
    }

public:
    static bool inScale (int note, int key, int scale)
    {
        static constexpr int m[6][12] = { { 1,0,1,0,1,1,0,1,0,1,0,1 }, { 1,0,1,1,0,1,0,1,1,0,1,0 }, { 1,1,1,1,1,1,1,1,1,1,1,1 },
                                          { 1,0,1,1,0,1,0,1,1,0,0,1 }, { 1,0,0,1,0,1,0,1,0,0,1,0 }, { 1,0,1,0,1,0,0,1,0,1,0,0 } };
        return m[juce::jlimit (0, 5, scale)][((note - key) % 12 + 12) % 12] != 0;
    }

    static int stepInScale (int note, int steps, int key, int scale)
    {
        const int dir = steps > 0 ? 1 : -1;
        for (int i = 0; i != steps; i += dir)
        {
            int guard = 0;
            do { note += dir; } while (! inScale (note, key, scale) && ++guard < 12);
        }
        return note;
    }

    // tonacja z histogramu klas dźwięków (profile Krumhansla-Kesslera); false = za mało danych
    static bool detectKey (const std::array<float, 12>& h, int& key, int& mode)
    {
        static constexpr float prof[2][12] = { { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f },
                                               { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f } };
        float total = 0.0f;
        for (auto v : h) total += v;
        if (total <= 0.0f) return false;
        float best = -1e9f;
        for (int k = 0; k < 12; ++k)
            for (int md = 0; md < 2; ++md)
            {
                float mp = 0;
                for (int i = 0; i < 12; ++i) mp += prof[md][i];
                mp /= 12.0f;
                const float mh = total / 12.0f;
                float num = 0, dh = 0, dp = 0;
                for (int i = 0; i < 12; ++i)
                {
                    const float a = h[(size_t) ((i + k) % 12)] - mh, b = prof[md][i] - mp;
                    num += a * b; dh += a * a; dp += b * b;
                }
                const float c = num / std::sqrt (dh * dp + 1e-12f);
                if (c > best) { best = c; key = k; mode = md; }
            }
        return true;
    }

private:
    void addMark (int64_t pos, float p, bool v)
    {
        marks[(size_t) markHead] = { pos, p, v };
        markHead = (markHead + 1) % (int) marks.size();
        markCount = juce::jmin (markCount + 1, (int) marks.size());
    }

    const Mark& nearestMark (int64_t pos) const
    {
        int bestIdx = (markHead - 1 + (int) marks.size()) % (int) marks.size();
        int64_t bestD = std::abs (marks[(size_t) bestIdx].pos - pos);
        for (int i = 2; i <= markCount; ++i)
        {
            const int idx = (markHead - i + (int) marks.size() * 2) % (int) marks.size();
            const int64_t d = std::abs (marks[(size_t) idx].pos - pos);
            if (d < bestD) { bestD = d; bestIdx = idx; }
            else if (marks[(size_t) idx].pos < pos) break;   // znaczniki rosną - dalej tylko gorzej
        }
        return marks[(size_t) bestIdx];
    }

    double sr = 48000.0;
    int latency = 1920, size = 8192, mask = 8191;
    std::array<std::vector<float>, 2> in, acc;
    std::vector<float> win, monoBuf;
    YinDetector yin;
    std::array<Mark, 256> marks {};
    int markCount = 0, markHead = 0;
    int64_t n = 0, lastMark = 0;
    double nextSynth = 0.0;
    float period = 400.0f, unvoicedPeriod = 384.0f;
    bool voiced = false;
    float corr = 0.0f, target = 0.0f, vibPhase = 0.0f, engineMix = 0.0f;
    float detectedMidi = -1.0f, appliedShift = 0.0f;
    int heldSamples = 0, lastNote = -1000;
    std::array<float, 12> hist {};
};
