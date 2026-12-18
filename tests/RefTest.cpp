// Test AIO Reference: kalibracja LUFS, tempo, tonacja, porady, odczyt WAV, zrzut GUI
#include "../Source/Reference/RefComponent.h"
#include <iostream>
#include <random>

static juce::AudioBuffer<float> makeTrack (double sr, double secs, float bassGain, float highCut, float gain, float bpm)
{
    const int n = (int) (sr * secs);
    juce::AudioBuffer<float> b (2, n);
    b.clear();
    std::mt19937 rng (11); std::normal_distribution<float> nd;
    const double beat = 60.0 / bpm;
    const double chord[] = { 220.0, 261.63, 329.63 };   // A C E
    float lp[2] = { 0, 0 };
    const float a = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * highCut / (float) sr);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        const double tb = std::fmod (t, beat), t8 = std::fmod (t, beat / 2);
        // stopa (opadająca sinusoida), hi-hat na ósemkach, bas A1 i akord A-moll
        const double kick = std::exp (-tb * 18.0) * std::sin (2 * juce::MathConstants<double>::pi * (50.0 + 90.0 * std::exp (-tb * 30.0)) * tb);
        const float hat = (float) (std::exp (-t8 * 60.0)) * 0.15f * nd (rng);
        const double bass = bassGain * 0.35 * std::sin (2 * juce::MathConstants<double>::pi * 55.0 * t);
        double padL = 0, padR = 0;
        for (int k = 0; k < 3; ++k)
            for (int h = 1; h <= 5; ++h)
            {
                padL += 0.05 / h * std::sin (2 * juce::MathConstants<double>::pi * chord[k] * h * t + k);
                padR += 0.05 / h * std::sin (2 * juce::MathConstants<double>::pi * chord[k] * h * 1.003 * t + k);
            }
        const float hatR = (float) (std::exp (-t8 * 60.0)) * 0.15f * nd (rng);
        float l = (float) (0.6 * kick + bass + padL) + hat;
        float r = (float) (0.6 * kick + bass + padR) + hatR;
        lp[0] += a * (l - lp[0]); lp[1] += a * (r - lp[1]);
        b.setSample (0, i, gain * lp[0]);
        b.setSample (1, i, gain * lp[1]);
    }
    return b;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 44100.0;

    {   // kalibracja: sinus 1 kHz, amplituda 0.1 w obu kanałach = -20 LUFS
        juce::AudioBuffer<float> s (2, (int) (sr * 10));
        for (int i = 0; i < s.getNumSamples(); ++i) { const float v = 0.1f * (float) std::sin (2 * juce::MathConstants<double>::pi * 1000.0 * i / sr); s.setSample (0, i, v); s.setSample (1, i, v); }
        auto r = ref::analyseBuffer (s, sr);
        std::cout << "calibration 1 kHz @ -20 dBFS: " << r.lufs << " LUFS (expected -20.0), true peak " << r.truePeak << " dBTP\n";
    }

    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    auto refBuf = makeTrack (sr, 60, 1.0f, 18000.0f, 0.9f, 140.0f);
    auto mixBuf = makeTrack (sr, 60, 2.0f, 4000.0f, 0.55f, 140.0f);   // za dużo basu, ciemny, cichszy
    // zapis WAV i odczyt jak w aplikacji
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory);
    auto writeWav = [&] (const juce::AudioBuffer<float>& b, const juce::String& name)
    {
        auto f = dir.getChildFile (name); f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        return f;
    };
    const auto fRef = writeWav (refBuf, "aio_ref_test_reference.wav"), fMix = writeWav (mixBuf, "aio_ref_test_mix.wav");
    auto a = ref::analyseFile (fRef);
    auto m = ref::analyseFile (fMix);
    std::cout << "analysis of 2 x 60 s: " << (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0 << " s (incl. generating)\n";
    for (auto* r : { &a, &m })
    {
        std::cout << r->fileName << ": ok " << r->ok << " " << r->error << " | " << r->lufs << " LUFS, ST max " << r->shortTermMax << ", TP " << r->truePeak
                  << ", PLR " << r->plr << ", " << r->bpm << " BPM, " << ref::keyName (r->key, r->mode) << " (conf " << r->keyConfidence
                  << "), width hi " << r->widthHigh << " dB, corr " << r->correlation << "\n   bands:";
        for (auto v : r->bands) std::cout << " " << v;
        std::cout << "\n";
    }
    int score = 0;
    auto adv = ref::compare (a, m, score);
    std::cout << "\nmatch " << score << "%\n" << adv.joinIntoString ("\n") << "\n";

    if (argc > 1)
    {
        RefComponent c;
        c.setResult (0, a);
        c.setResult (1, m);
        c.setVisible (true);
        auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
        juce::File f (argv[1]); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
        std::cout << "GUI -> " << f.getFullPathName() << "\n";
    }
    fRef.deleteFile(); fMix.deleteFile();
    return 0;
}
