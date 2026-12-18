#pragma once
#include "RefAnalysis.h"
#include "../AIOStyle.h"
#include "BinaryData.h"

// Główne okno AIO Reference: referencja vs twój miks
class RefComponent : public juce::Component,
                     public juce::FileDragAndDropTarget,
                     private juce::Timer
{
public:
    RefComponent();
    ~RefComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int x, int) override { dragSide = x < getWidth() / 2 ? 0 : 1; repaint(); }
    void fileDragMove (const juce::StringArray&, int x, int) override { const int s = x < getWidth() / 2 ? 0 : 1; if (s != dragSide) { dragSide = s; repaint(); } }
    void fileDragExit (const juce::StringArray&) override { dragSide = -1; repaint(); }

    void load (int slot, const juce::File& f);
    void setResult (int slot, const ref::Result& r);   // też do testów

private:
    void timerCallback() override;
    void updateAdvice();
    void drawCard (juce::Graphics&, int slot, juce::Rectangle<int>);
    void drawSpectrum (juce::Graphics&, juce::Rectangle<int>);
    void drawBands (juce::Graphics&, juce::Rectangle<int>);

    struct Job : juce::Thread
    {
        Job (RefComponent& o, int s, juce::File f) : juce::Thread ("AIO Reference analysis"), owner (o), slot (s), file (std::move (f)) {}
        void run() override;
        RefComponent& owner;
        int slot;
        juce::File file;
        std::atomic<float> progress { 0.0f };
        std::atomic<bool> cancel { false };
    };

    aio::AIOLookAndFeel lnf;
    juce::Image background;
    std::array<std::unique_ptr<Job>, 2> jobs;
    std::array<ref::Result, 2> results;
    std::array<juce::String, 2> pendingName;
    std::array<juce::TextButton, 2> loadButtons;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TextEditor adviceBox;
    juce::TextButton copyButton;
    int score = -1, dragSide = -1;

    juce::Rectangle<int> headerArea, cardArea[2], spectrumArea, bandsArea, adviceArea;
};
