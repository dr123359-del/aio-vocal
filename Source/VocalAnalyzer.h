#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

// Analizuje surowy wokal (w trybie AUTO/Learn). process() działa w wątku audio
// i nie alokuje pamięci; compute() wywołuje się w wątku wiadomości po zakończeniu nasłuchu.
class VocalAnalyzer
{
public:
    enum Band { Rumble = 0, Low, Mud, Boxy, Mid, Harsh, Sibilance, Air, NumBands };

    struct Result
    {
        bool valid = false;
        float activeSeconds = 0.0f;
        float peakDb = -100.0f;
        float noiseFloorDb = -100.0f;  // poziom szumu (RMS ramek, percentyl 10)
        float medianDb = -100.0f;      // mediana głośności aktywnego wokalu
        float loudDb = -100.0f;        // percentyl 95
        float dynamicRangeDb = 0.0f;   // p95 - p20 aktywnych ramek
        std::array<float, NumBands> bandRelDb {};  // energia pasma względem całości [dB]
        float sibilanceP95Db = -100.0f;  // poziom pasma 5-9 kHz (p95) w aktywnych ramkach
        float sibilanceP80Db = -100.0f;
        float sibilanceRatioP95Db = -100.0f; // ile "S" dominuje nad resztą w najgorszych ramkach
    };

    void prepare (double sampleRate, double maxSeconds = 90.0);
    void reset();
    void process (const float* mono, int numSamples);   // wątek audio
    Result compute() const;                              // wątek wiadomości

    float getRecordedSeconds() const noexcept { return (float) numFrames * frameSeconds; }
    float getVoicedSeconds() const noexcept   { return (float) voicedFrames * frameSeconds; }
    bool isFull() const noexcept              { return numFrames >= maxFrames; }

private:
    struct Frame { float totalDb; std::array<float, NumBands> bandDb; };

    double sr = 44100.0;
    float frameSeconds = 0.01f;
    int frameLen = 441, frameCounter = 0;
    int maxFrames = 0, numFrames = 0, voicedFrames = 0;
    float peak = 0.0f;
    double accTotal = 0.0;
    std::array<double, NumBands> accBand {};
    std::array<juce::dsp::IIR::Filter<float>, NumBands> hp, lp;
    std::array<bool, NumBands> useHp {}, useLp {};
    std::vector<Frame> frames;
};
