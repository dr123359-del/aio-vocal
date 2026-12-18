#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    // ===== Charakter stylów / presetów =====
    struct Style
    {
        float compDepth, ratioMul, attackMs, releaseMs, sat, presence, air;
        float revMix, revSize, dlyMix; int dlyDiv; float dlyFb, deessAggr, hpfBase;
        float dist, width, lofi;
        const char* description;
    };

    // dlyDiv: 0 = 1/4, 1 = 1/8, 2 = 1/8 kropk., 3 = 1/16
    const Style styles[] = {
        //  depth ratio  att    rel     sat    pres  air   rev    size   dly   div fb     deess hpf     dist  width lofi
        {   7.0f, 1.25f, 5.0f,  60.0f,  0.25f, 1.0f, 1.0f, 0.06f, 0.35f, 0.07f, 1, 0.22f, 1.1f, 90.0f,  0.00f, 0.15f, 0.00f,
            "klasyczny, czysty rap: wokal z przodu, mało pogłosu" },
        {   6.0f, 1.00f, 10.0f, 80.0f,  0.15f, 1.0f, 2.0f, 0.13f, 0.60f, 0.09f, 0, 0.30f, 1.0f, 100.0f, 0.00f, 0.20f, 0.00f,
            "gładki, jasny pop" },
        {   5.0f, 0.90f, 15.0f, 110.0f, 0.20f, 0.0f, 1.5f, 0.18f, 0.75f, 0.11f, 2, 0.35f, 1.0f, 90.0f,  0.00f, 0.25f, 0.00f,
            "ciepły, miękki, dużo przestrzeni" },
        {   8.0f, 1.35f, 3.0f,  50.0f,  0.45f, 2.0f, 0.0f, 0.10f, 0.50f, 0.06f, 0, 0.20f, 0.9f, 110.0f, 0.10f, 0.10f, 0.00f,
            "zadziorny, gęsty, do przodu" },
        {   6.0f, 1.10f, 4.0f,  70.0f,  0.30f, 1.5f, 1.0f, 0.08f, 0.45f, 0.10f, 3, 0.30f, 1.1f, 95.0f,  0.05f, 0.15f, 0.00f,
            "twardy, suchy, delay 1/16" },
        {   6.0f, 1.00f, 10.0f, 100.0f, 0.05f, 0.5f, 0.5f, 0.00f, 0.30f, 0.00f, 0, 0.00f, 1.0f, 80.0f,  0.00f, 0.00f, 0.00f,
            "naturalny głos, bez efektów" },
        // ----- presety inspirowane scenami / artystami (interpretacja, nie oryginalne ustawienia) -----
        {   9.0f, 1.50f, 2.0f,  40.0f,  0.50f, 3.0f, 3.0f, 0.08f, 0.40f, 0.08f, 1, 0.25f, 1.2f, 120.0f, 0.45f, 0.30f, 0.00f,
            "rage: głośno, przester, jasno, mocno skompresowany, krótki pogłos" },
        {  10.0f, 1.60f, 1.0f,  35.0f,  0.60f, 3.5f, 2.0f, 0.05f, 0.30f, 0.06f, 3, 0.20f, 1.2f, 130.0f, 0.65f, 0.20f, 0.10f,
            "agresywny rage/jerk: brudny przester, sucho, wokal w twarz" },
        {   8.0f, 1.30f, 3.0f,  50.0f,  0.35f, 2.5f, 4.0f, 0.12f, 0.55f, 0.10f, 1, 0.30f, 1.2f, 120.0f, 0.20f, 0.45f, 0.00f,
            "jasny hyperpop: szeroki dubler, dużo powietrza" },
        {   7.0f, 1.20f, 5.0f,  70.0f,  0.30f, 1.0f, 1.5f, 0.22f, 0.80f, 0.16f, 2, 0.40f, 1.0f, 110.0f, 0.15f, 0.35f, 0.15f,
            "mroczny, przestrzenny: duży pogłos i delay, lekkie lo-fi" },
        {   9.0f, 1.40f, 2.0f,  40.0f,  0.40f, 3.0f, 2.0f, 0.10f, 0.50f, 0.12f, 3, 0.35f, 1.2f, 140.0f, 0.30f, 0.40f, 0.40f,
            "glitch/hyperpop: telefoniczny filtr, delay 1/16, szeroko" },
        {   6.0f, 1.00f, 12.0f, 120.0f, 0.20f, 0.5f, 4.5f, 0.30f, 0.90f, 0.15f, 2, 0.45f, 1.1f, 100.0f, 0.00f, 0.50f, 0.05f,
            "marzycielski bedroom: miękko, dużo powietrza i pogłosu, szeroko" },
    };

    // Docelowe proporcje pasm dla "gotowego" wokalu (dB względem całości):
    //                         Rumble  Low   Mud   Boxy  Mid   Harsh  Sib    Air
    constexpr float target[] = { -32.f, -7.f, -5.f, -6.f, -8.f, -12.f, -17.f, -24.f };

    const juce::StringArray divNames { "1/4", "1/8", "1/8 kropk.", "1/16" };
    constexpr float divBeats[] = { 1.0f, 0.5f, 0.75f, 0.25f };

    juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }
    juce::String db (float v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; }
}

const juce::StringArray AIOVocalProcessor::styleNames { "Rap / Trap", "Pop", "R&B / Soul", "Rock", "Drill", "Mowa / Podcast",
                                                        "che (rage)", "Bleood Slayr (rage/jerk)", "mattproxy (hyperpop)",
                                                        "disoc8 (dark)", "rebzyyx (glitch)", "Lucy Bedroque (bedroom)" };

juce::AudioProcessorValueTreeState::ParameterLayout AIOVocalProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto fl = [&] (const char* id, const char* name, float lo, float hi, float def, float step = 0.01f, float skewCentre = 0.0f, const char* unit = "")
    {
        NormalisableRange<float> r (lo, hi, step);
        if (skewCentre > 0.0f) r.setSkewForCentre (skewCentre);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                            AudioParameterFloatAttributes().withLabel (unit)));
    };

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Styl", styleNames, 0));

    fl ("inGain", "Wejscie", -24.f, 24.f, 0.f, 0.1f, 0.f, "dB");
    fl ("hpf", "Low Cut", 20.f, 300.f, 90.f, 1.f, 100.f, "Hz");
    fl ("gate", "Bramka", -90.f, -20.f, -90.f, 0.1f, 0.f, "dB");

    fl ("mudGain", "Bloto 300Hz", -12.f, 6.f, 0.f, 0.1f, 0.f, "dB");
    fl ("boxGain", "Pudlo 800Hz", -12.f, 6.f, 0.f, 0.1f, 0.f, "dB");
    fl ("harshFreq", "Ostrosc Hz", 2000.f, 6000.f, 3500.f, 1.f, 3500.f, "Hz");
    fl ("harshGain", "Ostrosc", -12.f, 6.f, 0.f, 0.1f, 0.f, "dB");

    fl ("compThresh", "Komp Prog", -50.f, 0.f, -24.f, 0.1f, 0.f, "dB");
    fl ("compRatio", "Komp Ratio", 1.f, 20.f, 3.f, 0.1f, 4.f, ":1");
    fl ("compAttack", "Komp Atak", 0.1f, 100.f, 10.f, 0.1f, 10.f, "ms");
    fl ("compRelease", "Komp Release", 10.f, 500.f, 80.f, 1.f, 100.f, "ms");
    fl ("compMakeup", "Komp Makeup", 0.f, 24.f, 4.f, 0.1f, 0.f, "dB");

    fl ("deessFreq", "De-ess Hz", 3000.f, 10000.f, 6500.f, 1.f, 6000.f, "Hz");
    fl ("deessThresh", "De-ess Prog", -60.f, 0.f, -30.f, 0.1f, 0.f, "dB");
    fl ("deessRange", "De-ess Max", 0.f, 18.f, 6.f, 0.1f, 0.f, "dB");

    fl ("sat", "Saturacja", 0.f, 1.f, 0.2f, 0.01f);
    fl ("lowShelf", "Dol 150Hz", -6.f, 6.f, 0.f, 0.1f, 0.f, "dB");
    fl ("presence", "Obecnosc 5k", -6.f, 8.f, 1.f, 0.1f, 0.f, "dB");
    fl ("air", "Powietrze 12k", -6.f, 10.f, 2.f, 0.1f, 0.f, "dB");

    fl ("dist", "Przester", 0.f, 1.f, 0.f, 0.01f);
    fl ("width", "Szerokosc", 0.f, 1.f, 0.15f, 0.01f);
    fl ("lofi", "Lo-fi", 0.f, 1.f, 0.f, 0.01f);

    fl ("dlyMix", "Delay", 0.f, 0.5f, 0.08f, 0.001f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "dlyDiv", 1 }, "Delay Nuta", divNames, 0));
    fl ("dlyFb", "Delay Feedback", 0.f, 0.9f, 0.3f, 0.01f);
    fl ("revMix", "Poglos", 0.f, 0.5f, 0.1f, 0.001f);
    fl ("revSize", "Poglos Rozmiar", 0.f, 1.f, 0.5f, 0.01f);

    fl ("ceiling", "Limiter Sufit", -6.f, 0.f, -1.f, 0.1f, 0.f, "dB");
    fl ("outGain", "Wyjscie", -24.f, 12.f, 0.f, 0.1f, 0.f, "dB");
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass (A/B)", false));

    return { p.begin(), p.end() };
}

AIOVocalProcessor::AIOVocalProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AIOVocal", createLayout())
{
    apvts.addParameterListener ("style", this);
}

AIOVocalProcessor::~AIOVocalProcessor()
{
    apvts.removeParameterListener ("style", this);
    cancelPendingUpdate();
}

void AIOVocalProcessor::parameterChanged (const juce::String&, float)
{
    triggerAsyncUpdate();   // może przyjść z wątku audio (automatyka) - ustawienia zmieniamy w wątku GUI
}

void AIOVocalProcessor::handleAsyncUpdate()
{
    if ((int) param ("style") != lastAppliedStyle.load() && ! learning.load())
        applyAnalysis();
}

bool AIOVocalProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return out == l.getMainInputChannelSet();
}

void AIOVocalProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = samplesPerBlock;
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) samplesPerBlock, 2 };

    for (auto* arr : { &hpf1, &hpf2, &mudEq, &boxEq, &harshEq, &lowShelf, &presEq, &airShelf, &revHp, &dlyLp, &lofiHp, &lofiLp })
        for (auto& f : *arr) f.reset();

    gate.prepare (spec);
    comp.prepare (spec);
    deessSplit.prepare (spec);
    deessSplit.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    reverb.prepare (spec);
    limGain = 1.0f;
    limRelCoef = 1.0f - std::exp (-1.0f / (0.08f * (float) sr));

    for (auto* s : { &inGain, &outGain, &makeup, &satDrive, &dlyMix, &revMix, &distAmt, &widthAmt, &wetAmt })
        s->reset (sr, 0.05);
    dblLine.setSize (1, (int) (sr * 0.06) + 4);
    dblLine.clear();
    dblWrite = 0;
    lfoPhase = 0.0f;

    deessAtt = std::exp (-1.0f / (0.0005f * (float) sr));
    deessRel = std::exp (-1.0f / (0.060f * (float) sr));
    deessEnv = 0.0f;

    dryBuf.setSize (2, samplesPerBlock);
    fxBuf.setSize (2, samplesPerBlock);
    revBuf.setSize (2, samplesPerBlock);
    monoBuf.setSize (1, samplesPerBlock);
    delayLine.setSize (2, (int) (sr * 3.0) + 4);
    delayLine.clear();
    delayWrite = 0;

    {
        const juce::SpinLock::ScopedLockType sl (analyzerLock);
        analyzer.prepare (sr);
    }
    updateDsp();
    for (auto* s : { &inGain, &outGain, &makeup, &satDrive, &dlyMix, &revMix, &distAmt, &widthAmt, &wetAmt })
        s->setCurrentAndTargetValue (s->getTargetValue());
}

void AIOVocalProcessor::updateDsp()
{
    // współczynniki filtrów przeliczamy tylko gdy coś się zmieniło (bez alokacji w każdym bloku)
    const std::array<float, 10> cur { param ("hpf"), param ("mudGain"), param ("boxGain"), param ("harshFreq"),
                                      param ("harshGain"), param ("lowShelf"), param ("presence"), param ("air"),
                                      param ("lofi"), (float) sr };
    const bool filtersChanged = (cur != lastFilterVals);
    lastFilterVals = cur;

    const auto hp = param ("hpf");
    auto setAll = [] (std::array<Filter, 2>& f, Coefs::Ptr c) { for (auto& x : f) x.coefficients = c; };

    if (filtersChanged)
    {
        setAll (hpf1, Coefs::makeHighPass (sr, hp, 0.54f));   // 2x Butterworth 2. rzędu ~ 24 dB/okt
        setAll (hpf2, Coefs::makeHighPass (sr, hp, 1.31f));
        setAll (mudEq, Coefs::makePeakFilter (sr, 300.0, 1.2f, juce::Decibels::decibelsToGain (param ("mudGain"))));
        setAll (boxEq, Coefs::makePeakFilter (sr, 800.0, 1.4f, juce::Decibels::decibelsToGain (param ("boxGain"))));
        setAll (harshEq, Coefs::makePeakFilter (sr, param ("harshFreq"), 2.0f, juce::Decibels::decibelsToGain (param ("harshGain"))));
        setAll (lowShelf, Coefs::makeLowShelf (sr, 150.0, 0.7f, juce::Decibels::decibelsToGain (param ("lowShelf"))));
        setAll (presEq, Coefs::makePeakFilter (sr, 5000.0, 0.8f, juce::Decibels::decibelsToGain (param ("presence"))));
        setAll (airShelf, Coefs::makeHighShelf (sr, juce::jmin (12000.0, sr * 0.42), 0.7f, juce::Decibels::decibelsToGain (param ("air"))));
        setAll (revHp, Coefs::makeHighPass (sr, 250.0));
        setAll (dlyLp, Coefs::makeLowPass (sr, juce::jmin (5000.0, sr * 0.4)));
        // lo-fi / "telefon": zwężanie pasma 20 Hz-20 kHz -> ~700 Hz-3.2 kHz
        const float lf = param ("lofi");
        setAll (lofiHp, Coefs::makeHighPass (sr, 20.0f * std::pow (35.0f, lf), 0.9f));
        setAll (lofiLp, Coefs::makeLowPass (sr, juce::jmin (20000.0f * std::pow (0.16f, lf), (float) sr * 0.45f), 0.9f));
    }

    gate.setThreshold (param ("gate"));
    gate.setRatio (4.0f);
    gate.setAttack (2.0f);
    gate.setRelease (150.0f);

    comp.setThreshold (param ("compThresh"));
    comp.setRatio (param ("compRatio"));
    comp.setAttack (param ("compAttack"));
    comp.setRelease (param ("compRelease"));

    const float dsF = juce::jmin (param ("deessFreq"), (float) sr * 0.4f);
    if (dsF != deessSplit.getCutoffFrequency()) deessSplit.setCutoffFrequency (dsF);

    juce::dsp::Reverb::Parameters rp;
    rp.roomSize = param ("revSize");
    rp.damping = 0.45f;
    rp.wetLevel = 1.0f;
    rp.dryLevel = 0.0f;
    rp.width = 1.0f;
    if (rp.roomSize != reverb.getParameters().roomSize) reverb.setParameters (rp);


    inGain.setTargetValue (juce::Decibels::decibelsToGain (param ("inGain")));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (param ("outGain")));
    makeup.setTargetValue (juce::Decibels::decibelsToGain (param ("compMakeup")));
    satDrive.setTargetValue (param ("sat"));
    dlyMix.setTargetValue (param ("dlyMix"));
    revMix.setTargetValue (param ("revMix"));
    distAmt.setTargetValue (param ("dist"));
    widthAmt.setTargetValue (param ("width"));
    wetAmt.setTargetValue (param ("bypass") > 0.5f ? 0.0f : 1.0f);

    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm()) bpm = juce::jlimit (40.0, 300.0, *b);
    const auto beats = divBeats[juce::jlimit (0, 3, (int) param ("dlyDiv"))];
    delaySamples = juce::jlimit (1.0f, (float) delayLine.getNumSamples() - 2.0f, (float) (60.0 / bpm * beats * sr));
}

static float blockRms (const juce::AudioBuffer<float>& b, int ch, int n)
{
    float s = 0.0f;
    for (int c = 0; c < ch; ++c) s += b.getRMSLevel (c, 0, n);
    return s / (float) juce::jmax (1, ch);
}

void AIOVocalProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = juce::jmin (2, getTotalNumInputChannels(), buffer.getNumChannels());
    if (n == 0 || numCh == 0) return;
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);

    if (n > dryBuf.getNumSamples())   // gdyby host dał większy blok niż zapowiedział
    {
        dryBuf.setSize (2, n, false, false, true);
        fxBuf.setSize (2, n, false, false, true);
        revBuf.setSize (2, n, false, false, true);
        monoBuf.setSize (1, n, false, false, true);
    }

    updateDsp();

    for (int c = 0; c < numCh; ++c) dryBuf.copyFrom (c, 0, buffer, c, 0, n);   // do porównania A/B

    // ===== nasłuch AUTO (surowy sygnał) =====
    if (learning.load())
    {
        const juce::SpinLock::ScopedTryLockType tl (analyzerLock);
        if (tl.isLocked())
        {
            auto* m = monoBuf.getWritePointer (0);
            for (int i = 0; i < n; ++i)
            {
                float s = 0.0f;
                for (int c = 0; c < numCh; ++c) s += buffer.getSample (c, i);
                m[i] = s / (float) numCh;
            }
            analyzer.process (m, n);
        }
    }

    // ===== wejście =====
    for (int i = 0; i < n; ++i)
    {
        const float g = inGain.getNextValue();
        for (int c = 0; c < numCh; ++c) buffer.getWritePointer (c)[i] *= g;
    }
    meterIn = juce::Decibels::gainToDecibels (buffer.getMagnitude (0, n), -100.0f);

    auto processFilters = [&] (std::initializer_list<std::array<Filter, 2>*> list)
    {
        for (int c = 0; c < numCh; ++c)
        {
            auto* d = buffer.getWritePointer (c);
            for (auto* arr : list)
                for (int i = 0; i < n; ++i) d[i] = (*arr)[(size_t) c].processSample (d[i]);
        }
    };

    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) n);
    juce::dsp::ProcessContextReplacing<float> ctx (block);

    // 1-3: Low cut, bramka, EQ korekcyjny
    processFilters ({ &hpf1, &hpf2 });
    if (param ("gate") > -89.0f) gate.process (ctx);
    processFilters ({ &mudEq, &boxEq, &harshEq });

    // 4: kompresor
    const float preRms = blockRms (buffer, numCh, n);
    comp.process (ctx);
    const float postRms = blockRms (buffer, numCh, n);
    meterComp = (preRms > 1.0e-5f) ? juce::jmax (0.0f, juce::Decibels::gainToDecibels (preRms / juce::jmax (postRms, 1.0e-9f))) : 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float g = makeup.getNextValue();
        for (int c = 0; c < numCh; ++c) buffer.getWritePointer (c)[i] *= g;
    }

    // 5: de-esser (split-band: tłumi tylko górę podczas "S")
    {
        const float thr = param ("deessThresh"), range = param ("deessRange");
        float maxGr = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float lo[2] {}, hi[2] {}, det = 0.0f;
            for (int c = 0; c < numCh; ++c)
            {
                deessSplit.processSample (c, buffer.getSample (c, i), lo[c], hi[c]);
                det = juce::jmax (det, std::abs (hi[c]));
            }
            const float coef = det > deessEnv ? deessAtt : deessRel;
            deessEnv = coef * deessEnv + (1.0f - coef) * det;
            const float envDb = juce::Decibels::gainToDecibels (deessEnv, -120.0f);
            const float gr = juce::jlimit (0.0f, range, (envDb - thr) * 0.75f);
            maxGr = juce::jmax (maxGr, gr);
            const float g = juce::Decibels::decibelsToGain (-gr);
            for (int c = 0; c < numCh; ++c) buffer.setSample (c, i, lo[c] + hi[c] * g);
        }
        meterDeess = maxGr;
    }

    // 6: saturacja (miękkie nasycenie, ciepło / harmoniczne)
    for (int i = 0; i < n; ++i)
    {
        const float m = satDrive.getNextValue();
        const float k = 1.0f + 3.0f * m;
        for (int c = 0; c < numCh; ++c)
        {
            auto* d = buffer.getWritePointer (c);
            d[i] = (1.0f - m) * d[i] + m * std::tanh (k * d[i]) / k;
        }
    }

    // 6b: przester (rage / jerk) - twarde nasycenie z wyrównaniem głośności
    for (int i = 0; i < n; ++i)
    {
        const float d = distAmt.getNextValue();
        if (d < 0.001f) continue;
        const float g = juce::Decibels::decibelsToGain (d * 30.0f);
        const float comp = 0.1f / (0.6366f * std::atan (0.1f * g));   // utrzymuje poziom ok. -20 dBFS
        const float mix = juce::jmin (1.0f, d * 1.6f);
        for (int c = 0; c < numCh; ++c)
        {
            auto* x = buffer.getWritePointer (c);
            const float wet = 0.6366f * std::atan (x[i] * g) * comp;
            x[i] += mix * (wet - x[i]);
        }
    }

    // 7: EQ barwy
    processFilters ({ &lowShelf, &presEq, &airShelf });

    // 7b: lo-fi / telefon
    if (param ("lofi") > 0.005f) processFilters ({ &lofiHp, &lofiLp });

    // 7c: dubler / szerokość stereo (dwa krótkie, modulowane opóźnienia L/P)
    {
        const int len = dblLine.getNumSamples();
        auto* dl = dblLine.getWritePointer (0);
        const float msToS = (float) sr * 0.001f;
        const float lfoInc = juce::MathConstants<float>::twoPi * 0.35f / (float) sr;
        for (int i = 0; i < n; ++i)
        {
            const float w = widthAmt.getNextValue();
            float mono = 0.0f;
            for (int c = 0; c < numCh; ++c) mono += buffer.getSample (c, i);
            mono /= (float) numCh;
            dl[dblWrite] = mono;

            if (numCh == 2 && w > 0.001f)
            {
                auto tap = [&] (float delayMs)
                {
                    float rp = (float) dblWrite - delayMs * msToS;
                    while (rp < 0) rp += (float) len;
                    const int i0 = (int) rp, i1 = (i0 + 1) % len;
                    const float fr = rp - (float) i0;
                    return dl[i0] + fr * (dl[i1] - dl[i0]);
                };
                const float l = tap (13.0f + 2.0f * std::sin (lfoPhase));
                const float r = tap (21.0f + 2.0f * std::cos (lfoPhase * 1.3f));
                const float amt = 0.55f * w;
                buffer.getWritePointer (0)[i] += amt * l;
                buffer.getWritePointer (1)[i] += amt * r;
            }
            lfoPhase += lfoInc;
            if (lfoPhase > 100.0f * juce::MathConstants<float>::twoPi) lfoPhase -= 100.0f * juce::MathConstants<float>::twoPi;
            if (++dblWrite >= len) dblWrite = 0;
        }
    }

    // 8: delay + pogłos (równoległe wysyłki)
    {
        const int dlLen = delayLine.getNumSamples();
        const float fb = param ("dlyFb");
        for (int c = 0; c < numCh; ++c)
            revBuf.copyFrom (c, 0, buffer, c, 0, n);
        if (numCh == 1) revBuf.copyFrom (1, 0, buffer, 0, 0, n);

        for (int i = 0; i < n; ++i)
        {
            float readPos = (float) delayWrite - delaySamples;
            if (readPos < 0) readPos += (float) dlLen;
            const int i0 = (int) readPos;
            const int i1 = (i0 + 1) % dlLen;
            const float frac = readPos - (float) i0;
            for (int c = 0; c < numCh; ++c)
            {
                auto* dl = delayLine.getWritePointer (c);
                const float out = dl[i0] + frac * (dl[i1] - dl[i0]);
                const float in = buffer.getSample (c, i);
                dl[delayWrite] = in + dlyLp[(size_t) c].processSample (out) * fb;
                fxBuf.setSample (c, i, out);
            }
            if (++delayWrite >= dlLen) delayWrite = 0;
        }

        for (int c = 0; c < 2; ++c)
        {
            auto* r = revBuf.getWritePointer (c);
            for (int i = 0; i < n; ++i) r[i] = revHp[(size_t) c].processSample (r[i]);
        }
        juce::dsp::AudioBlock<float> rb (revBuf.getArrayOfWritePointers(), 2, (size_t) n);
        reverb.process (juce::dsp::ProcessContextReplacing<float> (rb));

        for (int i = 0; i < n; ++i)
        {
            const float dm = dlyMix.getNextValue();
            const float rm = revMix.getNextValue();
            for (int c = 0; c < numCh; ++c)
            {
                const float rv = numCh == 1 ? 0.5f * (revBuf.getSample (0, i) + revBuf.getSample (1, i)) : revBuf.getSample (c, i);
                buffer.getWritePointer (c)[i] += dm * fxBuf.getSample (c, i) + rm * rv;
            }
        }
    }

    // 9: wyjście + limiter
    for (int i = 0; i < n; ++i)
    {
        const float g = outGain.getNextValue();
        for (int c = 0; c < numCh; ++c) buffer.getWritePointer (c)[i] *= g;
    }
    // limiter szczytowy: natychmiastowy atak, płynny release, twardy sufit
    {
        const float ceil = juce::Decibels::decibelsToGain (param ("ceiling"));
        for (int i = 0; i < n; ++i)
        {
            float pk = 0.0f;
            for (int c = 0; c < numCh; ++c) pk = juce::jmax (pk, std::abs (buffer.getSample (c, i)));
            const float want = pk > ceil ? ceil / pk : 1.0f;
            limGain = want < limGain ? want : limGain + (1.0f - limGain) * limRelCoef;
            for (int c = 0; c < numCh; ++c)
                buffer.setSample (c, i, juce::jlimit (-ceil, ceil, buffer.getSample (c, i) * limGain));
        }
    }
    // bypass A/B (płynne przejście)
    if (wetAmt.isSmoothing() || wetAmt.getTargetValue() < 0.5f)
        for (int i = 0; i < n; ++i)
        {
            const float w = wetAmt.getNextValue();
            for (int c = 0; c < numCh; ++c)
                buffer.setSample (c, i, dryBuf.getSample (c, i) + w * (buffer.getSample (c, i) - dryBuf.getSample (c, i)));
        }
    meterOut = juce::Decibels::gainToDecibels (buffer.getMagnitude (0, n), -100.0f);
}

// ======================= AUTO =======================

void AIOVocalProcessor::startLearning()
{
    {
        const juce::SpinLock::ScopedLockType sl (analyzerLock);
        analyzer.reset();
    }
    learning = true;
    report = T ("Słucham... puść wokal. Zatrzymam się sam po ok. ") + juce::String ((int) learnTargetSeconds) + T (" s śpiewu.");
}

void AIOVocalProcessor::finishLearning()
{
    learning = false;
    VocalAnalyzer::Result r;
    {
        const juce::SpinLock::ScopedLockType sl (analyzerLock);
        r = analyzer.compute();
    }
    if (! r.valid)
    {
        report = T ("Za mało materiału - nie wykryłem wokalu. Kliknij AUTO, puść ścieżkę (play) i poczekaj kilka sekund.");
        return;
    }
    lastAnalysis = r;
    applyAnalysis();
}

void AIOVocalProcessor::setParam (const char* id, float value)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void AIOVocalProcessor::applyAnalysis()
{
    // bez analizy: neutralny "głos", żeby preset dało się użyć od razu
    VocalAnalyzer::Result neutral;
    neutral.valid = true;
    neutral.medianDb = -20.0f - param ("inGain");
    neutral.peakDb = -6.0f;
    neutral.noiseFloorDb = -100.0f;
    neutral.dynamicRangeDb = 8.0f;
    for (size_t b = 0; b < VocalAnalyzer::NumBands; ++b) neutral.bandRelDb[b] = target[b];
    neutral.sibilanceP80Db = -34.0f - param ("inGain");
    neutral.sibilanceRatioP95Db = -12.0f;
    const bool fromAnalysis = lastAnalysis.valid;
    const auto& a = fromAnalysis ? lastAnalysis : neutral;

    const int styleIdx = juce::jlimit (0, styleNames.size() - 1, (int) param ("style"));
    lastAppliedStyle = styleIdx;
    const auto& st = styles[styleIdx];
    auto dev = [&] (int b) { return a.bandRelDb[(size_t) b] - target[b]; };
    using B = VocalAnalyzer::Band;

    juce::StringArray lines;
    if (fromAnalysis)
        lines.add ("AUTO gotowe (" + styleNames[styleIdx] + ", przeanalizowano " + juce::String (a.activeSeconds, 1) + " s wokalu):");
    else
        lines.add (T ("Preset ") + styleNames[styleIdx] + T (" załadowany. Kliknij AUTO, żeby dopasować go do Twojego głosu."));
    lines.add (T ("Charakter: ") + T (st.description));

    // --- gain staging ---
    const float inG = juce::jlimit (-24.0f, 24.0f, -20.0f - a.medianDb);
    setParam ("inGain", inG);
    lines.add (T ("- Poziom: średnio ") + db (a.medianDb) + ", szczyt " + db (a.peakDb) + T ("  ->  wejście ") + db (inG));
    if (a.peakDb > -0.3f) lines.add (T ("  UWAGA: nagranie dotyka 0 dB - możliwy przester na wejściu (clipping)."));

    // --- low cut ---
    const float hpf = juce::jlimit (60.0f, 130.0f, st.hpfBase + juce::jmax (0.0f, dev (B::Rumble)) * 1.5f);
    setParam ("hpf", hpf);
    lines.add ("- Dudnienie <80 Hz: " + db (dev (B::Rumble)) + " vs norma  ->  Low Cut " + juce::String ((int) hpf) + " Hz");

    // --- bramka ---
    const float noisePost = a.noiseFloorDb + inG;
    const float gap = -20.0f - noisePost;
    if (gap < 40.0f)
    {
        const float g = juce::jmin (-35.0f, noisePost + 5.0f);
        setParam ("gate", g);
        lines.add (T ("- Szum tła tylko ") + juce::String ((int) gap) + " dB pod wokalem  ->  bramka ON (" + db (g) + ")");
    }
    else
    {
        setParam ("gate", -90.0f);
        lines.add (T ("- Czyste tło (") + juce::String ((int) gap) + T (" dB odstępu)  ->  bramka OFF"));
    }

    // --- EQ korekcyjny (tylko cięcia) ---
    auto cut = [&] (int b, float maxCut) { return juce::jlimit (-maxCut, 0.0f, -dev (b) * 0.6f); };
    const float mud = cut (B::Mud, 6.0f), box = cut (B::Boxy, 5.0f), harsh = cut (B::Harsh, 6.0f);
    setParam ("mudGain", mud);
    setParam ("boxGain", box);
    setParam ("harshGain", harsh);
    setParam ("harshFreq", 3500.0f);
    lines.add (T ("- Błoto 250-500 Hz: ") + db (dev (B::Mud)) + "  ->  " + db (mud) + " @300 Hz");
    lines.add (T ("- Pudełkowość 500-1k: ") + db (dev (B::Boxy)) + "  ->  " + db (box) + " @800 Hz");
    lines.add (T ("- Ostrość 2.5-5k: ") + db (dev (B::Harsh)) + "  ->  " + db (harsh) + " @3.5 kHz");

    // --- kompresor ---
    const float thr = -18.0f - st.compDepth;
    const float ratio = juce::jlimit (1.5f, 8.0f, (2.0f + (a.dynamicRangeDb - 8.0f) * 0.2f) * st.ratioMul);
    const float mk = juce::jlimit (0.0f, 18.0f, (-20.0f - thr) * (1.0f - 1.0f / ratio) * 0.8f + 1.0f);
    setParam ("compThresh", thr);
    setParam ("compRatio", ratio);
    setParam ("compAttack", st.attackMs);
    setParam ("compRelease", st.releaseMs);
    setParam ("compMakeup", mk);
    lines.add ("- Dynamika " + juce::String (a.dynamicRangeDb, 1) + " dB  ->  kompresja " + juce::String (ratio, 1) + T (":1, próg ")
               + db (thr) + ", makeup " + db (mk));

    // --- de-esser ---
    const float sibPost = a.sibilanceP80Db + inG;
    const float dsThr = juce::jlimit (-60.0f, -6.0f, sibPost + 4.0f);
    const float dsRange = juce::jlimit (2.0f, 12.0f, (4.0f + (a.sibilanceRatioP95Db + 12.0f) * 0.5f + juce::jmax (0.0f, dev (B::Sibilance))) * st.deessAggr);
    setParam ("deessFreq", 6000.0f);
    setParam ("deessThresh", dsThr);
    setParam ("deessRange", dsRange);
    lines.add ("- Sybilanty (S/Sz/Cz): " + db (dev (B::Sibilance)) + " vs norma  ->  de-esser max " + db (-dsRange)
               + (dsRange > 7.0f ? " (mocne S!)" : ""));

    // --- barwa ---
    const float body = juce::jlimit (-3.0f, 3.0f, -dev (B::Low) * 0.4f);
    const float pres = juce::jlimit (-2.0f, 6.0f, st.presence + (harsh < -0.5f ? 0.0f : juce::jlimit (0.0f, 4.0f, -dev (B::Harsh) * 0.5f)));
    const float air = juce::jlimit (-2.0f, 8.0f, st.air + juce::jlimit (0.0f, 6.0f, -dev (B::Air) * 0.5f));
    setParam ("lowShelf", body);
    setParam ("presence", pres);
    setParam ("air", air);
    setParam ("sat", st.sat);
    lines.add (T ("- Barwa: dół ") + db (body) + T (", obecność ") + db (pres) + ", powietrze " + db (air)
               + ", saturacja " + juce::String ((int) (st.sat * 100)) + "%");

    // --- przestrzeń ---
    setParam ("dlyMix", st.dlyMix);
    setParam ("dlyDiv", (float) st.dlyDiv);
    setParam ("dlyFb", st.dlyFb);
    setParam ("revMix", st.revMix);
    setParam ("revSize", st.revSize);
    lines.add (T ("- Przestrzeń: delay ") + divNames[st.dlyDiv] + " " + juce::String ((int) (st.dlyMix * 100)) + T ("%, pogłos ")
               + juce::String ((int) (st.revMix * 100)) + "% (BPM z FL)");

    setParam ("dist", st.dist);
    setParam ("width", st.width);
    setParam ("lofi", st.lofi);
    if (st.dist > 0.0f || st.lofi > 0.0f || st.width > 0.0f)
        lines.add (T ("- Charakter: przester ") + juce::String ((int) (st.dist * 100)) + T ("%, szerokość ")
                   + juce::String ((int) (st.width * 100)) + "%, lo-fi " + juce::String ((int) (st.lofi * 100)) + "%");

    setParam ("ceiling", -1.0f);
    setParam ("outGain", 0.0f);
    lines.add (T ("- Limiter: sufit -1 dB. Wszystko możesz dalej kręcić ręcznie."));

    report = lines.joinIntoString ("\n");
}

// ======================= stan =======================

void AIOVocalProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("report", report, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void AIOVocalProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            report = vt.getProperty ("report", report).toString();
            // wczytanie projektu nie może nadpisać zapisanych gałek presetem
            lastAppliedStyle = (int) vt.getChildWithProperty ("id", "style").getProperty ("value", 0.0f);
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* AIOVocalProcessor::createEditor() { return new AIOVocalEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AIOVocalProcessor(); }
