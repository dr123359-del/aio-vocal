#include "ShapeProcessor.h"
#include "ShapeEditor.h"

namespace
{
    const juce::StringArray rateNames { "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars" };
    constexpr double rateBeats[] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0 };
    const char* const laneIds[] = { "time", "vol", "filt", "pan" };
    using P = juce::Point<float>;
    using Curve = AIOShapeProcessor::Curve;

    Curve flat (float y) { return { { 0, y }, { 1, y } }; }

    Curve steps (const std::vector<int>& pattern, float gateLen)
    {   // bramka: n kroków, 1 = otwarty przez gateLen kroku
        Curve c;
        const float n = (float) pattern.size();
        for (size_t i = 0; i < pattern.size(); ++i)
        {
            const float x0 = (float) i / n, x1 = ((float) i + gateLen) / n, x2 = (float) (i + 1) / n;
            const float on = pattern[i] ? 1.0f : 0.0f;
            c.push_back ({ x0, on });
            c.push_back ({ x1, on });
            c.push_back ({ x1, 0.0f });
            c.push_back ({ x2, 0.0f });
        }
        return c;
    }

    Curve tapeStop (float from)
    {   // stała prędkość do "from", potem zwalnianie do zera (opóźnienie = u^2/2 * długość)
        Curve c { { 0, 0 } };
        if (from > 0) c.push_back ({ from, 0 });
        const float len = 1.0f - from;
        for (int k = 1; k <= 12; ++k)
        {
            const float u = (float) k / 12.0f;
            c.push_back ({ from + u * len, 0.5f * u * u * len });
        }
        return c;
    }

    struct LanePreset { int shape; bool on; int rate; float depth; };
    struct Preset
    {
        const char* name;
        LanePreset lanes[4];
        int filtType; float reso;
    };
    // kształty: indeksy z laneShapeNames
    const Preset presets[] = {
        { "Init",                { { 0, false, 4, 1.0f }, { 0, false, 2, 1.0f }, { 0, false, 3, 1.0f }, { 0, false, 2, 1.0f } }, 0, 0.3f },
        { "Half-time",           { { 1, true, 4, 1.0f }, { 0, false, 2, 1.0f }, { 0, false, 3, 1.0f }, { 0, false, 2, 1.0f } }, 0, 0.3f },
        { "Half-time last beat", { { 2, true, 4, 1.0f }, { 0, false, 2, 1.0f }, { 0, false, 3, 1.0f }, { 0, false, 2, 1.0f } }, 0, 0.3f },
        { "Tape stop (end of bar)", { { 4, true, 4, 1.0f }, { 0, false, 2, 1.0f }, { 0, false, 3, 1.0f }, { 0, false, 2, 1.0f } }, 0, 0.3f },
        { "Scratch",             { { 5, true, 3, 1.0f }, { 0, false, 2, 1.0f }, { 0, false, 3, 1.0f }, { 0, false, 2, 1.0f } }, 0, 0.3f },
        { "Reverse half",        { { 6, true, 3, 1.0f }, { 0, false, 2, 1.0f }, { 0, false, 3, 1.0f }, { 0, false, 2, 1.0f } }, 0, 0.3f },
        { "Stutter",             { { 7, true, 2, 1.0f }, { 0, false, 2, 1.0f }, { 0, false, 3, 1.0f }, { 0, false, 2, 1.0f } }, 0, 0.3f },
        { "Sidechain pump",      { { 0, false, 4, 1.0f }, { 1, true, 2, 0.85f }, { 0, false, 3, 1.0f }, { 0, false, 2, 1.0f } }, 0, 0.3f },
        { "Trance gate",         { { 0, false, 4, 1.0f }, { 3, true, 4, 1.0f }, { 0, false, 3, 1.0f }, { 0, false, 2, 1.0f } }, 0, 0.3f },
        { "Wobble filter",       { { 0, false, 4, 1.0f }, { 0, false, 2, 1.0f }, { 2, true, 3, 1.0f }, { 0, false, 2, 1.0f } }, 0, 0.65f },
        { "Filter sweep up",     { { 0, false, 4, 1.0f }, { 0, false, 2, 1.0f }, { 1, true, 5, 1.0f }, { 0, false, 2, 1.0f } }, 0, 0.45f },
        { "Ping-pong gate",      { { 0, false, 4, 1.0f }, { 2, true, 2, 0.8f }, { 0, false, 3, 1.0f }, { 1, true, 2, 0.8f } }, 0, 0.3f },
        { "Lo-fi half-time",     { { 1, true, 4, 1.0f }, { 1, true, 2, 0.4f }, { 3, true, 3, 0.7f }, { 2, true, 4, 0.4f } }, 0, 0.35f },
    };
}

const char* AIOShapeProcessor::laneId (int lane) { return laneIds[juce::jlimit (0, 3, lane)]; }

const juce::StringArray& AIOShapeProcessor::laneShapeNames (int lane)
{
    static const juce::StringArray names[4] = {
        { "Off", "Half speed", "Half speed (last beat)", "Tape stop", "Tape stop (end)", "Scratch", "Reverse half", "Stutter 1/16" },
        { "Off", "Sidechain pump", "Gate 1/16", "Trance gate", "Fade in", "Fade out" },
        { "Off", "Sweep up", "Wobble", "Dip", "Sweep down" },
        { "Center", "Ping-pong", "Auto pan" },
    };
    return names[juce::jlimit (0, 3, lane)];
}

AIOShapeProcessor::Curve AIOShapeProcessor::laneShape (int lane, int i)
{
    switch (lane)
    {
        case Time:
            switch (i)
            {
                case 1: return { { 0, 0 }, { 1, 0.5f } };
                case 2: return { { 0, 0 }, { 0.75f, 0 }, { 1, 0.125f } };
                case 3: return tapeStop (0.0f);
                case 4: return tapeStop (0.75f);
                case 5: return { { 0, 0 }, { 0.125f, 0.15f }, { 0.25f, 0 }, { 0.375f, 0.15f }, { 0.5f, 0 }, { 0.625f, 0.15f }, { 0.75f, 0 }, { 0.875f, 0.15f }, { 1, 0 } };
                case 6: return { { 0, 0 }, { 0.5f, 1.0f }, { 0.5f, 0 }, { 1, 0 } };
                case 7: return { { 0, 0 }, { 0.25f, 0 }, { 0.25f, 0.25f }, { 0.5f, 0.25f }, { 0.5f, 0.5f }, { 0.75f, 0.5f }, { 0.75f, 0.75f }, { 1, 0.75f } };
                default: return flat (0.0f);
            }
        case Volume:
            switch (i)
            {
                case 1: return { { 0, 0 }, { 0.12f, 0.55f }, { 0.35f, 0.92f }, { 1, 1 } };
                case 2: return steps ({ 1, 1, 1, 1 }, 0.5f);
                case 3: return steps ({ 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1 }, 0.8f);
                case 4: return { { 0, 0 }, { 1, 1 } };
                case 5: return { { 0, 1 }, { 1, 0 } };
                default: return flat (1.0f);
            }
        case Filter:
            switch (i)
            {
                case 1: return { { 0, 0.15f }, { 1, 1 } };
                case 2: return { { 0, 0.2f }, { 0.25f, 0.8f }, { 0.5f, 0.2f }, { 0.75f, 0.8f }, { 1, 0.2f } };
                case 3: return { { 0, 1 }, { 0.5f, 0.35f }, { 1, 1 } };
                case 4: return { { 0, 1 }, { 1, 0.15f } };
                default: return flat (1.0f);
            }
        case Pan:
            switch (i)
            {
                case 1: return { { 0, 0 }, { 0.5f, 0 }, { 0.5f, 1 }, { 1, 1 } };
                case 2: return { { 0, 0.5f }, { 0.25f, 1 }, { 0.5f, 0.5f }, { 0.75f, 0 }, { 1, 0.5f } };
                default: return flat (0.5f);
            }
        default: return flat (0.0f);
    }
}

const juce::StringArray& AIOShapeProcessor::presetNames()
{
    static const juce::StringArray n = [] { juce::StringArray a; for (auto& p : presets) a.add (p.name); return a; }();
    return n;
}

juce::AudioProcessorValueTreeState::ParameterLayout AIOShapeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&] (const String& id, const String& name, float lo, float hi, float def, const char* unit = "")
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi), def,
                                                     AudioParameterFloatAttributes().withLabel (unit)));
    };
    const char* names[] = { "Time", "Volume", "Filter", "Pan" };
    const int defRate[] = { 4, 2, 3, 2 };
    for (int i = 0; i < numLanes; ++i)
    {
        const String id (laneIds[i]);
        l.add (std::make_unique<AudioParameterBool> (ParameterID { id + "On", 1 }, String (names[i]) + " On", i == Volume));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { id + "Rate", 1 }, String (names[i]) + " Rate", rateNames, defRate[i]));
        f (id + "Depth", String (names[i]) + " Depth", 0.0f, 1.0f, i == Volume ? 0.85f : 1.0f);
    }
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "filtType", 1 }, "Filter Type", StringArray { "Low-pass", "High-pass", "Band-pass" }, 0));
    f ("filtReso", "Resonance", 0.0f, 1.0f, 0.3f);
    f ("mix", "Mix", 0.0f, 1.0f, 1.0f);
    f ("outGain", "Output", -12.0f, 12.0f, 0.0f, "dB");
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

AIOShapeProcessor::AIOShapeProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AIOShape", createLayout())
{
    for (int i = 0; i < numLanes; ++i)
        setCurve (i, laneShape (i, i == Volume ? 1 : 0));
}

bool AIOShapeProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return l.getMainInputChannelSet() == out;
}

void AIOShapeProcessor::setCurve (int lane, const Curve& c)
{
    if (c.size() < 2) return;
    curves[(size_t) lane] = c;
    juce::String s;
    for (auto& p : c) s << juce::String (p.x, 4) << "," << juce::String (p.y, 4) << ";";
    apvts.state.setProperty ("curve" + juce::String (lane), s, nullptr);
    publish (lane);
}

void AIOShapeProcessor::publish (int lane)
{
    const auto& c = curves[(size_t) lane];
    const int target = 1 - activePts[(size_t) lane].load();
    auto& d = audioPts[(size_t) lane][(size_t) target];
    d.n = (int) juce::jmin ((size_t) maxPoints, c.size());
    for (int i = 0; i < d.n; ++i) d.pts[(size_t) i] = c[(size_t) i];
    activePts[(size_t) lane].store (target);
}

// wartość krzywej: odcinki liniowe, pionowy skok (dwa punkty o tym samym x) jest dokładny
float AIOShapeProcessor::lookup (int lane, double phase)
{
    const auto& d = audioPts[(size_t) lane][(size_t) activePts[(size_t) lane].load (std::memory_order_acquire)];
    if (d.n < 2) return 0.0f;
    const float x = (float) phase;
    int& seg = segCache[(size_t) lane];
    if (seg >= d.n - 1 || x < d.pts[(size_t) seg].x) seg = 0;
    while (seg + 2 < d.n && d.pts[(size_t) seg + 1].x <= x) ++seg;
    const auto a = d.pts[(size_t) seg], b = d.pts[(size_t) seg + 1];
    const float w = b.x - a.x;
    const float u = w > 1.0e-6f ? juce::jlimit (0.0f, 1.0f, (x - a.x) / w) : 1.0f;
    return juce::jlimit (0.0f, 1.0f, a.y + u * (b.y - a.y));
}

double AIOShapeProcessor::laneBeats (int lane) const
{
    return rateBeats[juce::jlimit (0, 6, (int) apvts.getRawParameterValue (juce::String (laneIds[lane]) + "Rate")->load())];
}

double AIOShapeProcessor::lanePhase (int lane) const
{
    const double b = laneBeats (lane);
    const double ph = std::fmod (ppqNow.load() / b, 1.0);
    return ph < 0 ? ph + 1.0 : ph;
}

void AIOShapeProcessor::prepareToPlay (double sampleRate, int)
{
    currentSr = sampleRate;
    ringSize = (int) (sampleRate * 17.0);   // 4 takty przy 60 BPM
    for (auto& r : ring) r.assign ((size_t) ringSize, 0.0f);
    write = 0;
    prevDelay = oldDelay = 0.0;
    xfadeLeft = 0;
    xfadeLen = (int) (sampleRate * 0.006);
    volSm = 1.0f; panSm = 0.0f; cutSm = 1.0f;
    for (int c = 0; c < 2; ++c) svfIc1[c] = svfIc2[c] = 0.0f;
    coefCounter = 0;
    freePpq = 0.0;
    for (auto* s : { &wetAmt, &mixAmt, &outGain }) s->reset (sampleRate, 0.03);
    wetAmt.setCurrentAndTargetValue (apvts.getRawParameterValue ("bypass")->load() > 0.5f ? 0.0f : 1.0f);
    mixAmt.setCurrentAndTargetValue (apvts.getRawParameterValue ("mix")->load());
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("outGain")->load()));
    setLatencySamples (0);
}

void AIOShapeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int ns = buffer.getNumSamples();
    const int numCh = juce::jmin (2, buffer.getNumChannels());
    if (numCh == 0) return;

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
    const double ppqPerSample = bpm / 60.0 / currentSr;

    auto p = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    bool on[numLanes];
    double beats[numLanes];
    float depth[numLanes];
    for (int i = 0; i < numLanes; ++i)
    {
        const juce::String id (laneIds[i]);
        on[i] = p (id + "On") > 0.5f;
        beats[i] = laneBeats (i);
        depth[i] = p (id + "Depth");
    }
    const int filtType = (int) p ("filtType");
    svfK = 2.0f - 1.9f * p ("filtReso");   // 2 = brak rezonansu, 0.1 = mocny
    wetAmt.setTargetValue (p ("bypass") > 0.5f ? 0.0f : 1.0f);
    mixAmt.setTargetValue (p ("mix"));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (p ("outGain")));
    const float smooth = 1.0f - std::exp (-1.0f / (0.0015f * (float) currentSr));

    auto readRing = [this] (int ch, double delay)
    {
        double pos = (double) write - delay;
        while (pos < 0) pos += ringSize;
        const int i0 = (int) pos % ringSize;
        const float fr = (float) (pos - std::floor (pos));
        const auto& r = ring[(size_t) ch];
        return r[(size_t) i0] + fr * (r[(size_t) ((i0 + 1) % ringSize)] - r[(size_t) i0]);
    };

    for (int i = 0; i < ns; ++i)
    {
        const double q = ppq + (double) i * ppqPerSample;
        float in[2], x[2];
        for (int c = 0; c < numCh; ++c) { in[c] = buffer.getSample (c, i); ring[(size_t) c][(size_t) write] = in[c]; x[c] = in[c]; }

        // TIME: odczyt z przeszłości, opóźnienie z krzywej (skoki -> krótki crossfade)
        if (on[Time])
        {
            const double cycle = beats[Time] / ppqPerSample;
            const double ph = std::fmod (q / beats[Time], 1.0);
            const double d = juce::jlimit (0.0, (double) ringSize - 4.0, (double) lookup (Time, ph < 0 ? ph + 1 : ph) * depth[Time] * cycle);
            if (std::abs (d - prevDelay) > 48.0)
            {
                oldDelay = prevDelay;
                xfadeLeft = xfadeLen;
            }
            prevDelay = d;
            for (int c = 0; c < numCh; ++c)
            {
                float y = readRing (c, d);
                if (xfadeLeft > 0)
                {
                    const float w = (float) xfadeLeft / (float) xfadeLen;
                    y = y * (1.0f - w) + readRing (c, oldDelay) * w;
                }
                x[c] = y;
            }
            if (xfadeLeft > 0) --xfadeLeft;
        }
        else if (prevDelay != 0.0)
        {   // wyłączenie TIME: płynny powrót
            oldDelay = prevDelay; prevDelay = 0.0; xfadeLeft = xfadeLen;
        }

        // FILTER: SVF (Cytomic), odcięcie z krzywej w skali logarytmicznej
        if (on[Filter])
        {
            const double ph = std::fmod (q / beats[Filter], 1.0);
            const float y = lookup (Filter, ph < 0 ? ph + 1 : ph);
            const float open = filtType == 0 ? 1.0f : (filtType == 1 ? 0.0f : 0.6f);
            const float target = open + depth[Filter] * (y - open);
            cutSm += smooth * (target - cutSm);
            if (--coefCounter <= 0)
            {
                coefCounter = 8;
                const float fc = juce::jmin (20.0f * std::pow (1000.0f, cutSm), (float) currentSr * 0.45f);
                svfG = std::tan (juce::MathConstants<float>::pi * fc / (float) currentSr);
            }
            const float a1 = 1.0f / (1.0f + svfG * (svfG + svfK)), a2 = svfG * a1, a3 = svfG * a2;
            for (int c = 0; c < numCh; ++c)
            {
                const float v3 = x[c] - svfIc2[c];
                const float v1 = a1 * svfIc1[c] + a2 * v3;
                const float v2 = svfIc2[c] + a2 * svfIc1[c] + a3 * v3;
                svfIc1[c] = 2.0f * v1 - svfIc1[c];
                svfIc2[c] = 2.0f * v2 - svfIc2[c];
                x[c] = filtType == 0 ? v2 : (filtType == 1 ? x[c] - svfK * v1 - v2 : v1 * svfK);
            }
        }

        // VOLUME
        if (on[Volume])
        {
            const double ph = std::fmod (q / beats[Volume], 1.0);
            const float target = 1.0f - depth[Volume] * (1.0f - lookup (Volume, ph < 0 ? ph + 1 : ph));
            volSm += smooth * (target - volSm);
        }
        else volSm += smooth * (1.0f - volSm);
        for (int c = 0; c < numCh; ++c) x[c] *= volSm;

        // PAN (balans)
        if (on[Pan])
        {
            const double ph = std::fmod (q / beats[Pan], 1.0);
            const float target = (lookup (Pan, ph < 0 ? ph + 1 : ph) - 0.5f) * 2.0f * depth[Pan];
            panSm += smooth * (target - panSm);
        }
        else panSm += smooth * (0.0f - panSm);
        if (numCh == 2)
        {
            x[0] *= panSm > 0.0f ? 1.0f - panSm : 1.0f;
            x[1] *= panSm < 0.0f ? 1.0f + panSm : 1.0f;
        }

        const float wa = wetAmt.getNextValue();
        const float mix = mixAmt.getNextValue() * wa;
        const float g = 1.0f + wa * (outGain.getNextValue() - 1.0f);
        for (int c = 0; c < numCh; ++c) buffer.setSample (c, i, (in[c] + mix * (x[c] - in[c])) * g);

        write = (write + 1) % ringSize;
    }
    if (numCh == 1 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, ns);
    freePpq = ppq + (double) ns * ppqPerSample;
    ppqNow.store (freePpq);
}

void AIOShapeProcessor::setParam (const juce::String& id, float value)
{
    if (auto* q = apvts.getParameter (id))
        q->setValueNotifyingHost (q->convertTo0to1 (value));
}

void AIOShapeProcessor::applyPreset (int index)
{
    if (index < 0 || index >= (int) std::size (presets)) return;
    const auto& pr = presets[index];
    for (int i = 0; i < numLanes; ++i)
    {
        const juce::String id (laneIds[i]);
        setCurve (i, laneShape (i, pr.lanes[i].shape));
        setParam (id + "On", pr.lanes[i].on ? 1.0f : 0.0f);
        setParam (id + "Rate", (float) pr.lanes[i].rate);
        setParam (id + "Depth", pr.lanes[i].depth);
    }
    setParam ("filtType", (float) pr.filtType);
    setParam ("filtReso", pr.reso);
}

void AIOShapeProcessor::loadCurvesFromState()
{
    for (int i = 0; i < numLanes; ++i)
    {
        const auto s = apvts.state.getProperty ("curve" + juce::String (i)).toString();
        if (s.isEmpty()) continue;
        Curve c;
        for (auto& pt : juce::StringArray::fromTokens (s, ";", ""))
            if (pt.contains (","))
                c.push_back ({ juce::jlimit (0.0f, 1.0f, pt.upToFirstOccurrenceOf (",", false, false).getFloatValue()),
                               juce::jlimit (0.0f, 1.0f, pt.fromFirstOccurrenceOf (",", false, false).getFloatValue()) });
        if (c.size() >= 2) setCurve (i, c);
    }
}

void AIOShapeProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void AIOShapeProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            loadCurvesFromState();
        }
}

juce::AudioProcessorEditor* AIOShapeProcessor::createEditor() { return new AIOShapeEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AIOShapeProcessor(); }
