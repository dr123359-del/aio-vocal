#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>

// Analiza utworu do porównania z referencją:
// głośność (LUFS wg ITU-R BS.1770), true peak, PLR, tempo, tonacja, widmo, balans pasm, szerokość stereo.
namespace ref
{
    constexpr int numBands = 6;
    inline const char* const bandNames[numBands] = { "Sub", "Bass", "Low-mid", "Mid", "Presence", "Air" };
    inline const char* const bandRanges[numBands] = { "20-60 Hz", "60-250 Hz", "250-800 Hz", "0.8-2.5 kHz", "2.5-6 kHz", "6-20 kHz" };
    inline constexpr float bandEdges[numBands + 1] = { 20.0f, 60.0f, 250.0f, 800.0f, 2500.0f, 6000.0f, 20000.0f };
    constexpr int spectrumPoints = 240;   // krzywa widma 20 Hz .. 20 kHz (log)

    struct Result
    {
        bool ok = false;
        juce::String error, fileName;
        double seconds = 0.0, sampleRate = 0.0;
        float lufs = -100.0f, shortTermMax = -100.0f, truePeak = -100.0f, plr = 0.0f, lra = 0.0f;
        float bpm = 0.0f;
        int key = -1, mode = 0;          // mode: 0 major, 1 minor
        float keyConfidence = 0.0f;
        std::array<float, numBands> bands {};        // dB względem całości
        std::array<float, spectrumPoints> spectrum {};   // dB, znormalizowane (średnia = 0)
        float widthLow = -100.0f, widthMid = -100.0f, widthHigh = -100.0f;   // side/mid w dB
        float correlation = 1.0f;
        bool stereo = false;
    };

    // przebieg progress: 0..1, cancel: przerwij
    Result analyseBuffer (const juce::AudioBuffer<float>& audio, double sampleRate,
                          std::atomic<float>* progress = nullptr, std::atomic<bool>* cancel = nullptr);
    Result analyseFile (const juce::File& file, std::atomic<float>* progress = nullptr, std::atomic<bool>* cancel = nullptr);

    // porównanie: lista porad (mix względem referencji) + ocena zgodności 0..100
    juce::StringArray compare (const Result& reference, const Result& mix, int& matchScore);

    juce::String keyName (int key, int mode);
    float spectrumFreq (int point);
}
