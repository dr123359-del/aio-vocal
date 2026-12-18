#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

// AIO Shape: rysowane krzywe zsynchronizowane z tempem na 4 ścieżkach:
//  TIME   - przesunięcie odczytu w czasie (half-time, tape stop, scratch, reverse, stutter)
//  VOLUME - głośność (sidechain, gate), FILTER - odcięcie filtra, PAN - panorama.
// Krzywe: punkty (x = pozycja w cyklu 0..1, y = 0..1), zapisywane w stanie projektu.
class AIOShapeProcessor : public juce::AudioProcessor
{
public:
    enum Lane { Time = 0, Volume, Filter, Pan, numLanes };
    using Curve = std::vector<juce::Point<float>>;
    static constexpr int maxPoints = 256;

    AIOShapeProcessor();
    ~AIOShapeProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AIO Shape"; }
    bool acceptsMidi() const override { return false; }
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

    // krzywe (wątek GUI)
    Curve getCurve (int lane) const { return curves[(size_t) lane]; }
    void setCurve (int lane, const Curve& c);
    static const juce::StringArray& laneShapeNames (int lane);
    static Curve laneShape (int lane, int index);
    static const juce::StringArray& presetNames();
    void applyPreset (int index);
    static const char* laneId (int lane);

    double lanePhase (int lane) const;   // pozycja odtwarzania w cyklu ścieżki (dla GUI)
    std::atomic<double> ppqNow { 0.0 };
    std::atomic<bool> hostPlaying { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setParam (const juce::String& id, float value);
    void publish (int lane);
    void loadCurvesFromState();
    float lookup (int lane, double phase);
    double laneBeats (int lane) const;

    std::array<Curve, numLanes> curves;
    // kopie punktów dla wątku audio (podwójny bufor)
    struct Points { int n = 0; std::array<juce::Point<float>, maxPoints> pts {}; };
    std::array<std::array<Points, 2>, numLanes> audioPts {};
    std::array<std::atomic<int>, numLanes> activePts {};
    std::array<int, numLanes> segCache {};

    double currentSr = 48000.0, freePpq = 0.0;
    std::vector<float> ring[2];
    int ringSize = 1, write = 0;
    double prevDelay = 0.0, oldDelay = 0.0;
    int xfadeLeft = 0, xfadeLen = 240;
    float volSm = 1.0f, panSm = 0.0f, cutSm = 1.0f;
    float svfIc1[2] {}, svfIc2[2] {};
    float svfG = 1.0f, svfK = 1.4f;
    int coefCounter = 0;
    juce::SmoothedValue<float> wetAmt, mixAmt, outGain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AIOShapeProcessor)
};
