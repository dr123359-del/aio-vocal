#pragma once
#include "TuneProcessor.h"
#include "../AIOStyle.h"
#include "BinaryData.h"

class AIOTuneEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AIOTuneEditor (AIOTuneProcessor&);
    ~AIOTuneEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() { timerCallback(); }

private:
    void timerCallback() override;
    void drawGraph (juce::Graphics&, juce::Rectangle<int>);

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Section { juce::String title; std::vector<Knob*> knobs; juce::Rectangle<int> area; };
    Knob* addKnob (const juce::String& id, const juce::String& name);

    AIOTuneProcessor& proc;
    aio::AIOLookAndFeel lnf;
    juce::Image background;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<Section> sections;

    juce::ComboBox keyBox, scaleBox, presetBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt;
    juce::Label keyLabel, scaleLabel, presetLabel;
    juce::TextButton detectButton, lowLatButton, bypassButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lowLatAtt, bypassAtt;
    double detectProgress = 0.0;
    juce::ProgressBar progress { detectProgress };

    juce::Rectangle<int> headerArea, graphArea, sideArea, infoArea;
    std::array<float, AIOTuneProcessor::historySize> in {}, out {};
    float viewCentre = 57.0f;
    float shownIn = -1.0f, shownOut = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AIOTuneEditor)
};
