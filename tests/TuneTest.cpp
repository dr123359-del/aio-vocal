// Test offline AIO Tune: strojenie, tryb niskiego opóźnienia, transpozycja, NaN, zrzut GUI
#include "../Source/Tune/TuneEditor.h"
#include <iostream>

static double measureF0 (const std::vector<float>& out, double sr, double lo, double hi)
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
    AIOTuneProcessor p;
    p.setPlayConfigDetails (2, 2, sr, bs);
    auto set = [&] (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    bool bad = false;

    auto run = [&] (double inF, int blocks, std::vector<float>* out)
    {
        juce::AudioBuffer<float> b (2, bs); juce::MidiBuffer m; int64_t t = 0;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int k = 0; k < blocks; ++k)
        {
            for (int i = 0; i < bs; ++i, ++t)
            {
                double v = 0; for (int h = 1; h <= 6; ++h) v += std::sin (2 * juce::MathConstants<double>::pi * inF * h * (double) t / sr) / h;
                b.setSample (0, i, (float) (0.15 * v)); b.setSample (1, i, (float) (0.15 * v));
            }
            p.processBlock (b, m);
            for (int i = 0; i < bs; ++i) { if (! std::isfinite (b.getSample (0, i))) bad = true; if (out && k > 40) out->push_back (b.getSample (0, i)); }
        }
        return (juce::Time::getMillisecondCounterHiRes() - t0) / (blocks * bs / sr * 1000.0) * 100.0;
    };

    set ("key", 0); set ("scale", 0); set ("amount", 1); set ("speed", 0); set ("humanize", 0); set ("flex", 0);
    for (int low = 0; low <= 1; ++low)
    {
        set ("lowLatency", (float) low);
        p.prepareToPlay (sr, bs);
        std::cout << (low ? "LOW LATENCY" : "FULL") << ": latency " << p.getLatencySamples() << " samples (" << p.getLatencyMs() << " ms)\n";
        for (double inF : { 452.0, 300.0, 210.0, 90.0 })
        {
            p.prepareToPlay (sr, bs);
            std::vector<float> out;
            const double cpu = run (inF, 200, &out);
            const double f = measureF0 (out, sr, inF * 0.85, inF * 1.15);
            std::cout << "  tune " << inF << " Hz -> " << f << " Hz, CPU " << cpu << "%\n";
        }
    }
    set ("lowLatency", 0);
    for (float tr : { 12.0f, -12.0f })
    {
        set ("transpose", tr); set ("amount", 0);
        p.prepareToPlay (sr, bs);
        std::vector<float> out; run (220.0, 200, &out);
        const double exp = 220.0 * std::pow (2.0, tr / 12.0);
        std::cout << "transpose " << tr << ": 220 -> " << measureF0 (out, sr, exp * 0.9, exp * 1.1) << " Hz (expected " << exp << ")\n";
    }
    set ("transpose", 0); set ("amount", 1);

    // preset + wykrywanie tonacji: melodia w E-moll
    p.applyPreset (1);
    p.prepareToPlay (sr, bs);
    p.startKeyDetection();
    {
        const int mel[] = { 64, 67, 71, 69, 67, 66, 64, 62, 64, 59, 64, 67, 72, 71, 67, 64 };
        juce::AudioBuffer<float> b (2, bs); juce::MidiBuffer m; int64_t t = 0; double ph = 0;
        for (int k = 0; k < (int) (12 * sr / bs) && p.isDetectingKey(); ++k)
        {
            for (int i = 0; i < bs; ++i, ++t)
            {
                const double s = (double) t / sr;
                const int note = mel[(int) (s / 0.4) % 16] - 12;
                const double f = 440.0 * std::pow (2.0, (note - 69 + 0.3 * std::sin (s * 3.0)) / 12.0);   // lekko fałszuje
                ph += 2 * juce::MathConstants<double>::pi * f / sr;
                double v = 0; for (int h = 1; h <= 6; ++h) v += std::sin (ph * h) / h;
                const bool gap = std::fmod (s, 0.4) > 0.36;
                b.setSample (0, i, gap ? 0.0f : (float) (0.15 * v)); b.setSample (1, i, b.getSample (0, i));
            }
            p.processBlock (b, m);
            if (p.getDetectSeconds() >= AIOTuneProcessor::detectTargetSeconds) p.finishKeyDetection();
        }
    }
    std::cout << "detected key: " << p.apvts.getParameter ("key")->getCurrentValueAsText() << " " << p.apvts.getParameter ("scale")->getCurrentValueAsText()
              << " (expected E Minor)\n";
    std::cout << "NaN/Inf: " << (bad ? "TAK" : "nie") << "\n";

    if (argc > 1)
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setVisible (true);
        if (auto* te = dynamic_cast<AIOTuneEditor*> (ed.get())) for (int i = 0; i < 40; ++i) te->refresh();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f (argv[1]); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
        std::cout << "GUI -> " << f.getFullPathName() << "\n";
    }
    return bad ? 1 : 0;
}
