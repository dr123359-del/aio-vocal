#include "VocalAnalyzer.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float bandLo[] = { 20.0f, 80.0f, 250.0f, 500.0f, 1000.0f, 2500.0f, 5000.0f, 9000.0f };
    constexpr float bandHi[] = { 80.0f, 250.0f, 500.0f, 1000.0f, 2500.0f, 5000.0f, 9000.0f, 16000.0f };

    inline float toDb (double meanSquare) { return (float) (10.0 * std::log10 (meanSquare + 1.0e-12)); }

    float percentile (std::vector<float> v, float p)
    {
        if (v.empty()) return -100.0f;
        const auto idx = (size_t) juce::jlimit (0, (int) v.size() - 1, (int) std::round (p * (float) (v.size() - 1)));
        std::nth_element (v.begin(), v.begin() + (long) idx, v.end());
        return v[idx];
    }
}

void VocalAnalyzer::prepare (double sampleRate, double maxSeconds)
{
    sr = sampleRate;
    frameLen = juce::jmax (64, (int) std::round (sr * 0.01));
    frameSeconds = (float) frameLen / (float) sr;
    maxFrames = (int) (maxSeconds / frameSeconds);
    frames.assign ((size_t) maxFrames, Frame {});

    const float nyq = (float) sr * 0.5f;
    for (int b = 0; b < NumBands; ++b)
    {
        useHp[(size_t) b] = bandLo[b] > 25.0f;
        useLp[(size_t) b] = bandHi[b] < nyq * 0.9f;
        hp[(size_t) b].coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, juce::jmin (bandLo[b], nyq * 0.8f));
        lp[(size_t) b].coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass  (sr, juce::jmin (bandHi[b], nyq * 0.9f));
    }
    reset();
}

void VocalAnalyzer::reset()
{
    numFrames = voicedFrames = frameCounter = 0;
    peak = 0.0f;
    accTotal = 0.0;
    accBand.fill (0.0);
    for (auto& f : hp) f.reset();
    for (auto& f : lp) f.reset();
}

void VocalAnalyzer::process (const float* x, int n)
{
    for (int i = 0; i < n; ++i)
    {
        if (numFrames >= maxFrames) return;

        const float s = x[i];
        peak = juce::jmax (peak, std::abs (s));
        accTotal += (double) s * s;

        for (size_t b = 0; b < NumBands; ++b)
        {
            float y = s;
            if (useHp[b]) y = hp[b].processSample (y);
            if (useLp[b]) y = lp[b].processSample (y);
            accBand[b] += (double) y * y;
        }

        if (++frameCounter >= frameLen)
        {
            auto& f = frames[(size_t) numFrames++];
            f.totalDb = toDb (accTotal / frameLen);
            for (size_t b = 0; b < NumBands; ++b)
                f.bandDb[b] = toDb (accBand[b] / frameLen);

            if (f.totalDb > -55.0f) ++voicedFrames;

            frameCounter = 0;
            accTotal = 0.0;
            accBand.fill (0.0);
        }
    }
}

VocalAnalyzer::Result VocalAnalyzer::compute() const
{
    Result r;
    if (numFrames < 50) return r;

    std::vector<float> all;
    all.reserve ((size_t) numFrames);
    for (int i = 0; i < numFrames; ++i) all.push_back (frames[(size_t) i].totalDb);

    r.peakDb = juce::Decibels::gainToDecibels (peak, -100.0f);
    r.noiseFloorDb = percentile (all, 0.10f);
    const float p95all = percentile (all, 0.95f);

    // aktywne ramki = śpiew, nie cisza/szum między frazami
    const float activeThresh = juce::jmax (r.noiseFloorDb + 10.0f, p95all - 35.0f, -70.0f);

    std::vector<float> act, sibLevel, sibRatio;
    std::array<double, NumBands> bandSum {};
    double totalBandEnergy = 0.0;

    for (int i = 0; i < numFrames; ++i)
    {
        const auto& f = frames[(size_t) i];
        if (f.totalDb < activeThresh) continue;
        act.push_back (f.totalDb);
        sibLevel.push_back (f.bandDb[Sibilance]);
        sibRatio.push_back (f.bandDb[Sibilance] - f.totalDb);
        for (size_t b = 0; b < NumBands; ++b)
        {
            const double e = std::pow (10.0, f.bandDb[b] / 10.0);
            bandSum[b] += e;
            totalBandEnergy += e;
        }
    }

    if (act.size() < 30) return r;

    r.activeSeconds = (float) act.size() * frameSeconds;
    r.medianDb = percentile (act, 0.50f);
    r.loudDb = percentile (act, 0.95f);
    r.dynamicRangeDb = r.loudDb - percentile (act, 0.20f);
    for (size_t b = 0; b < NumBands; ++b)
        r.bandRelDb[b] = (float) (10.0 * std::log10 (bandSum[b] / (totalBandEnergy + 1e-20) + 1e-12));
    r.sibilanceP95Db = percentile (sibLevel, 0.95f);
    r.sibilanceP80Db = percentile (sibLevel, 0.80f);
    r.sibilanceRatioP95Db = percentile (sibRatio, 0.95f);
    r.valid = true;
    return r;
}
