#include "TuneEditor.h"

using namespace aio;

namespace
{
    const char* const noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    juce::String noteName (int midi) { return juce::String (noteNames[((midi % 12) + 12) % 12]) + juce::String (midi / 12 - 1); }
}

AIOTuneEditor::Knob* AIOTuneEditor::addKnob (const juce::String& id, const juce::String& name)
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

    const bool isPercent = id == "amount" || id == "humanize" || id == "flex" || id == "vibDepth" || id == "mix";
    const bool isSpeed = id == "speed";
    const juce::String unit = proc.apvts.getParameter (id)->getLabel();
    k->slider.textFromValueFunction = [isPercent, isSpeed, unit] (double v) -> juce::String
    {
        if (isPercent) return juce::String (juce::roundToInt (v * 100.0)) + " %";
        if (isSpeed) return juce::String (juce::roundToInt (0.5 + v * v * 250.0)) + " ms";   // czas dojścia do nuty
        if (unit == "st") return (v > 0.05 ? "+" : "") + juce::String (v, std::abs (v - std::round (v)) < 0.01 ? 0 : 1) + " st";
        if (unit == "dB") return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB";
        return juce::String (v, 1) + " " + unit;
    };
    k->slider.valueFromTextFunction = [isPercent, isSpeed] (const juce::String& t)
    {
        const double v = t.retainCharacters ("-0123456789.").getDoubleValue();
        if (isPercent) return v / 100.0;
        if (isSpeed) return std::sqrt (juce::jmax (0.0, (v - 0.5) / 250.0));
        return v;
    };
    k->slider.updateText();
    knobs.push_back (std::move (k));
    return knobs.back().get();
}

AIOTuneEditor::AIOTuneEditor (AIOTuneProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    background = juce::ImageCache::getFromMemory (BinaryData::background_png, BinaryData::background_pngSize);

    sections.push_back ({ "Correction", { addKnob ("speed", "Retune Speed"), addKnob ("amount", "Amount"),
                                          addKnob ("humanize", "Humanize"), addKnob ("flex", "Flex-Tune") }, {} });
    sections.push_back ({ "Voice", { addKnob ("formant", "Formant"), addKnob ("transpose", "Transpose"),
                                     addKnob ("vibDepth", "Vibrato"), addKnob ("vibRate", "Vib Rate") }, {} });
    sections.push_back ({ "Output", { addKnob ("mix", "Mix"), addKnob ("outGain", "Output") }, {} });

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
    presetBox.addItemList (AIOTuneProcessor::presetNames(), 1);
    presetBox.onChange = [this]
    {
        if (presetBox.getSelectedItemIndex() >= 0) proc.applyPreset (presetBox.getSelectedItemIndex());
    };
    addAndMakeVisible (presetBox);

    detectButton.setButtonText ("DETECT KEY");
    detectButton.setClickingTogglesState (false);
    detectButton.onClick = [this]
    {
        if (proc.isDetectingKey()) proc.finishKeyDetection();
        else proc.startKeyDetection();
    };
    addAndMakeVisible (detectButton);
    addChildComponent (progress);
    progress.setPercentageDisplay (false);

    lowLatButton.setButtonText ("LOW LATENCY (recording)");
    lowLatButton.setClickingTogglesState (true);
    addAndMakeVisible (lowLatButton);
    lowLatAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "lowLatency", lowLatButton);

    bypassButton.setButtonText ("A/B");
    bypassButton.setClickingTogglesState (true);
    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypassButton);

    in.fill (-1.0f);
    out.fill (-1.0f);
    setSize (1100, 720);
    startTimerHz (30);
}

AIOTuneEditor::~AIOTuneEditor() { setLookAndFeel (nullptr); }

void AIOTuneEditor::timerCallback()
{
    if (proc.isDetectingKey())
    {
        detectProgress = juce::jlimit (0.0, 1.0, (double) proc.getDetectSeconds() / AIOTuneProcessor::detectTargetSeconds);
        if (detectProgress >= 1.0) proc.finishKeyDetection();
    }
    const bool det = proc.isDetectingKey();
    detectButton.setToggleState (det, juce::dontSendNotification);
    detectButton.setButtonText (det ? "LISTENING... (click to stop)" : "DETECT KEY");
    progress.setVisible (det);

    // kopia historii: od najstarszej do najnowszej
    const int w = proc.histWrite.load (std::memory_order_acquire);
    constexpr int N = AIOTuneProcessor::historySize;
    for (int i = 0; i < N; ++i)
    {
        const int idx = (w + 1 + i) % N;
        in[(size_t) i] = proc.histIn[(size_t) idx].load (std::memory_order_relaxed);
        out[(size_t) i] = proc.histOut[(size_t) idx].load (std::memory_order_relaxed);
    }

    // środek widoku podąża za śpiewem
    float sum = 0.0f; int cnt = 0;
    for (int i = N - 200; i < N; ++i) if (in[(size_t) i] > 0.0f) { sum += in[(size_t) i]; ++cnt; }
    if (cnt > 10) viewCentre += (sum / (float) cnt - viewCentre) * 0.08f;

    // odczyt bieżącej nuty (ostatnie 50 ms)
    shownIn = shownOut = -1.0f;
    for (int i = N - 5; i < N; ++i) if (in[(size_t) i] > 0.0f) { shownIn = in[(size_t) i]; shownOut = out[(size_t) i]; }

    repaint (graphArea);
    repaint (infoArea);
}

void AIOTuneEditor::drawGraph (juce::Graphics& g, juce::Rectangle<int> area)
{
    const auto r = area.toFloat();
    constexpr float range = 9.0f;   // półtony w górę i w dół od środka
    const float lo = viewCentre - range, hi = viewCentre + range;
    auto yOf = [&] (float midi) { return r.getBottom() - (midi - lo) / (hi - lo) * r.getHeight(); };
    const int key = (int) proc.apvts.getRawParameterValue ("key")->load();
    const int scale = (int) proc.apvts.getRawParameterValue ("scale")->load();
    const float labelW = 40.0f;

    // siatka nut: dźwięki skali jaśniej, tonika w kolorze róży
    for (int m = (int) std::ceil (lo); m <= (int) std::floor (hi); ++m)
    {
        const float y = yOf ((float) m);
        const int pc = ((m % 12) + 12) % 12;
        const bool inScale = AIOTuneProcessor::scaleMask (scale, pc - key) != 0;
        const bool tonic = pc == key;
        g.setColour (tonic ? rose.withAlpha (0.55f) : accent.withAlpha (inScale ? 0.14f : 0.04f));
        g.fillRect (juce::Rectangle<float> (r.getX() + labelW, y - 0.5f, r.getWidth() - labelW, 1.0f));
        if (inScale)
        {
            g.setColour (tonic ? rose.brighter (0.6f) : dim);
            g.setFont (serif (11.0f, false));
            g.drawText (noteName (m), juce::Rectangle<float> (r.getX() + 4, y - 7, labelW - 8, 14), juce::Justification::centredLeft);
        }
    }

    constexpr int N = AIOTuneProcessor::historySize;
    const float x0 = r.getX() + labelW, dx = (r.getWidth() - labelW) / (float) (N - 1);
    auto makePath = [&] (const std::array<float, N>& v)
    {
        juce::Path p;
        bool drawing = false;
        for (int i = 0; i < N; ++i)
        {
            const float m = v[(size_t) i];
            if (m <= 0.0f || m < lo - 3 || m > hi + 3) { drawing = false; continue; }
            const float x = x0 + dx * (float) i, y = yOf (m);
            if (! drawing) { p.startNewSubPath (x, y); drawing = true; }
            else p.lineTo (x, y);
        }
        return p;
    };

    g.saveState();
    g.reduceClipRegion (area);
    const auto pin = makePath (in), pout = makePath (out);
    g.setColour (accent2.withAlpha (0.55f));
    g.strokePath (pin, juce::PathStrokeType (1.3f));
    g.setColour (accent.withAlpha (0.18f));
    g.strokePath (pout, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (pout, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.restoreState();

    // legenda
    auto leg = area.reduced (12, 8).removeFromBottom (16).removeFromRight (260);
    g.setFont (serif (11.5f));
    g.setColour (accent2.withAlpha (0.8f));
    g.fillRect (leg.removeFromLeft (18).withSizeKeepingCentre (18, 2));
    g.setColour (dim);
    g.drawText ("  your voice", leg.removeFromLeft (100), juce::Justification::centredLeft);
    g.setColour (accent);
    g.fillRect (leg.removeFromLeft (18).withSizeKeepingCentre (18, 2));
    g.setColour (dim);
    g.drawText ("  tuned", leg, juce::Justification::centredLeft);
}

void AIOTuneEditor::paint (juce::Graphics& g)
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
    shadowText ("AIO Tune", headerArea.withWidth (240).withHeight (44), serif (38.0f, true), accent, juce::Justification::centredLeft);
    shadowText ("~ pitch correction ~", headerArea.withWidth (240).withY (headerArea.getY() + 40).withHeight (16),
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

    drawPanel (graphArea, {});
    drawGraph (g, graphArea.reduced (2));
    drawPanel (sideArea, "Key & Mode");
    for (auto& s : sections) drawPanel (s.area, s.title);

    // odczyt nuty: śpiewana -> docelowa
    auto info = infoArea;
    if (shownIn > 0.0f)
    {
        const int nIn = juce::roundToInt (shownIn);
        const int cents = juce::roundToInt ((shownIn - (float) nIn) * 100.0f);
        const int nOut = juce::roundToInt (shownOut);
        shadowText (noteName (nOut), info.removeFromTop (46), serif (40.0f, true), accent, juce::Justification::centredRight);
        shadowText ("sung " + noteName (nIn) + (cents >= 0 ? " +" : " ") + juce::String (cents) + " c",
                    info.removeFromTop (18), serif (13.0f), text, juce::Justification::centredRight);
    }
    else
        shadowText ("-", info.removeFromTop (46), serif (40.0f, true), dim, juce::Justification::centredRight);

    // stan w panelu bocznym
    auto st = sideArea.reduced (14, 0).withTop (lowLatButton.getBottom() + 10).withBottom (sideArea.getBottom() - 10);
    g.setFont (serif (12.5f));
    const int midiNote = proc.midiHeld.load();
    const juce::String lines[] = {
        "Latency: " + juce::String (proc.getLatencyMs()) + " ms (FL compensates on playback)",
        proc.apvts.getRawParameterValue ("lowLatency")->load() > 0.5f ? juce::String ("Low latency: voices below ~110 Hz pass untouched")
                                                                      : juce::String ("Full range: voices from ~70 Hz"),
        midiNote >= 0 ? "MIDI: tuning to " + noteName (midiNote) : juce::String ("MIDI: send notes to tune to them exactly"),
    };
    for (auto& l : lines)
    {
        g.setColour (l.startsWith ("MIDI: tuning") ? accent : dim);
        g.drawFittedText (l, st.removeFromTop (34), juce::Justification::topLeft, 2);
    }
}

void AIOTuneEditor::resized()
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

    auto top = b.removeFromTop (360);
    sideArea = top.removeFromRight (300);
    top.removeFromRight (14);
    graphArea = top;
    infoArea = graphArea.reduced (16, 10).removeFromTop (70).removeFromRight (240);

    {
        auto s = sideArea.reduced (14, 0);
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
        s.removeFromTop (4);
        detectButton.setBounds (s.removeFromTop (34));
        progress.setBounds (s.removeFromTop (6).withTrimmedTop (2));
        s.removeFromTop (10);
        lowLatButton.setBounds (s.removeFromTop (34));
    }

    b.removeFromTop (14);
    const int gap = 14;
    const float units = 10.0f;
    const float unitW = (float) (b.getWidth() - gap * 2) / units;
    for (auto& sec : sections)
    {
        const int w = juce::roundToInt (unitW * (float) sec.knobs.size());
        sec.area = (&sec == &sections.back()) ? b : b.removeFromLeft (w);
        if (&sec != &sections.back()) b.removeFromLeft (gap);
        auto inner = sec.area.reduced (8, 0);
        inner.removeFromTop (34);
        inner.removeFromBottom (8);
        const int kw = inner.getWidth() / (int) sec.knobs.size();
        for (auto* k : sec.knobs)
        {
            auto cell = inner.removeFromLeft (kw);
            k->label.setBounds (cell.removeFromBottom (22));
            k->slider.setBounds (cell.reduced (4, 0));
        }
    }
}
