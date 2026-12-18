#include "PluginEditor.h"

namespace
{
    const juce::Colour bg     { 0xff15171c };
    const juce::Colour panel  { 0xff1f232b };
    const juce::Colour accent { 0xffff8a2a };   // pomarańcz w klimacie FL
    const juce::Colour accent2{ 0xff35d0ba };
    const juce::Colour text   { 0xffd8dde6 };
    const juce::Colour dim    { 0xff7b8494 };

    juce::String T (const char* s) { return juce::String::fromUTF8 (s); }
}

AIOLookAndFeel::AIOLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, panel.brighter (0.1f));
    setColour (juce::ComboBox::outlineColourId, dim.withAlpha (0.4f));
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.6f));
    setColour (juce::TextButton::buttonColourId, accent);
    setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe0463c));
    setColour (juce::TextButton::textColourOffId, juce::Colours::black);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::TextEditor::backgroundColourId, panel);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, dim.withAlpha (0.3f));
    setColour (juce::ProgressBar::foregroundColourId, accent2);
    setColour (juce::ProgressBar::backgroundColourId, panel);
}

void AIOLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    const auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, end, true);
    value.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, angle, true);
    g.setColour (panel.brighter (0.25f));
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (value, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (panel.brighter (0.08f));
    g.fillEllipse (c.x - r + 8, c.y - r + 8, (r - 8) * 2, (r - 8) * 2);
    const juce::Point<float> tip (c.x + (r - 11) * std::sin (angle), c.y - (r - 11) * std::cos (angle));
    g.setColour (text);
    g.drawLine ({ c, tip }, 2.0f);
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
    k->label.setFont (juce::FontOptions (12.0f));
    k->label.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->slider);

    // wyświetlanie wartości z jednostką
    const bool isPercent = id == "sat" || id == "dlyMix" || id == "dlyFb" || id == "revMix" || id == "revSize" || id == "dist" || id == "width" || id == "lofi";
    const juce::String unit = proc.apvts.getParameter (id)->getLabel();
    k->slider.textFromValueFunction = [isPercent, unit] (double v) -> juce::String
    {
        if (isPercent) return juce::String (juce::roundToInt (v * 100.0)) + " %";
        if (unit == "Hz") return v >= 1000.0 ? juce::String (v / 1000.0, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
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

    sections.push_back ({ T ("WEJŚCIE"),     { addKnob ("inGain", T ("Gain")), addKnob ("hpf", "Low Cut"), addKnob ("gate", "Bramka") }, {} });
    sections.push_back ({ T ("EQ KOREKCJA"), { addKnob ("mudGain", T ("Błoto 300")), addKnob ("boxGain", T ("Pudło 800")),
                                               addKnob ("harshFreq", T ("Ostrość Hz")), addKnob ("harshGain", T ("Ostrość")) }, {} });
    sections.push_back ({ T ("KOMPRESOR"),   { addKnob ("compThresh", T ("Próg")), addKnob ("compRatio", "Ratio"), addKnob ("compAttack", "Atak"),
                                               addKnob ("compRelease", "Release"), addKnob ("compMakeup", "Makeup") }, {} });
    sections.push_back ({ T ("DE-ESSER"),    { addKnob ("deessFreq", T ("Częstotl.")), addKnob ("deessThresh", T ("Próg")),
                                               addKnob ("deessRange", "Max") }, {} });
    sections.push_back ({ T ("BARWA"),       { addKnob ("sat", "Saturacja"), addKnob ("lowShelf", T ("Dół 150")),
                                               addKnob ("presence", T ("Obecność")), addKnob ("air", "Powietrze") }, {} });
    sections.push_back ({ T ("CHARAKTER"),   { addKnob ("dist", "Przester"), addKnob ("width", T ("Szerokość")),
                                               addKnob ("lofi", "Lo-fi") }, {} });
    sections.push_back ({ T ("PRZESTRZEŃ"),  { addKnob ("dlyMix", "Delay"), addKnob ("dlyFb", "Feedback"),
                                               addKnob ("revMix", T ("Pogłos")), addKnob ("revSize", "Rozmiar") }, {} });
    sections.push_back ({ T ("WYJŚCIE"),     { addKnob ("ceiling", "Limiter"), addKnob ("outGain", "Gain") }, {} });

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

    bypassButton.setButtonText (T ("A/B  (porównaj z oryginałem)"));
    bypassButton.setClickingTogglesState (true);
    bypassButton.setColour (juce::TextButton::buttonColourId, panel.brighter (0.15f));
    bypassButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe0463c));
    bypassButton.setColour (juce::TextButton::textColourOffId, text);
    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypassButton);

    divBox.addItemList ({ "1/4", "1/8", T ("1/8 kropk."), "1/16" }, 1);
    addAndMakeVisible (divBox);
    divAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "dlyDiv", divBox);
    divLabel.setText ("Delay nuta", juce::dontSendNotification);
    divLabel.setFont (juce::FontOptions (12.0f));
    divLabel.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (divLabel);

    reportBox.setMultiLine (true);
    reportBox.setReadOnly (true);
    reportBox.setCaretVisible (false);
    reportBox.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (reportBox);
    shownReport = proc.getReport();
    reportBox.setText (shownReport, false);
    addAndMakeVisible (progress);
    progress.setVisible (false);

    setSize (1120, 660);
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
    autoButton.setButtonText (learning ? T ("STOP / ZASTOSUJ") : "AUTO");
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

    // nagłówek
    g.setColour (accent);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("AIO VOCAL", headerArea.withWidth (220), juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (T ("auto mix & master wokalu"), headerArea.withWidth (220).translated (0, 22), juce::Justification::centredLeft);

    for (auto& s : sections)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (s.area.toFloat(), 8.0f);
        g.setColour (accent.withAlpha (0.85f));
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (s.title, s.area.withHeight (24).reduced (10, 0), juce::Justification::centredLeft);
    }

    // mierniki
    g.setColour (panel);
    g.fillRoundedRectangle (meterArea.toFloat(), 8.0f);
    auto m = meterArea.reduced (10, 8);
    const int w = m.getWidth() / 4;
    auto drawMeter = [&] (juce::Rectangle<int> a, const juce::String& name, float norm, juce::Colour col, const juce::String& val)
    {
        auto lbl = a.removeFromBottom (30);
        auto bar = a.withSizeKeepingCentre (14, a.getHeight());
        g.setColour (bg);
        g.fillRoundedRectangle (bar.toFloat(), 3.0f);
        const int fh = (int) (juce::jlimit (0.0f, 1.0f, norm) * (float) bar.getHeight());
        g.setColour (col);
        g.fillRoundedRectangle (bar.removeFromBottom (fh).toFloat(), 3.0f);
        g.setColour (dim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (name, lbl.removeFromTop (15), juce::Justification::centred);
        g.setColour (text);
        g.drawText (val, lbl, juce::Justification::centred);
    };
    auto lvl = [] (float dbv) { return (dbv + 60.0f) / 60.0f; };
    drawMeter (m.removeFromLeft (w), "IN", lvl (mIn), accent2, juce::String ((int) mIn));
    drawMeter (m.removeFromLeft (w), "KOMP", mComp / 20.0f, accent, "-" + juce::String (mComp, 1));
    drawMeter (m.removeFromLeft (w), "DE-ESS", mDeess / 12.0f, juce::Colour (0xffe0463c), "-" + juce::String (mDeess, 1));
    drawMeter (m, "OUT", lvl (mOut), accent2, juce::String ((int) mOut));
}

void AIOVocalEditor::resized()
{
    auto area = getLocalBounds().reduced (12);

    // górny pasek: logo | styl + AUTO | raport | mierniki
    auto top = area.removeFromTop (210);
    headerArea = top.removeFromLeft (220).removeFromTop (40);
    auto left = top.removeFromLeft (220).withTrimmedTop (0);
    left = juce::Rectangle<int> (12, 12 + 54, 210, 150);
    styleBox.setBounds (left.removeFromTop (30));
    left.removeFromTop (8);
    autoButton.setBounds (left.removeFromTop (54));
    left.removeFromTop (8);
    bypassButton.setBounds (left.removeFromTop (26));
    left.removeFromTop (6);
    progress.setBounds (left.removeFromTop (16));

    meterArea = top.removeFromRight (200);
    top.removeFromRight (10);
    top.removeFromLeft (10);
    reportBox.setBounds (top.withX (12 + 220 + 10).withRight (meterArea.getX() - 10));

    area.removeFromTop (12);

    // sekcje z gałkami: 2 rzędy
    const int rowH = (area.getHeight() - 10) / 2;
    auto row1 = area.removeFromTop (rowH);
    area.removeFromTop (10);
    auto row2 = area;

    auto layoutRow = [] (juce::Rectangle<int> row, std::vector<Section*> secs)
    {
        int total = 0;
        for (auto* s : secs) total += (int) s->knobs.size();
        const int gap = 10;
        const int unit = (row.getWidth() - gap * ((int) secs.size() - 1)) / total;
        for (auto* s : secs)
        {
            s->area = row.removeFromLeft (unit * (int) s->knobs.size());
            row.removeFromLeft (gap);
            auto inner = s->area.reduced (4).withTrimmedTop (22);
            const int kw = inner.getWidth() / (int) s->knobs.size();
            for (auto* k : s->knobs)
            {
                auto cell = inner.removeFromLeft (kw);
                k->label.setBounds (cell.removeFromBottom (16));
                k->slider.setBounds (cell.reduced (2));
            }
        }
    };

    layoutRow (row1, { &sections[0], &sections[1], &sections[2], &sections[3] });
    layoutRow (row2, { &sections[4], &sections[5], &sections[6], &sections[7] });

    // wybór nuty delaya w sekcji PRZESTRZEŃ (pod tytułem, po prawej)
    auto sp = sections[6].area;
    divBox.setBounds (sp.getRight() - 90, sp.getY() + 3, 82, 20);
    divLabel.setBounds (sp.getRight() - 170, sp.getY() + 3, 78, 20);
}
