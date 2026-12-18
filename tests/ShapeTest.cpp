// Test offline AIO Shape
#include "../Source/Shape/ShapeEditor.h"
#include <iostream>
#include <random>

static double peakFreq (const float* x, int N, double sr, double lo, double hi)
{
    double best = 0, bestF = 0;
    for (double f = lo; f < hi; f += 0.5)
    {
        double re = 0, im = 0;
        for (int i = 0; i < N; ++i) { const double ph = 2 * juce::MathConstants<double>::pi * f * i / sr; re += x[i] * std::cos (ph); im += x[i] * std::sin (ph); }
        if (re * re + im * im > best) { best = re * re + im * im; bestF = f; }
    }
    return bestF;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0; const int bs = 512;
    AIOShapeProcessor p;
    p.setPlayConfigDetails (2, 2, sr, bs);
    auto set = [&] (const juce::String& id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    bool bad = false;
    std::mt19937 rng (5); std::normal_distribution<float> nd;
    const int bar = (int) (2.0 * sr);   // 1 takt przy 120 BPM

    auto run = [&] (int blocks, bool noise, std::vector<float>& in, std::vector<float>& outL, std::vector<float>& outR)
    {
        juce::AudioBuffer<float> b (2, bs); juce::MidiBuffer m; int64_t t = (int64_t) in.size();
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int k = 0; k < blocks; ++k)
        {
            for (int i = 0; i < bs; ++i, ++t)
            {
                float x;
                if (noise) x = 0.2f * nd (rng);
                else { double v = 0; for (int h = 1; h <= 4; ++h) v += std::sin (2 * juce::MathConstants<double>::pi * 440.0 * h * (double) t / sr) / h; x = (float) (0.2 * v); }
                in.push_back (x); b.setSample (0, i, x); b.setSample (1, i, x);
            }
            p.processBlock (b, m);
            for (int i = 0; i < bs; ++i) { if (! std::isfinite (b.getSample (0, i))) bad = true; outL.push_back (b.getSample (0, i)); outR.push_back (b.getSample (1, i)); }
        }
        return (juce::Time::getMillisecondCounterHiRes() - t0) / (blocks * bs / sr * 1000.0) * 100.0;
    };
    auto lanesOff = [&] { for (auto* l : { "time", "vol", "filt", "pan" }) set (juce::String (l) + "On", 0); };

    // half speed: 440 Hz -> 220 Hz w środku taktu
    lanesOff(); p.applyPreset (1); p.prepareToPlay (sr, bs);
    {
        std::vector<float> in, l, r; run (800, false, in, l, r);
        std::cout << "half-time: 440 Hz -> " << peakFreq (l.data() + 2 * bar + bar / 4, 16384, sr, 150, 500) << " Hz (expected 220)\n";
    }
    // tape stop (koniec taktu): początek bez zmian, pod koniec niżej
    p.applyPreset (3); p.prepareToPlay (sr, bs);
    {
        std::vector<float> in, l, r; run (800, false, in, l, r);
        std::cout << "tape stop: start " << peakFreq (l.data() + 2 * bar + bar / 8, 8192, sr, 100, 500)
                  << " Hz, near end " << peakFreq (l.data() + 2 * bar + (int) (bar * 0.86), 4096, sr, 60, 500) << " Hz (should drop)\n";
    }
    // stutter: w cyklu 1/4 wycinek 1/16 powtarza się
    p.applyPreset (6); p.prepareToPlay (sr, bs);
    {
        std::vector<float> in, l, r; run (800, true, in, l, r);
        const int beat = bar / 4, slice = beat / 4; double err = 0, ref = 0;
        for (int bt = 8; bt < 12; ++bt)
            for (int s = 1; s < 4; ++s)
                for (int t = 400; t < slice - 400; ++t)
                { const size_t a = (size_t) (bt * beat + t), c = (size_t) (bt * beat + s * slice + t); err += std::pow (l[a] - l[c], 2); ref += l[a] * l[a]; }
        std::cout << "stutter repeat error: " << 100 * std::sqrt (err / ref) << " %\n";
    }
    // trance gate: zamknięte kroki są ciche
    p.applyPreset (8); p.prepareToPlay (sr, bs);
    {
        std::vector<float> in, l, r; run (800, true, in, l, r);
        const int st = bar / 16; double eOn = 0, eOff = 0;
        for (int t = 200; t < st / 2; ++t) { eOn += l[(size_t) (2 * bar + t)] * l[(size_t) (2 * bar + t)]; eOff += l[(size_t) (2 * bar + st + t)] * l[(size_t) (2 * bar + st + t)]; }
        std::cout << "trance gate: closed step " << 10 * std::log10 (eOff / eOn) << " dB vs open\n";
    }
    // ping-pong: pierwsza połowa w lewo
    p.applyPreset (11); p.prepareToPlay (sr, bs);
    {
        std::vector<float> in, l, r; run (800, true, in, l, r);
        double el = 0, er = 0; const int beat = bar / 4;
        for (int t = 300; t < beat / 2 - 300; ++t) { el += l[(size_t) (8 * beat + t)] * l[(size_t) (8 * beat + t)]; er += r[(size_t) (8 * beat + t)] * r[(size_t) (8 * beat + t)]; }
        std::cout << "ping-pong first half: L/R " << 10 * std::log10 ((el + 1e-9) / (er + 1e-9)) << " dB (should be > 0)\n";
    }
    for (int pr = 0; pr < AIOShapeProcessor::presetNames().size(); ++pr)
    {
        p.applyPreset (pr); p.prepareToPlay (sr, bs);
        std::vector<float> in, l, r; const double cpu = run (800, false, in, l, r);
        float pk = 0; for (auto y : l) pk = std::max (pk, std::abs (y));
        std::cout << "preset " << AIOShapeProcessor::presetNames()[pr] << ": peak " << juce::Decibels::gainToDecibels (pk) << " dBFS, CPU " << cpu << "%\n";
    }
    // zapis/odczyt stanu z krzywą
    {
        p.applyPreset (8);
        juce::MemoryBlock mb; p.getStateInformation (mb);
        AIOShapeProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
        std::cout << "state restore: curve points " << q.getCurve (1).size() << " (expected " << p.getCurve (1).size() << ")\n";
    }
    std::cout << "NaN/Inf: " << (bad ? "TAK" : "nie") << "\n";

    if (argc > 1)
    {
        p.applyPreset (7); p.prepareToPlay (sr, bs);
        std::vector<float> in, l, r; run (50, false, in, l, r);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setVisible (true);
        if (auto* se = dynamic_cast<AIOShapeEditor*> (ed.get())) { se->showLane (1); se->refresh(); }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f (argv[1]); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
        std::cout << "GUI -> " << f.getFullPathName() << "\n";
    }
    return bad ? 1 : 0;
}
