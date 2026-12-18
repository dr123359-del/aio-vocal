#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../PsolaTuner.h"
#include <atomic>

// AIO Tune: samodzielny auto-tune na silniku PSOLA z AIO Vocal.
// - tryb "Low latency" (~25 ms) do nagrywania z odsłuchem, tryb pełny (~45 ms) do miksu
// - wykrywanie tonacji z wokalu, wejście MIDI, presety, historia wysokości dla wykresu
class AIOTuneProcessor : public juce::AudioProcessor,
                         private juce::AudioProcessorValueTreeState::Listener,
                         private juce::AsyncUpdater
{
public:
    AIOTuneProcessor();
    ~AIOTuneProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AIO Tune"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // presety (ustawiane z wątku GUI)
    static const juce::StringArray& presetNames();
    void applyPreset (int index);

    // wykrywanie tonacji
    void startKeyDetection();
    void finishKeyDetection();
    bool isDetectingKey() const noexcept { return detecting.load(); }
    float getDetectSeconds() const noexcept { return (float) detectVoiced.load() / (float) juce::jmax (1.0, currentSr); }
    static constexpr float detectTargetSeconds = 8.0f;

    // historia wysokości (dla wykresu): wejście i wyjście w MIDI, -1 = brak tonu
    static constexpr int historySize = 600;   // 600 x 10 ms = 6 s
    std::array<std::atomic<float>, historySize> histIn {}, histOut {};
    std::atomic<int> histWrite { 0 };
    std::atomic<int> midiHeld { -1 };
    std::atomic<float> meterOut { -100.0f };

    int getLatencyMs() const noexcept { return juce::roundToInt (1000.0 * getLatencySamples() / juce::jmax (1.0, currentSr)); }

    static int scaleMask (int scale, int pitchClass);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String&, float) override;
    void handleAsyncUpdate() override;
    void setupEngine();
    void setParam (const char* id, float value);

    PsolaTuner psola;
    double currentSr = 48000.0;
    int blockSize = 512;
    std::vector<float> dryLine[2];
    int dryWrite = 0;
    juce::Array<int> heldNotes;
    juce::SmoothedValue<float> mixAmt, outGain, wetAmt;
    int histCounter = 0;

    std::atomic<bool> detecting { false };
    std::atomic<int64_t> detectVoiced { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AIOTuneProcessor)
};
