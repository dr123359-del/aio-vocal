#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    // ===== Charakter stylów / presetów =====
    struct Style
    {
        float compDepth = 6, ratioMul = 1, attackMs = 10, releaseMs = 80, sat = 0, presence = 0, air = 0;
        float revMix = 0, revSize = 0.4f, dlyMix = 0; int dlyDiv = 0; float dlyFb = 0.25f, deessAggr = 1, hpfBase = 90;
        float dist = 0, width = 0, lofi = 0;     // przester, dubler stereo, filtr "telefon"
        float pitch = 0, pitchMix = 0;           // pitch shift [półtony] i ile przesuniętego głosu
        float crush = 0, wobble = 0, noise = 0;  // bitcrusher, chwianie taśmy, szum/trzaski
        float tune = 0, tuneSpeed = 0;           // Auto-Tune: siła, szybkość (0 = twardy, robotyczny)
        float humanize = 0, flex = 0, formant = 0;  // Auto-Tune: humanize, flex-tune, formanty [półtony]
        float ott = 0, glitch = 0;               // kompresja wielopasmowa OTT, stutter
        const char* description = "";
    };

    // dlyDiv: 0 = 1/4, 1 = 1/8, 2 = 1/8 dotted, 3 = 1/16
    const Style styles[] = {
        { .compDepth = 7, .ratioMul = 1.25f, .attackMs = 5, .releaseMs = 60, .sat = 0.25f, .presence = 1, .air = 1,
          .revMix = 0.06f, .revSize = 0.35f, .dlyMix = 0.07f, .dlyDiv = 1, .dlyFb = 0.22f, .deessAggr = 1.1f, .hpfBase = 90,
          .width = 0.15f, .description = "classic clean rap: vocal upfront, little reverb" },
        { .compDepth = 6, .attackMs = 10, .releaseMs = 80, .sat = 0.15f, .presence = 1, .air = 2,
          .revMix = 0.13f, .revSize = 0.6f, .dlyMix = 0.09f, .dlyDiv = 0, .dlyFb = 0.3f, .hpfBase = 100,
          .width = 0.2f, .tune = 0.5f, .tuneSpeed = 0.5f, .humanize = 0.4f, .flex = 0.3f, .description = "smooth, bright pop with gentle tuning" },
        { .compDepth = 5, .ratioMul = 0.9f, .attackMs = 15, .releaseMs = 110, .sat = 0.2f, .air = 1.5f,
          .revMix = 0.18f, .revSize = 0.75f, .dlyMix = 0.11f, .dlyDiv = 2, .dlyFb = 0.35f, .hpfBase = 90,
          .width = 0.25f, .description = "warm, soft, lots of space" },
        { .compDepth = 8, .ratioMul = 1.35f, .attackMs = 3, .releaseMs = 50, .sat = 0.45f, .presence = 2,
          .revMix = 0.1f, .revSize = 0.5f, .dlyMix = 0.06f, .dlyFb = 0.2f, .deessAggr = 0.9f, .hpfBase = 110,
          .dist = 0.1f, .width = 0.1f, .description = "gritty, dense, in your face" },
        { .compDepth = 6, .ratioMul = 1.1f, .attackMs = 4, .releaseMs = 70, .sat = 0.3f, .presence = 1.5f, .air = 1,
          .revMix = 0.08f, .revSize = 0.45f, .dlyMix = 0.1f, .dlyDiv = 3, .dlyFb = 0.3f, .deessAggr = 1.1f, .hpfBase = 95,
          .dist = 0.05f, .width = 0.15f, .description = "hard, dry, 1/16 delay" },
        { .compDepth = 6, .attackMs = 10, .releaseMs = 100, .sat = 0.05f, .presence = 0.5f, .air = 0.5f,
          .revSize = 0.3f, .dlyFb = 0, .hpfBase = 80, .description = "natural voice, no effects" },

        // ----- presety inspirowane artystami: interpretacja opisów brzmienia z recenzji, nie ich oryginalne ustawienia -----
        // che - "platonic ideal of rage", ciągły przester, krzyczany autotune, wysoki głos, lo-fi
        { .compDepth = 11, .ratioMul = 1.7f, .attackMs = 1, .releaseMs = 35, .sat = 0.6f, .presence = 3, .air = 1,
          .revMix = 0.05f, .revSize = 0.3f, .dlyMix = 0.05f, .dlyDiv = 3, .dlyFb = 0.2f, .deessAggr = 1.3f, .hpfBase = 150,
          .dist = 0.92f, .width = 0.25f, .lofi = 0.25f, .pitch = 2, .pitchMix = 0.5f, .crush = 0.2f,
          .tune = 1, .tuneSpeed = 0, .ott = 0.35f,
          .description = "che: screamed hard-tuned rage, constant blown-out distortion, pitched up, lo-fi" },
        // bleood - "layered, blown-out vocals", "garbled vocals as a texture", rozmyty miks
        { .compDepth = 11, .ratioMul = 1.7f, .attackMs = 1, .releaseMs = 30, .sat = 0.6f, .presence = 2, .air = 0.5f,
          .revMix = 0.12f, .revSize = 0.5f, .dlyMix = 0.06f, .dlyDiv = 3, .dlyFb = 0.25f, .deessAggr = 1.3f, .hpfBase = 150,
          .dist = 0.97f, .width = 0.5f, .lofi = 0.35f, .crush = 0.25f, .noise = 0.1f,
          .tune = 1, .tuneSpeed = 0.05f, .ott = 0.45f,
          .description = "bleood: layered, garbled, blown-out vocal sitting inside a blurry rage mix" },
        // slayr - "99% autotune", gładki autotune, autotune + pogłos jako znak rozpoznawczy, "Travis Scott"
        { .compDepth = 8, .ratioMul = 1.3f, .attackMs = 3, .releaseMs = 60, .sat = 0.35f, .presence = 2.5f, .air = 3.5f,
          .revMix = 0.24f, .revSize = 0.72f, .dlyMix = 0.13f, .dlyDiv = 1, .dlyFb = 0.35f, .deessAggr = 1.2f, .hpfBase = 120,
          .dist = 0.25f, .width = 0.35f, .tune = 1, .tuneSpeed = 0.06f, .humanize = 0.25f, .ott = 0.3f,
          .description = "slayr: slick, heavy auto-tune drenched in reverb, clear syllables, light grit" },
        // matt proxy - "fuzzy autotuned vocal leads", "bottom of a tin can", "buzzing, crackling", "digitised vocals"
        { .compDepth = 10, .ratioMul = 1.5f, .attackMs = 2, .releaseMs = 45, .sat = 0.7f, .presence = 1.5f,
          .revMix = 0.08f, .revSize = 0.4f, .dlyMix = 0.05f, .dlyDiv = 3, .dlyFb = 0.2f, .deessAggr = 1.1f, .hpfBase = 160,
          .dist = 0.85f, .width = 0.2f, .lofi = 0.65f, .crush = 0.4f, .wobble = 0.1f, .noise = 0.35f,
          .tune = 0.9f, .tuneSpeed = 0.08f, .ott = 0.3f,
          .description = "matt proxy: fuzzy auto-tuned lead, tin-can band-limited, buzzing crackle, digitised" },
        // disoc8 - "suicidal love" (2024): brak opisów brzmienia w sieci - zgadywanie: melodyjny emo-rap
        { .compDepth = 8, .ratioMul = 1.2f, .attackMs = 4, .releaseMs = 80, .sat = 0.4f, .presence = 1.5f, .air = 2.5f,
          .revMix = 0.22f, .revSize = 0.78f, .dlyMix = 0.15f, .dlyDiv = 2, .dlyFb = 0.38f, .deessAggr = 1.1f, .hpfBase = 120,
          .dist = 0.35f, .width = 0.4f, .lofi = 0.15f, .crush = 0.1f, .wobble = 0.15f, .noise = 0.1f,
          .tune = 1, .tuneSpeed = 0.04f, .humanize = 0.15f, .ott = 0.3f,
          .description = "disoc8 (suicidal love): emotional hard-tuned melody, washed in reverb + delay, light grit" },
        // rebzyyx - "saturated in autotune, bitcrushed, stutter effects", wysoki, kruchy głos, wywodzi się z nightcore
        { .compDepth = 9, .ratioMul = 1.4f, .attackMs = 2, .releaseMs = 45, .sat = 0.4f, .presence = 3.5f, .air = 4.5f,
          .revMix = 0.12f, .revSize = 0.55f, .dlyMix = 0.1f, .dlyDiv = 3, .dlyFb = 0.3f, .deessAggr = 1.3f, .hpfBase = 150,
          .dist = 0.3f, .width = 0.5f, .lofi = 0.1f, .pitch = 4, .pitchMix = 1, .crush = 0.45f,
          .tune = 1, .tuneSpeed = 0, .formant = 2.5f, .ott = 0.55f, .glitch = 0.35f,
          .description = "rebzyyx: nightcore-high hard-tuned voice, bitcrushed, stuttering, glossy OTT" },
        // Lucy Bedroque - "ultraprocessed cyborg", autotune + pitch shifting + krzyk, ostrzej na "c"
        { .compDepth = 9, .ratioMul = 1.4f, .attackMs = 2, .releaseMs = 50, .sat = 0.5f, .presence = 2.5f, .air = 3,
          .revMix = 0.1f, .revSize = 0.55f, .dlyMix = 0.08f, .dlyDiv = 1, .dlyFb = 0.3f, .deessAggr = 1.2f, .hpfBase = 140,
          .dist = 0.7f, .width = 0.45f, .lofi = 0.2f, .pitch = 12, .pitchMix = 0.4f, .crush = 0.35f,
          .tune = 1, .tuneSpeed = 0, .formant = -1.0f, .ott = 0.5f, .glitch = 0.1f,
          .description = "Lucy Bedroque: ultra-processed cyborg voice, robotic tune, octave-up layer, rough crush" },
    };

    // profile tonacji Krumhansla-Kesslera (do wykrywania tonacji z wokalu)
    constexpr float majorProfile[] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    constexpr float minorProfile[] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
    const juce::StringArray keyNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const juce::StringArray scaleNames { "Major", "Minor", "Chromatic" };
    constexpr int scaleMasks[3][12] = { { 1,0,1,0,1,1,0,1,0,1,0,1 }, { 1,0,1,1,0,1,0,1,1,0,1,0 }, { 1,1,1,1,1,1,1,1,1,1,1,1 } };

    // Docelowe proporcje pasm dla "gotowego" wokalu (dB względem całości):
    //                         Rumble  Low   Mud   Boxy  Mid   Harsh  Sib    Air
    constexpr float target[] = { -32.f, -7.f, -5.f, -6.f, -8.f, -12.f, -17.f, -24.f };

    const juce::StringArray divNames { "1/4", "1/8", "1/8 dotted", "1/16" };
    constexpr float divBeats[] = { 1.0f, 0.5f, 0.75f, 0.25f };

    juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }
    juce::String db (float v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; }
}

const juce::StringArray AIOVocalProcessor::styleNames { "Rap / Trap", "Pop", "R&B / Soul", "Rock", "Drill", "Speech / Podcast",
                                                        "che (rage)", "bleood (rage)", "slayr (digicore)", "matt proxy (experimental)",
                                                        "disoc8 (suicidal love)", "rebzyyx (hyperpop)", "Lucy Bedroque (cyborg)" };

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

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Style", styleNames, 0));

    fl ("inGain", "Input", -24.f, 24.f, 0.f, 0.1f, 0.f, "dB");
    fl ("hpf", "Low Cut", 20.f, 300.f, 90.f, 1.f, 100.f, "Hz");
    fl ("gate", "Gate", -90.f, -20.f, -90.f, 0.1f, 0.f, "dB");

    fl ("mudGain", "Mud 300Hz", -12.f, 6.f, 0.f, 0.1f, 0.f, "dB");
    fl ("boxGain", "Box 800Hz", -12.f, 6.f, 0.f, 0.1f, 0.f, "dB");
    fl ("harshFreq", "Harsh Freq", 2000.f, 6000.f, 3500.f, 1.f, 3500.f, "Hz");
    fl ("harshGain", "Harsh", -12.f, 6.f, 0.f, 0.1f, 0.f, "dB");

    fl ("compThresh", "Comp Threshold", -50.f, 0.f, -24.f, 0.1f, 0.f, "dB");
    fl ("compRatio", "Comp Ratio", 1.f, 20.f, 3.f, 0.1f, 4.f, ":1");
    fl ("compAttack", "Comp Attack", 0.1f, 100.f, 10.f, 0.1f, 10.f, "ms");
    fl ("compRelease", "Comp Release", 10.f, 500.f, 80.f, 1.f, 100.f, "ms");
    fl ("compMakeup", "Comp Makeup", 0.f, 24.f, 4.f, 0.1f, 0.f, "dB");

    fl ("deessFreq", "De-ess Hz", 3000.f, 10000.f, 6500.f, 1.f, 6000.f, "Hz");
    fl ("deessThresh", "De-ess Threshold", -60.f, 0.f, -30.f, 0.1f, 0.f, "dB");
    fl ("deessRange", "De-ess Range", 0.f, 18.f, 6.f, 0.1f, 0.f, "dB");

    fl ("sat", "Saturation", 0.f, 1.f, 0.2f, 0.01f);
    fl ("lowShelf", "Low 150Hz", -6.f, 6.f, 0.f, 0.1f, 0.f, "dB");
    fl ("presence", "Presence 5k", -6.f, 8.f, 1.f, 0.1f, 0.f, "dB");
    fl ("air", "Air 12k", -6.f, 10.f, 2.f, 0.1f, 0.f, "dB");

    fl ("dist", "Distortion", 0.f, 1.f, 0.f, 0.01f);
    fl ("width", "Width", 0.f, 1.f, 0.15f, 0.01f);
    fl ("lofi", "Lo-fi Filter", 0.f, 1.f, 0.f, 0.01f);
    fl ("pitch", "Pitch", -12.f, 12.f, 0.f, 0.1f, 0.f, "st");
    fl ("pitchMix", "Pitch Mix", 0.f, 1.f, 0.f, 0.01f);
    fl ("crush", "Crush", 0.f, 1.f, 0.f, 0.01f);
    fl ("tune", "Auto-Tune Amount", 0.f, 1.f, 0.f, 0.01f);
    fl ("tuneSpeed", "Auto-Tune Speed", 0.f, 1.f, 0.f, 0.01f);
    fl ("humanize", "Humanize", 0.f, 1.f, 0.f, 0.01f);
    fl ("flex", "Flex-Tune", 0.f, 1.f, 0.f, 0.01f);
    fl ("formant", "Formant", -5.f, 5.f, 0.f, 0.1f, 0.f, "st");
    fl ("vibDepth", "Vibrato", 0.f, 1.f, 0.f, 0.01f);
    fl ("vibRate", "Vibrato Rate", 3.f, 8.f, 5.5f, 0.1f, 0.f, "Hz");
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", keyNames, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", scaleNames, 1));
    fl ("ott", "OTT", 0.f, 1.f, 0.f, 0.01f);
    fl ("glitch", "Glitch", 0.f, 1.f, 0.f, 0.01f);
    fl ("wobble", "Wobble", 0.f, 1.f, 0.f, 0.01f);
    fl ("noise", "Noise", 0.f, 1.f, 0.f, 0.01f);

    fl ("dlyMix", "Delay", 0.f, 0.5f, 0.08f, 0.001f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "dlyDiv", 1 }, "Delay Note", divNames, 0));
    fl ("dlyFb", "Delay Feedback", 0.f, 0.9f, 0.3f, 0.01f);
    fl ("revMix", "Reverb", 0.f, 0.5f, 0.1f, 0.001f);
    fl ("revSize", "Reverb Size", 0.f, 1.f, 0.5f, 0.01f);

    fl ("ceiling", "Limiter Ceiling", -6.f, 0.f, -1.f, 0.1f, 0.f, "dB");
    fl ("outGain", "Output", -24.f, 12.f, 0.f, 0.1f, 0.f, "dB");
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

    for (auto* s : { &inGain, &outGain, &makeup, &satDrive, &dlyMix, &revMix, &distAmt, &widthAmt, &wetAmt, &pitchMixAmt, &wobbleAmt })
        s->reset (sr, 0.05);
    creativeShifter.prepare (sr, 45.0f);
    psola.prepare (sr);
    setLatencySamples (psola.getLatency());
    dryDelay.setSize (2, psola.getLatency() + samplesPerBlock * 2 + 8);
    dryDelay.clear();
    dryWrite = 0;
    heldNotes.clear();
    for (auto* f : { &ottSplit1, &ottSplit2 }) { f->prepare (spec); f->reset(); }
    ottSplit1.setCutoffFrequency (200.0f);
    ottSplit2.setCutoffFrequency (juce::jmin (3000.0f, (float) sr * 0.4f));
    for (auto& e : ottEnv) e = 0.0f;
    ottAtt = 1.0f - std::exp (-1.0f / (0.004f * (float) sr));
    ottRel = 1.0f - std::exp (-1.0f / (0.09f * (float) sr));
    glitchBuf.setSize (2, (int) (sr * 1.0) + 8);
    glitchBuf.clear();
    glitchPos = 0; glitchStepLen = (int) (sr * 0.125); glitchActive = false; glitchLoop = 1;
    wbLine.setSize (2, (int) (sr * 0.02) + 8);
    wbLine.clear();
    wbWrite = 0;
    wowPhase = flutterPhase = 0.0f;
    holdCount = 0.0f;
    held[0] = held[1] = 0.0f;
    crackleEnv = 0.0f;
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
    for (auto* s : { &inGain, &outGain, &makeup, &satDrive, &dlyMix, &revMix, &distAmt, &widthAmt, &wetAmt, &pitchMixAmt, &wobbleAmt })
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
    pitchMixAmt.setTargetValue (param ("pitchMix"));
    wobbleAmt.setTargetValue (param ("wobble"));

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

void AIOVocalProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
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

    // A/B: oryginał opóźniony o tę samą latencję co tor (PSOLA)
    {
        const int dl = dryDelay.getNumSamples(), lat = psola.getLatency();
        for (int i = 0; i < n; ++i)
        {
            int rd = dryWrite - lat;
            if (rd < 0) rd += dl;
            for (int c = 0; c < numCh; ++c)
            {
                dryDelay.setSample (c, dryWrite, buffer.getSample (c, i));
                dryBuf.setSample (c, i, dryDelay.getSample (c, rd));
            }
            if (++dryWrite >= dl) dryWrite = 0;
        }
    }

    // MIDI: trzymane nuty = docelowe nuty Auto-Tune
    for (const auto meta : midiMessages)
    {
        const auto msg = meta.getMessage();
        if (msg.isNoteOn()) { heldNotes.removeFirstMatchingValue (msg.getNoteNumber()); heldNotes.add (msg.getNoteNumber()); }
        else if (msg.isNoteOff()) heldNotes.removeFirstMatchingValue (msg.getNoteNumber());
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) heldNotes.clear();
    }
    midiMessages.clear();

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
    // 3b: AUTO-TUNE (PSOLA, formanty, humanize, flex-tune, vibrato, MIDI)
    {
        PsolaTuner::Settings st;
        st.amount = param ("tune");
        st.speed = param ("tuneSpeed");
        st.humanize = param ("humanize");
        st.flex = param ("flex");
        st.formantSt = param ("formant");
        st.vibDepth = param ("vibDepth");
        st.vibRate = param ("vibRate");
        st.key = (int) param ("key");
        st.scale = (int) param ("scale");
        st.midiNote = heldNotes.isEmpty() ? -1 : heldNotes.getLast();
        if (st.midiNote >= 0) st.amount = juce::jmax (st.amount, 1.0f);
        st.transposeSt = param ("pitchMix") >= 0.995f ? param ("pitch") : 0.0f;   // 100% pitch = czysta transpozycja z formantami
        st.collectHistogram = learning.load();
        float frame[2];
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < numCh; ++c) frame[c] = buffer.getSample (c, i);
            psola.process (frame, numCh, st);
            for (int c = 0; c < numCh; ++c) buffer.setSample (c, i, frame[c]);
        }
    }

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

    // 5b: pitch shifter (kreatywny: warstwa oktawy / podbity głos)
    {
        const float ratio = std::pow (2.0f, param ("pitch") / 12.0f);
        const bool viaPsola = param ("pitchMix") >= 0.995f;
        for (int i = 0; i < n; ++i)
        {
            const float mix = viaPsola ? 0.0f : pitchMixAmt.getNextValue();
            for (int c = 0; c < numCh; ++c)
            {
                const float x = buffer.getSample (c, i);
                const float wet = creativeShifter.process (c, x);
                if (mix > 0.0005f) buffer.setSample (c, i, x + mix * (wet - x));
            }
            creativeShifter.advance (ratio);
        }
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
        const float g = juce::Decibels::decibelsToGain (d * 42.0f);
        const float hard = juce::jlimit (0.0f, 1.0f, (d - 0.45f) * 2.0f);   // powyżej ~50%: twarde obcinanie (fuzz)
        const float ref = 0.1f;                                              // wyrównanie poziomu do ok. -20 dBFS
        const float refOut = (1.0f - hard) * 0.6366f * std::atan (ref * g) + hard * juce::jmin (1.0f, ref * g);
        const float comp = ref / refOut;
        const float mix = juce::jmin (1.0f, d * 1.6f);
        for (int c = 0; c < numCh; ++c)
        {
            auto* x = buffer.getWritePointer (c);
            const float v = x[i] * g;
            const float shaped = (1.0f - hard) * 0.6366f * std::atan (v) + hard * juce::jlimit (-1.0f, 1.0f, v);
            x[i] += mix * (shaped * comp - x[i]);
        }
    }

    // 7: EQ barwy
    processFilters ({ &lowShelf, &presEq, &airShelf });

    // 7a: OTT - agresywna kompresja 3-pasmowa w górę i w dół (hyperpop / digicore)
    if (const float depth = param ("ott"); depth > 0.005f)
    {
        constexpr float downThr = -24.0f, upThr = -40.0f;
        for (int i = 0; i < n; ++i)
        {
            float bands[3][2] {};
            float peak[3] {};
            for (int c = 0; c < numCh; ++c)
            {
                float lo, rest, mid, hi;
                ottSplit1.processSample (c, buffer.getSample (c, i), lo, rest);
                ottSplit2.processSample (c, rest, mid, hi);
                bands[0][c] = lo; bands[1][c] = mid; bands[2][c] = hi;
                peak[0] = juce::jmax (peak[0], std::abs (lo));
                peak[1] = juce::jmax (peak[1], std::abs (mid));
                peak[2] = juce::jmax (peak[2], std::abs (hi));
            }
            float g[3];
            for (int b = 0; b < 3; ++b)
            {
                auto& env = ottEnv[(size_t) b];
                env += (peak[b] > env ? ottAtt : ottRel) * (peak[b] - env);
                const float lvl = juce::Decibels::gainToDecibels (env, -100.0f);
                float gainDb = 0.0f;
                if (lvl > downThr) gainDb = -(lvl - downThr) * (1.0f - 1.0f / 6.0f);              // w dół 6:1
                else if (lvl < upThr && lvl > -75.0f) gainDb = juce::jmin (14.0f, (upThr - lvl) * 0.6f); // w górę
                g[b] = juce::Decibels::decibelsToGain (gainDb * depth + 3.0f * depth);  // + makeup jak w OTT
            }
            for (int c = 0; c < numCh; ++c)
                buffer.setSample (c, i, bands[0][c] * g[0] + bands[1][c] * g[1] + bands[2][c] * g[2]);
        }
    }

    // 7b: lo-fi / telefon
    if (param ("lofi") > 0.005f) processFilters ({ &lofiHp, &lofiLp });

    // 7b2: bitcrusher (mniej bitów + niższe próbkowanie)
    if (const float cr = param ("crush"); cr > 0.005f)
    {
        const float holdLen = std::pow (8.0f, cr);                   // 1x .. 8x (48 kHz -> ~6 kHz)
        const float steps = std::pow (2.0f, 15.0f - 11.0f * cr);     // 16 bit -> ~5 bit
        const float mix = juce::jmin (1.0f, cr * 2.0f);
        for (int i = 0; i < n; ++i)
        {
            holdCount += 1.0f;
            const bool take = holdCount >= holdLen;
            if (take) holdCount -= holdLen;
            for (int c = 0; c < numCh; ++c)
            {
                const float x = buffer.getSample (c, i);
                if (take) held[c] = std::round (x * steps) / steps;
                buffer.setSample (c, i, x + mix * (held[c] - x));
            }
        }
    }

    // 7b3: chwianie taśmy (wow + flutter)
    {
        const int len = wbLine.getNumSamples();
        const float msToS = (float) sr * 0.001f;
        const float wowInc = juce::MathConstants<float>::twoPi * 0.6f / (float) sr;
        const float flInc  = juce::MathConstants<float>::twoPi * 6.5f / (float) sr;
        for (int i = 0; i < n; ++i)
        {
            const float w = wobbleAmt.getNextValue();
            wowPhase += wowInc;
            flutterPhase += flInc;
            if (wowPhase > juce::MathConstants<float>::twoPi) wowPhase -= juce::MathConstants<float>::twoPi;
            if (flutterPhase > juce::MathConstants<float>::twoPi) flutterPhase -= juce::MathConstants<float>::twoPi;
            const float dMs = w * (4.0f + 3.5f * std::sin (wowPhase) + 0.35f * std::sin (flutterPhase));
            for (int c = 0; c < numCh; ++c)
            {
                auto* dl = wbLine.getWritePointer (c);
                dl[wbWrite] = buffer.getSample (c, i);
                if (w < 0.0005f) continue;
                float rp = (float) wbWrite - dMs * msToS;
                if (rp < 0.0f) rp += (float) len;
                const int i0 = (int) rp, i1 = (i0 + 1) % len;
                const float fr = rp - (float) i0;
                buffer.setSample (c, i, dl[i0] + fr * (dl[i1] - dl[i0]));
            }
            if (++wbWrite >= len) wbWrite = 0;
        }
    }

    // 7b4: szum taśmy + trzaski winylu
    if (const float nz = param ("noise"); nz > 0.005f)
    {
        const float hiss = 0.0035f * nz;
        const float crackleProb = 0.00025f * nz;
        for (int i = 0; i < n; ++i)
        {
            if (rng.nextFloat() < crackleProb) crackleEnv = (0.05f + 0.2f * rng.nextFloat()) * nz * (rng.nextBool() ? 1.0f : -1.0f);
            const float cr = crackleEnv;
            crackleEnv *= 0.55f;
            for (int c = 0; c < numCh; ++c)
                buffer.getWritePointer (c)[i] += hiss * (rng.nextFloat() * 2.0f - 1.0f) + cr;
        }
    }

    // 7b5: GLITCH - stutter zsynchronizowany z tempem (losowe kroki 1/16 zapętlone)
    if (const float gl = param ("glitch"); gl > 0.005f)
    {
        double bpm = 120.0, ppq = -1.0;
        bool playing = false;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto b = pos->getBpm()) bpm = juce::jlimit (40.0, 300.0, *b);
                if (auto q = pos->getPpqPosition()) ppq = *q;
                playing = pos->getIsPlaying();
            }
        glitchStepLen = juce::jlimit (64, glitchBuf.getNumSamples() - 1, (int) (60.0 / bpm * 0.25 * sr));
        if (playing && ppq >= 0.0)
            glitchPos = (int) ((ppq * 4.0 - std::floor (ppq * 4.0)) * glitchStepLen);   // wyrównanie do siatki FL

        for (int i = 0; i < n; ++i)
        {
            if (glitchPos >= glitchStepLen) glitchPos = 0;
            if (glitchPos == 0)
            {
                glitchActive = rng.nextFloat() < gl * 0.45f;
                const int div = rng.nextFloat() < 0.5f ? 4 : (rng.nextFloat() < 0.5f ? 2 : 8);
                glitchLoop = juce::jmax (32, glitchStepLen / div);
            }
            const int fade = juce::jmin (96, glitchLoop / 4);
            for (int c = 0; c < numCh; ++c)
            {
                const float x = buffer.getSample (c, i);
                auto* gb = glitchBuf.getWritePointer (c);
                if (glitchPos < glitchLoop) gb[glitchPos] = x;   // nagrywaj początek kroku
                if (glitchActive && glitchPos >= glitchLoop)
                {
                    const int lp = (glitchPos - glitchLoop) % glitchLoop;
                    float y = gb[lp];
                    if (lp < fade) y *= (float) lp / (float) fade;                      // bez trzasków
                    else if (lp > glitchLoop - fade) y *= (float) (glitchLoop - lp) / (float) fade;
                    buffer.setSample (c, i, y);
                }
            }
            ++glitchPos;
        }
    }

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
    psola.histogram().fill (0.0f);
    learning = true;
    report = "Listening... play your vocal. I will stop by myself after about " + juce::String ((int) learnTargetSeconds) + " s of singing.";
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
        report = "Not enough material - no vocal detected. Click AUTO, press play and wait a few seconds.";
        return;
    }
    lastAnalysis = r;

    // tonacja z histogramu wysokości dźwięków wokalu
    detectedKey = -1;
    float total = 0.0f;
    const auto pitchClassHist = psola.histogram();
    for (auto v : pitchClassHist) total += v;
    if (total > 0.0f)
    {
        float best = -1e9f;
        for (int k = 0; k < 12; ++k)
            for (int mode = 0; mode < 2; ++mode)
            {
                const float* prof = mode == 0 ? majorProfile : minorProfile;
                float mh = 0, mp = 0;
                for (int i = 0; i < 12; ++i) { mh += pitchClassHist[(size_t) i]; mp += prof[i]; }
                mh /= 12.0f; mp /= 12.0f;
                float num = 0, dh = 0, dp = 0;
                for (int i = 0; i < 12; ++i)
                {
                    const float h = pitchClassHist[(size_t) ((i + k) % 12)] - mh, q = prof[i] - mp;
                    num += h * q; dh += h * h; dp += q * q;
                }
                const float corr = num / std::sqrt (dh * dp + 1e-12f);
                if (corr > best) { best = corr; detectedKey = k; detectedMode = mode; }
            }
        setParam ("key", (float) detectedKey);
        setParam ("scale", (float) detectedMode);
    }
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
        lines.add ("AUTO done (" + styleNames[styleIdx] + ", analyzed " + juce::String (a.activeSeconds, 1) + " s of vocal):");
    else
        lines.add ("Preset " + styleNames[styleIdx] + " loaded. Click AUTO to fit it to your voice.");
    lines.add ("Character: " + juce::String (st.description));

    // --- gain staging ---
    const float inG = juce::jlimit (-24.0f, 24.0f, -20.0f - a.medianDb);
    setParam ("inGain", inG);
    lines.add ("- Level: average " + db (a.medianDb) + ", peak " + db (a.peakDb) + "  ->  input " + db (inG));
    if (a.peakDb > -0.3f) lines.add ("  WARNING: recording hits 0 dB - it may be clipped at the source.");

    // --- low cut ---
    const float hpf = juce::jlimit (60.0f, 130.0f, st.hpfBase + juce::jmax (0.0f, dev (B::Rumble)) * 1.5f);
    setParam ("hpf", hpf);
    lines.add ("- Rumble <80 Hz: " + db (dev (B::Rumble)) + " vs target  ->  Low Cut " + juce::String ((int) hpf) + " Hz");

    // --- bramka ---
    const float noisePost = a.noiseFloorDb + inG;
    const float gap = -20.0f - noisePost;
    if (gap < 40.0f)
    {
        const float g = juce::jmin (-35.0f, noisePost + 5.0f);
        setParam ("gate", g);
        lines.add ("- Background noise only " + juce::String ((int) gap) + " dB below vocal  ->  gate ON (" + db (g) + ")");
    }
    else
    {
        setParam ("gate", -90.0f);
        lines.add ("- Clean background (" + juce::String ((int) gap) + " dB below vocal)  ->  gate OFF");
    }

    // --- EQ korekcyjny (tylko cięcia) ---
    auto cut = [&] (int b, float maxCut) { return juce::jlimit (-maxCut, 0.0f, -dev (b) * 0.6f); };
    const float mud = cut (B::Mud, 6.0f), box = cut (B::Boxy, 5.0f), harsh = cut (B::Harsh, 6.0f);
    setParam ("mudGain", mud);
    setParam ("boxGain", box);
    setParam ("harshGain", harsh);
    setParam ("harshFreq", 3500.0f);
    lines.add ("- Mud 250-500 Hz: " + db (dev (B::Mud)) + "  ->  " + db (mud) + " @300 Hz");
    lines.add ("- Boxiness 500-1k: " + db (dev (B::Boxy)) + "  ->  " + db (box) + " @800 Hz");
    lines.add ("- Harshness 2.5-5k: " + db (dev (B::Harsh)) + "  ->  " + db (harsh) + " @3.5 kHz");

    // --- kompresor ---
    const float thr = -18.0f - st.compDepth;
    const float ratio = juce::jlimit (1.5f, 8.0f, (2.0f + (a.dynamicRangeDb - 8.0f) * 0.2f) * st.ratioMul);
    const float mk = juce::jlimit (0.0f, 18.0f, (-20.0f - thr) * (1.0f - 1.0f / ratio) * 0.8f + 1.0f);
    setParam ("compThresh", thr);
    setParam ("compRatio", ratio);
    setParam ("compAttack", st.attackMs);
    setParam ("compRelease", st.releaseMs);
    setParam ("compMakeup", mk);
    lines.add ("- Dynamics " + juce::String (a.dynamicRangeDb, 1) + " dB  ->  compression " + juce::String (ratio, 1) + ":1, threshold "
               + db (thr) + ", makeup " + db (mk));

    // --- de-esser ---
    const float sibPost = a.sibilanceP80Db + inG;
    const float dsThr = juce::jlimit (-60.0f, -6.0f, sibPost + 4.0f);
    const float dsRange = juce::jlimit (2.0f, 12.0f, (4.0f + (a.sibilanceRatioP95Db + 12.0f) * 0.5f + juce::jmax (0.0f, dev (B::Sibilance))) * st.deessAggr);
    setParam ("deessFreq", 6000.0f);
    setParam ("deessThresh", dsThr);
    setParam ("deessRange", dsRange);
    lines.add ("- Sibilance (S/SH/CH): " + db (dev (B::Sibilance)) + " vs target  ->  de-esser up to " + db (-dsRange)
               + (dsRange > 7.0f ? " (harsh S!)" : ""));

    // --- barwa ---
    const float body = juce::jlimit (-3.0f, 3.0f, -dev (B::Low) * 0.4f);
    const float pres = juce::jlimit (-2.0f, 6.0f, st.presence + (harsh < -0.5f ? 0.0f : juce::jlimit (0.0f, 4.0f, -dev (B::Harsh) * 0.5f)));
    const float air = juce::jlimit (-2.0f, 8.0f, st.air + juce::jlimit (0.0f, 6.0f, -dev (B::Air) * 0.5f));
    setParam ("lowShelf", body);
    setParam ("presence", pres);
    setParam ("air", air);
    setParam ("sat", st.sat);
    lines.add ("- Tone: low " + db (body) + ", presence " + db (pres) + ", air " + db (air)
               + ", saturation " + juce::String ((int) (st.sat * 100)) + "%");

    // --- przestrzeń ---
    setParam ("dlyMix", st.dlyMix);
    setParam ("dlyDiv", (float) st.dlyDiv);
    setParam ("dlyFb", st.dlyFb);
    setParam ("revMix", st.revMix);
    setParam ("revSize", st.revSize);
    lines.add ("- Space: delay " + divNames[st.dlyDiv] + " " + juce::String ((int) (st.dlyMix * 100)) + "%, reverb "
               + juce::String ((int) (st.revMix * 100)) + "% (synced to FL tempo)");

    auto pc = [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; };
    setParam ("dist", st.dist);
    setParam ("width", st.width);
    setParam ("lofi", st.lofi);
    setParam ("pitch", st.pitch);
    setParam ("pitchMix", st.pitchMix);
    setParam ("crush", st.crush);
    setParam ("wobble", st.wobble);
    setParam ("noise", st.noise);
    setParam ("tune", st.tune);
    setParam ("tuneSpeed", st.tuneSpeed);
    setParam ("humanize", st.humanize);
    setParam ("flex", st.flex);
    setParam ("formant", st.formant);
    setParam ("vibDepth", 0.0f);
    setParam ("ott", st.ott);
    setParam ("glitch", st.glitch);
    if (st.tune > 0.0f)
        lines.add ("- Auto-Tune: " + pc (st.tune) + ", speed " + (st.tuneSpeed < 0.02f ? juce::String ("hard / robotic")
                                                                    : pc (st.tuneSpeed))
                   + ", key " + keyNames[(int) param ("key")] + " " + scaleNames[(int) param ("scale")]
                   + (detectedKey >= 0 && fromAnalysis ? " (detected from your vocal - check it matches the beat!)"
                                                       : " (set the key of your beat!)")
                   + (st.humanize > 0 ? ", humanize " + pc (st.humanize) : juce::String())
                   + (st.flex > 0 ? ", flex-tune " + pc (st.flex) : juce::String())
                   + (st.formant != 0 ? ", formant " + juce::String (st.formant > 0 ? "+" : "") + juce::String (st.formant, 1) + " st"
                                      : juce::String()));
    if (st.ott > 0.0f || st.glitch > 0.0f)
        lines.add ("- OTT " + pc (st.ott) + ", glitch/stutter " + pc (st.glitch));
    if (st.dist > 0.0f || st.width > 0.0f || st.pitchMix > 0.0f)
        lines.add ("- Character: distortion " + pc (st.dist) + ", width " + pc (st.width)
                   + (st.pitchMix > 0.0f ? ", pitch " + juce::String (st.pitch > 0 ? "+" : "") + juce::String ((int) st.pitch)
                                           + " st at " + pc (st.pitchMix) : juce::String()));
    if (st.lofi > 0.0f || st.crush > 0.0f || st.wobble > 0.0f || st.noise > 0.0f)
        lines.add ("- Lo-fi: filter " + pc (st.lofi) + ", crush " + pc (st.crush) + ", wobble " + pc (st.wobble)
                   + ", noise " + pc (st.noise));

    setParam ("ceiling", -1.0f);
    setParam ("outGain", 0.0f);
    lines.add ("- Limiter: ceiling -1 dB. You can still tweak every knob by hand.");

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
