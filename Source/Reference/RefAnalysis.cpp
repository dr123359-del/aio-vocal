#include "RefAnalysis.h"

namespace ref
{
namespace
{
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        float process (float x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return (float) y;
        }
    };

    // filtry K (BS.1770) dla dowolnej częstotliwości próbkowania
    void kWeighting (double sr, Biquad& shelf, Biquad& hp)
    {
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (juce::MathConstants<double>::pi * f0 / sr);
            const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            shelf.b0 = (Vh + Vb * K / Q + K * K) / a0;
            shelf.b1 = 2.0 * (K * K - Vh) / a0;
            shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
            shelf.a1 = 2.0 * (K * K - 1.0) / a0;
            shelf.a2 = (1.0 - K / Q + K * K) / a0;
        }
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K = std::tan (juce::MathConstants<double>::pi * f0 / sr);
            const double a0 = 1.0 + K / Q + K * K;
            hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
            hp.a1 = 2.0 * (K * K - 1.0) / a0;
            hp.a2 = (1.0 - K / Q + K * K) / a0;
        }
    }

    constexpr float majorProfile[] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    constexpr float minorProfile[] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };

    float toDb (double power) { return (float) (10.0 * std::log10 (power + 1.0e-20)); }
}

float spectrumFreq (int point) { return 20.0f * std::pow (1000.0f, (float) point / (float) (spectrumPoints - 1)); }

juce::String keyName (int key, int mode)
{
    static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (key < 0) return "?";
    return juce::String (names[key % 12]) + (mode == 0 ? " major" : " minor");
}

Result analyseBuffer (const juce::AudioBuffer<float>& audio, double sr, std::atomic<float>* progress, std::atomic<bool>* cancel)
{
    Result r;
    r.sampleRate = sr;
    const int n = audio.getNumSamples();
    const int chs = juce::jmin (2, audio.getNumChannels());
    r.seconds = (double) n / sr;
    r.stereo = chs == 2;
    if (n < (int) (sr * 2.0)) { r.error = "File too short (needs at least 2 seconds)."; return r; }
    auto setProgress = [&] (float v) { if (progress) progress->store (v); };
    auto cancelled = [&] { return cancel != nullptr && cancel->load(); };
    const float* L = audio.getReadPointer (0);
    const float* R = audio.getReadPointer (chs > 1 ? 1 : 0);

    // ---------- 1. głośność: K-weighting, bloki 400 ms (krok 100 ms), bramki -70 / -10 ----------
    {
        Biquad sh[2], hp[2];
        for (int c = 0; c < 2; ++c) kWeighting (sr, sh[c], hp[c]);
        const int step = (int) (sr * 0.1);
        std::vector<double> sub;   // średni kwadrat na każde 100 ms (suma kanałów)
        sub.reserve ((size_t) (n / step + 1));
        double acc = 0.0; int cnt = 0;
        for (int i = 0; i < n; ++i)
        {
            double s = 0.0;
            for (int c = 0; c < chs; ++c)
            {
                const float y = hp[c].process (sh[c].process ((c == 0 ? L : R)[i]));
                s += (double) y * y;
            }
            if (chs == 1) s *= 1.0;   // mono: jeden kanał (wg normy)
            acc += s;
            if (++cnt == step) { sub.push_back (acc / step); acc = 0.0; cnt = 0; }
        }
        auto loud = [] (double ms) { return -0.691 + 10.0 * std::log10 (ms + 1.0e-20); };
        std::vector<double> blocks;   // 400 ms
        for (size_t i = 3; i < sub.size(); ++i) blocks.push_back ((sub[i] + sub[i - 1] + sub[i - 2] + sub[i - 3]) * 0.25);
        double sumAbs = 0.0; int nAbs = 0;
        for (auto b : blocks) if (loud (b) > -70.0) { sumAbs += b; ++nAbs; }
        if (nAbs > 0)
        {
            const double relGate = loud (sumAbs / nAbs) - 10.0;
            double sumRel = 0.0; int nRel = 0;
            for (auto b : blocks) if (loud (b) > -70.0 && loud (b) > relGate) { sumRel += b; ++nRel; }
            r.lufs = (float) loud (nRel > 0 ? sumRel / nRel : sumAbs / nAbs);
        }
        // short-term (3 s) max i zakres głośności (LRA: 10..95 percentyl, bramka -20 LU)
        std::vector<float> st;
        for (size_t i = 29; i < sub.size(); ++i)
        {
            double s = 0.0;
            for (size_t k = i - 29; k <= i; ++k) s += sub[k];
            st.push_back ((float) loud (s / 30.0));
        }
        if (! st.empty())
        {
            r.shortTermMax = *std::max_element (st.begin(), st.end());
            std::vector<float> gated;
            for (auto v : st) if (v > -70.0f && v > r.lufs - 20.0f) gated.push_back (v);
            if (gated.size() > 4)
            {
                std::sort (gated.begin(), gated.end());
                r.lra = gated[(size_t) (gated.size() * 0.95) - 1] - gated[(size_t) (gated.size() * 0.10)];
            }
        }
    }
    setProgress (0.2f);
    if (cancelled()) return r;

    // ---------- 2. true peak: nadpróbkowanie x4 (FIR sinc z oknem) ----------
    {
        constexpr int taps = 12, os = 4;
        float h[os][taps];
        for (int ph = 0; ph < os; ++ph)
            for (int k = 0; k < taps; ++k)
            {
                const double t = (double) (k - taps / 2) + (double) ph / os;
                const double sinc = std::abs (t) < 1e-9 ? 1.0 : std::sin (juce::MathConstants<double>::pi * t) / (juce::MathConstants<double>::pi * t);
                const double w = 0.5 + 0.5 * std::cos (juce::MathConstants<double>::pi * t / (taps / 2 + 1));
                h[ph][k] = (float) (sinc * w);
            }
        float peak = 0.0f;
        for (int c = 0; c < chs; ++c)
        {
            const float* x = c == 0 ? L : R;
            for (int i = taps; i < n; ++i)
            {
                peak = juce::jmax (peak, std::abs (x[i]));
                for (int ph = 1; ph < os; ++ph)
                {
                    float y = 0.0f;
                    for (int k = 0; k < taps; ++k) y += h[ph][k] * x[i - k];
                    peak = juce::jmax (peak, std::abs (y));
                }
            }
        }
        r.truePeak = juce::Decibels::gainToDecibels (peak, -100.0f);
        r.plr = r.truePeak - r.lufs;
    }
    setProgress (0.4f);
    if (cancelled()) return r;

    // ---------- 3. widmo, pasma, stereo, chroma (FFT 8192) ----------
    {
        constexpr int order = 13, N = 1 << order, hop = N / 2;
        juce::dsp::FFT fft (order);
        std::vector<float> win ((size_t) N), bufM ((size_t) N * 2), bufS ((size_t) N * 2);
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N);
        std::vector<double> powM ((size_t) N / 2 + 1, 0.0), powS ((size_t) N / 2 + 1, 0.0);
        std::array<double, 12> chroma {};
        int frames = 0;
        double sumLR = 0.0, sumLL = 0.0, sumRR = 0.0;
        for (int i = 0; i < n; ++i) { sumLR += (double) L[i] * R[i]; sumLL += (double) L[i] * L[i]; sumRR += (double) R[i] * R[i]; }
        r.correlation = (float) (sumLR / std::sqrt (sumLL * sumRR + 1.0e-20));

        const int totalFrames = juce::jmax (1, (n - N) / hop);
        for (int start = 0, f = 0; start + N <= n; start += hop, ++f)
        {
            double e = 0.0;
            for (int i = 0; i < N; ++i)
            {
                const float m = 0.5f * (L[start + i] + R[start + i]), s = 0.5f * (L[start + i] - R[start + i]);
                bufM[(size_t) i] = m * win[(size_t) i];
                bufS[(size_t) i] = s * win[(size_t) i];
                e += (double) m * m;
            }
            if (e / N < 1.0e-7) continue;   // cisza (< -70 dBFS) nie liczy się do średniej
            fft.performFrequencyOnlyForwardTransform (bufM.data());
            fft.performFrequencyOnlyForwardTransform (bufS.data());
            std::array<double, 12> frameChroma {};
            for (int k = 1; k <= N / 2; ++k)
            {
                const double pm = (double) bufM[(size_t) k] * bufM[(size_t) k], ps = (double) bufS[(size_t) k] * bufS[(size_t) k];
                powM[(size_t) k] += pm;
                powS[(size_t) k] += ps;
                const double fHz = (double) k * sr / N;
                if (fHz > 110.0 && fHz < 2000.0)   // bez stopy i subu
                {
                    const double midi = 69.0 + 12.0 * std::log2 (fHz / 440.0);
                    const int pc = (((int) std::lround (midi)) % 12 + 12) % 12;
                    frameChroma[(size_t) pc] += std::sqrt (pm);
                }
            }
            double fc = 0.0;
            for (auto v : frameChroma) fc += v;
            if (fc > 0) for (int c = 0; c < 12; ++c) chroma[(size_t) c] += frameChroma[(size_t) c] / fc;   // każda ramka z tą samą wagą
            ++frames;
            if ((f & 15) == 0) setProgress (0.4f + 0.4f * (float) f / (float) totalFrames);
            if (cancelled()) return r;
        }
        if (frames == 0) { r.error = "The file is silent."; return r; }

        // pasma: poziom względem środka pasma 200 Hz - 6 kHz (zakres wokalu) - porównanie jak "na słuch"
        auto bandPower = [&] (const std::vector<double>& p, float lo, float hi)
        {
            double s = 0.0;
            for (int k = 1; k <= N / 2; ++k) { const double fHz = (double) k * sr / N; if (fHz >= lo && fHz < hi) s += p[(size_t) k]; }
            return s;
        };
        const double total = bandPower (powM, 200.0f, 6000.0f);
        for (int b = 0; b < numBands; ++b) r.bands[(size_t) b] = toDb (bandPower (powM, bandEdges[b], bandEdges[b + 1]) / total);
        if (r.stereo)
        {
            r.widthLow = toDb (bandPower (powS, 20.0f, 150.0f) / (bandPower (powM, 20.0f, 150.0f) + 1.0e-20));
            r.widthMid = toDb (bandPower (powS, 150.0f, 2000.0f) / (bandPower (powM, 150.0f, 2000.0f) + 1.0e-20));
            r.widthHigh = toDb (bandPower (powS, 2000.0f, 20000.0f) / (bandPower (powM, 2000.0f, 20000.0f) + 1.0e-20));
        }

        // krzywa widma wygładzona 1/6 oktawy, nachylenie +3 dB/okt (różowy szum = płasko), średnia 0 dB
        double mean = 0.0; int meanN = 0;
        for (int pnt = 0; pnt < spectrumPoints; ++pnt)
        {
            const float fc = spectrumFreq (pnt);
            const float lo = fc * std::pow (2.0f, -1.0f / 12.0f), hi = fc * std::pow (2.0f, 1.0f / 12.0f);
            double s = 0.0; int cnt = 0;
            for (int k = juce::jmax (1, (int) std::floor (lo * N / sr)); k <= juce::jmin (N / 2, (int) std::ceil (hi * N / sr)); ++k) { s += powM[(size_t) k]; ++cnt; }
            const float db = toDb (s / juce::jmax (1, cnt) / frames) + 3.0f * std::log2 (fc / 1000.0f);
            r.spectrum[(size_t) pnt] = db;
            if (fc > 200.0f && fc < 6000.0f) { mean += db; ++meanN; }
        }
        for (auto& v : r.spectrum) v -= (float) (mean / juce::jmax (1, meanN));

        // tonacja
        float best = -1e9f, second = -1e9f;
        double ch = 0.0;
        for (auto v : chroma) ch += v;
        for (int k = 0; k < 12; ++k)
            for (int md = 0; md < 2; ++md)
            {
                const float* prof = md == 0 ? majorProfile : minorProfile;
                float mh = (float) (ch / 12.0), mp = 0;
                for (int i = 0; i < 12; ++i) mp += prof[i];
                mp /= 12.0f;
                float num = 0, dh = 0, dp = 0;
                for (int i = 0; i < 12; ++i)
                {
                    const float a = (float) chroma[(size_t) ((i + k) % 12)] - mh, b = prof[i] - mp;
                    num += a * b; dh += a * a; dp += b * b;
                }
                const float corr = num / std::sqrt (dh * dp + 1e-12f);
                if (corr > best) { second = best; best = corr; r.key = k; r.mode = md; }
                else if (corr > second) second = corr;
            }
        r.keyConfidence = juce::jlimit (0.0f, 1.0f, best);
    }
    setProgress (0.8f);
    if (cancelled()) return r;

    // ---------- 4. tempo: strumień widmowy (FFT 1024, krok 512) + autokorelacja ----------
    {
        constexpr int order = 10, N = 1 << order, hop = N / 2;
        juce::dsp::FFT fft (order);
        std::vector<float> buf ((size_t) N * 2), prev ((size_t) N / 2 + 1, 0.0f), win ((size_t) N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N);
        std::vector<float> onset;
        for (int start = 0; start + N <= n; start += hop)
        {
            for (int i = 0; i < N; ++i) buf[(size_t) i] = 0.5f * (L[start + i] + R[start + i]) * win[(size_t) i];
            fft.performFrequencyOnlyForwardTransform (buf.data());
            float flux = 0.0f;
            for (int k = 1; k <= N / 2; ++k)
            {
                const float m = std::log1p (100.0f * buf[(size_t) k]);
                flux += juce::jmax (0.0f, m - prev[(size_t) k]);
                prev[(size_t) k] = m;
            }
            onset.push_back (flux);
        }
        // usunięcie trendu (średnia ruchoma ~0.5 s)
        const double fps = sr / hop;
        const int w = (int) (fps * 0.5);
        std::vector<float> o (onset.size(), 0.0f);
        double run = 0.0;
        for (size_t i = 0; i < onset.size(); ++i)
        {
            run += onset[i];
            if (i >= (size_t) w) run -= onset[i - (size_t) w];
            o[i] = juce::jmax (0.0f, onset[i] - (float) (run / juce::jmin ((int) i + 1, w)));
        }
        const int lagMin = (int) (fps * 60.0 / 200.0), lagMax = (int) (fps * 60.0 / 60.0);
        std::vector<double> ac ((size_t) lagMax + 2, 0.0);
        for (int lag = lagMin - 1; lag <= lagMax + 1; ++lag)
        {
            double s = 0.0;
            for (size_t i = (size_t) lag; i < o.size(); ++i) s += (double) o[i] * o[i - (size_t) lag];
            ac[(size_t) lag] = s / (double) (o.size() - (size_t) lag);
        }
        // wzmocnienie wielokrotności (rytm) i preferencja ~130 BPM
        double bestScore = -1.0; int bestLag = lagMin;
        for (int lag = lagMin; lag <= lagMax; ++lag)
        {
            double s = ac[(size_t) lag];
            if (lag * 2 <= lagMax + 1) s += 0.5 * ac[(size_t) lag * 2];
            const double bpm = 60.0 * fps / lag;
            s *= std::exp (-0.5 * std::pow (std::log2 (bpm / 130.0) / 0.9, 2));
            if (s > bestScore) { bestScore = s; bestLag = lag; }
        }
        // interpolacja paraboliczna
        const double y0 = ac[(size_t) bestLag - 1], y1 = ac[(size_t) bestLag], y2 = ac[(size_t) bestLag + 1];
        const double den = y0 - 2 * y1 + y2;
        const double shift = std::abs (den) > 1e-12 ? juce::jlimit (-0.5, 0.5, 0.5 * (y0 - y2) / den) : 0.0;
        r.bpm = (float) (60.0 * fps / (bestLag + shift));
    }
    setProgress (1.0f);
    r.ok = true;
    return r;
}

Result analyseFile (const juce::File& file, std::atomic<float>* progress, std::atomic<bool>* cancel)
{
    Result r;
    r.fileName = file.getFileName();
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) { r.error = "Can't open this file. Use WAV, MP3, FLAC, OGG or AIFF."; return r; }
    const auto len = reader->lengthInSamples;
    if (len > (int64_t) (reader->sampleRate * 60 * 20)) { r.error = "File is longer than 20 minutes."; return r; }
    juce::AudioBuffer<float> buf (2, (int) len);
    reader->read (&buf, 0, (int) len, 0, true, true);
    if (reader->numChannels == 1) buf.copyFrom (1, 0, buf, 0, 0, (int) len);
    r = analyseBuffer (buf, reader->sampleRate, progress, cancel);
    r.fileName = file.getFileName();
    if (reader->numChannels == 1) r.stereo = false;
    return r;
}

juce::StringArray compare (const Result& a, const Result& m, int& score)
{
    juce::StringArray out;
    auto f1 = [] (float v) { return juce::String (std::abs (v), 1); };
    double penalty = 0.0;

    // głośność
    const float dl = m.lufs - a.lufs;
    if (dl < -1.0f) out.add ("LOUDNESS: your mix is " + f1 (dl) + " LU quieter than the reference. Push the master limiter about " + f1 (dl) + " dB harder (AIO Vocal: Output knob, or the limiter on your master).");
    else if (dl > 1.0f) out.add ("LOUDNESS: your mix is " + f1 (dl) + " LU louder than the reference. Turn the limiter down about " + f1 (dl) + " dB; you will get punch back.");
    else out.add ("LOUDNESS: matches the reference (" + juce::String (m.lufs, 1) + " vs " + juce::String (a.lufs, 1) + " LUFS).");
    penalty += std::abs (dl) * 4.0;

    if (m.truePeak > -0.3f) out.add ("PEAKS: true peak is " + juce::String (m.truePeak, 1) + " dBTP. Streaming encoders may distort it. Set the limiter ceiling to -1.0 dB.");

    // dynamika
    const float dp = m.plr - a.plr;
    if (dp > 2.0f) out.add ("DYNAMICS: your mix is more dynamic (PLR " + juce::String (m.plr, 1) + " vs " + juce::String (a.plr, 1) + " dB). Add bus compression or more limiting to sound as dense.");
    else if (dp < -2.0f) out.add ("DYNAMICS: your mix is more squashed (PLR " + juce::String (m.plr, 1) + " vs " + juce::String (a.plr, 1) + " dB). Ease off the limiter or compressor to get the transients back.");
    penalty += juce::jmax (0.0f, std::abs (dp) - 1.0f) * 2.0;

    // balans tonalny
    static const char* const fixes[numBands][2] = {
        { "cut with a low shelf at ~50 Hz", "boost with a low shelf at ~50 Hz (or a louder 808 sub)" },
        { "cut a wide bell around 120 Hz", "boost a wide bell around 120 Hz" },
        { "cut a bell around 400 Hz (mud / boxiness)", "add a little warmth around 400 Hz" },
        { "cut a bell around 1.5 kHz (honky / nasal)", "boost around 1.5 kHz for more body in the vocal" },
        { "cut around 4 kHz (harsh / sharp), or de-ess more", "boost presence around 4 kHz so the vocal cuts through" },
        { "cut the air with a high shelf at ~10 kHz", "boost the air with a high shelf at ~10 kHz" },
    };
    for (int b = 0; b < numBands; ++b)
    {
        const float d = m.bands[(size_t) b] - a.bands[(size_t) b];
        if (std::abs (d) >= 1.5f)
            out.add (juce::String (bandNames[b]).toUpperCase() + " (" + bandRanges[b] + "): " + (d > 0 ? "+" : "-") + f1 (d)
                     + " dB vs reference. " + juce::String (fixes[b][d > 0 ? 0 : 1]).substring (0, 1).toUpperCase()
                     + juce::String (fixes[b][d > 0 ? 0 : 1]).substring (1) + " by about " + f1 (d * 0.8f) + " dB.");
        penalty += juce::jmax (0.0f, std::abs (d) - 0.5f) * 3.0;
    }

    // stereo
    if (a.stereo && m.stereo)
    {
        if (m.widthLow - a.widthLow > 4.0f || m.widthLow > -12.0f)
            out.add ("STEREO LOW END: your bass is wider than it should be (" + juce::String (m.widthLow, 1) + " dB side). Make everything below ~120 Hz mono.");
        if (a.widthHigh - m.widthHigh > 3.0f)
            out.add ("STEREO: the reference is wider in the highs (" + juce::String (a.widthHigh, 1) + " vs " + juce::String (m.widthHigh, 1)
                     + " dB). Widen vocals and pads (doubler, AIO Harmony 'Wide double').");
        else if (m.widthHigh - a.widthHigh > 4.0f)
            out.add ("STEREO: your highs are much wider than the reference. Check the mix in mono; narrow wide effects a bit.");
        if (m.correlation < 0.2f) out.add ("PHASE: low L/R correlation (" + juce::String (m.correlation, 2) + "). Parts may disappear in mono.");
        penalty += std::abs (m.widthHigh - a.widthHigh) * 1.0;
    }

    // tempo i tonacja (informacyjnie)
    juce::String info = "INFO: reference " + juce::String (juce::roundToInt (a.bpm)) + " BPM, " + keyName (a.key, a.mode)
                        + " | your mix " + juce::String (juce::roundToInt (m.bpm)) + " BPM, " + keyName (m.key, m.mode) + ".";
    if (a.key >= 0 && m.key >= 0 && (a.key != m.key || a.mode != m.mode))
        info << " Different keys: that is fine for a reference, just compare the sound, not the notes.";
    out.add (info);

    if (out.size() <= 2) out.insert (1, "BALANCE: very close to the reference. Nice.");
    score = juce::jlimit (0, 100, (int) std::round (100.0 - penalty));
    return out;
}
}
