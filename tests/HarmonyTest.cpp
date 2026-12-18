// Test offline AIO Harmony: interwały w tonacji, akord MIDI, NaN, CPU, zrzut GUI
#include "../Source/Harmony/HarmonyEditor.h"
#include <iostream>

static double peakFreq (const std::vector<float>& out, double sr, double lo, double hi)
{
    double best = 0, bestF = 0; const int N = 32768;
    for (double f = lo; f < hi; f += 0.25)
    {
        double re = 0, im = 0;
        for (int i = 0; i < N; ++i) { const double ph = 2 * juce::MathConstants<double>::pi * f * i / sr; re += out[(size_t) i] * std::cos (ph); im += out[(size_t) i] * std::sin (ph); }
        if (re * re + im * im > best) { best = re * re + im * im; bestF = f; }
    }
    return bestF;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0; const int bs = 512;
    AIOHarmonyProcessor p;
    p.setPlayConfigDetails (2, 2, sr, bs);
    auto set = [&] (const juce::String& id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    bool bad = false;
    const double inF = 164.81 * std::pow (2.0, 0.3 / 12.0);   // E3, lekko za wysoko

    auto run = [&] (int blocks, std::vector<float>* out, juce::MidiBuffer chord)
    {
        juce::AudioBuffer<float> b (2, bs); int64_t t = 0;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int k = 0; k < blocks; ++k)
        {
            for (int i = 0; i < bs; ++i, ++t)
            {
                double v = 0; for (int h = 1; h <= 6; ++h) v += std::sin (2 * juce::MathConstants<double>::pi * inF * h * (double) t / sr) / h;
                b.setSample (0, i, (float) (0.15 * v)); b.setSample (1, i, (float) (0.15 * v));
            }
            juce::MidiBuffer m; if (k == 0) m = chord;
            p.processBlock (b, m);
            for (int i = 0; i < bs; ++i) { if (! std::isfinite (b.getSample (0, i)) || ! std::isfinite (b.getSample (1, i))) bad = true;
                                           if (out && k > 40) out->push_back (0.5f * (b.getSample (0, i) + b.getSample (1, i))); }
        }
        return (juce::Time::getMillisecondCounterHiRes() - t0) / (blocks * bs / sr * 1000.0) * 100.0;
    };

    set ("key", 0); set ("scale", 0); set ("lead", 0); set ("humanize", 0); set ("speed", 0); set ("tone", 0); set ("width", 0);
    struct Case { int interval; const char* name; double expect; };
    const Case cases[] = { { 7, "3rd up   (G3)", 196.0 }, { 9, "5th up   (B3)", 246.94 }, { 1, "oct down (E2)", 82.41 },
                           { 5, "3rd down (C3)", 130.81 }, { 6, "double   (E3)", 164.81 }, { 11, "oct up   (E4)", 329.63 } };
    for (auto& c : cases)
    {
        for (int v = 1; v <= 4; ++v) set ("int" + juce::String (v), v == 1 ? (float) c.interval : 0.0f);
        set ("lvl1", 0);
        p.prepareToPlay (sr, bs);
        std::vector<float> out; run (200, &out, {});
        std::cout << c.name << ": " << peakFreq (out, sr, c.expect * 0.9, c.expect * 1.1) << " Hz (expected " << c.expect << ")\n";
    }

    // MIDI: akord C4 E4 G4 -> głosy 1..3
    set ("int1", 7); set ("int2", 9); set ("int3", 1); set ("int4", 0);
    for (int v = 1; v <= 3; ++v) set ("lvl" + juce::String (v), 0);
    p.prepareToPlay (sr, bs);
    {
        juce::MidiBuffer chord;
        for (int n : { 60, 64, 67 }) chord.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0);
        std::vector<float> out; const double cpu = run (200, &out, chord);
        std::cout << "MIDI chord C4/E4/G4 -> " << peakFreq (out, sr, 250, 275) << " / " << peakFreq (out, sr, 320, 340) << " / " << peakFreq (out, sr, 385, 400)
                  << " Hz (expected 261.6 / 329.6 / 392.0), CPU (3 voices): " << cpu << "%\n";
    }

    // wszystkie presety: NaN + poziom
    for (int pr = 0; pr < AIOHarmonyProcessor::presetNames().size(); ++pr)
    {
        p.applyPreset (pr);
        p.prepareToPlay (sr, bs);
        std::vector<float> out; const double cpu = run (150, &out, {});
        float peak = 0; for (auto x : out) peak = std::max (peak, std::abs (x));
        std::cout << "preset " << AIOHarmonyProcessor::presetNames()[pr] << ": peak " << juce::Decibels::gainToDecibels (peak) << " dBFS, CPU " << cpu << "%\n";
    }
    std::cout << "NaN/Inf: " << (bad ? "TAK" : "nie") << "\n";

    if (argc > 1)
    {
        p.applyPreset (1);
        p.prepareToPlay (sr, bs);
        run (120, nullptr, {});
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setVisible (true);
        if (auto* he = dynamic_cast<AIOHarmonyEditor*> (ed.get())) he->refresh();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f (argv[1]); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
        std::cout << "GUI -> " << f.getFullPathName() << "\n";
    }
    return bad ? 1 : 0;
}
