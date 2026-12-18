#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "VocalAnalyzer.h"
#include "PitchTools.h"

class AIOVocalProcessor : public juce::AudioProcessor,
                          private juce::AudioProcessorValueTreeState::Listener,
                          private juce::AsyncUpdater
{
public:
    AIOVocalProcessor();
    ~AIOVocalProcessor() override;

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
    void applyAnalysis();            // ustawia preset stylu (dopasowany do analizy, jeśli była)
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
    void parameterChanged (const juce::String& id, float) override;   // zmiana stylu -> załaduj preset
    void handleAsyncUpdate() override;
    std::atomic<int> lastAppliedStyle { 0 };
    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void setParam (const char* id, float value);

    double sr = 44100.0;
    int maxBlock = 512;

    // tor: HPF -> gate -> EQ korekcyjny -> kompresor -> de-esser -> saturacja -> EQ barwy -> (delay, reverb) -> limiter
    std::array<Filter, 2> hpf1, hpf2, mudEq, boxEq, harshEq, lowShelf, presEq, airShelf, revHp, dlyLp, lofiHp, lofiLp;
    juce::dsp::NoiseGate<float> gate;
    juce::dsp::Compressor<float> comp;
    juce::dsp::LinkwitzRileyFilter<float> deessSplit;
    juce::dsp::Reverb reverb;
    float limGain = 1.0f, limRelCoef = 0.001f;
    juce::SmoothedValue<float> inGain, outGain, makeup, satDrive, dlyMix, revMix, distAmt, widthAmt, wetAmt, pitchMixAmt, wobbleAmt;
    juce::AudioBuffer<float> dblLine;
    juce::AudioBuffer<float> wbLine;
    int wbWrite = 0;
    PitchShifter creativeShifter, tuneShifter;
    YinDetector yin;
    float tuneCorr = 0.0f, tuneTarget = 0.0f;
    juce::SmoothedValue<float> tuneMix;
    std::array<float, 12> pitchClassHist {};
    int detectedKey = -1, detectedMode = 1;
    juce::dsp::LinkwitzRileyFilter<float> ottSplit1, ottSplit2;
    std::array<float, 3> ottEnv {};
    float ottAtt = 0.01f, ottRel = 0.001f;
    juce::AudioBuffer<float> glitchBuf;
    int glitchPos = 0, glitchStepLen = 6000, glitchLoop = 1;
    bool glitchActive = false;
    float wowPhase = 0.0f, flutterPhase = 0.0f;
    float holdCount = 0.0f, held[2] {};
    float crackleEnv = 0.0f;
    juce::Random rng;
    int dblWrite = 0;
    float lfoPhase = 0.0f;

    std::array<float, 10> lastFilterVals {};
    float deessEnv = 0.0f, deessAtt = 0.0f, deessRel = 0.0f;

    juce::AudioBuffer<float> dryBuf, delayLine, fxBuf, revBuf;
    int delayWrite = 0;
    float delaySamples = 22050.0f;

    juce::AudioBuffer<float> monoBuf;
    VocalAnalyzer analyzer;
    std::atomic<bool> learning { false };
    juce::SpinLock analyzerLock;
    VocalAnalyzer::Result lastAnalysis;
    juce::String report { "Click AUTO and play your vocal (ideally a full verse or hook)." };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AIOVocalProcessor)
};
