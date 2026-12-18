#include "RefComponent.h"

using namespace aio;

namespace
{
    const char* const slotTitles[] = { "Reference", "Your mix" };
    juce::Colour slotColour (int s) { return s == 0 ? accent : rose.brighter (0.45f); }
}

void RefComponent::Job::run()
{
    auto r = ref::analyseFile (file, &progress, &cancel);
    if (cancel.load()) return;
    juce::Component::SafePointer<RefComponent> safe (&owner);
    const int s = slot;
    juce::MessageManager::callAsync ([safe, s, r]
    {
        if (safe != nullptr) safe->setResult (s, r);
    });
}

RefComponent::RefComponent()
{
    setLookAndFeel (&lnf);
    background = juce::ImageCache::getFromMemory (BinaryData::background_png, BinaryData::background_pngSize);

    for (int s = 0; s < 2; ++s)
    {
        loadButtons[(size_t) s].setButtonText (s == 0 ? "LOAD REFERENCE" : "LOAD YOUR MIX");
        loadButtons[(size_t) s].onClick = [this, s]
        {
            chooser = std::make_unique<juce::FileChooser> (s == 0 ? "Choose the reference track" : "Choose your mix",
                                                           juce::File(), "*.wav;*.mp3;*.flac;*.ogg;*.aif;*.aiff");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this, s] (const juce::FileChooser& fc)
                                  {
                                      if (fc.getResult().existsAsFile()) load (s, fc.getResult());
                                  });
        };
        addAndMakeVisible (loadButtons[(size_t) s]);
    }

    adviceBox.setMultiLine (true, true);
    adviceBox.setReadOnly (true);
    adviceBox.setScrollbarsShown (true);
    adviceBox.setCaretVisible (false);
    adviceBox.setFont (serif (14.0f, false));
    adviceBox.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    adviceBox.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    adviceBox.setText ("Drop a reference track on the left and your mix on the right (WAV, MP3, FLAC, OGG, AIFF).\n\n"
                       "Tip: export your mix from FL Studio as WAV (File > Export > WAV). Use a reference in the style you want, "
                       "for example a disoc8 or che track.");
    addAndMakeVisible (adviceBox);

    copyButton.setButtonText ("COPY");
    copyButton.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (adviceBox.getText()); };
    addAndMakeVisible (copyButton);

    setSize (1200, 840);
    startTimerHz (20);
}

RefComponent::~RefComponent()
{
    for (auto& j : jobs)
        if (j != nullptr) { j->cancel = true; j->stopThread (5000); }
    setLookAndFeel (nullptr);
}

void RefComponent::filesDropped (const juce::StringArray& files, int x, int)
{
    dragSide = -1;
    if (files.size() >= 2 && results[0].fileName.isEmpty() && results[1].fileName.isEmpty())
    {   // dwa pliki naraz: pierwszy = referencja, drugi = miks
        load (0, juce::File (files[0]));
        load (1, juce::File (files[1]));
        return;
    }
    if (! files.isEmpty()) load (x < getWidth() / 2 ? 0 : 1, juce::File (files[0]));
}

void RefComponent::load (int slot, const juce::File& f)
{
    auto& j = jobs[(size_t) slot];
    if (j != nullptr) { j->cancel = true; j->stopThread (5000); }
    results[(size_t) slot] = {};
    pendingName[(size_t) slot] = f.getFileName();
    j = std::make_unique<Job> (*this, slot, f);
    j->startThread();
    updateAdvice();
    repaint();
}

void RefComponent::setResult (int slot, const ref::Result& r)
{
    results[(size_t) slot] = r;
    if (results[(size_t) slot].fileName.isEmpty()) results[(size_t) slot].fileName = pendingName[(size_t) slot];
    pendingName[(size_t) slot] = {};
    updateAdvice();
    repaint();
}

void RefComponent::updateAdvice()
{
    const auto& a = results[0];
    const auto& m = results[1];
    if (a.ok && m.ok)
    {
        auto lines = ref::compare (a, m, score);
        adviceBox.setText (lines.joinIntoString ("\n\n"));
    }
    else
    {
        score = -1;
        juce::String t;
        for (int s = 0; s < 2; ++s)
            if (results[(size_t) s].error.isNotEmpty()) t << slotTitles[s] << ": " << results[(size_t) s].error << "\n\n";
        if (t.isEmpty()) t = a.ok ? "Now drop your mix on the right." : (m.ok ? "Now drop a reference track on the left." : adviceBox.getText());
        adviceBox.setText (t);
    }
}

void RefComponent::timerCallback()
{
    bool busy = false;
    for (auto& j : jobs) busy |= j != nullptr && j->isThreadRunning();
    if (busy) repaint (cardArea[0].getUnion (cardArea[1]));
}

void RefComponent::drawCard (juce::Graphics& g, int s, juce::Rectangle<int> area)
{
    const auto& r = results[(size_t) s];
    auto b = area.reduced (16, 0);
    b.removeFromTop (36);
    b.removeFromBottom (52);
    g.setFont (serif (15.0f, false, true));
    g.setColour (slotColour (s));
    const auto name = r.fileName.isNotEmpty() ? r.fileName : pendingName[(size_t) s];
    g.drawText (name.isEmpty() ? juce::String ("drop a file here") : name, b.removeFromTop (22), juce::Justification::centredLeft, true);
    b.removeFromTop (6);

    auto& j = jobs[(size_t) s];
    if (j != nullptr && j->isThreadRunning())
    {
        auto bar = b.removeFromTop (8).toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (slotColour (s));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * j->progress.load()), 3.0f);
        g.setColour (dim);
        g.setFont (serif (13.0f));
        g.drawText ("analysing...", b.removeFromTop (24), juce::Justification::centredLeft);
        return;
    }
    if (! r.ok)
    {
        g.setColour (dim);
        g.setFont (serif (13.0f));
        g.drawFittedText (r.error.isNotEmpty() ? r.error : juce::String ("Loudness, peaks, dynamics, tempo, key, tone and stereo width will show here."),
                          b.removeFromTop (40), juce::Justification::topLeft, 2);
        return;
    }

    auto row = [&] (const juce::String& k, const juce::String& v)
    {
        auto line = b.removeFromTop (19);
        g.setColour (dim);
        g.setFont (serif (13.0f));
        g.drawText (k, line.removeFromLeft (150), juce::Justification::centredLeft);
        g.setColour (text);
        g.setFont (serif (14.0f, false));
        g.drawText (v, line, juce::Justification::centredLeft);
    };
    const int secs = (int) r.seconds;
    row ("Loudness", juce::String (r.lufs, 1) + " LUFS");
    row ("Loudest 3 s", juce::String (r.shortTermMax, 1) + " LUFS");
    row ("True peak", juce::String (r.truePeak, 1) + " dBTP");
    row ("Punch (PLR)", juce::String (r.plr, 1) + " dB" + (r.plr < 7.0f ? "  (very dense)" : (r.plr > 12.0f ? "  (open, dynamic)" : "")));
    row ("Tempo", juce::String (juce::roundToInt (r.bpm)) + " BPM");
    row ("Key", ref::keyName (r.key, r.mode));
    row ("Stereo width", r.stereo ? juce::String (r.widthHigh, 1) + " dB side (highs)" : juce::String ("mono"));
    row ("Length", juce::String (secs / 60) + ":" + juce::String (secs % 60).paddedLeft ('0', 2));
}

void RefComponent::drawSpectrum (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto r = area.toFloat().reduced (16.0f, 0.0f).withTrimmedTop (36.0f).withTrimmedBottom (26.0f).withTrimmedLeft (30.0f);
    const float lo = -30.0f, hi = 18.0f;
    auto yOf = [&] (float db) { return r.getBottom() - (juce::jlimit (lo, hi, db) - lo) / (hi - lo) * r.getHeight(); };
    auto xOf = [&] (float f) { return r.getX() + std::log (f / 20.0f) / std::log (1000.0f) * r.getWidth(); };

    g.setFont (serif (11.0f, false));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = xOf (f);
        g.setColour (accent.withAlpha (0.1f));
        g.fillRect (juce::Rectangle<float> (x - 0.5f, r.getY(), 1.0f, r.getHeight()));
        g.setColour (dim);
        g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f), juce::Rectangle<float> (x - 20, r.getBottom() + 4, 40, 14), juce::Justification::centred);
    }
    for (float db = lo; db <= hi; db += 6.0f)
    {
        const float y = yOf (db);
        g.setColour (accent.withAlpha (std::abs (db) < 0.01f ? 0.2f : 0.07f));
        g.fillRect (juce::Rectangle<float> (r.getX(), y - 0.5f, r.getWidth(), 1.0f));
        g.setColour (dim);
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (r.getX() - 32, y - 7, 28, 14), juce::Justification::centredRight);
    }
    // pasma w tle
    for (int b = 1; b < ref::numBands; ++b)
    {
        const float x = xOf (ref::bandEdges[b]);
        g.setColour (rose.withAlpha (0.25f));
        g.fillRect (juce::Rectangle<float> (x - 0.5f, r.getY(), 1.0f, r.getHeight()));
    }

    for (int s = 0; s < 2; ++s)
    {
        const auto& res = results[(size_t) s];
        if (! res.ok) continue;
        juce::Path p;
        for (int i = 0; i < ref::spectrumPoints; ++i)
        {
            const juce::Point<float> pt (xOf (ref::spectrumFreq (i)), yOf (res.spectrum[(size_t) i]));
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (slotColour (s).withAlpha (0.2f));
        g.strokePath (p, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (slotColour (s));
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // legenda
    auto leg = area.reduced (16, 0).withHeight (26).withTrimmedLeft (200);
    g.setFont (serif (12.5f));
    for (int s = 1; s >= 0; --s)
    {
        auto item = leg.removeFromRight (140);
        g.setColour (slotColour (s));
        g.fillRect (item.removeFromLeft (20).withSizeKeepingCentre (20, 2));
        g.setColour (dim);
        g.drawText (juce::String ("  ") + slotTitles[s], item, juce::Justification::centredLeft);
    }
}

void RefComponent::drawBands (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto r = area.reduced (16, 0).withTrimmedTop (36).withTrimmedBottom (10);
    const bool both = results[0].ok && results[1].ok;
    const int w = r.getWidth() / ref::numBands;
    for (int b = 0; b < ref::numBands; ++b)
    {
        auto cell = r.removeFromLeft (w).reduced (6, 0);
        auto label = cell.removeFromBottom (34);
        g.setColour (text);
        g.setFont (serif (13.5f, true));
        g.drawText (ref::bandNames[b], label.removeFromTop (17), juce::Justification::centred);
        g.setColour (dim);
        g.setFont (serif (11.0f, false));
        g.drawText (ref::bandRanges[b], label, juce::Justification::centred);

        // słupek różnicy: środek = jak w referencji, w górę = więcej niż referencja
        auto bar = cell.withSizeKeepingCentre (26, cell.getHeight() - 20).toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (bar, 3.0f);
        const float mid = bar.getCentreY();
        g.setColour (accent.withAlpha (0.4f));
        g.fillRect (juce::Rectangle<float> (bar.getX() - 6, mid - 0.5f, bar.getWidth() + 12, 1.0f));
        if (! both) continue;
        const float d = results[1].bands[(size_t) b] - results[0].bands[(size_t) b];
        const float h = juce::jlimit (-1.0f, 1.0f, d / 6.0f) * bar.getHeight() * 0.5f;
        const auto fillR = juce::Rectangle<float> (bar.getX() + 3, juce::jmin (mid, mid - h), bar.getWidth() - 6, std::abs (h));
        const bool ok = std::abs (d) < 1.5f;
        g.setColour ((ok ? accent : rose.brighter (0.4f)).withAlpha (0.9f));
        g.fillRoundedRectangle (fillR, 2.0f);
        g.setColour (ok ? text : rose.brighter (0.7f));
        g.setFont (serif (13.0f, false, true));
        g.drawText ((d > 0 ? "+" : "") + juce::String (d, 1) + " dB", cell.removeFromTop (18), juce::Justification::centred);
    }
}

void RefComponent::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    const auto full = getLocalBounds().toFloat();
    if (background.isValid())
        g.drawImage (background, full, juce::RectanglePlacement::fillDestination);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.1f), 0, 0, juce::Colours::black.withAlpha (0.55f), 0, full.getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, full.getCentreX(), full.getCentreY(), juce::Colours::black.withAlpha (0.5f), 0, 0, true));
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
    shadowText ("AIO Reference", headerArea.withWidth (400).withHeight (44), serif (38.0f, true), accent, juce::Justification::centredLeft);
    shadowText ("~ your mix vs the sound you want ~", headerArea.withWidth (400).withY (headerArea.getY() + 40).withHeight (16),
                serif (13.0f, true), text, juce::Justification::centredLeft);
    if (score >= 0)
    {
        auto h = headerArea;
        shadowText (juce::String (score) + "%", h.withTrimmedLeft (h.getWidth() - 200).withHeight (50), serif (42.0f, true),
                    score >= 80 ? accent : rose.brighter (0.5f), juce::Justification::centredRight);
        shadowText ("match with the reference", h.withTrimmedTop (50).withTrimmedLeft (h.getWidth() - 260).withHeight (16), serif (12.5f), text, juce::Justification::centredRight);
    }

    auto drawPanel = [&] (juce::Rectangle<int> area, const juce::String& title, bool highlight)
    {
        const auto r = area.toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (highlight ? rose.brighter (0.4f) : accent.withAlpha (0.14f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, highlight ? 2.0f : 1.0f);
        g.setColour (accent);
        g.setFont (serif (16.0f, true));
        g.drawText (title, area.withHeight (26).reduced (12, 0), juce::Justification::centredLeft);
        const float ly = (float) area.getY() + 26.0f;
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.45f), (float) area.getX() + 12, ly, accent.withAlpha (0.0f), (float) area.getRight() - 12, ly, false));
        g.fillRect (juce::Rectangle<float> ((float) area.getX() + 12, ly, (float) area.getWidth() - 24, 1.0f));
        g.setColour (rose.withAlpha (0.9f));
        g.fillEllipse ((float) area.getRight() - 16, (float) area.getY() + 11, 4.0f, 4.0f);
    };
    for (int s = 0; s < 2; ++s)
    {
        drawPanel (cardArea[s], slotTitles[s], dragSide == s);
        drawCard (g, s, cardArea[s]);
    }
    drawPanel (spectrumArea, "Spectrum (tonal balance)", false);
    drawSpectrum (g, spectrumArea);
    drawPanel (bandsArea, "Your mix vs reference", false);
    drawBands (g, bandsArea);
    drawPanel (adviceArea, "What to change", false);
}

void RefComponent::resized()
{
    auto b = getLocalBounds().reduced (18);
    headerArea = b.removeFromTop (72);
    b.removeFromTop (6);
    const int gap = 14;

    auto top = b.removeFromTop (262);
    cardArea[0] = top.removeFromLeft ((top.getWidth() - gap) / 2);
    top.removeFromLeft (gap);
    cardArea[1] = top;
    for (int s = 0; s < 2; ++s)
        loadButtons[(size_t) s].setBounds (cardArea[s].reduced (16, 0).removeFromBottom (44).withTrimmedBottom (10));

    b.removeFromTop (gap);
    auto mid = b.removeFromTop (250);
    spectrumArea = mid;

    b.removeFromTop (gap);
    bandsArea = b.removeFromLeft (560);
    b.removeFromLeft (gap);
    adviceArea = b;
    auto inner = adviceArea.reduced (12, 0).withTrimmedTop (32).withTrimmedBottom (8);
    copyButton.setBounds (adviceArea.getRight() - 96, adviceArea.getY() + 4, 76, 22);
    adviceBox.setBounds (inner);
}
