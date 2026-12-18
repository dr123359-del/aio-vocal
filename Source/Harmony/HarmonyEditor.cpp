#include "HarmonyEditor.h"

using namespace aio;

namespace
{
    const char* const noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    juce::String noteName (int midi) { return juce::String (noteNames[((midi % 12) + 12) % 12]) + juce::String (midi / 12 - 1); }
    constexpr int kbLow = 36, kbHigh = 84;   // C2 .. C6
    bool isBlack (int m) { const int pc = ((m % 12) + 12) % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
}

AIOHarmonyEditor::Knob* AIOHarmonyEditor::addKnob (const juce::String& id, const juce::String& name)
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

    const bool isPercent = id == "lead" || id == "width" || id == "humanize" || id == "tone";
    const bool isSpeed = id == "speed", isPan = id.startsWith ("pan");
    const juce::String unit = proc.apvts.getParameter (id)->getLabel();
    k->slider.textFromValueFunction = [isPercent, isSpeed, isPan, unit] (double v) -> juce::String
    {
        if (isPercent) return juce::String (juce::roundToInt (v * 100.0)) + " %";
        if (isSpeed) return juce::String (juce::roundToInt (0.5 + v * v * 250.0)) + " ms";
        if (isPan) return std::abs (v) < 0.01 ? juce::String ("C") : juce::String (juce::roundToInt (std::abs (v) * 100.0)) + (v < 0 ? " L" : " R");
        if (unit == "st") return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " st";
        if (unit == "dB") return v <= -23.95 ? juce::String ("-inf") : (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB";
        return juce::String (v, 1) + " " + unit;
    };
    k->slider.valueFromTextFunction = [isPercent, isSpeed, isPan] (const juce::String& t)
    {
        const double v = t.retainCharacters ("-0123456789.").getDoubleValue();
        if (isPercent) return v / 100.0;
        if (isSpeed) return std::sqrt (juce::jmax (0.0, (v - 0.5) / 250.0));
        if (isPan) return (t.containsIgnoreCase ("L") ? -v : v) / 100.0;
        return v;
    };
    k->slider.updateText();
    knobs.push_back (std::move (k));
    return knobs.back().get();
}

AIOHarmonyEditor::AIOHarmonyEditor (AIOHarmonyProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    background = juce::ImageCache::getFromMemory (BinaryData::background_png, BinaryData::background_pngSize);

    sections.push_back ({ "Global", { addKnob ("lead", "Lead"), addKnob ("harm", "Harmonies"), addKnob ("width", "Width"),
                                      addKnob ("humanize", "Humanize"), addKnob ("speed", "Retune Speed"), addKnob ("tone", "Darken") }, {} });
    for (int v = 0; v < AIOHarmonyProcessor::numVoices; ++v)
    {
        const juce::String n (v + 1);
        auto& box = intervalBoxes[(size_t) v];
        box.addItemList (AIOHarmonyProcessor::intervalNames(), 1);
        addAndMakeVisible (box);
        intervalAtts[(size_t) v] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "int" + n, box);
        sections.push_back ({ "Voice " + n, { addKnob ("lvl" + n, "Level"), addKnob ("pan" + n, "Pan"), addKnob ("fmt" + n, "Formant") }, {}, &box });
    }

    auto setupLabel = [this] (juce::Label& l, const juce::String& t)
    {
        l.setText (t, juce::dontSendNotification);
        l.setFont (serif (14.0f));
        l.setColour (juce::Label::textColourId, dim);
        addAndMakeVisible (l);
    };
    setupLabel (keyLabel, "Key");
    setupLabel (scaleLabel, "Scale");
    setupLabel (presetLabel, "Preset");

    for (auto* name : noteNames) keyBox.addItem (name, keyBox.getNumItems() + 1);
    for (auto* name : { "Major", "Minor", "Chromatic", "Harmonic Minor", "Minor Pentatonic", "Major Pentatonic" })
        scaleBox.addItem (name, scaleBox.getNumItems() + 1);
    addAndMakeVisible (keyBox);
    addAndMakeVisible (scaleBox);
    keyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "key", keyBox);
    scaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "scale", scaleBox);

    presetBox.setTextWhenNothingSelected ("choose a preset...");
    presetBox.addItemList (AIOHarmonyProcessor::presetNames(), 1);
    presetBox.onChange = [this] { if (presetBox.getSelectedItemIndex() >= 0) proc.applyPreset (presetBox.getSelectedItemIndex()); };
    addAndMakeVisible (presetBox);

    detectButton.setButtonText ("DETECT KEY");
    detectButton.onClick = [this] { if (proc.isDetectingKey()) proc.finishKeyDetection(); else proc.startKeyDetection(); };
    addAndMakeVisible (detectButton);
    addChildComponent (progress);
    progress.setPercentageDisplay (false);

    bypassButton.setButtonText ("A/B");
    bypassButton.setClickingTogglesState (true);
    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypassButton);

    vn.fill (-1.0f);
    setSize (1100, 740);
    startTimerHz (30);
}

AIOHarmonyEditor::~AIOHarmonyEditor() { setLookAndFeel (nullptr); }

void AIOHarmonyEditor::timerCallback()
{
    if (proc.isDetectingKey())
    {
        detectProgress = juce::jlimit (0.0, 1.0, (double) proc.getDetectSeconds() / AIOHarmonyProcessor::detectTargetSeconds);
        if (detectProgress >= 1.0) proc.finishKeyDetection();
    }
    const bool det = proc.isDetectingKey();
    detectButton.setToggleState (det, juce::dontSendNotification);
    detectButton.setButtonText (det ? "LISTENING... (click to stop)" : "DETECT KEY");
    progress.setVisible (det);

    lead = proc.leadNote.load();
    for (int v = 0; v < AIOHarmonyProcessor::numVoices; ++v) vn[(size_t) v] = proc.voiceNote[(size_t) v].load();
    repaint (kbArea);
    repaint (infoArea);
}

void AIOHarmonyEditor::drawKeyboard (juce::Graphics& g, juce::Rectangle<int> area)
{
    int whites = 0;
    for (int m = kbLow; m <= kbHigh; ++m) if (! isBlack (m)) ++whites;
    const float ww = (float) area.getWidth() / (float) whites;
    const float h = (float) area.getHeight();
    const int key = (int) proc.apvts.getRawParameterValue ("key")->load();
    const int scale = (int) proc.apvts.getRawParameterValue ("scale")->load();

    auto keyRect = [&] (int m) -> juce::Rectangle<float>
    {
        int wi = 0;
        for (int k = kbLow; k < m; ++k) if (! isBlack (k)) ++wi;
        if (! isBlack (m)) return { (float) area.getX() + ww * (float) wi, (float) area.getY(), ww, h };
        return { (float) area.getX() + ww * (float) wi - ww * 0.3f, (float) area.getY(), ww * 0.6f, h * 0.6f };
    };

    // podświetlenie: prowadzący (kość słoniowa) i głosy (róża z numerem)
    auto colourFor = [&] (int m, int& voiceIdx) -> juce::Colour
    {
        voiceIdx = -1;
        for (int v = 0; v < AIOHarmonyProcessor::numVoices; ++v)
            if (vn[(size_t) v] > 0.0f && juce::roundToInt (vn[(size_t) v]) == m) { voiceIdx = v; return rose.brighter (0.25f); }
        if (lead > 0.0f && juce::roundToInt (lead) == m) return juce::Colour (0xff3c3c46);
        return juce::Colours::transparentBlack;
    };

    for (int pass = 0; pass < 2; ++pass)
        for (int m = kbLow; m <= kbHigh; ++m)
        {
            if (isBlack (m) != (pass == 1)) continue;
            auto r = keyRect (m).reduced (1.0f, 0.0f);
            const bool black = pass == 1;
            g.setColour (black ? juce::Colour (0xff0c0c0e) : juce::Colour (0xffd9d6d0).withAlpha (0.82f));
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.drawRoundedRectangle (r, 2.0f, 0.8f);
            if (PsolaTuner::inScale (m, key, scale))
            {   // kropka: dźwięk skali
                g.setColour (black ? accent.withAlpha (0.5f) : juce::Colours::black.withAlpha (0.35f));
                g.fillEllipse (r.getCentreX() - 2.0f, r.getBottom() - 10.0f, 4.0f, 4.0f);
            }
            int vi = -1;
            const auto c = colourFor (m, vi);
            if (! c.isTransparent())
            {
                g.setColour (c.withAlpha (0.9f));
                g.fillRoundedRectangle (r.reduced (2.0f).withTrimmedTop (r.getHeight() * 0.35f), 2.0f);
                g.setColour (vi >= 0 ? juce::Colours::black : accent);
                g.setFont (serif (12.0f, false, true));
                g.drawText (vi >= 0 ? juce::String (vi + 1) : juce::String ("L"), r.withTrimmedTop (r.getHeight() * 0.45f), juce::Justification::centred);
            }
            if (! black && m % 12 == 0)
            {
                g.setColour (juce::Colours::black.withAlpha (0.6f));
                g.setFont (serif (10.0f, false));
                g.drawText (noteName (m), r.removeFromBottom (14.0f).translated (0, -12.0f), juce::Justification::centred);
            }
        }
}

void AIOHarmonyEditor::paint (juce::Graphics& g)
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
    shadowText ("AIO Harmony", headerArea.withWidth (300).withHeight (44), serif (38.0f, true), accent, juce::Justification::centredLeft);
    shadowText ("~ vocal harmonizer ~", headerArea.withWidth (300).withY (headerArea.getY() + 40).withHeight (16),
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

    drawPanel (keyArea, "Key & Mode");
    for (auto& s : sections) drawPanel (s.area, s.title);
    const auto kbPanel = kbArea.expanded (12, 0).withTop (kbArea.getY() - 34).withBottom (kbArea.getBottom() + 10);
    drawPanel (kbPanel, "Notes");
    drawKeyboard (g, kbArea);

    // linia stanu: prowadzący -> głosy
    juce::String line;
    if (lead > 0.0f)
    {
        line = "lead " + noteName (juce::roundToInt (lead));
        for (int v = 0; v < AIOHarmonyProcessor::numVoices; ++v)
            if (vn[(size_t) v] > 0.0f) line << "   |   " << (v + 1) << ": " << noteName (juce::roundToInt (vn[(size_t) v]));
    }
    else line = "sing to see the harmony notes";
    g.setColour (text);
    g.setFont (serif (13.0f));
    g.drawText (line, infoArea, juce::Justification::centredRight);

    auto st = keyArea.reduced (14, 0).withTop (detectButton.getBottom() + 14).withBottom (keyArea.getBottom() - 8);
    g.setFont (serif (12.5f));
    if (proc.midiMode.load())
    {
        g.setColour (accent);
        g.drawFittedText ("MIDI: voices sing the chord you play", st, juce::Justification::topLeft, 2);
    }
    else
    {
        g.setColour (dim);
        g.drawFittedText ("Play a chord via MIDI and the voices sing its notes.", st, juce::Justification::topLeft, 3);
    }
}

void AIOHarmonyEditor::resized()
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
    auto top = b.removeFromTop (210);
    keyArea = top.removeFromLeft (300);
    top.removeFromLeft (gap);
    sections[0].area = top;
    {
        auto s = keyArea.reduced (14, 0);
        s.removeFromTop (36);
        auto row = [&] (juce::Label& l, juce::ComboBox& c)
        {
            auto r = s.removeFromTop (30);
            l.setBounds (r.removeFromLeft (60));
            c.setBounds (r);
            s.removeFromTop (8);
        };
        row (keyLabel, keyBox);
        row (scaleLabel, scaleBox);
        detectButton.setBounds (s.removeFromTop (32));
        progress.setBounds (s.removeFromTop (6).withTrimmedTop (2));
    }

    b.removeFromTop (gap);
    auto kb = b.removeFromTop (150);
    kbArea = kb.reduced (12, 0).withTrimmedTop (34).withTrimmedBottom (10);
    infoArea = kb.reduced (16, 0).withHeight (26).withTrimmedLeft (100).withTrimmedRight (16);

    b.removeFromTop (gap);
    const int vw = (b.getWidth() - gap * 3) / 4;
    for (int v = 1; v <= AIOHarmonyProcessor::numVoices; ++v)
    {
        sections[(size_t) v].area = v == AIOHarmonyProcessor::numVoices ? b : b.removeFromLeft (vw);
        if (v < AIOHarmonyProcessor::numVoices) b.removeFromLeft (gap);
    }

    for (auto& sec : sections)
    {
        auto inner = sec.area.reduced (10, 0);
        inner.removeFromTop (34);
        if (sec.combo != nullptr)
        {
            sec.combo->setBounds (inner.removeFromTop (28));
            inner.removeFromTop (6);
        }
        inner.removeFromBottom (8);
        const int kw = inner.getWidth() / (int) sec.knobs.size();
        for (auto* k : sec.knobs)
        {
            auto cell = inner.removeFromLeft (kw);
            k->label.setBounds (cell.removeFromBottom (22));
            k->slider.setBounds (cell.reduced (2, 0));
        }
    }
}
