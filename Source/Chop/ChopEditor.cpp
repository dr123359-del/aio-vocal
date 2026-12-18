#include "ChopEditor.h"

using namespace aio;

namespace
{
    const char* const shortNames[] = { "", "S", "O", "R", "T", "H", "G" };

    juce::Colour eventColour (int e)
    {
        switch (e)
        {
            case AIOChopProcessor::Stutter:   return accent;
            case AIOChopProcessor::Octave:    return accent2;
            case AIOChopProcessor::Reverse:   return rose.brighter (0.35f);
            case AIOChopProcessor::TapeStop:  return rose.darker (0.2f);
            case AIOChopProcessor::HalfSpeed: return juce::Colour (0xff6f6c78);
            case AIOChopProcessor::Gate:      return juce::Colour (0xff3a1420);
            default:                          return juce::Colours::black.withAlpha (0.35f);
        }
    }
}

AIOChopEditor::Knob* AIOChopEditor::addKnob (const juce::String& id, const juce::String& name)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 16);
    k->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k->slider.setColour (juce::Slider::textBoxTextColourId, text);
    k->label.setText (name, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (serif (13.5f));
    k->label.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->slider);

    const juce::String unit = proc.apvts.getParameter (id)->getLabel();
    k->slider.textFromValueFunction = [unit] (double v) -> juce::String
    {
        if (unit == "st") return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " st";
        if (unit == "ms") return juce::String (v, 1) + " ms";
        return juce::String (juce::roundToInt (v * 100.0)) + " %";
    };
    k->slider.valueFromTextFunction = [unit] (const juce::String& t)
    {
        const double v = t.retainCharacters ("-0123456789.").getDoubleValue();
        return unit.isEmpty() ? v / 100.0 : v;
    };
    k->slider.updateText();
    knobs.push_back (std::move (k));
    return knobs.back().get();
}

AIOChopEditor::AIOChopEditor (AIOChopProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    background = juce::ImageCache::getFromMemory (BinaryData::background_png, BinaryData::background_pngSize);

    sections.push_back ({ "Glitch", { addKnob ("chaos", "Chaos"), addKnob ("mix", "Mix"), addKnob ("ramp", "Pitch Ramp"), addKnob ("fade", "Smooth") }, {} });
    sections.push_back ({ "Effects", { addKnob ("wStutter", "Stutter"), addKnob ("wOctave", "Octave"), addKnob ("wReverse", "Reverse"),
                                       addKnob ("wTape", "Tape Stop"), addKnob ("wHalf", "Half Speed"), addKnob ("wGate", "Gate") }, {} });

    auto setupLabel = [this] (juce::Label& l, const juce::String& t)
    {
        l.setText (t, juce::dontSendNotification);
        l.setFont (serif (14.0f));
        l.setColour (juce::Label::textColourId, dim);
        addAndMakeVisible (l);
    };
    setupLabel (rateLabel, "Rate");
    setupLabel (repeatLabel, "Repeat");
    setupLabel (patternLabel, "Pattern");
    setupLabel (presetLabel, "Preset");

    auto setupBox = [this] (juce::ComboBox& b, const char* id, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& att)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
            b.addItemList (c->choices, 1);
        addAndMakeVisible (b);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, b);
    };
    setupBox (rateBox, "rate", rateAtt);
    setupBox (repeatBox, "repeat", repeatAtt);
    setupBox (patternBox, "pattern", patternAtt);

    presetBox.setTextWhenNothingSelected ("choose a preset...");
    presetBox.addItemList (AIOChopProcessor::presetNames(), 1);
    presetBox.onChange = [this] { if (presetBox.getSelectedItemIndex() >= 0) proc.applyPreset (presetBox.getSelectedItemIndex()); };
    addAndMakeVisible (presetBox);

    newButton.setButtonText ("NEW PATTERN");
    newButton.onClick = [this] { proc.newPattern(); };
    addAndMakeVisible (newButton);

    bypassButton.setButtonText ("A/B");
    bypassButton.setClickingTogglesState (true);
    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypassButton);

    setSize (1100, 780);
    startTimerHz (30);
}

AIOChopEditor::~AIOChopEditor() { setLookAndFeel (nullptr); }

void AIOChopEditor::timerCallback()
{
    shownStep = proc.currentStep.load();
    repaint (patternArea);
}

void AIOChopEditor::drawPattern (juce::Graphics& g, juce::Rectangle<int> area)
{
    const int spb = proc.stepsPerBar();
    const int64_t step = shownStep;
    const int64_t bar = (int64_t) std::floor ((double) step / (double) spb);
    const int inBar = (int) (step - bar * spb);
    const float cw = (float) area.getWidth() / (float) spb;

    for (int s = 0; s < spb; ++s)
    {
        const int e = proc.patternEvent (bar, s);
        auto r = juce::Rectangle<float> ((float) area.getX() + cw * (float) s, (float) area.getY(), cw, (float) area.getHeight()).reduced (juce::jmin (3.0f, cw * 0.1f), 0.0f);
        const bool beat = (s * 4) % spb == 0;
        g.setColour (eventColour (e).withMultipliedAlpha (e == 0 ? 1.0f : 0.92f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (accent.withAlpha (beat ? 0.35f : 0.14f));
        g.drawRoundedRectangle (r, 3.0f, beat ? 1.2f : 0.8f);
        if (e != 0)
        {
            g.setColour (e == AIOChopProcessor::Gate || e == AIOChopProcessor::HalfSpeed || e == AIOChopProcessor::TapeStop ? text : juce::Colours::black);
            g.setFont (serif (juce::jmin (18.0f, cw * 0.6f), false, true));
            g.drawText (shortNames[e], r, juce::Justification::centred);
        }
        if (s == inBar)
        {   // bieżący krok: poświata
            g.setColour (accent.withAlpha (0.25f));
            g.drawRoundedRectangle (r.expanded (2.0f), 4.0f, 4.0f);
            g.setColour (accent);
            g.drawRoundedRectangle (r.expanded (1.0f), 4.0f, 1.6f);
        }
    }
}

void AIOChopEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    const auto full = getLocalBounds().toFloat();
    if (background.isValid())
        g.drawImage (background, full, juce::RectanglePlacement::fillDestination);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), 0, 0,
                                            juce::Colours::black.withAlpha (0.5f), 0, full.getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, full.getCentreX(), full.getCentreY(),
                                            juce::Colours::black.withAlpha (0.5f), 0, 0, true));
    g.fillAll();

    auto shadowText = [&] (const juce::String& txt, juce::Rectangle<int> r, juce::FontOptions f, juce::Colour c, juce::Justification j)
    {
        g.setFont (f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        for (auto [dx, dy] : { std::pair { 1, 1 }, std::pair { 2, 2 }, std::pair { -1, 1 }, std::pair { 1, -1 } })
            g.drawText (txt, r.translated (dx, dy), j);
        g.setColour (c);
        g.drawText (txt, r, j);
    };
    shadowText ("AIO Chop", headerArea.withWidth (300).withHeight (44), serif (38.0f, true), accent, juce::Justification::centredLeft);
    shadowText ("~ vocal glitch ~", headerArea.withWidth (300).withY (headerArea.getY() + 40).withHeight (16),
                serif (13.0f, true), text, juce::Justification::centredLeft);

    auto drawPanel = [&] (juce::Rectangle<int> area, const juce::String& title)
    {
        const auto r = area.toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (accent.withAlpha (0.14f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        if (title.isEmpty()) return;
        g.setColour (accent);
        g.setFont (serif (16.0f, true));
        g.drawText (title, area.withHeight (26).reduced (12, 0), juce::Justification::centredLeft);
        const float ly = (float) area.getY() + 26.0f;
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.45f), (float) area.getX() + 12, ly,
                                                 accent.withAlpha (0.0f), (float) area.getRight() - 12, ly, false));
        g.fillRect (juce::Rectangle<float> ((float) area.getX() + 12, ly, (float) area.getWidth() - 24, 1.0f));
        g.setColour (rose.withAlpha (0.9f));
        g.fillEllipse ((float) area.getRight() - 16, (float) area.getY() + 11, 4.0f, 4.0f);
    };

    drawPanel (patternArea, "Pattern");
    drawPanel (gridArea, "Grid");
    for (auto& s : sections) drawPanel (s.area, s.title);
    drawPattern (g, cellsArea);

    // stan zegara
    const int spb = proc.stepsPerBar();
    const int64_t bar = (int64_t) std::floor ((double) shownStep / (double) spb);
    g.setColour (text);
    g.setFont (serif (13.0f));
    g.drawText ("bar " + juce::String (bar + 1) + "   |   " + juce::String (proc.currentBpm.load(), 1) + " BPM   |   "
                    + (proc.hostPlaying.load() ? "synced to FL" : "free running (press play in FL to sync)"),
                patternArea.withHeight (26).reduced (24, 0), juce::Justification::centredRight);

    // legenda
    auto leg = patternArea.reduced (14, 0).withTop (cellsArea.getBottom() + 10).withHeight (18);
    g.setFont (serif (12.5f));
    for (int e = 1; e < AIOChopProcessor::numEvents; ++e)
    {
        auto item = leg.removeFromLeft (150);
        g.setColour (eventColour (e));
        g.fillRoundedRectangle (item.removeFromLeft (14).toFloat().reduced (0, 2), 2.0f);
        g.setColour (dim);
        g.drawText ("  " + juce::String (shortNames[e]) + " = " + AIOChopProcessor::eventNames()[e], item, juce::Justification::centredLeft);
    }

    auto hint = gridArea.reduced (14, 0).withTop (newButton.getBottom() + 10).withBottom (gridArea.getBottom() - 8);
    g.setColour (dim);
    g.setFont (serif (12.0f));
    g.drawFittedText ("MIDI trigger: C3 stutter, D3 octave, E3 reverse, F3 tape stop, G3 half speed, A3 gate",
                      hint, juce::Justification::topLeft, 3);
}

void AIOChopEditor::resized()
{
    auto b = getLocalBounds().reduced (18);
    auto header = b.removeFromTop (70);
    headerArea = header;
    {
        auto right = header.removeFromRight (520).withSizeKeepingCentre (520, 32);
        bypassButton.setBounds (right.removeFromRight (70));
        right.removeFromRight (12);
        presetBox.setBounds (right.removeFromRight (260));
        right.removeFromRight (8);
        presetLabel.setBounds (right.removeFromRight (60));
    }
    b.removeFromTop (8);

    const int gap = 14;
    patternArea = b.removeFromTop (190);
    cellsArea = patternArea.reduced (14, 0).withTrimmedTop (40).withHeight (100);

    b.removeFromTop (gap);
    auto mid = b.removeFromTop (230);
    gridArea = mid.removeFromLeft (340);
    mid.removeFromLeft (gap);
    sections[0].area = mid;
    {
        auto s = gridArea.reduced (14, 0);
        s.removeFromTop (38);
        auto row = [&] (juce::Label& l, juce::ComboBox& c)
        {
            auto r = s.removeFromTop (28);
            l.setBounds (r.removeFromLeft (70));
            c.setBounds (r);
            s.removeFromTop (8);
        };
        row (rateLabel, rateBox);
        row (repeatLabel, repeatBox);
        row (patternLabel, patternBox);
        newButton.setBounds (s.removeFromTop (30));
    }

    b.removeFromTop (gap);
    sections[1].area = b;

    for (auto& sec : sections)
    {
        auto inner = sec.area.reduced (10, 0);
        inner.removeFromTop (34);
        inner.removeFromBottom (8);
        const int kw = inner.getWidth() / (int) sec.knobs.size();
        for (auto* k : sec.knobs)
        {
            auto cell = inner.removeFromLeft (kw);
            k->label.setBounds (cell.removeFromBottom (22));
            k->slider.setBounds (cell.reduced (6, 0));
        }
    }
}
