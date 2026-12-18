#include "HarmonyProcessor.h"
#include "HarmonyEditor.h"

namespace
{
    const juce::StringArray keyNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const juce::StringArray scaleNames { "Major", "Minor", "Chromatic", "Harmonic Minor", "Minor Pentatonic", "Major Pentatonic" };

    enum Interval { Off, OctDown, SixthDown, FifthDown, FourthDown, ThirdDown, Double, ThirdUp, FourthUp, FifthUp, SixthUp, OctUp };

    struct VoicePreset { int interval; float levelDb, pan, formant; };
    struct Preset
    {
        const char* name;
        VoicePreset v[4];
        float lead, harm, width, humanize, speed, tone;
    };
    const Preset presets[] = {
        { "Thirds (pop)",        { { ThirdUp, -4, -0.5f, 0 }, { ThirdDown, -6, 0.5f, 0 }, { Off, -6, 0, 0 }, { Off, -6, 0, 0 } },          1.0f, 0, 0.8f, 0.4f, 0.2f, 0.2f },
        { "Triad stack",         { { ThirdUp, -5, -0.7f, 0 }, { FifthUp, -6, 0.7f, 0 }, { OctDown, -9, 0, -1 }, { Off, -6, 0, 0 } },       1.0f, 0, 1.0f, 0.4f, 0.15f, 0.25f },
        { "Wide double",         { { Double, -4, -1, 0 }, { Double, -4, 1, 0 }, { Off, -6, 0, 0 }, { Off, -6, 0, 0 } },                    1.0f, 0, 1.0f, 0.6f, 0.3f, 0.1f },
        { "Octaves",             { { OctUp, -7, -0.4f, 0.5f }, { OctDown, -6, 0.4f, -1 }, { Off, -6, 0, 0 }, { Off, -6, 0, 0 } },          1.0f, 0, 0.8f, 0.3f, 0.1f, 0.2f },
        { "Angel choir",         { { ThirdUp, -6, -0.8f, 1 }, { FifthUp, -7, 0.8f, 1 }, { OctUp, -9, -0.3f, 2 }, { ThirdDown, -8, 0.3f, 0 } }, 1.0f, 0, 1.0f, 0.8f, 0.4f, 0.35f },
        { "Digicore stack",      { { OctUp, -6, -0.6f, 2 }, { Double, -5, 0.6f, 0.5f }, { FifthUp, -9, 0, 1 }, { Off, -6, 0, 0 } },        1.0f, 0, 0.9f, 0.2f, 0.05f, 0.1f },
        { "Hyperpop chipmunk",   { { OctUp, -4, -0.7f, 3.5f }, { FifthUp, -6, 0.7f, 3 }, { Double, -6, 0, 1 }, { Off, -6, 0, 0 } },        1.0f, 0, 1.0f, 0.1f, 0.0f, 0.0f },
        { "Demon layer",         { { OctDown, -3, -0.3f, -3.5f }, { OctDown, -6, 0.3f, -2 }, { Off, -6, 0, 0 }, { Off, -6, 0, 0 } },       1.0f, 0, 0.6f, 0.3f, 0.05f, 0.45f },
        { "Rage ad-lib",         { { OctDown, -4, -0.5f, -2 }, { OctUp, -6, 0.5f, 1.5f }, { Double, -6, 0, 0 }, { Off, -6, 0, 0 } },       1.0f, 0, 1.0f, 0.3f, 0.0f, 0.1f },
        { "Power fifths",        { { FifthUp, -5, -0.6f, 0 }, { FifthDown, -6, 0.6f, 0 }, { OctDown, -10, 0, -1 }, { Off, -6, 0, 0 } },    1.0f, 0, 0.9f, 0.3f, 0.1f, 0.3f },
    };
}

const juce::StringArray& AIOHarmonyProcessor::intervalNames()
{
    static const juce::StringArray n { "Off", "Octave down", "6th down", "5th down", "4th down", "3rd down",
                                       "Double", "3rd up", "4th up", "5th up", "6th up", "Octave up" };
    return n;
}

const juce::StringArray& AIOHarmonyProcessor::presetNames()
{
    static const juce::StringArray n = []
    {
        juce::StringArray a;
        for (auto& p : presets) a.add (p.name);
        return a;
    }();
    return n;
}

// interwał -> stopnie skali (+ oktawa w półtonach); w skali chromatycznej stopień = półton
int AIOHarmonyProcessor::stepsFor (int interval, int scale, float& octave)
{
    octave = 0.0f;
    const bool chroma = scale == 2, penta = scale >= 4;
    auto pick = [&] (int diatonic, int semis, int pent) { return chroma ? semis : (penta ? pent : diatonic); };
    switch (interval)
    {
        case OctDown:    octave = -12.0f; return 0;
        case OctUp:      octave = 12.0f;  return 0;
        case SixthDown:  return -pick (5, 9, 4);
        case FifthDown:  return -pick (4, 7, 3);
        case FourthDown: return -pick (3, 5, 2);
        case ThirdDown:  return -pick (2, 4, 1);
        case ThirdUp:    return pick (2, 4, 1);
        case FourthUp:   return pick (3, 5, 2);
        case FifthUp:    return pick (4, 7, 3);
        case SixthUp:    return pick (5, 9, 4);
        default:         return 0;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout AIOHarmonyProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&] (const String& id, const String& name, float lo, float hi, float def, const char* unit = "", float step = 0.0f)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step), def,
                                                     AudioParameterFloatAttributes().withLabel (unit)));
    };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", keyNames, 9));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", scaleNames, 1));
    f ("lead", "Lead", 0.0f, 1.0f, 1.0f);
    f ("harm", "Harmonies", -24.0f, 6.0f, 0.0f, "dB", 0.1f);
    f ("width", "Width", 0.0f, 1.0f, 0.8f);
    f ("humanize", "Humanize", 0.0f, 1.0f, 0.4f);
    f ("speed", "Retune Speed", 0.0f, 1.0f, 0.15f);
    f ("tone", "Darken", 0.0f, 1.0f, 0.2f);
    const int defInt[] = { ThirdUp, FifthUp, Off, Off };
    const float defPan[] = { -0.6f, 0.6f, -0.3f, 0.3f };
    for (int v = 0; v < numVoices; ++v)
    {
        const String n (v + 1);
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "int" + n, 1 }, "Voice " + n + " Interval", intervalNames(), defInt[v]));
        f ("lvl" + n, "Voice " + n + " Level", -24.0f, 6.0f, -5.0f, "dB", 0.1f);
        f ("pan" + n, "Voice " + n + " Pan", -1.0f, 1.0f, defPan[v], "", 0.01f);
        f ("fmt" + n, "Voice " + n + " Formant", -5.0f, 5.0f, 0.0f, "st", 0.1f);
    }
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

AIOHarmonyProcessor::AIOHarmonyProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AIOHarmony", createLayout())
{
    for (auto& v : voiceNote) v.store (-1.0f);
}

bool AIOHarmonyProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo()) return false;   // harmonie w stereo
    const auto in = l.getMainInputChannelSet();
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void AIOHarmonyProcessor::prepareToPlay (double sampleRate, int)
{
    currentSr = sampleRate;
    juce::Random rnd (1234);
    for (auto& v : voices)
    {
        v.tuner.prepare (sampleRate);
        v.delay.assign ((size_t) (sampleRate * 0.06) + 2, 0.0f);
        v.write = 0;
        v.driftPhase = rnd.nextFloat() * juce::MathConstants<float>::twoPi;
        v.driftRate = 0.18f + 0.25f * rnd.nextFloat();
        for (auto* s : { &v.gain, &v.panL, &v.panR }) s->reset (sampleRate, 0.05);
        v.gain.setCurrentAndTargetValue (0.0f);
    }
    latency = voices[0].tuner.getLatency();
    for (auto& d : dryLine) d.assign ((size_t) latency + 1, 0.0f);
    dryWrite = 0;
    setLatencySamples (latency);
    leadYin.prepare (sampleRate);
    for (auto* s : { &leadGain, &harmGain, &wetAmt }) s->reset (sampleRate, 0.03);
    leadGain.setCurrentAndTargetValue (apvts.getRawParameterValue ("lead")->load());
    harmGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("harm")->load()));
    wetAmt.setCurrentAndTargetValue (apvts.getRawParameterValue ("bypass")->load() > 0.5f ? 0.0f : 1.0f);
    lpState[0] = lpState[1] = 0.0f;
    lastTone = -1.0f;
    heldNotes.clearQuick();
}

void AIOHarmonyProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int ns = buffer.getNumSamples();
    const int inCh = juce::jmin (getTotalNumInputChannels(), buffer.getNumChannels());
    if (buffer.getNumChannels() < 2 || inCh == 0) return;
    if (inCh == 1) buffer.copyFrom (1, 0, buffer, 0, 0, ns);

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) heldNotes.addIfNotAlreadyThere (m.getNoteNumber());
        else if (m.isNoteOff()) heldNotes.removeFirstMatchingValue (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) heldNotes.clearQuick();
    }
    juce::Array<int> chord (heldNotes);
    chord.sort();
    midiMode.store (! chord.isEmpty());

    auto p = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    const int key = (int) p ("key"), scale = (int) p ("scale");
    const float humanize = p ("humanize"), width = p ("width");

    leadGain.setTargetValue (p ("lead"));
    harmGain.setTargetValue (juce::Decibels::decibelsToGain (p ("harm")));
    wetAmt.setTargetValue (p ("bypass") > 0.5f ? 0.0f : 1.0f);

    const float tone = p ("tone");
    if (tone != lastTone)
    {
        lastTone = tone;
        const float fc = 18000.0f * std::pow (2500.0f / 18000.0f, tone);   // Darken: 18 kHz -> 2.5 kHz
        lpCoef = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * fc / (float) currentSr);
    }

    // ustawienia głosów na ten blok
    std::array<PsolaTuner::Settings, numVoices> set;
    std::array<bool, numVoices> on {};
    std::array<float, numVoices> baseShift {}, delaySamples {};
    for (int v = 0; v < numVoices; ++v)
    {
        const juce::String n (v + 1);
        const int interval = (int) p ("int" + n);
        auto& s = set[(size_t) v];
        float octave = 0.0f;
        s.amount = 1.0f;
        s.speed = p ("speed");
        s.humanize = humanize * 0.6f;
        s.key = key;
        s.scale = scale;
        s.formantSt = p ("fmt" + n);
        if (! chord.isEmpty())
        {   // MIDI: głos v śpiewa v-tą nutę akordu (pozostałe głosy milczą)
            on[(size_t) v] = v < chord.size();
            s.midiNote = on[(size_t) v] ? chord[v] : -1;
            s.midiExact = true;
        }
        else
        {
            on[(size_t) v] = interval != Off;
            s.scaleSteps = stepsFor (interval, scale, octave);
        }
        baseShift[(size_t) v] = octave;
        // dubel: zawsze lekko rozstrojony i spóźniony; inne głosy - wg Humanize
        const bool dbl = interval == Double && chord.isEmpty();
        delaySamples[(size_t) v] = (float) currentSr * 0.001f * ((dbl ? 14.0f : 0.0f) + humanize * (6.0f + 7.0f * (float) v));
        auto& vo = voices[(size_t) v];
        const float pan = juce::jlimit (-1.0f, 1.0f, p ("pan" + n) * width);
        const float ang = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        vo.gain.setTargetValue (on[(size_t) v] ? juce::Decibels::decibelsToGain (p ("lvl" + n)) : 0.0f);
        vo.panL.setTargetValue (std::cos (ang) * juce::MathConstants<float>::sqrt2);
        vo.panR.setTargetValue (std::sin (ang) * juce::MathConstants<float>::sqrt2);
        if (dbl) baseShift[(size_t) v] = (v % 2 == 0 ? 1.0f : -1.0f) * (0.07f + 0.08f * humanize);
    }

    const int dlen = latency + 1;
    int64_t voicedCount = 0;
    for (int i = 0; i < ns; ++i)
    {
        const float inL = buffer.getSample (0, i), inR = buffer.getSample (1, i);
        float mono = 0.5f * (inL + inR);

        // tonacja / podgląd: osobny detektor na głosie prowadzącym
        if (leadYin.push (mono))
        {
            if (leadYin.isVoiced())
            {
                const float midiNow = 69.0f + 12.0f * std::log2 (leadYin.getFrequency() / 440.0f);
                leadNote.store (midiNow);
                if (detecting.load())
                    keyHist[(size_t) (((int) std::round (midiNow) % 12 + 12) % 12)] += juce::Decibels::decibelsToGain (leadYin.getLevelDb() * 0.5f);
            }
            else leadNote.store (-1.0f);
        }
        if (leadNote.load (std::memory_order_relaxed) > 0.0f) ++voicedCount;

        // prowadzący wokal opóźniony o latency
        dryLine[0][(size_t) dryWrite] = inL;
        dryLine[1][(size_t) dryWrite] = inR;
        dryWrite = (dryWrite + 1) % dlen;
        const float dryL = dryLine[0][(size_t) dryWrite], dryR = dryLine[1][(size_t) dryWrite];

        float hl = 0.0f, hr = 0.0f;
        for (int v = 0; v < numVoices; ++v)
        {
            auto& vo = voices[(size_t) v];
            const float g = vo.gain.getNextValue();
            const float pl = vo.panL.getNextValue(), pr = vo.panR.getNextValue();
            if (! on[(size_t) v] && g < 1.0e-4f) continue;

            auto s = set[(size_t) v];
            vo.driftPhase += juce::MathConstants<float>::twoPi * vo.driftRate / (float) currentSr;
            if (vo.driftPhase > juce::MathConstants<float>::twoPi) vo.driftPhase -= juce::MathConstants<float>::twoPi;
            s.transposeSt = baseShift[(size_t) v] + humanize * 0.12f * std::sin (vo.driftPhase);
            float x = mono;
            vo.tuner.process (&x, 1, s);

            const int dl = (int) vo.delay.size();
            vo.delay[(size_t) vo.write] = x;
            const float d = juce::jlimit (0.0f, (float) dl - 2.0f, delaySamples[(size_t) v]);
            const float rp = (float) vo.write - d + (float) dl;
            const int i0 = (int) rp % dl;
            const float fr = rp - std::floor (rp);
            const float y = vo.delay[(size_t) i0] + fr * (vo.delay[(size_t) ((i0 + 1) % dl)] - vo.delay[(size_t) i0]);
            vo.write = (vo.write + 1) % dl;

            hl += y * g * pl;
            hr += y * g * pr;
        }

        lpState[0] += lpCoef * (hl - lpState[0]);
        lpState[1] += lpCoef * (hr - lpState[1]);
        const float hg = harmGain.getNextValue();
        const float wa = wetAmt.getNextValue();
        const float lg = 1.0f + wa * (leadGain.getNextValue() - 1.0f);
        buffer.setSample (0, i, dryL * lg + wa * hg * lpState[0]);
        buffer.setSample (1, i, dryR * lg + wa * hg * lpState[1]);
    }
    if (detecting.load()) detectVoiced += voicedCount;

    for (int v = 0; v < numVoices; ++v)
    {
        const auto& t = voices[(size_t) v].tuner;
        const float dm = t.getDetectedMidi();
        voiceNote[(size_t) v].store (on[(size_t) v] && dm > 0.0f ? dm + t.getAppliedShift() : -1.0f);
    }
}

void AIOHarmonyProcessor::startKeyDetection()
{
    keyHist.fill (0.0f);
    detectVoiced = 0;
    detecting = true;
}

void AIOHarmonyProcessor::finishKeyDetection()
{
    detecting = false;
    int k = 0, m = 1;
    if (PsolaTuner::detectKey (keyHist, k, m))
    {
        setParam ("key", (float) k);
        setParam ("scale", (float) m);
    }
}

void AIOHarmonyProcessor::setParam (const juce::String& id, float value)
{
    if (auto* q = apvts.getParameter (id))
        q->setValueNotifyingHost (q->convertTo0to1 (value));
}

void AIOHarmonyProcessor::applyPreset (int index)
{
    if (index < 0 || index >= (int) std::size (presets)) return;
    const auto& pr = presets[index];
    for (int v = 0; v < numVoices; ++v)
    {
        const juce::String n (v + 1);
        setParam ("int" + n, (float) pr.v[v].interval);
        setParam ("lvl" + n, pr.v[v].levelDb);
        setParam ("pan" + n, pr.v[v].pan);
        setParam ("fmt" + n, pr.v[v].formant);
    }
    setParam ("lead", pr.lead);
    setParam ("harm", pr.harm);
    setParam ("width", pr.width);
    setParam ("humanize", pr.humanize);
    setParam ("speed", pr.speed);
    setParam ("tone", pr.tone);
}

void AIOHarmonyProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void AIOHarmonyProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* AIOHarmonyProcessor::createEditor() { return new AIOHarmonyEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AIOHarmonyProcessor(); }
