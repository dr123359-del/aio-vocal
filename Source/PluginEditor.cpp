#include "PluginEditor.h"

namespace
{
    // monochromatyczna, gotycka paleta pod grafikę w tle
    const juce::Colour bg     { 0xff050505 };
    const juce::Colour panel  { 0x80000000 };   // półprzezroczysta czerń - grafika prześwituje
    const juce::Colour accent { 0xfff1efea };   // kość słoniowa / biel
    const juce::Colour accent2{ 0xffa8a8b0 };   // srebro
    const juce::Colour rose   { 0xff9b1c31 };   // ciemna róża - tylko drobne akcenty
    const juce::Colour text   { 0xffe9e6e1 };
    const juce::Colour dim    { 0xffa3a0a6 };

    juce::String T (const char* s) { return juce::String::fromUTF8 (s); }

    juce::String serifName()
    {
        static const juce::String name = []
        {
            const auto all = juce::Font::findAllTypefaceNames();
            for (auto* n : { "Georgia", "Palatino Linotype", "Times New Roman", "DejaVu Serif", "Liberation Serif" })
                if (all.contains (n)) return juce::String (n);
            return juce::String();
        }();
        return name;
    }

    juce::FontOptions serif (float size, bool italic = true, bool bold = false)
    {
        const int style = (italic ? juce::Font::italic : 0) | (bold ? juce::Font::bold : 0);
        return serifName().isEmpty() ? juce::FontOptions (size, style) : juce::FontOptions (serifName(), size, style);
    }
}

AIOLookAndFeel::AIOLookAndFeel()
{
    if (serifName().isNotEmpty()) setDefaultSansSerifTypefaceName (serifName());

    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::outlineColourId, accent.withAlpha (0.35f));
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xf0101010));
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.85f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    setColour (juce::TextButton::buttonColourId, panel);
    setColour (juce::TextButton::buttonOnColourId, accent.withAlpha (0.9f));
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::TextEditor::backgroundColourId, panel);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, accent.withAlpha (0.18f));
    setColour (juce::TextEditor::focusedOutlineColourId, accent.withAlpha (0.3f));
    setColour (juce::ProgressBar::foregroundColourId, accent);
    setColour (juce::ScrollBar::thumbColourId, accent.withAlpha (0.45f));
    setColour (juce::ProgressBar::backgroundColourId, panel);
}

void AIOLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto c = base;
    if (down) c = c.brighter (0.2f);
    else if (over) c = c.brighter (0.08f).withMultipliedAlpha (1.15f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (accent.withAlpha (over ? 0.75f : 0.45f));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    g.setColour (accent.withAlpha (0.12f));
    g.drawRoundedRectangle (r.reduced (3.0f), 2.0f, 0.7f);   // podwójna, "ozdobna" ramka
}

juce::Font AIOLookAndFeel::getTextButtonFont (juce::TextButton& b, int h)
{
    return juce::Font (serif (juce::jmin (26.0f, (float) h * (b.getHeight() > 40 ? 0.5f : 0.6f)), true));
}

void AIOLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    const auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);

    // tarcza: czarne szkło
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (c.x - r + 6, c.y - r + 6, (r - 6) * 2, (r - 6) * 2);
    g.setColour (accent.withAlpha (0.22f));
    g.drawEllipse (c.x - r + 6, c.y - r + 6, (r - 6) * 2, (r - 6) * 2, 0.8f);

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, r - 2, r - 2, 0, start, end, true);
    value.addCentredArc (c.x, c.y, r - 2, r - 2, 0, start, angle, true);
    g.setColour (accent.withAlpha (0.16f));
    g.strokePath (track, juce::PathStrokeType (1.5f));
    g.setColour (accent.withAlpha (0.18f));                       // poświata
    g.strokePath (value, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (value, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const juce::Point<float> tip (c.x + (r - 10) * std::sin (angle), c.y - (r - 10) * std::cos (angle));
    const juce::Point<float> base (c.x + (r * 0.25f) * std::sin (angle), c.y - (r * 0.25f) * std::cos (angle));
    g.setColour (accent);
    g.drawLine ({ base, tip }, 1.6f);
    g.fillEllipse (tip.x - 2.2f, tip.y - 2.2f, 4.4f, 4.4f);
}

AIOVocalEditor::Knob* AIOVocalEditor::addKnob (const juce::String& id, const juce::String& name)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k->slider.setColour (juce::Slider::textBoxTextColourId, text);
    k->label.setText (name, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (serif (13.0f));
    k->label.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->slider);

    // wyświetlanie wartości z jednostką
    const bool isPercent = id == "sat" || id == "dlyMix" || id == "dlyFb" || id == "revMix" || id == "revSize" || id == "dist" || id == "width" || id == "lofi"
                           || id == "pitchMix" || id == "crush" || id == "wobble" || id == "noise"
                           || id == "tune" || id == "tuneSpeed" || id == "ott" || id == "glitch"
                           || id == "humanize" || id == "flex" || id == "vibDepth";
    const juce::String unit = proc.apvts.getParameter (id)->getLabel();
    k->slider.textFromValueFunction = [isPercent, unit] (double v) -> juce::String
    {
        if (isPercent) return juce::String (juce::roundToInt (v * 100.0)) + " %";
        if (unit == "Hz") return v >= 1000.0 ? juce::String (v / 1000.0, 2) + " kHz"
                                 : (v < 20.0 ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " Hz";
        if (unit == "st") return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " st";
        if (unit == ":1") return juce::String (v, 1) + ":1";
        if (unit == "ms") return juce::String (v, v < 10.0 ? 1 : 0) + " ms";
        return juce::String (v, 1) + " " + unit;
    };
    k->slider.valueFromTextFunction = [isPercent] (const juce::String& t)
    {
        const double v = t.retainCharacters ("-0123456789.").getDoubleValue();
        return isPercent ? v / 100.0 : (t.containsIgnoreCase ("k") ? v * 1000.0 : v);
    };
    k->slider.updateText();
    knobs.push_back (std::move (k));
    return knobs.back().get();
}

AIOVocalEditor::AIOVocalEditor (AIOVocalProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    background = juce::ImageCache::getFromMemory (BinaryData::background_png, BinaryData::background_pngSize);

    sections.push_back ({ "Input",     { addKnob ("inGain", "Gain"), addKnob ("hpf", "Low Cut"), addKnob ("gate", "Gate") }, {} });
    sections.push_back ({ "Corrective EQ", { addKnob ("mudGain", "Mud 300"), addKnob ("boxGain", "Box 800"),
                                               addKnob ("harshFreq", "Harsh Hz"), addKnob ("harshGain", "Harsh") }, {} });
    sections.push_back ({ "Compressor",   { addKnob ("compThresh", "Threshold"), addKnob ("compRatio", "Ratio"), addKnob ("compAttack", "Attack"),
                                               addKnob ("compRelease", "Release"), addKnob ("compMakeup", "Makeup") }, {} });
    sections.push_back ({ "De-esser",    { addKnob ("deessFreq", "Freq"), addKnob ("deessThresh", "Threshold"),
                                               addKnob ("deessRange", "Range") }, {} });
    sections.push_back ({ "Tone",       { addKnob ("sat", "Saturation"), addKnob ("lowShelf", "Low 150"),
                                               addKnob ("presence", "Presence"), addKnob ("air", "Air") }, {} });
    sections.push_back ({ "Character",   { addKnob ("dist", "Distortion"), addKnob ("width", "Width"),
                                           addKnob ("pitch", "Pitch"), addKnob ("pitchMix", "Pitch Mix"),
                                           addKnob ("ott", "OTT"), addKnob ("glitch", "Glitch") }, {} });
    sections.push_back ({ "Lo-fi",       { addKnob ("lofi", "Filter"), addKnob ("crush", "Crush"),
                                           addKnob ("wobble", "Wobble"), addKnob ("noise", "Noise") }, {} });
    sections.push_back ({ "Space",  { addKnob ("dlyMix", "Delay"), addKnob ("dlyFb", "Feedback"),
                                               addKnob ("revMix", "Reverb"), addKnob ("revSize", "Size") }, {} });
    sections.push_back ({ "Output",     { addKnob ("ceiling", "Limiter"), addKnob ("outGain", "Gain") }, {} });
    sections.push_back ({ "Auto-Tune",   { addKnob ("tune", "Amount"), addKnob ("tuneSpeed", "Speed"), addKnob ("humanize", "Humanize"),
                                           addKnob ("flex", "Flex-Tune"), addKnob ("formant", "Formant"),
                                           addKnob ("vibDepth", "Vibrato"), addKnob ("vibRate", "Vib Rate") }, {}, 1.4f });

    keyBox.addItemList ({ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
    scaleBox.addItemList ({ "Major", "Minor", "Chromatic" }, 1);
    for (auto* b : { &keyBox, &scaleBox }) addAndMakeVisible (b);
    keyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "key", keyBox);
    scaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "scale", scaleBox);
    for (auto* l : { &keyLabel, &scaleLabel })
    {
        l->setFont (serif (13.0f));
        l->setColour (juce::Label::textColourId, dim);
        l->setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (l);
    }
    keyLabel.setText ("Key", juce::dontSendNotification);
    scaleLabel.setText ("Scale", juce::dontSendNotification);

    autoButton.setButtonText ("AUTO");
    autoButton.setClickingTogglesState (false);
    autoButton.onClick = [this]
    {
        if (proc.isLearning()) proc.finishLearning();
        else proc.startLearning();
    };
    addAndMakeVisible (autoButton);

    styleBox.addItemList (AIOVocalProcessor::styleNames, 1);
    addAndMakeVisible (styleBox);
    styleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "style", styleBox);

    bypassButton.setButtonText ("A/B  (compare to original)");
    bypassButton.setClickingTogglesState (true);
    bypassButton.setColour (juce::TextButton::buttonOnColourId, rose);
    bypassButton.setColour (juce::TextButton::textColourOnId, text);
    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypassButton);

    divBox.addItemList ({ "1/4", "1/8", "1/8 dotted", "1/16" }, 1);
    addAndMakeVisible (divBox);
    divAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "dlyDiv", divBox);
    divLabel.setText ("Delay note", juce::dontSendNotification);
    divLabel.setFont (serif (13.0f));
    divLabel.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (divLabel);

    reportBox.setMultiLine (true);
    reportBox.setReadOnly (true);
    reportBox.setCaretVisible (false);
    reportBox.setFont (serif (12.5f, false));
    reportBox.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0x99000000));
    addAndMakeVisible (reportBox);
    shownReport = proc.getReport();
    reportBox.setText (shownReport, false);
    addAndMakeVisible (progress);
    progress.setVisible (false);

    setSize (1400, 860);
    startTimerHz (30);
}

AIOVocalEditor::~AIOVocalEditor() { setLookAndFeel (nullptr); }

void AIOVocalEditor::timerCallback()
{
    // AUTO: postęp nasłuchu i automatyczne zakończenie
    if (proc.isLearning())
    {
        learnProgress = juce::jlimit (0.0, 1.0, (double) proc.getLearnVoicedSeconds() / AIOVocalProcessor::learnTargetSeconds);
        if (learnProgress >= 1.0 || proc.learnBufferFull())
            proc.finishLearning();
    }
    const bool learning = proc.isLearning();
    autoButton.setToggleState (learning, juce::dontSendNotification);
    autoButton.setButtonText (learning ? "STOP / APPLY" : "AUTO");
    progress.setVisible (learning);


    const auto r = proc.getReport();
    if (r != shownReport) { shownReport = r; reportBox.setText (r, false); }

    auto smooth = [] (float& v, float target, float fall) { v = target > v ? target : v + (target - v) * fall; };
    smooth (mIn, proc.meterIn.load(), 0.15f);
    smooth (mOut, proc.meterOut.load(), 0.15f);
    smooth (mComp, proc.meterComp.load(), 0.2f);
    smooth (mDeess, proc.meterDeess.load(), 0.2f);
    repaint (meterArea);
}

void AIOVocalEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    const auto full = getLocalBounds().toFloat();

    // tło: grafika na całe okno, przyciemniona i z winietą
    if (background.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImage (background, full, juce::RectanglePlacement::fillDestination);
    }
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), 0, 0,
                                            juce::Colours::black.withAlpha (0.45f), 0, full.getHeight(), false));
    g.fillAll();
    {
        juce::ColourGradient vignette (juce::Colours::transparentBlack, full.getCentreX(), full.getCentreY(),
                                       juce::Colours::black.withAlpha (0.5f), 0, 0, true);
        g.setGradientFill (vignette);
        g.fillAll();
    }

    // nagłówek (z cieniem, żeby był czytelny na jasnej grafice)
    auto shadowText = [&] (const juce::String& txt, juce::Rectangle<int> r, juce::FontOptions f, juce::Colour c)
    {
        g.setFont (f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        for (auto [dx, dy] : { std::pair { 1, 1 }, std::pair { 2, 2 }, std::pair { -1, 1 }, std::pair { 1, -1 } })
            g.drawText (txt, r.translated (dx, dy), juce::Justification::centredLeft);
        g.setColour (c);
        g.drawText (txt, r, juce::Justification::centredLeft);
    };
    shadowText ("AIO Vocal", headerArea.withWidth (240).withHeight (44), serif (38.0f, true), accent);
    shadowText ("~ auto vocal mix & master ~", headerArea.withWidth (240).withY (headerArea.getY() + 40).withHeight (16),
                serif (13.0f, true), text);

    auto drawPanel = [&] (juce::Rectangle<int> area)
    {
        const auto r = area.toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (accent.withAlpha (0.14f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    };

    for (auto& s : sections)
    {
        drawPanel (s.area);
        auto title = s.area.withHeight (26).reduced (12, 0);
        g.setColour (accent);
        g.setFont (serif (16.0f, true));
        g.drawText (s.title, title, juce::Justification::centredLeft);
        // cienka linia pod tytułem, zanikająca w prawo
        const float ly = (float) s.area.getY() + 26.0f;
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.45f), (float) s.area.getX() + 12, ly,
                                                 accent.withAlpha (0.0f), (float) s.area.getRight() - 12, ly, false));
        g.fillRect (juce::Rectangle<float> ((float) s.area.getX() + 12, ly, (float) s.area.getWidth() - 24, 1.0f));
        g.setColour (rose.withAlpha (0.9f));
        g.fillEllipse ((float) s.area.getRight() - 16, (float) s.area.getY() + 11, 4.0f, 4.0f);
    }

    // mierniki
    drawPanel (meterArea);
    auto m = meterArea.reduced (10, 8);
    const int w = m.getWidth() / 4;
    auto drawMeter = [&] (juce::Rectangle<int> a, const juce::String& name, float norm, juce::Colour col, const juce::String& val)
    {
        auto lbl = a.removeFromBottom (32);
        auto bar = a.withSizeKeepingCentre (8, a.getHeight());
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRect (bar);
        g.setColour (accent.withAlpha (0.2f));
        g.drawRect (bar.expanded (1), 1);
        const int fh = (int) (juce::jlimit (0.0f, 1.0f, norm) * (float) bar.getHeight());
        auto fill = bar.removeFromBottom (fh).toFloat();
        g.setColour (col.withAlpha (0.25f));
        g.fillRect (fill.expanded (3.0f, 0));
        g.setColour (col);
        g.fillRect (fill);
        g.setColour (dim);
        g.setFont (serif (12.0f));
        g.drawText (name, lbl.removeFromTop (16), juce::Justification::centred);
        g.setColour (text);
        g.drawText (val, lbl, juce::Justification::centred);
    };
    auto lvl = [] (float dbv) { return (dbv + 60.0f) / 60.0f; };
    drawMeter (m.removeFromLeft (w), "in", lvl (mIn), accent2, juce::String ((int) mIn));
    drawMeter (m.removeFromLeft (w), "comp", mComp / 20.0f, accent, "-" + juce::String (mComp, 1));
    drawMeter (m.removeFromLeft (w), "de-ess", mDeess / 12.0f, rose.brighter (0.3f), "-" + juce::String (mDeess, 1));
    drawMeter (m, "out", lvl (mOut), accent2, juce::String ((int) mOut));
}

void AIOVocalEditor::resized()
{
    auto area = getLocalBounds().reduced (12);

    // górny pasek: logo | styl + AUTO | raport | mierniki
    auto top = area.removeFromTop (190);
    headerArea = top.removeFromLeft (220).removeFromTop (60);
    auto left = top.removeFromLeft (220).withTrimmedTop (0);
    left = juce::Rectangle<int> (12, 12 + 58, 210, 132);
    styleBox.setBounds (left.removeFromTop (30));
    left.removeFromTop (8);
    autoButton.setBounds (left.removeFromTop (48));
    left.removeFromTop (8);
    bypassButton.setBounds (left.removeFromTop (26));
    left.removeFromTop (6);
    progress.setBounds (left.removeFromTop (16));

    meterArea = top.removeFromRight (200);
    top.removeFromRight (10);
    top.removeFromLeft (10);
    reportBox.setBounds (top.withX (500).withRight (meterArea.getX() - 10));

    area.removeFromTop (12);

    // sekcje z gałkami: 2 rzędy
    const int rowH = (area.getHeight() - 20) / 3;
    auto row1 = area.removeFromTop (rowH);
    area.removeFromTop (10);
    auto rowMid = area.removeFromTop (rowH);
    area.removeFromTop (10);
    auto row2 = area;

    auto layoutRow = [] (juce::Rectangle<int> row, std::vector<Section*> secs)
    {
        float total = 0;
        for (auto* s : secs) total += (float) s->knobs.size() + s->extra;
        const int gap = 10;
        const float unit = (float) (row.getWidth() - gap * ((int) secs.size() - 1)) / total;
        for (auto* s : secs)
        {
            s->area = row.removeFromLeft ((int) (unit * ((float) s->knobs.size() + s->extra)));
            row.removeFromLeft (gap);
            auto inner = s->area.reduced (4).withTrimmedTop (22);
            s->extraArea = inner.removeFromRight ((int) (unit * s->extra));
            const int kw = inner.getWidth() / (int) s->knobs.size();
            for (auto* k : s->knobs)
            {
                auto cell = inner.removeFromLeft (kw);
                k->label.setBounds (cell.removeFromBottom (16));
                k->slider.setBounds (cell.reduced (2));
            }
        }
    };

    layoutRow (row1,   { &sections[0], &sections[9], &sections[1] });                  // Input | Auto-Tune | EQ
    layoutRow (rowMid, { &sections[2], &sections[3], &sections[4], &sections[8] });   // Comp | De-esser | Tone | Output
    layoutRow (row2,   { &sections[5], &sections[6], &sections[7] });                 // Character | Lo-fi | Space

    // Auto-Tune: tonacja i skala obok gałek
    auto ex = sections[9].extraArea.reduced (4, 0);
    ex = ex.withSizeKeepingCentre (ex.getWidth(), 112);
    keyLabel.setBounds (ex.removeFromTop (20));
    keyBox.setBounds (ex.removeFromTop (26));
    ex.removeFromTop (14);
    scaleLabel.setBounds (ex.removeFromTop (20));
    scaleBox.setBounds (ex.removeFromTop (26));

    // wybór nuty delaya w sekcji PRZESTRZEŃ (pod tytułem, po prawej)
    auto sp = sections[7].area;
    divBox.setBounds (sp.getRight() - 128, sp.getY() + 3, 106, 21);
    divLabel.setBounds (sp.getRight() - 210, sp.getY() + 3, 80, 21);
}
