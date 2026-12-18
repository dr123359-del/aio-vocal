#include "TuneProcessor.h"
#include "TuneEditor.h"

namespace
{
    const juce::StringArray keyNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const juce::StringArray scaleNames { "Major", "Minor", "Chromatic", "Harmonic Minor", "Minor Pentatonic", "Major Pentatonic" };
    constexpr int masks[6][12] = { { 1,0,1,0,1,1,0,1,0,1,0,1 }, { 1,0,1,1,0,1,0,1,1,0,1,0 }, { 1,1,1,1,1,1,1,1,1,1,1,1 },
                                   { 1,0,1,1,0,1,0,1,1,0,0,1 }, { 1,0,0,1,0,1,0,1,0,0,1,0 }, { 1,0,1,0,1,0,0,1,0,1,0,0 } };

    // profile tonacji Krumhansla-Kesslera
    constexpr float majorProfile[] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    constexpr float minorProfile[] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };

    constexpr double latencyFull = 0.045, latencyLow = 0.025;

    struct Preset
    {
        const char* name;
        float amount, speed, humanize, flex, formant, transpose, vibDepth, vibRate, mix;
    };
    const Preset presets[] = {
        { "Natural",                 0.80f, 0.45f, 0.50f, 0.45f,  0.0f,   0, 0.00f, 5.5f, 1.0f },
        { "Pop polish",              1.00f, 0.30f, 0.35f, 0.20f,  0.0f,   0, 0.00f, 5.5f, 1.0f },
        { "Hard tune (trap)",        1.00f, 0.00f, 0.00f, 0.00f,  0.0f,   0, 0.00f, 5.5f, 1.0f },
        { "Rage robot",              1.00f, 0.00f, 0.00f, 0.00f, -0.5f,   0, 0.00f, 5.5f, 1.0f },
        { "Digicore",                1.00f, 0.05f, 0.20f, 0.00f,  1.0f,   0, 0.00f, 5.5f, 1.0f },
        { "Hyperpop chipmunk",       1.00f, 0.00f, 0.00f, 0.00f,  3.0f,   4, 0.00f, 5.5f, 1.0f },
        { "Octave up (angel)",       1.00f, 0.05f, 0.10f, 0.00f,  1.5f,  12, 0.00f, 5.5f, 1.0f },
        { "Octave down (demon)",     1.00f, 0.05f, 0.10f, 0.00f, -3.0f, -12, 0.00f, 5.5f, 1.0f },
        { "Singer vibrato",          1.00f, 0.40f, 0.50f, 0.30f,  0.0f,   0, 0.45f, 5.5f, 1.0f },
        { "Subtle (50% blend)",      1.00f, 0.20f, 0.30f, 0.30f,  0.0f,   0, 0.00f, 5.5f, 0.5f },
    };
}

int AIOTuneProcessor::scaleMask (int scale, int pc) { return masks[juce::jlimit (0, 5, scale)][((pc % 12) + 12) % 12]; }

const juce::StringArray& AIOTuneProcessor::presetNames()
{
    static const juce::StringArray names = []
    {
        juce::StringArray n;
        for (auto& p : presets) n.add (p.name);
        return n;
    }();
    return names;
}

juce::AudioProcessorValueTreeState::ParameterLayout AIOTuneProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&] (const char* id, const char* name, float lo, float hi, float def, const char* unit = "", float step = 0.0f)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step), def,
                                                     AudioParameterFloatAttributes().withLabel (unit)));
    };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", keyNames, 9));        // A
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", scaleNames, 1));  // Minor
    f ("amount", "Amount", 0.0f, 1.0f, 1.0f);
    f ("speed", "Retune Speed", 0.0f, 1.0f, 0.1f);
    f ("humanize", "Humanize", 0.0f, 1.0f, 0.2f);
    f ("flex", "Flex-Tune", 0.0f, 1.0f, 0.0f);
    f ("formant", "Formant", -5.0f, 5.0f, 0.0f, "st", 0.1f);
    f ("transpose", "Transpose", -12.0f, 12.0f, 0.0f, "st", 1.0f);
    f ("vibDepth", "Vibrato", 0.0f, 1.0f, 0.0f);
    f ("vibRate", "Vibrato Rate", 3.0f, 8.0f, 5.5f, "Hz", 0.1f);
    f ("mix", "Mix", 0.0f, 1.0f, 1.0f);
    f ("outGain", "Output", -12.0f, 12.0f, 0.0f, "dB", 0.1f);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "lowLatency", 1 }, "Low Latency", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

AIOTuneProcessor::AIOTuneProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AIOTune", createLayout())
{
    for (auto& h : histIn) h.store (-1.0f);
    for (auto& h : histOut) h.store (-1.0f);
    apvts.addParameterListener ("lowLatency", this);
}

AIOTuneProcessor::~AIOTuneProcessor()
{
    apvts.removeParameterListener ("lowLatency", this);
    cancelPendingUpdate();
}

bool AIOTuneProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return l.getMainInputChannelSet() == out;
}

void AIOTuneProcessor::setupEngine()
{
    const bool low = apvts.getRawParameterValue ("lowLatency")->load() > 0.5f;
    psola.prepare (currentSr, low ? latencyLow : latencyFull);
    const int lat = psola.getLatency();
    for (auto& d : dryLine) d.assign ((size_t) lat + 1, 0.0f);
    dryWrite = 0;
    setLatencySamples (lat);
}

void AIOTuneProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSr = sampleRate;
    blockSize = samplesPerBlock;
    setupEngine();
    for (auto* s : { &mixAmt, &outGain, &wetAmt }) s->reset (sampleRate, 0.03);
    mixAmt.setCurrentAndTargetValue (apvts.getRawParameterValue ("mix")->load());
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("outGain")->load()));
    wetAmt.setCurrentAndTargetValue (apvts.getRawParameterValue ("bypass")->load() > 0.5f ? 0.0f : 1.0f);
    heldNotes.clearQuick();
    histCounter = 0;
}

void AIOTuneProcessor::parameterChanged (const juce::String&, float) { triggerAsyncUpdate(); }

void AIOTuneProcessor::handleAsyncUpdate()
{
    // zmiana opóźnienia: przebuduj silnik poza wątkiem audio i zgłoś nowe opóźnienie do hosta
    suspendProcessing (true);
    setupEngine();
    suspendProcessing (false);
}

void AIOTuneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (2, buffer.getNumChannels());
    const int ns = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, ns);
    if (numCh == 0) return;

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) heldNotes.addIfNotAlreadyThere (m.getNoteNumber());
        else if (m.isNoteOff()) heldNotes.removeFirstMatchingValue (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) heldNotes.clearQuick();
    }
    midiHeld.store (heldNotes.isEmpty() ? -1 : heldNotes.getLast());

    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    PsolaTuner::Settings s;
    s.amount = p ("amount");
    s.speed = p ("speed");
    s.humanize = p ("humanize");
    s.flex = p ("flex");
    s.formantSt = p ("formant");
    s.transposeSt = std::round (p ("transpose"));
    s.vibDepth = p ("vibDepth");
    s.vibRate = p ("vibRate");
    s.key = (int) p ("key");
    s.scale = (int) p ("scale");
    s.midiNote = heldNotes.isEmpty() ? -1 : heldNotes.getLast();
    s.collectHistogram = detecting.load();

    mixAmt.setTargetValue (p ("mix"));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (p ("outGain")));
    wetAmt.setTargetValue (p ("bypass") > 0.5f ? 0.0f : 1.0f);

    const int lat = (int) dryLine[0].size() - 1;
    const int histStep = juce::jmax (1, (int) (currentSr * 0.01));
    float peak = 0.0f;
    int64_t voicedCount = 0;

    for (int i = 0; i < ns; ++i)
    {
        float x[2];
        for (int c = 0; c < numCh; ++c) x[c] = buffer.getSample (c, i);
        float dry[2];
        for (int c = 0; c < numCh; ++c)
        {
            auto& d = dryLine[(size_t) c];
            d[(size_t) dryWrite] = x[c];
            dry[c] = d[(size_t) ((dryWrite + 1) % (lat + 1))];   // wejście opóźnione o latency
        }
        dryWrite = (dryWrite + 1) % (lat + 1);

        psola.process (x, numCh, s);

        const float wa = wetAmt.getNextValue();             // A/B: płynne przejście do sygnału bez zmian
        const float mix = mixAmt.getNextValue() * wa;
        const float g = 1.0f + wa * (outGain.getNextValue() - 1.0f);
        for (int c = 0; c < numCh; ++c)
        {
            const float y = (dry[c] + mix * (x[c] - dry[c])) * g;
            buffer.setSample (c, i, y);
            peak = juce::jmax (peak, std::abs (y));
        }

        const float dm = psola.getDetectedMidi();
        if (dm >= 0.0f) ++voicedCount;
        if (++histCounter >= histStep)
        {
            histCounter = 0;
            const int w = (histWrite.load (std::memory_order_relaxed) + 1) % historySize;
            histIn[(size_t) w].store (dm, std::memory_order_relaxed);
            histOut[(size_t) w].store (dm >= 0.0f ? dm + psola.getAppliedShift() : -1.0f, std::memory_order_relaxed);
            histWrite.store (w, std::memory_order_release);
        }
    }
    if (numCh == 1 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, ns);
    if (detecting.load()) detectVoiced += voicedCount;
    meterOut.store (juce::Decibels::gainToDecibels (peak, -100.0f));
}

void AIOTuneProcessor::startKeyDetection()
{
    psola.histogram().fill (0.0f);
    detectVoiced = 0;
    detecting = true;
}

void AIOTuneProcessor::finishKeyDetection()
{
    detecting = false;
    const auto h = psola.histogram();
    float total = 0.0f;
    for (auto v : h) total += v;
    if (total <= 0.0f) return;

    int bestKey = 0, bestMode = 1;
    float best = -1e9f;
    for (int k = 0; k < 12; ++k)
        for (int mode = 0; mode < 2; ++mode)
        {
            const float* prof = mode == 0 ? majorProfile : minorProfile;
            float mh = total / 12.0f, mp = 0;
            for (int i = 0; i < 12; ++i) mp += prof[i];
            mp /= 12.0f;
            float num = 0, dh = 0, dp = 0;
            for (int i = 0; i < 12; ++i)
            {
                const float a = h[(size_t) ((i + k) % 12)] - mh, b = prof[i] - mp;
                num += a * b; dh += a * a; dp += b * b;
            }
            const float corr = num / std::sqrt (dh * dp + 1e-12f);
            if (corr > best) { best = corr; bestKey = k; bestMode = mode; }
        }
    setParam ("key", (float) bestKey);
    setParam ("scale", (float) bestMode);
}

void AIOTuneProcessor::setParam (const char* id, float value)
{
    if (auto* q = apvts.getParameter (id))
        q->setValueNotifyingHost (q->convertTo0to1 (value));
}

void AIOTuneProcessor::applyPreset (int index)
{
    if (index < 0 || index >= (int) std::size (presets)) return;
    const auto& pr = presets[index];
    setParam ("amount", pr.amount);
    setParam ("speed", pr.speed);
    setParam ("humanize", pr.humanize);
    setParam ("flex", pr.flex);
    setParam ("formant", pr.formant);
    setParam ("transpose", pr.transpose);
    setParam ("vibDepth", pr.vibDepth);
    setParam ("vibRate", pr.vibRate);
    setParam ("mix", pr.mix);
}

void AIOTuneProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void AIOTuneProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* AIOTuneProcessor::createEditor() { return new AIOTuneEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AIOTuneProcessor(); }
