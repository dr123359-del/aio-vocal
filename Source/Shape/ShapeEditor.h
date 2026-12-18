#pragma once
#include "ShapeProcessor.h"
#include "../AIOStyle.h"
#include "BinaryData.h"

// Edytor krzywej jednej ścieżki: klik = nowy punkt, przeciąganie = przesuwanie, podwójny klik = usunięcie
class CurveEditor : public juce::Component
{
public:
    explicit CurveEditor (AIOShapeProcessor& p) : proc (p) {}
    void setLane (int l) { lane = l; selected = -1; repaint(); }
    void setSnap (bool s) { snap = s; }
    int getLane() const { return lane; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { selected = -1; }
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (14.0f, 12.0f).withTrimmedLeft (36.0f); }
    juce::Point<float> toScreen (juce::Point<float> v) const;
    juce::Point<float> fromScreen (juce::Point<float> s) const;
    int hit (juce::Point<float> s) const;

    AIOShapeProcessor& proc;
    int lane = 1, selected = -1;
    bool snap = true;
};

class AIOShapeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AIOShapeEditor (AIOShapeProcessor&);
    ~AIOShapeEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() { timerCallback(); }
    void showLane (int lane);

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    void setupKnob (Knob&, const juce::String& id, const juce::String& name);

    AIOShapeProcessor& proc;
    aio::AIOLookAndFeel lnf;
    juce::Image background;
    CurveEditor curve;

    std::array<juce::TextButton, AIOShapeProcessor::numLanes> tabs;
    juce::TextButton onButton, snapButton, clearButton, bypassButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt, bypassAtt;
    juce::ComboBox rateBox, shapeBox, presetBox, typeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAtt, typeAtt;
    juce::Label rateLabel, shapeLabel, presetLabel, typeLabel;
    Knob depth, reso, mix, out;

    juce::Rectangle<int> headerArea, curveArea, laneArea, globalArea;
    int lane = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AIOShapeEditor)
};
