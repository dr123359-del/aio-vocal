#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "VocalAnalyzer.h"

class AIOVocalProcessor : public juce::AudioProcessor
{
public:
    AIOVocalProcessor();
    ~AIOVocalProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AIO Vocal"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ===== AUTO =====
    void startLearning();
    void finishLearning();           // analizuje i ustawia wszystkie parametry
    bool isLearning() const noexcept { return learning.load(); }
    float getLearnVoicedSeconds() const noexcept { return analyzer.getVoicedSeconds(); }
    bool learnBufferFull() const noexcept { return analyzer.isFull(); }
    bool hasAnalysis() const noexcept { return lastAnalysis.valid; }
    void applyAnalysis();            // ponownie (np. po zmianie stylu)
    juce::String getReport() const   { return report; }

    static constexpr float learnTargetSeconds = 12.0f;

    // ===== mierniki =====
    std::atomic<float> meterIn { -100.0f }, meterOut { -100.0f }, meterComp { 0.0f }, meterDeess { 0.0f };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray styleNames;

private:
    using Filter = juce::dsp::IIR::Filter<float>;
    using Coefs  = juce::dsp::IIR::Coefficients<float>;

    void updateDsp();
    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void setParam (const char* id, float value);

    double sr = 44100.0;
    int maxBlock = 512;

    // tor: HPF -> gate -> EQ korekcyjny -> kompresor -> de-esser -> saturacja -> EQ barwy -> (delay, reverb) -> limiter
    std::array<Filter, 2> hpf1, hpf2, mudEq, boxEq, harshEq, lowShelf, presEq, airShelf, revHp, dlyLp;
    juce::dsp::NoiseGate<float> gate;
    juce::dsp::Compressor<float> comp;
    juce::dsp::LinkwitzRileyFilter<float> deessSplit;
    juce::dsp::Reverb reverb;
    float limGain = 1.0f, limRelCoef = 0.001f;
    juce::SmoothedValue<float> inGain, outGain, makeup, satDrive, dlyMix, revMix;

    std::array<float, 9> lastFilterVals {};
    float deessEnv = 0.0f, deessAtt = 0.0f, deessRel = 0.0f;

    juce::AudioBuffer<float> dryBuf, delayLine, fxBuf, revBuf;
    int delayWrite = 0;
    float delaySamples = 22050.0f;

    juce::AudioBuffer<float> monoBuf;
    VocalAnalyzer analyzer;
    std::atomic<bool> learning { false };
    juce::SpinLock analyzerLock;
    VocalAnalyzer::Result lastAnalysis;
    juce::String report { juce::String::fromUTF8 ("Kliknij AUTO i puść wokal (najlepiej cały refren / zwrotkę).") };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AIOVocalProcessor)
};
