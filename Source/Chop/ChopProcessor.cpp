#include "ChopProcessor.h"
#include "ChopEditor.h"

namespace
{
    const juce::StringArray rateNames { "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };
    constexpr double rateBeats[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    const juce::StringArray repeatNames { "1x", "2x", "4x", "8x", "16x" };
    constexpr int repeatDiv[] = { 1, 2, 4, 8, 16 };
    const juce::StringArray patternNames { "Random", "Loop 1 bar", "Loop 2 bars", "Loop 4 bars" };
    constexpr int patternBars[] = { 0, 1, 2, 4 };
    const char* const fxIds[] = { "wStutter", "wOctave", "wReverse", "wTape", "wHalf", "wGate" };

    // deterministyczny "rzut kością" z liczb całkowitych
    double hash01 (uint64_t a, uint64_t b, uint64_t c)
    {
        uint64_t x = a * 0x9E3779B97F4A7C15ull ^ (b + 0x632BE59BD9B4E019ull) * 0xBF58476D1CE4E5B9ull ^ (c + 1) * 0x94D049BB133111EBull;
        x ^= x >> 31; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 27; x *= 0x94D049BB133111EBull; x ^= x >> 33;
        return (double) (x >> 11) * (1.0 / 9007199254740992.0);
    }

    struct Preset
    {
        const char* name;
        int rate, repeat, pattern;
        float chaos, mix, ramp, fade;
        float w[6];   // stutter, octave, reverse, tape, half, gate
    };
    const Preset presets[] = {
        { "Subtle stutter",   3, 1, 1, 0.20f, 1.0f,  0.0f, 4.0f, { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f } },
        { "Hyperpop glitch",  3, 2, 2, 0.50f, 1.0f,  0.0f, 2.0f, { 0.8f, 0.6f, 0.3f, 0.0f, 0.0f, 0.4f } },
        { "Chaos (1/32)",     5, 2, 0, 0.70f, 1.0f,  5.0f, 1.5f, { 1.0f, 0.7f, 0.5f, 0.2f, 0.3f, 0.6f } },
        { "Tape stop ends",   0, 0, 1, 0.25f, 1.0f,  0.0f, 6.0f, { 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f } },
        { "Reverse fx",       1, 0, 2, 0.35f, 1.0f,  0.0f, 6.0f, { 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f } },
        { "Trap triplets",    4, 1, 1, 0.35f, 1.0f,  0.0f, 3.0f, { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f } },
        { "Robot gate",       3, 0, 1, 0.55f, 1.0f,  0.0f, 1.5f, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f } },
        { "Digicore skip",    1, 1, 2, 0.40f, 1.0f, -5.0f, 3.0f, { 0.4f, 0.8f, 0.0f, 0.0f, 0.6f, 0.0f } },
        { "Rising stutter",   3, 3, 1, 0.30f, 1.0f, 12.0f, 2.0f, { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f } },
    };
}

const juce::StringArray& AIOChopProcessor::presetNames()
{
    static const juce::StringArray n = [] { juce::StringArray a; for (auto& p : presets) a.add (p.name); return a; }();
    return n;
}

const juce::StringArray& AIOChopProcessor::eventNames()
{
    static const juce::StringArray n { "-", "Stutter", "Octave", "Reverse", "Tape Stop", "Half Speed", "Gate" };
    return n;
}

juce::AudioProcessorValueTreeState::ParameterLayout AIOChopProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&] (const String& id, const String& name, float lo, float hi, float def, const char* unit = "", float step = 0.0f)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step), def,
                                                     AudioParameterFloatAttributes().withLabel (unit)));
    };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "rate", 1 }, "Rate", rateNames, 3));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "repeat", 1 }, "Repeat", repeatNames, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "pattern", 1 }, "Pattern", patternNames, 1));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "seed", 1 }, "Seed", 0, 9999, 7));
    f ("chaos", "Chaos", 0.0f, 1.0f, 0.4f);
    f ("mix", "Mix", 0.0f, 1.0f, 1.0f);
    f ("ramp", "Pitch Ramp", -12.0f, 12.0f, 0.0f, "st", 0.1f);
    f ("fade", "Smooth", 0.5f, 20.0f, 3.0f, "ms", 0.1f);
    const float defW[] = { 1.0f, 0.5f, 0.4f, 0.2f, 0.2f, 0.4f };
    const char* names[] = { "Stutter", "Octave Stutter", "Reverse", "Tape Stop", "Half Speed", "Gate" };
    for (int i = 0; i < numFx; ++i) f (fxIds[i], names[i], 0.0f, 1.0f, defW[i]);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

AIOChopProcessor::AIOChopProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AIOChop", createLayout())
{
    for (auto& c : eventCounts) c.store (0);
}

bool AIOChopProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return l.getMainInputChannelSet() == out;
}

void AIOChopProcessor::prepareToPlay (double sampleRate, int)
{
    currentSr = sampleRate;
    ringSize = (int) (sampleRate * 4.0);
    for (auto& r : ring) r.assign ((size_t) ringSize, 0.0f);
    write = 0;
    evType = Pass;
    evT = 0.0;
    evLen = 1.0;
    lastStep = -1;
    freePpq = 0.0;
    heldNotes.clearQuick();
    midiForced = -1;
    wetAmt.reset (sampleRate, 0.02);
    wetAmt.setCurrentAndTargetValue (apvts.getRawParameterValue ("bypass")->load() > 0.5f ? 0.0f : 1.0f);
    setLatencySamples (0);
}

double AIOChopProcessor::beatsPerStep() const { return rateBeats[juce::jlimit (0, 5, (int) apvts.getRawParameterValue ("rate")->load())]; }

int AIOChopProcessor::stepsPerBar() const { return juce::roundToInt (4.0 / beatsPerStep()); }

int AIOChopProcessor::patternEvent (int64_t bar, int stepInBar) const
{
    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const int len = patternBars[juce::jlimit (0, 3, (int) p ("pattern"))];
    const int64_t effBar = len > 0 ? ((bar % len) + len) % len : bar;
    const auto seed = (uint64_t) p ("seed") + 1;
    const auto key = (uint64_t) (effBar * 64 + stepInBar) + (len > 0 ? 0 : 0x5000000ull);

    if (hash01 (seed, key, 0) >= p ("chaos")) return Pass;
    float total = 0.0f;
    float w[numFx];
    for (int i = 0; i < numFx; ++i) { w[i] = p (fxIds[i]); total += w[i]; }
    if (total <= 0.0f) return Pass;
    float r = (float) hash01 (seed, key, 1) * total;
    for (int i = 0; i < numFx; ++i)
    {
        if (r < w[i]) return i + 1;
        r -= w[i];
    }
    return numFx;
}

void AIOChopProcessor::startEvent (int type, double stepLenSamples)
{
    evType = type;
    evStart = write;
    evLen = juce::jmax (16.0, stepLenSamples);
    evT = 0.0;
    evRead = 0.0;
    const int rep = repeatDiv[juce::jlimit (0, 4, (int) apvts.getRawParameterValue ("repeat")->load())];
    sliceLen = juce::jlimit (64.0, (double) ringSize * 0.4, evLen / (double) rep);
    currentEvent.store (type);
    eventCounts[(size_t) type].fetch_add (1);
}

void AIOChopProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int ns = buffer.getNumSamples();
    const int numCh = juce::jmin (2, buffer.getNumChannels());
    if (numCh == 0) return;

    // zegar: pozycja z hosta (FL) albo wewnętrzny, gdy transport stoi
    double bpm = 120.0, ppq = freePpq;
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jlimit (30.0, 400.0, *b);
            playing = pos->getIsPlaying();
            if (playing)
                if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    hostPlaying.store (playing);
    currentBpm.store ((float) bpm);
    const double ppqPerSample = bpm / 60.0 / currentSr;
    const double bps = beatsPerStep();
    const double stepLenSamples = bps / ppqPerSample;
    const int spb = stepsPerBar();

    // MIDI: C3 stutter, D3 octave, E3 reverse, F3 tape stop, G3 half speed, A3 gate (wyzwalanie ręczne)
    static constexpr int noteMap[] = { 60, 62, 64, 65, 67, 69 };
    auto typeForNote = [] (int n) { for (int i = 0; i < numFx; ++i) if (noteMap[i] == n) return i + 1; return -1; };
    std::vector<std::pair<int, int>> midiStarts;   // (sample, typ)
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int t = typeForNote (m.getNoteNumber());
        if (m.isNoteOn() && t > 0) { heldNotes.addIfNotAlreadyThere (m.getNoteNumber()); midiStarts.push_back ({ meta.samplePosition, t }); }
        else if (m.isNoteOff()) heldNotes.removeFirstMatchingValue (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) heldNotes.clearQuick();
    }
    midiForced = heldNotes.isEmpty() ? -1 : typeForNote (heldNotes.getLast());
    size_t nextMidi = 0;

    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const float mix = p ("mix");
    const float ramp = p ("ramp");
    const double fade = juce::jmax (8.0, (double) p ("fade") * 0.001 * currentSr);
    wetAmt.setTargetValue (p ("bypass") > 0.5f ? 0.0f : 1.0f);

    auto readRing = [this] (int ch, double pos)
    {
        const double wrapped = std::fmod (pos, (double) ringSize) + (pos < 0 ? (double) ringSize : 0.0);
        const int i0 = (int) wrapped % ringSize;
        const float fr = (float) (wrapped - std::floor (wrapped));
        const auto& r = ring[(size_t) ch];
        return r[(size_t) i0] + fr * (r[(size_t) ((i0 + 1) % ringSize)] - r[(size_t) i0]);
    };

    for (int i = 0; i < ns; ++i)
    {
        // granica kroku -> nowe zdarzenie
        const double ppqNow = ppq + (double) i * ppqPerSample;
        const auto step = (int64_t) std::floor (ppqNow / bps + 1.0e-9);
        if (step != lastStep)
        {
            lastStep = step;
            const int64_t bar = (int64_t) std::floor ((double) step / (double) spb);
            const int inBar = (int) (step - bar * spb);
            const double remaining = ((double) (step + 1) * bps - ppqNow) / ppqPerSample;
            startEvent (midiForced > 0 ? midiForced : patternEvent (bar, inBar), remaining);
            currentStep.store (step);
        }
        while (nextMidi < midiStarts.size() && midiStarts[nextMidi].first <= i)
        {   // nuta MIDI: efekt od razu, do końca kroku
            const double remaining = ((double) (step + 1) * bps - ppqNow) / ppqPerSample;
            startEvent (midiStarts[nextMidi].second, juce::jmax (remaining, stepLenSamples * 0.5));
            ++nextMidi;
        }

        float in[2];
        for (int c = 0; c < numCh; ++c) { in[c] = buffer.getSample (c, i); ring[(size_t) c][(size_t) write] = in[c]; }

        // obwiednia zdarzenia: miękkie wejście/wyjście (bez trzasków)
        const double t = evT;
        float env = (float) juce::jmin (1.0, t / fade, (evLen - t) / fade);
        env = juce::jmax (0.0f, env);
        float wet[2] = { 0.0f, 0.0f };
        bool active = evType != Pass;

        switch (evType)
        {
            case Stutter:
            case Octave:
            {   // pętla ostatniego wycinka; Pitch Ramp podnosi/obniża kolejne powtórzenia, Octave = 2x szybciej
                const double prog = t / evLen;
                const double speed = (evType == Octave ? 2.0 : 1.0) * std::pow (2.0, ramp * prog / 12.0);
                const double posInSlice = std::fmod (evRead, sliceLen);
                const float sliceEnv = (float) juce::jlimit (0.0, 1.0, juce::jmin (posInSlice / (fade * 0.5), (sliceLen - posInSlice) / (fade * 0.5)));
                for (int c = 0; c < numCh; ++c) wet[c] = readRing (c, (double) evStart - sliceLen + posInSlice) * sliceEnv;
                evRead += speed;
                break;
            }
            case Reverse:
            {   // poprzedni krok od tyłu
                const double len = juce::jmin (evLen, (double) ringSize * 0.4);
                for (int c = 0; c < numCh; ++c) wet[c] = readRing (c, (double) evStart - 1.0 - std::fmod (t, len));
                break;
            }
            case TapeStop:
            {   // zwalnianie taśmy do zera
                const double prog = juce::jmin (1.0, t / evLen);
                const double speed = std::pow (1.0 - prog, 1.6);
                for (int c = 0; c < numCh; ++c) wet[c] = readRing (c, (double) evStart + evRead);
                evRead += speed;
                break;
            }
            case HalfSpeed:
            {   // połowa prędkości = oktawa niżej, "przeciągnięty" głos
                for (int c = 0; c < numCh; ++c) wet[c] = readRing (c, (double) evStart + evRead);
                evRead += 0.5;
                break;
            }
            case Gate:
                wet[0] = wet[1] = 0.0f;
                break;
            default:
                active = false;
                break;
        }

        const float wa = wetAmt.getNextValue();
        const float g = active ? env * mix * wa : 0.0f;
        for (int c = 0; c < numCh; ++c) buffer.setSample (c, i, in[c] + g * (wet[c] - in[c]));

        write = (write + 1) % ringSize;
        evT += 1.0;
    }
    if (numCh == 1 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, ns);

    freePpq = ppq + (double) ns * ppqPerSample;
}

void AIOChopProcessor::setParam (const juce::String& id, float value)
{
    if (auto* q = apvts.getParameter (id))
        q->setValueNotifyingHost (q->convertTo0to1 (value));
}

void AIOChopProcessor::newPattern()
{
    setParam ("seed", (float) juce::Random::getSystemRandom().nextInt (10000));
}

void AIOChopProcessor::applyPreset (int index)
{
    if (index < 0 || index >= (int) std::size (presets)) return;
    const auto& pr = presets[index];
    setParam ("rate", (float) pr.rate);
    setParam ("repeat", (float) pr.repeat);
    setParam ("pattern", (float) pr.pattern);
    setParam ("chaos", pr.chaos);
    setParam ("mix", pr.mix);
    setParam ("ramp", pr.ramp);
    setParam ("fade", pr.fade);
    for (int i = 0; i < numFx; ++i) setParam (fxIds[i], pr.w[i]);
}

void AIOChopProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void AIOChopProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* AIOChopProcessor::createEditor() { return new AIOChopEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AIOChopProcessor(); }
