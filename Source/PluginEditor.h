#pragma once
#include "PluginProcessor.h"
#include "BinaryData.h"

class AIOLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AIOLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
};

class AIOVocalEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AIOVocalEditor (AIOVocalProcessor&);
    ~AIOVocalEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Section { juce::String title; std::vector<Knob*> knobs; juce::Rectangle<int> area; float extra = 0.0f; juce::Rectangle<int> extraArea {}; };

    Knob* addKnob (const juce::String& paramId, const juce::String& text);

    AIOVocalProcessor& proc;
    AIOLookAndFeel lnf;
    juce::Image background;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<Section> sections;

    juce::TextButton autoButton, bypassButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;
    juce::ComboBox styleBox, divBox, keyBox, scaleBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt;
    juce::Label keyLabel, scaleLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> styleAtt, divAtt;
    juce::Label divLabel;
    juce::TextEditor reportBox;
    juce::String shownReport;
    double learnProgress = 0.0;
    juce::ProgressBar progress { learnProgress };

    float mIn = -100, mOut = -100, mComp = 0, mDeess = 0;
    juce::Rectangle<int> meterArea, headerArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AIOVocalEditor)
};
