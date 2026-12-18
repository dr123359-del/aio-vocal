// Test offline AIO Chop
#include "../Source/Chop/ChopEditor.h"
#include <iostream>
#include <random>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0; const int bs = 512;
    AIOChopProcessor p;
    p.setPlayConfigDetails (2, 2, sr, bs);
    auto set = [&] (const juce::String& id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    bool bad = false;
    std::mt19937 rng (3); std::normal_distribution<float> nd;

    auto run = [&] (int blocks, std::vector<float>& in, std::vector<float>& out, juce::MidiBuffer midiAt0 = {})
    {
        juce::AudioBuffer<float> b (2, bs);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int k = 0; k < blocks; ++k)
        {
            for (int i = 0; i < bs; ++i) { const float x = 0.2f * nd (rng); in.push_back (x); b.setSample (0, i, x); b.setSample (1, i, x); }
            juce::MidiBuffer m; if (k == 0) m = midiAt0;
            p.processBlock (b, m);
            for (int i = 0; i < bs; ++i) { const float y = b.getSample (0, i); if (! std::isfinite (y)) bad = true; out.push_back (y); }
        }
        return (juce::Time::getMillisecondCounterHiRes() - t0) / (blocks * bs / sr * 1000.0) * 100.0;
    };
    auto only = [&] (const char* id)
    {
        for (auto* w : { "wStutter", "wOctave", "wReverse", "wTape", "wHalf", "wGate" }) set (w, juce::String (w) == id ? 1.0f : 0.0f);
    };
    const int step = (int) (0.125 * sr);   // 1/16 @ 120 BPM

    // stutter: wyjście powtarza się co (krok / 4)
    set ("rate", 3); set ("repeat", 2); set ("chaos", 1); set ("mix", 1); set ("fade", 0.5f); set ("ramp", 0); only ("wStutter");
    p.prepareToPlay (sr, bs);
    {
        std::vector<float> in, out; run (200, in, out);
        const int slice = step / 4; double err = 0, ref = 0;
        for (int s = 4; s < 12; ++s)
            for (int t = 100; t < slice - 100; ++t)
            { const size_t a = (size_t) (s * step + t); err += std::pow (out[a] - out[a + slice], 2); ref += out[a] * out[a]; }
        std::cout << "stutter repeat error: " << 100.0 * std::sqrt (err / ref) << " % (0 = perfect loop)\n";
    }
    // reverse: krok k = krok k-1 od tyłu
    only ("wReverse");
    p.prepareToPlay (sr, bs);
    {
        std::vector<float> in, out; run (200, in, out);
        double err = 0, ref = 0;
        for (int s = 4; s < 12; ++s)
            for (int t = 100; t < step - 100; ++t)
            { const size_t a = (size_t) (s * step + t); const float exp = in[(size_t) (s * step - 1 - t)]; err += std::pow (out[a] - exp, 2); ref += exp * exp; }
        std::cout << "reverse error: " << 100.0 * std::sqrt (err / ref) << " %\n";
    }
    // gate: cisza
    only ("wGate");
    p.prepareToPlay (sr, bs);
    {
        std::vector<float> in, out; run (200, in, out);
        double e1 = 0, e0 = 0; for (size_t i = 0; i < out.size(); ++i) { e1 += out[i] * out[i]; e0 += in[i] * in[i]; }
        std::cout << "gate level: " << 10 * std::log10 (e1 / e0) << " dB\n";
    }
    // wzór zapętlony co takt
    set ("pattern", 1); set ("chaos", 0.5f);
    for (auto* w : { "wStutter", "wOctave", "wReverse", "wTape", "wHalf", "wGate" }) set (w, 0.5f);
    bool same = true, differs = false;
    for (int s = 0; s < 16; ++s) { if (p.patternEvent (0, s) != p.patternEvent (5, s)) same = false; }
    set ("pattern", 0);
    for (int s = 0; s < 16; ++s) { if (p.patternEvent (0, s) != p.patternEvent (5, s)) differs = true; }
    std::cout << "loop 1 bar repeats: " << (same ? "yes" : "NO") << ", random differs: " << (differs ? "yes" : "NO") << "\n";

    // MIDI E3 -> reverse
    set ("chaos", 0); p.prepareToPlay (sr, bs);
    for (auto& c : p.eventCounts) c.store (0);
    {
        juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 64, 0.8f), 100);
        std::vector<float> in, out; run (60, in, out, m);
        std::cout << "MIDI E3 -> reverse events: " << p.eventCounts[AIOChopProcessor::Reverse].load() << "\n";
    }

    // presety
    for (int pr = 0; pr < AIOChopProcessor::presetNames().size(); ++pr)
    {
        p.applyPreset (pr); p.prepareToPlay (sr, bs);
        for (auto& c : p.eventCounts) c.store (0);
        std::vector<float> in, out; const double cpu = run (400, in, out);
        float pk = 0; for (auto y : out) pk = std::max (pk, std::abs (y));
        juce::String counts; for (int e = 1; e < AIOChopProcessor::numEvents; ++e) counts << AIOChopProcessor::eventNames()[e] << " " << p.eventCounts[(size_t) e].load() << ", ";
        std::cout << "preset " << AIOChopProcessor::presetNames()[pr] << ": peak " << juce::Decibels::gainToDecibels (pk) << " dBFS, CPU " << cpu << "% | " << counts << "\n";
    }
    std::cout << "NaN/Inf: " << (bad ? "TAK" : "nie") << "\n";

    if (argc > 1)
    {
        p.applyPreset (1); p.prepareToPlay (sr, bs);
        std::vector<float> in, out; run (100, in, out);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setVisible (true);
        if (auto* ce = dynamic_cast<AIOChopEditor*> (ed.get())) ce->refresh();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f (argv[1]); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
        std::cout << "GUI -> " << f.getFullPathName() << "\n";
    }
    return bad ? 1 : 0;
}
