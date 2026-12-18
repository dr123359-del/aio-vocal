#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

// AIO Chop: glitch wokalu zsynchronizowany z tempem.
// Na każdym kroku siatki (1/4 .. 1/32) losowany jest efekt: stutter, octave stutter, reverse, tape stop,
// half speed albo gate. Wzór może się powtarzać co 1/2/4 takty. Nuty MIDI wyzwalają efekty ręcznie.
// Działa na przeszłym dźwięku - zero opóźnienia.
class AIOChopProcessor : public juce::AudioProcessor
{
public:
    enum Event { Pass = 0, Stutter, Octave, Reverse, TapeStop, HalfSpeed, Gate, numEvents };
    static constexpr int numFx = numEvents - 1;

    AIOChopProcessor();
    ~AIOChopProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AIO Chop"; }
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

    static const juce::StringArray& presetNames();
    static const juce::StringArray& eventNames();
    void applyPreset (int index);
    void newPattern();

    // wzór: efekt dla kroku w takcie (deterministyczny, ten sam w audio i w GUI)
    int patternEvent (int64_t bar, int stepInBar) const;
    int stepsPerBar() const;

    // stan dla GUI
    std::atomic<int64_t> currentStep { 0 };
    std::atomic<int> currentEvent { 0 };
    std::atomic<bool> hostPlaying { false };
    std::atomic<float> currentBpm { 120.0f };
    std::array<std::atomic<int>, numEvents> eventCounts {};   // statystyka (test)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setParam (const juce::String& id, float value);
    void startEvent (int type, double stepLenSamples);
    double beatsPerStep() const;

    double currentSr = 48000.0;
    std::vector<float> ring[2];
    int ringSize = 0, write = 0;

    // bieżące zdarzenie
    int evType = Pass;
    int evStart = 0;            // pozycja zapisu w chwili startu
    double evLen = 1.0, evT = 0.0, evRead = 0.0, sliceLen = 1.0;
    double freePpq = 0.0;
    int64_t lastStep = -1;
    juce::Array<int> heldNotes;
    int midiForced = -1;
    juce::SmoothedValue<float> wetAmt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AIOChopProcessor)
};
