#pragma once
// Wspólny wygląd pluginów AIO (AIO Vocal, AIO Tune): gotycka, monochromatyczna paleta + LookAndFeel
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace aio
{

    // monochromatyczna, gotycka paleta pod grafikę w tle
    inline const juce::Colour bg     { 0xff050505 };
    inline const juce::Colour panel  { 0x80000000 };   // półprzezroczysta czerń - grafika prześwituje
    inline const juce::Colour accent { 0xfff1efea };   // kość słoniowa / biel
    inline const juce::Colour accent2{ 0xffa8a8b0 };   // srebro
    inline const juce::Colour rose   { 0xff9b1c31 };   // ciemna róża - tylko drobne akcenty
    inline const juce::Colour text   { 0xffe9e6e1 };
    inline const juce::Colour dim    { 0xffa3a0a6 };

    inline juce::String T (const char* s) { return juce::String::fromUTF8 (s); }

    inline juce::String serifName()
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

    inline juce::FontOptions serif (float size, bool italic = true, bool bold = false)
    {
        const int style = (italic ? juce::Font::italic : 0) | (bold ? juce::Font::bold : 0);
        return serifName().isEmpty() ? juce::FontOptions (size, style) : juce::FontOptions (serifName(), size, style);
    }

    class AIOLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        AIOLookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    };
}

inline aio::AIOLookAndFeel::AIOLookAndFeel()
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

inline void aio::AIOLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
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

inline juce::Font aio::AIOLookAndFeel::getTextButtonFont (juce::TextButton& b, int h)
{
    return juce::Font (serif (juce::jmin (26.0f, (float) h * (b.getHeight() > 40 ? 0.5f : 0.6f)), true));
}

inline void aio::AIOLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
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
