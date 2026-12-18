#pragma once
#include "HarmonyProcessor.h"
#include "../AIOStyle.h"
#include "BinaryData.h"

class AIOHarmonyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AIOHarmonyEditor (AIOHarmonyProcessor&);
    ~AIOHarmonyEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() { timerCallback(); }

private:
    void timerCallback() override;
    void drawKeyboard (juce::Graphics&, juce::Rectangle<int>);

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Section
    {
        juce::String title;
        std::vector<Knob*> knobs;
        juce::Rectangle<int> area;
        juce::ComboBox* combo = nullptr;
    };
    Knob* addKnob (const juce::String& id, const juce::String& name);

    AIOHarmonyProcessor& proc;
    aio::AIOLookAndFeel lnf;
    juce::Image background;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<Section> sections;   // 0 = Global, 1..4 = głosy

    juce::ComboBox keyBox, scaleBox, presetBox;
    std::array<juce::ComboBox, AIOHarmonyProcessor::numVoices> intervalBoxes;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, AIOHarmonyProcessor::numVoices> intervalAtts;
    juce::Label keyLabel, scaleLabel, presetLabel;
    juce::TextButton detectButton, bypassButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;
    double detectProgress = 0.0;
    juce::ProgressBar progress { detectProgress };

    juce::Rectangle<int> headerArea, keyArea, kbArea, infoArea;
    float lead = -1.0f;
    std::array<float, AIOHarmonyProcessor::numVoices> vn {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AIOHarmonyEditor)
};
