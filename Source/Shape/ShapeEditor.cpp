#include "ShapeEditor.h"

using namespace aio;

namespace
{
    const char* const laneTitles[] = { "TIME", "VOLUME", "FILTER", "PAN" };
    const char* const laneHelp[] = {
        "Time: how far behind real time the audio plays. Rising line = slower (half speed), steps = stutter, steep rise = reverse.",
        "Volume: top = full level, bottom = silent. Sidechain pumps, gates and fades.",
        "Filter: top = open, bottom = closed. Sweeps and wobbles; set type and resonance below.",
        "Pan: top = right, bottom = left, middle = centre.",
    };
    constexpr float stepsPerCycle = 16.0f;   // siatka przyciągania
}

// ---------------- CurveEditor ----------------

juce::Point<float> CurveEditor::toScreen (juce::Point<float> v) const
{
    const auto r = plot();
    return { r.getX() + v.x * r.getWidth(), r.getBottom() - v.y * r.getHeight() };
}

juce::Point<float> CurveEditor::fromScreen (juce::Point<float> s) const
{
    const auto r = plot();
    float x = juce::jlimit (0.0f, 1.0f, (s.x - r.getX()) / r.getWidth());
    float y = juce::jlimit (0.0f, 1.0f, (r.getBottom() - s.y) / r.getHeight());
    if (snap)
    {
        x = std::round (x * stepsPerCycle) / stepsPerCycle;
        y = std::round (y * 16.0f) / 16.0f;
    }
    return { x, y };
}

int CurveEditor::hit (juce::Point<float> s) const
{
    const auto c = proc.getCurve (lane);
    int best = -1;
    float bestD = 10.0f;
    for (int i = 0; i < (int) c.size(); ++i)
    {
        const float d = toScreen (c[(size_t) i]).getDistanceFrom (s);
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

void CurveEditor::paint (juce::Graphics& g)
{
    const auto r = plot();
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRect (r);

    // siatka: 16 kroków, mocniej co 4
    for (int i = 0; i <= (int) stepsPerCycle; ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / stepsPerCycle;
        g.setColour (accent.withAlpha (i % 4 == 0 ? 0.22f : 0.07f));
        g.fillRect (juce::Rectangle<float> (x - 0.5f, r.getY(), 1.0f, r.getHeight()));
    }
    for (int i = 0; i <= 4; ++i)
    {
        const float y = r.getY() + r.getHeight() * (float) i / 4.0f;
        g.setColour (accent.withAlpha (0.08f));
        g.fillRect (juce::Rectangle<float> (r.getX(), y - 0.5f, r.getWidth(), 1.0f));
    }

    // etykiety osi Y
    const char* top[] = { "late", "100%", "open", "R" };
    const char* bottom[] = { "now", "0", "closed", "L" };
    g.setColour (dim);
    g.setFont (serif (11.0f, false));
    g.drawText (top[lane], juce::Rectangle<float> (r.getX() - 40.0f, r.getY() - 6.0f, 36.0f, 12.0f), juce::Justification::centredRight);
    g.drawText (bottom[lane], juce::Rectangle<float> (r.getX() - 40.0f, r.getBottom() - 6.0f, 36.0f, 12.0f), juce::Justification::centredRight);

    // krzywa z wypełnieniem
    const auto c = proc.getCurve (lane);
    juce::Path line, fill;
    for (size_t i = 0; i < c.size(); ++i)
    {
        const auto s = toScreen (c[i]);
        if (i == 0) { line.startNewSubPath (s); fill.startNewSubPath (s.x, r.getBottom()); fill.lineTo (s); }
        else { line.lineTo (s); fill.lineTo (s); }
    }
    fill.lineTo (toScreen (c.back()).x, r.getBottom());
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.28f), 0, r.getY(), accent.withAlpha (0.02f), 0, r.getBottom(), false));
    g.fillPath (fill);
    g.setColour (accent.withAlpha (0.2f));
    g.strokePath (line, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (line, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    for (size_t i = 0; i < c.size(); ++i)
    {
        const auto s = toScreen (c[i]);
        g.setColour (juce::Colours::black);
        g.fillEllipse (s.x - 5.0f, s.y - 5.0f, 10.0f, 10.0f);
        g.setColour ((int) i == selected ? rose.brighter (0.5f) : accent);
        g.drawEllipse (s.x - 5.0f, s.y - 5.0f, 10.0f, 10.0f, 1.6f);
    }

    // pozycja odtwarzania
    const float px = r.getX() + r.getWidth() * (float) proc.lanePhase (lane);
    g.setColour (rose.withAlpha (0.35f));
    g.fillRect (juce::Rectangle<float> (px - 3.0f, r.getY(), 6.0f, r.getHeight()));
    g.setColour (rose.brighter (0.4f));
    g.fillRect (juce::Rectangle<float> (px - 0.75f, r.getY(), 1.5f, r.getHeight()));
}

void CurveEditor::mouseDown (const juce::MouseEvent& e)
{
    selected = hit (e.position);
    if (selected < 0)
    {   // nowy punkt w odpowiednim miejscu
        auto c = proc.getCurve (lane);
        const auto v = fromScreen (e.position);
        size_t idx = 1;
        while (idx < c.size() && c[idx].x <= v.x) ++idx;
        idx = juce::jlimit ((size_t) 1, c.size() - 1, idx);
        c.insert (c.begin() + (long) idx, v);
        proc.setCurve (lane, c);
        selected = (int) idx;
    }
    repaint();
}

void CurveEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (selected < 0) return;
    auto c = proc.getCurve (lane);
    if (selected >= (int) c.size()) return;
    auto v = fromScreen (e.position);
    const int last = (int) c.size() - 1;
    if (selected == 0) v.x = 0.0f;                     // końce zostają na brzegach
    else if (selected == last) v.x = 1.0f;
    else v.x = juce::jlimit (c[(size_t) selected - 1].x, c[(size_t) selected + 1].x, v.x);
    c[(size_t) selected] = v;
    proc.setCurve (lane, c);
    repaint();
}

void CurveEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int h = hit (e.position);
    auto c = proc.getCurve (lane);
    if (h > 0 && h < (int) c.size() - 1)
    {
        c.erase (c.begin() + h);
        proc.setCurve (lane, c);
        selected = -1;
        repaint();
    }
}

// ---------------- AIOShapeEditor ----------------

void AIOShapeEditor::setupKnob (Knob& k, const juce::String& id, const juce::String& name)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 16);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setColour (juce::Slider::textBoxTextColourId, text);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (serif (13.5f));
    k.label.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    k.att.reset();
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
    const bool db = id == "outGain";
    k.slider.textFromValueFunction = [db] (double v) -> juce::String
    {
        if (db) return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB";
        return juce::String (juce::roundToInt (v * 100.0)) + " %";
    };
    k.slider.valueFromTextFunction = [db] (const juce::String& t)
    {
        const double v = t.retainCharacters ("-0123456789.").getDoubleValue();
        return db ? v : v / 100.0;
    };
    k.slider.updateText();
}

AIOShapeEditor::AIOShapeEditor (AIOShapeProcessor& p) : AudioProcessorEditor (&p), proc (p), curve (p)
{
    setLookAndFeel (&lnf);
    background = juce::ImageCache::getFromMemory (BinaryData::background_png, BinaryData::background_pngSize);
    addAndMakeVisible (curve);

    for (int i = 0; i < AIOShapeProcessor::numLanes; ++i)
    {
        tabs[(size_t) i].setButtonText (laneTitles[i]);
        tabs[(size_t) i].setClickingTogglesState (true);
        tabs[(size_t) i].setRadioGroupId (101);
        tabs[(size_t) i].onClick = [this, i] { showLane (i); };
        addAndMakeVisible (tabs[(size_t) i]);
    }

    auto setupLabel = [this] (juce::Label& l, const juce::String& t)
    {
        l.setText (t, juce::dontSendNotification);
        l.setFont (serif (14.0f));
        l.setColour (juce::Label::textColourId, dim);
        addAndMakeVisible (l);
    };
    setupLabel (rateLabel, "Rate");
    setupLabel (shapeLabel, "Shape");
    setupLabel (presetLabel, "Preset");
    setupLabel (typeLabel, "Type");

    onButton.setClickingTogglesState (true);
    addAndMakeVisible (onButton);
    snapButton.setButtonText ("SNAP");
    snapButton.setClickingTogglesState (true);
    snapButton.setToggleState (true, juce::dontSendNotification);
    snapButton.onClick = [this] { curve.setSnap (snapButton.getToggleState()); };
    addAndMakeVisible (snapButton);
    clearButton.setButtonText ("CLEAR");
    clearButton.onClick = [this] { proc.setCurve (lane, AIOShapeProcessor::laneShape (lane, 0)); curve.repaint(); };
    addAndMakeVisible (clearButton);

    rateBox.addItemList ({ "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars" }, 1);
    addAndMakeVisible (rateBox);
    shapeBox.onChange = [this]
    {
        if (shapeBox.getSelectedItemIndex() >= 0)
        {
            proc.setCurve (lane, AIOShapeProcessor::laneShape (lane, shapeBox.getSelectedItemIndex()));
            curve.repaint();
        }
    };
    addAndMakeVisible (shapeBox);
    typeBox.addItemList ({ "Low-pass", "High-pass", "Band-pass" }, 1);
    addAndMakeVisible (typeBox);
    typeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "filtType", typeBox);

    presetBox.setTextWhenNothingSelected ("choose a preset...");
    presetBox.addItemList (AIOShapeProcessor::presetNames(), 1);
    presetBox.onChange = [this]
    {
        if (presetBox.getSelectedItemIndex() >= 0)
        {
            proc.applyPreset (presetBox.getSelectedItemIndex());
            for (int i = 0; i < AIOShapeProcessor::numLanes; ++i)   // pokaż pierwszą włączoną ścieżkę
                if (proc.apvts.getRawParameterValue (juce::String (AIOShapeProcessor::laneId (i)) + "On")->load() > 0.5f) { showLane (i); break; }
            curve.repaint();
        }
    };
    addAndMakeVisible (presetBox);

    bypassButton.setButtonText ("A/B");
    bypassButton.setClickingTogglesState (true);
    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypassButton);

    setupKnob (reso, "filtReso", "Resonance");
    setupKnob (mix, "mix", "Mix");
    setupKnob (out, "outGain", "Output");

    setSize (1100, 760);
    showLane (AIOShapeProcessor::Volume);
    startTimerHz (30);
}

AIOShapeEditor::~AIOShapeEditor() { setLookAndFeel (nullptr); }

void AIOShapeEditor::showLane (int l)
{
    lane = l;
    tabs[(size_t) l].setToggleState (true, juce::dontSendNotification);
    curve.setLane (l);
    const juce::String id (AIOShapeProcessor::laneId (l));
    onAtt.reset();
    onButton.setButtonText (juce::String (laneTitles[l]) + " ON");
    onAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id + "On", onButton);
    rateAtt.reset();
    rateAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id + "Rate", rateBox);
    setupKnob (depth, id + "Depth", "Depth");
    shapeBox.clear (juce::dontSendNotification);
    shapeBox.addItemList (AIOShapeProcessor::laneShapeNames (l), 1);
    shapeBox.setTextWhenNothingSelected ("load a shape...");
    const bool f = l == AIOShapeProcessor::Filter;
    typeBox.setVisible (f);
    typeLabel.setVisible (f);
    reso.slider.setVisible (f);
    reso.label.setVisible (f);
    repaint();
}

void AIOShapeEditor::timerCallback()
{
    // kropka "włączone" na zakładkach + odświeżenie pozycji odtwarzania
    for (int i = 0; i < AIOShapeProcessor::numLanes; ++i)
    {
        const bool on = proc.apvts.getRawParameterValue (juce::String (AIOShapeProcessor::laneId (i)) + "On")->load() > 0.5f;
        tabs[(size_t) i].setButtonText (juce::String (laneTitles[i]) + (on ? T ("  \xe2\x80\xa2") : juce::String()));
    }
    curve.repaint();
}

void AIOShapeEditor::paint (juce::Graphics& g)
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
    shadowText ("AIO Shape", headerArea.withWidth (300).withHeight (44), serif (38.0f, true), accent, juce::Justification::centredLeft);
    shadowText ("~ time & volume shaper ~", headerArea.withWidth (300).withY (headerArea.getY() + 40).withHeight (16),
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
    drawPanel (curveArea, {});
    drawPanel (laneArea, juce::String (laneTitles[lane]).substring (0, 1) + juce::String (laneTitles[lane]).substring (1).toLowerCase() + " lane");
    drawPanel (globalArea, "Output");

    g.setColour (dim);
    g.setFont (serif (12.0f));
    g.drawFittedText (juce::String (laneHelp[lane]) + "  Click to add a point, drag to move, double-click to delete.",
                      laneArea.reduced (14, 0).withTop (laneArea.getBottom() - 40).withBottom (laneArea.getBottom() - 6),
                      juce::Justification::topLeft, 2);
    g.drawText (proc.hostPlaying.load() ? "synced to FL" : "free running (press play in FL to sync)",
                globalArea.reduced (14, 0).withTop (globalArea.getBottom() - 26), juce::Justification::centredLeft);
}

void AIOShapeEditor::resized()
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

    auto tabRow = b.removeFromTop (34);
    const int tw = 150;
    for (auto& t : tabs) { t.setBounds (tabRow.removeFromLeft (tw)); tabRow.removeFromLeft (8); }
    b.removeFromTop (8);

    curveArea = b.removeFromTop (380);
    curve.setBounds (curveArea.reduced (2));

    b.removeFromTop (14);
    globalArea = b.removeFromRight (260);
    b.removeFromRight (14);
    laneArea = b;

    {
        auto s = laneArea.reduced (14, 0);
        s.removeFromTop (36);
        s.removeFromBottom (44);
        auto left = s.removeFromLeft (330);
        auto row = [&] (juce::Label* l, juce::Component& c)
        {
            auto r = left.removeFromTop (28);
            if (l != nullptr) l->setBounds (r.removeFromLeft (60));
            c.setBounds (r);
            left.removeFromTop (8);
        };
        {
            auto r = left.removeFromTop (28);
            onButton.setBounds (r.removeFromLeft (150));
            r.removeFromLeft (8);
            snapButton.setBounds (r.removeFromLeft (80));
            r.removeFromLeft (8);
            clearButton.setBounds (r);
            left.removeFromTop (8);
        }
        row (&rateLabel, rateBox);
        row (&shapeLabel, shapeBox);
        s.removeFromLeft (14);
        auto k = s.removeFromLeft (110);
        depth.label.setBounds (k.removeFromBottom (20));
        depth.slider.setBounds (k);
        s.removeFromLeft (10);
        auto f = s.removeFromLeft (150);
        auto tr = f.removeFromTop (28);
        typeLabel.setBounds (tr.removeFromLeft (44));
        typeBox.setBounds (tr);
        f.removeFromTop (4);
        reso.label.setBounds (f.removeFromBottom (20));
        reso.slider.setBounds (f);
    }
    {
        auto s = globalArea.reduced (10, 0);
        s.removeFromTop (34);
        s.removeFromBottom (30);
        auto a = s.removeFromLeft (s.getWidth() / 2);
        mix.label.setBounds (a.removeFromBottom (20));
        mix.slider.setBounds (a);
        out.label.setBounds (s.removeFromBottom (20));
        out.slider.setBounds (s);
    }
}
