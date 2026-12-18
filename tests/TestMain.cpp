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
