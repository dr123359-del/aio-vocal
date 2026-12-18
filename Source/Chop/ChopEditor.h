#pragma once
#include "ChopProcessor.h"
#include "../AIOStyle.h"
#include "BinaryData.h"

class AIOChopEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AIOChopEditor (AIOChopProcessor&);
    ~AIOChopEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() { timerCallback(); }

private:
    void timerCallback() override;
    void drawPattern (juce::Graphics&, juce::Rectangle<int>);

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Section { juce::String title; std::vector<Knob*> knobs; juce::Rectangle<int> area; };
    Knob* addKnob (const juce::String& id, const juce::String& name);

    AIOChopProcessor& proc;
    aio::AIOLookAndFeel lnf;
    juce::Image background;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<Section> sections;   // 0 Glitch, 1 Effects

    juce::ComboBox rateBox, repeatBox, patternBox, presetBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAtt, repeatAtt, patternAtt;
    juce::Label rateLabel, repeatLabel, patternLabel, presetLabel;
    juce::TextButton newButton, bypassButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;

    juce::Rectangle<int> headerArea, patternArea, gridArea, cellsArea;
    int64_t shownStep = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AIOChopEditor)
};
