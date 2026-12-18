// Test offline: syntetyczny "wokal" -> AUTO -> raport + kontrola sygnału wyjściowego + zrzut GUI
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <random>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0; const int bs = 512;
    AIOVocalProcessor p;
    p.setPlayConfigDetails (2, 2, sr, bs);
    p.prepareToPlay (sr, bs);

    if (argc > 1 && juce::String (argv[1]) == "tune")   // test Auto-Tune: fałszujący ton -> najbliższy dźwięk skali
    {
        auto set = [&] (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        for (auto* id : { "sat", "dist", "width", "lofi", "crush", "wobble", "noise", "dlyMix", "revMix", "presence", "air", "pitchMix", "ott", "glitch" }) set (id, 0.0f);
        set ("compRatio", 1.0f); set ("hpf", 20.0f); set ("deessRange", 0.0f);
        set ("tune", 1.0f); set ("tuneSpeed", 0.0f); set ("key", 0.0f); set ("scale", 0.0f);   // C-dur
        for (double inF : { 452.0, 300.0, 210.0 })
        {
            p.prepareToPlay (sr, bs);
            juce::AudioBuffer<float> b (2, bs); juce::MidiBuffer m; int64_t t = 0; std::vector<float> out;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int k = 0; k < 200; ++k)
            {
                for (int i = 0; i < bs; ++i, ++t)
                {
                    double v = 0; for (int h = 1; h <= 6; ++h) v += std::sin (2 * juce::MathConstants<double>::pi * inF * h * (double) t / sr) / h;
                    b.setSample (0, i, (float) (0.15 * v)); b.setSample (1, i, (float) (0.15 * v));
                }
                p.processBlock (b, m);
                if (k > 40) for (int i = 0; i < bs; ++i) out.push_back (b.getSample (0, i));
            }
            const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
            double best = 0, bestF = 0; const int N = 65536;
            for (double f = inF * 0.85; f < inF * 1.15; f += 0.25)
            {
                double re = 0, im = 0;
                for (int i = 0; i < N; ++i) { const double ph = 2 * juce::MathConstants<double>::pi * f * i / sr; re += out[(size_t) i] * std::cos (ph); im += out[(size_t) i] * std::sin (ph); }
                if (re * re + im * im > best) { best = re * re + im * im; bestF = f; }
            }
            const double midi = 69 + 12 * std::log2 (inF / 440.0);
            std::cout << "tune: " << inF << " Hz (midi " << midi << ") -> " << bestF << " Hz (midi " << 69 + 12 * std::log2 (bestF / 440.0)
                      << "), CPU: " << (ms / (200.0 * bs / sr * 1000.0) * 100.0) << "% rdzenia\n";
        }
        return 0;
    }

    if (argc > 1 && juce::String (argv[1]) == "formant")   // formant: f0 bez zmian, środek ciężkości widma się przesuwa
    {
        auto set = [&] (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        for (float fm : { 0.0f, 4.0f, -4.0f })
        {
            for (auto* id : { "sat", "dist", "width", "lofi", "crush", "wobble", "noise", "dlyMix", "revMix", "presence", "air", "ott", "glitch", "tune", "pitchMix" }) set (id, 0.0f);
            set ("compRatio", 1.0f); set ("hpf", 20.0f); set ("deessRange", 0.0f); set ("formant", fm);
            p.prepareToPlay (sr, bs);
            juce::AudioBuffer<float> b (2, bs); juce::MidiBuffer m; int64_t t = 0; std::vector<float> out;
            for (int k = 0; k < 120; ++k)
            {
                for (int i = 0; i < bs; ++i, ++t)
                {   // "samogłoska": harmoniczne 200 Hz z formantem ~800 Hz
                    double v = 0; for (int h = 1; h <= 30; ++h) { const double fh = 200.0 * h; v += std::exp (-std::pow ((fh - 800.0) / 400.0, 2)) * std::sin (2 * juce::MathConstants<double>::pi * fh * (double) t / sr); }
                    b.setSample (0, i, (float) (0.2 * v)); b.setSample (1, i, (float) (0.2 * v));
                }
                p.processBlock (b, m);
                if (k > 30) for (int i = 0; i < bs; ++i) out.push_back (b.getSample (0, i));
            }
            double bestF = 0, bestC = -1e9; const int N = 16384;
            for (int lag = (int) (sr / 1000); lag < (int) (sr / 60); ++lag)
            { double c = 0; for (int k = 0; k < N; ++k) c += out[(size_t) k] * out[(size_t) k + lag]; if (c > bestC) { bestC = c; } }
            for (int lag = (int) (sr / 1000); lag < (int) (sr / 60); ++lag)   // pierwszy lag bliski maksimum = okres
            { double c = 0; for (int k = 0; k < N; ++k) c += out[(size_t) k] * out[(size_t) k + lag]; if (c > 0.9 * bestC) { bestF = sr / lag; break; } }
            double num = 0, den = 0;
            for (int h = 1; h <= 30; ++h)
            {
                const double f = 200.0 * h; double re = 0, im = 0;
                for (int i = 0; i < N; ++i) { const double ph = 2 * juce::MathConstants<double>::pi * f * i / sr; re += out[(size_t) i] * std::cos (ph); im += out[(size_t) i] * std::sin (ph); }
                const double mag = std::sqrt (re * re + im * im); num += f * mag; den += mag;
            }
            std::cout << "formant " << fm << " st: f0 " << bestF << " Hz, srodek widma " << num / den << " Hz\n";
        }
        return 0;
    }

    if (argc > 1 && juce::String (argv[1]) == "pitch")   // test pitch shiftera: 300 Hz -> ?
    {
        auto set = [&] (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        for (float semi : { 12.0f, 4.0f, -12.0f })
        {
            for (auto* id : { "sat", "dist", "width", "lofi", "crush", "wobble", "noise", "dlyMix", "revMix", "presence", "air" }) set (id, 0.0f);
            set ("compRatio", 1.0f); set ("hpf", 20.0f); set ("deessRange", 0.0f);
            set ("pitch", semi); set ("pitchMix", 1.0f); set ("formant", 0.0f); set ("tune", 0.0f);
            p.prepareToPlay (sr, bs);
            juce::AudioBuffer<float> b (2, bs); juce::MidiBuffer m; int64_t t = 0; std::vector<float> out;
            for (int k = 0; k < 200; ++k)
            {
                for (int i = 0; i < bs; ++i, ++t)
                {
                    double v = 0; for (int h = 1; h <= 8; ++h) v += std::sin (2 * juce::MathConstants<double>::pi * 220.0 * h * (double) t / sr) / h;
                    b.setSample (0, i, (float) (0.12 * v)); b.setSample (1, i, (float) (0.12 * v));
                }
                p.processBlock (b, m);
                if (k > 20) for (int i = 0; i < bs; ++i) out.push_back (b.getSample (0, i));
            }
            // f0 z autokorelacji (jak dla głosu)
            double bestF = 0, bestC = -1e9; const int N = 16384;
            for (int lag = (int) (sr / 1000); lag < (int) (sr / 60); ++lag)
            {
                double c = 0; for (int k = 0; k < N; ++k) c += out[(size_t) k] * out[(size_t) k + lag];
                if (c > bestC) { bestC = c; bestF = sr / lag; }
            }
            std::cout << "pitch " << semi << " st: 220 Hz -> " << bestF << " Hz (oczekiwane " << 220.0 * std::pow (2.0, semi / 12.0) << ")\n";
        }
        return 0;
    }
    if (argc > 1) p.apvts.getParameter ("style")->setValueNotifyingHost (p.apvts.getParameter ("style")->convertTo0to1 ((float) juce::String (argv[1]).getIntValue()));

    std::mt19937 rng (1); std::normal_distribution<float> nd;
    auto makeVocal = [&] (juce::AudioBuffer<float>& b, int64_t& t)
    {
        for (int i = 0; i < b.getNumSamples(); ++i, ++t)
        {
            const double s = (double) t / sr;
            const double phrase = std::fmod (s, 3.0);
            const bool singing = phrase < 2.4;
            const double f0 = 180.0 + 40.0 * std::sin (s * 1.7);
            float v = 0.0f;
            if (singing)
            {
                const float env = (float) (0.5 + 0.5 * std::sin (s * 6.0)) * 0.6f + 0.4f;   // dynamika
                for (int h = 1; h < 40; ++h)
                {
                    const double fh = f0 * h; if (fh > sr * 0.45) break;
                    // formanty + nadmiar "błota" ~350 Hz
                    double a = 1.0 / h;
                    a *= 1.0 + 2.5 * std::exp (-std::pow ((fh - 350.0) / 120.0, 2)) + 1.5 * std::exp (-std::pow ((fh - 2800.0) / 500.0, 2));
                    v += (float) (a * std::sin (2.0 * juce::MathConstants<double>::pi * fh * s + h));
                }
                v *= 0.12f * env;
                if (std::fmod (s, 0.8) < 0.08) v += 0.25f * nd (rng) * 0.5f;   // "S" (szum, filtrowany niżej)
            }
            v += 0.003f * nd (rng);                                           // szum tła
            v += 0.02f * (float) std::sin (2 * juce::MathConstants<double>::pi * 40.0 * s); // dudnienie 40 Hz
            b.setSample (0, i, v); b.setSample (1, i, v);
        }
    };

    juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi; int64_t t = 0;
    p.startLearning();
    int blocks = 0;
    while (p.isLearning() && blocks < 3000)
    {
        makeVocal (buf, t); p.processBlock (buf, midi); ++blocks;
        if (p.getLearnVoicedSeconds() >= AIOVocalProcessor::learnTargetSeconds) p.finishLearning();
    }
    std::cout << p.getReport() << "\n\n";

    // przetwarzanie 10 s i statystyki
    float peak = 0; double sq = 0; long n = 0; bool bad = false;
    for (int k = 0; k < (int) (10 * sr / bs); ++k)
    {
        makeVocal (buf, t); p.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < bs; ++i)
        { const float x = buf.getSample (c, i); if (! std::isfinite (x)) bad = true; peak = std::max (peak, std::abs (x)); sq += x * x; ++n; }
    }
    std::cout << "OUT peak " << juce::Decibels::gainToDecibels (peak) << " dBFS, RMS " << juce::Decibels::gainToDecibels ((float) std::sqrt (sq / n))
              << " dBFS, NaN/Inf: " << (bad ? "TAK" : "nie") << "\n";

    if (argc > 2)
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setVisible (true);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::File f (argv[2]); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
        std::cout << "GUI -> " << f.getFullPathName() << "\n";
    }
    p.releaseResources();
    return bad ? 1 : 0;
}
