#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../PsolaTuner.h"
#include <atomic>

// AIO Harmony: 4 głosy harmonii z wokalu (silnik PSOLA z AIO Vocal / AIO Tune).
// Każdy głos: interwał w tonacji (lub nuta z akordu MIDI), poziom, panorama, formant.
// Humanize: każdy głos lekko spóźniony i "pływający" w wysokości, jak prawdziwy chórek.
class AIOHarmonyProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numVoices = 4;

    AIOHarmonyProcessor();
    ~AIOHarmonyProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AIO Harmony"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    static const juce::StringArray& intervalNames();
    static const juce::StringArray& presetNames();
    void applyPreset (int index);

    void startKeyDetection();
    void finishKeyDetection();
    bool isDetectingKey() const noexcept { return detecting.load(); }
    float getDetectSeconds() const noexcept { return (float) detectVoiced.load() / (float) juce::jmax (1.0, currentSr); }
    static constexpr float detectTargetSeconds = 8.0f;

    // podgląd dla GUI: nuta śpiewana i nuty głosów (MIDI, -1 = cisza / wyłączony)
    std::atomic<float> leadNote { -1.0f };
    std::array<std::atomic<float>, numVoices> voiceNote {};
    std::atomic<bool> midiMode { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setParam (const juce::String& id, float value);
    static int stepsFor (int interval, int scale, float& octave);

    struct Voice
    {
        PsolaTuner tuner;
        std::vector<float> delay;   // przesunięcie w czasie (humanize / dubel)
        int write = 0;
        float driftPhase = 0.0f, driftRate = 0.3f;
        juce::SmoothedValue<float> gain, panL, panR;
    };
    std::array<Voice, numVoices> voices;

    YinDetector leadYin;
    std::array<float, 12> keyHist {};
    double currentSr = 48000.0;
    int latency = 0;
    std::vector<float> dryLine[2];
    int dryWrite = 0;
    juce::Array<int> heldNotes;
    juce::SmoothedValue<float> leadGain, harmGain, wetAmt;
    float lpState[2] {}, lpCoef = 1.0f, lastTone = -1.0f;

    std::atomic<bool> detecting { false };
    std::atomic<int64_t> detectVoiced { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AIOHarmonyProcessor)
};
