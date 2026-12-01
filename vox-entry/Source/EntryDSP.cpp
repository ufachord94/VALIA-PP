#include "EntryDSP.h"

namespace vox
{
namespace
{
constexpr double twoPi = 6.283185307179586;

// RBJ biquad, transposed direct form II
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    float process (float xin)
    {
        const double x = xin;
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }

    static Biquad make (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        Biquad q;
        q.b0 = b0 / a0; q.b1 = b1 / a0; q.b2 = b2 / a0;
        q.a1 = a1 / a0; q.a2 = a2 / a0;
        return q;
    }
    static Biquad lowPass (double fs, double f, double Q = 0.7071)
    {
        f = juce::jlimit (10.0, fs * 0.45, f);
        const double w = twoPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * Q);
        return make ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    static Biquad highPass (double fs, double f, double Q = 0.7071)
    {
        f = juce::jlimit (10.0, fs * 0.45, f);
        const double w = twoPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * Q);
        return make ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    static Biquad highShelf (double fs, double f, double gainDb)
    {
        f = juce::jlimit (10.0, fs * 0.45, f);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = twoPi * f / fs, c = std::cos (w), s = std::sin (w);
        const double al = s / 2 * std::sqrt (2.0);
        const double sa = 2 * std::sqrt (A) * al;
        return make (A * ((A + 1) + (A - 1) * c + sa),
                     -2 * A * ((A - 1) + (A + 1) * c),
                     A * ((A + 1) + (A - 1) * c - sa),
                     (A + 1) - (A - 1) * c + sa,
                     2 * ((A - 1) - (A + 1) * c),
                     (A + 1) - (A - 1) * c - sa);
    }
};

void applyFilter (juce::AudioBuffer<float>& b, const Biquad& proto, int start = 0, int num = -1)
{
    if (num < 0) num = b.getNumSamples() - start;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        Biquad f = proto;
        auto* d = b.getWritePointer (ch, start);
        for (int i = 0; i < num; ++i)
            d[i] = f.process (d[i]);
    }
}

void reverseBuffer (juce::AudioBuffer<float>& b)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        auto* d = b.getWritePointer (ch);
        std::reverse (d, d + b.getNumSamples());
    }
}

float peakOf (const juce::AudioBuffer<float>& b, int start = 0, int num = -1)
{
    if (num < 0) num = b.getNumSamples() - start;
    float p = 0.0f;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        p = juce::jmax (p, b.getMagnitude (ch, start, num));
    return p;
}

void safetyLimit (juce::AudioBuffer<float>& b)
{
    const float p = peakOf (b);
    if (p > 0.977f) // keep 0.2 dB headroom, never clip the exported file
        b.applyGain (0.977f / p);
}

void applyWidth (juce::AudioBuffer<float>& b, float width)
{
    if (b.getNumChannels() < 2) return;
    const float sideGain = juce::jlimit (0.0f, 2.0f, width * 1.6f);
    auto* l = b.getWritePointer (0);
    auto* r = b.getWritePointer (1);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float m = 0.5f * (l[i] + r[i]);
        const float s = 0.5f * (l[i] - r[i]) * sideGain;
        l[i] = m + s;
        r[i] = m - s;
    }
}

void fadeIn (juce::AudioBuffer<float>& b, int start, int len)
{
    len = juce::jmin (len, b.getNumSamples() - start);
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        auto* d = b.getWritePointer (ch, start);
        for (int i = 0; i < len; ++i)
        {
            const float x = (float) i / (float) juce::jmax (1, len);
            d[i] *= std::sin (x * juce::MathConstants<float>::halfPi);
        }
    }
}

void fadeOut (juce::AudioBuffer<float>& b, int end, int len)
{
    len = juce::jmin (len, end);
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        auto* d = b.getWritePointer (ch, end - len);
        for (int i = 0; i < len; ++i)
            d[i] *= 1.0f - (float) (i + 1) / (float) juce::jmax (1, len);
    }
}

float interp (const float* d, int n, double pos)
{
    const int i = (int) pos;
    if (i < 0 || i >= n) return 0.0f;
    const float frac = (float) (pos - i);
    const float a = d[i];
    const float b = (i + 1 < n) ? d[i + 1] : 0.0f;
    return a + (b - a) * frac;
}

// Tone: < 0.5 darkens with a low-pass, > 0.5 brightens with a high shelf
void applyTone (juce::AudioBuffer<float>& b, double fs, float tone)
{
    if (tone < 0.48f)
        applyFilter (b, Biquad::lowPass (fs, 1000.0 * std::pow (2.0, tone * 2.0 * 4.2)));
    else if (tone > 0.52f)
        applyFilter (b, Biquad::highShelf (fs, 3500.0, (tone - 0.5) * 2.0 * 9.0));
}

juce::String fmtSeconds (double samples, double fs)
{
    return juce::String (samples / fs, 3) + " s";
}

juce::String barsName (double bars)
{
    if (bars < 0.3) return "1/4 bar";
    if (bars < 0.6) return "1/2 bar";
    if (bars < 1.5) return "1 bar";
    return juce::String ((int) std::round (bars)) + " bars";
}

// Common back-half for the two "reverse" modes: shape the swell, level-match it
// to the word and build clip + preview.
RenderResult finishSwell (juce::AudioBuffer<float>& wet, const juce::AudioBuffer<float>& word,
                          int L, bool includeWord, float outputDb, double fs)
{
    const int N = word.getNumSamples();
    RenderResult r;

    fadeIn (wet, 0, juce::jmax (1, L / 12));

    const float wordPeak = juce::jmax (1.0e-4f, peakOf (word));
    const float swellPeak = juce::jmax (1.0e-6f, peakOf (wet, 0, L));
    const float g = wordPeak / swellPeak * juce::Decibels::decibelsToGain (outputDb);
    wet.applyGain (g);

    if (includeWord)
    {
        r.clip.setSize (2, L + N);
        r.clip.clear();
        for (int ch = 0; ch < 2; ++ch)
        {
            r.clip.copyFrom (ch, 0, wet, ch, 0, L);
            r.clip.copyFrom (ch, L, word, ch, 0, N);
            // the reverb keeps blooming softly under the word, then dies away
            auto* d = r.clip.getWritePointer (ch, L);
            const auto* w = wet.getReadPointer (ch, L);
            for (int i = 0; i < N; ++i)
                d[i] += w[i] * 0.35f * (1.0f - (float) i / (float) N);
        }
        r.preview.makeCopyOf (r.clip);
    }
    else
    {
        r.clip.setSize (2, L);
        for (int ch = 0; ch < 2; ++ch)
            r.clip.copyFrom (ch, 0, wet, ch, 0, L);
        fadeOut (r.clip, L, juce::jmax (8, (int) (0.002 * fs)));

        r.preview.setSize (2, L + N);
        r.preview.clear();
        for (int ch = 0; ch < 2; ++ch)
        {
            r.preview.copyFrom (ch, 0, r.clip, ch, 0, L);
            r.preview.copyFrom (ch, L, word, ch, 0, N);
        }
    }

    safetyLimit (r.clip);
    safetyLimit (r.preview);
    r.wordOffset = L;
    return r;
}

std::vector<float> envelope (const juce::AudioBuffer<float>& b, int hop)
{
    const int n = b.getNumSamples();
    const int numHops = n / hop + 1;
    std::vector<float> env ((size_t) numHops, 0.0f);
    for (int h = 0; h < numHops; ++h)
    {
        const int s = h * hop;
        const int len = juce::jmin (hop, n - s);
        if (len <= 0) break;
        double sum = 0.0;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            const auto* d = b.getReadPointer (ch, s);
            for (int i = 0; i < len; ++i)
                sum += (double) d[i] * d[i];
        }
        env[(size_t) h] = (float) std::sqrt (sum / (len * juce::jmax (1, b.getNumChannels())));
    }
    return env;
}
} // namespace

//==============================================================================
void FDNReverb::prepare (double fs, float sizeScale, float t60, float dampingHz)
{
    static const float lineMs[numLines] = { 31.7f, 37.3f, 41.9f, 47.3f, 53.9f, 59.3f, 67.1f, 73.7f };
    static const float diffMsL[4] = { 4.77f, 3.59f, 12.73f, 9.31f };
    static const float diffMsR[4] = { 5.21f, 3.17f, 11.89f, 8.63f };

    t60 = juce::jmax (0.1f, t60);
    for (int i = 0; i < numLines; ++i)
    {
        const int len = juce::jmax (8, (int) (lineMs[i] * sizeScale * 0.001 * fs));
        lines[i].buf.assign ((size_t) len, 0.0f);
        lines[i].pos = 0;
        gains[i] = (float) std::pow (10.0, -3.0 * len / (t60 * fs));
        lpState[i] = 0.0f;
    }
    for (int i = 0; i < 4; ++i)
    {
        diffL[i].buf.assign ((size_t) juce::jmax (4, (int) (diffMsL[i] * 0.001 * fs)), 0.0f);
        diffR[i].buf.assign ((size_t) juce::jmax (4, (int) (diffMsR[i] * 0.001 * fs)), 0.0f);
        diffL[i].pos = diffR[i].pos = 0;
        diffL[i].g = diffR[i].g = 0.62f;
    }
    lpCoef = (float) std::exp (-twoPi * juce::jlimit (500.0, fs * 0.45, (double) dampingHz) / fs);
}

void FDNReverb::process (const float* inL, const float* inR, float* outL, float* outR, int n)
{
    float o[numLines], f[numLines];
    for (int s = 0; s < n; ++s)
    {
        float a = inL[s], b = inR[s];
        for (int i = 0; i < 4; ++i) { a = diffL[i].process (a); b = diffR[i].process (b); }

        float sum = 0.0f;
        for (int i = 0; i < numLines; ++i)
        {
            o[i] = lines[i].read();
            lpState[i] = (1.0f - lpCoef) * o[i] + lpCoef * lpState[i];
            f[i] = lpState[i] * gains[i];
            sum += f[i];
        }
        const float h = sum * (2.0f / numLines); // Householder reflection
        for (int i = 0; i < numLines; ++i)
            lines[i].write (f[i] - h + ((i & 1) ? b : a) * 0.5f);

        outL[s] = (o[0] + o[1] - o[2] - o[3] + o[4] + o[5] - o[6] - o[7]) * 0.35f;
        outR[s] = (o[0] - o[1] + o[2] - o[3] + o[4] - o[5] + o[6] - o[7]) * 0.35f;
    }
}

//==============================================================================
juce::AudioBuffer<float> extractStereo (const juce::AudioBuffer<float>& src, int start, int end)
{
    start = juce::jlimit (0, src.getNumSamples(), start);
    end = juce::jlimit (start, src.getNumSamples(), end);
    juce::AudioBuffer<float> out (2, juce::jmax (1, end - start));
    out.clear();
    if (end > start && src.getNumChannels() > 0)
    {
        out.copyFrom (0, 0, src, 0, start, end - start);
        out.copyFrom (1, 0, src, src.getNumChannels() > 1 ? 1 : 0, start, end - start);
    }
    return out;
}

//==============================================================================
RenderResult renderReverseVerb (const juce::AudioBuffer<float>& word, const Timing& t, const ReverseVerbSettings& s)
{
    const double fs = t.sampleRate;
    const int N = word.getNumSamples();
    const int L = juce::jmax (64, (int) std::round (t.barToSamples (s.lengthBars)));
    const int total = N + L;

    // 1) reverse the word
    juce::AudioBuffer<float> rev (2, total);
    rev.clear();
    for (int ch = 0; ch < 2; ++ch)
        rev.copyFrom (ch, 0, word, ch, 0, N);
    {
        juce::AudioBuffer<float> tmp (2, N);
        for (int ch = 0; ch < 2; ++ch) tmp.copyFrom (ch, 0, word, ch, 0, N);
        reverseBuffer (tmp);
        for (int ch = 0; ch < 2; ++ch) rev.copyFrom (ch, 0, tmp, ch, 0, N);
    }
    if (s.lowCut)
        applyFilter (rev, Biquad::highPass (fs, 160.0), 0, N);

    // 2) big reverb, wet only. Decay follows the swell length so it fills it.
    const double lenSec = L / fs;
    const float t60 = (float) juce::jmax (0.4, lenSec * (0.8 + 2.4 * s.size));
    FDNReverb fdn;
    fdn.prepare (fs, 0.55f + s.size * 1.1f, t60, 3000.0f + s.tone * 13000.0f);
    juce::AudioBuffer<float> wet (2, total);
    fdn.process (rev.getReadPointer (0), rev.getReadPointer (1),
                 wet.getWritePointer (0), wet.getWritePointer (1), total);

    // 3) reverse back: the tail now swells up INTO the word
    reverseBuffer (wet);

    if (s.lowCut)
    {
        applyFilter (wet, Biquad::highPass (fs, 220.0));
        applyFilter (wet, Biquad::highPass (fs, 220.0));
    }
    applyTone (wet, fs, s.tone);
    applyWidth (wet, s.width);

    // 4) tremolo locked to the grid (phase measured back from the word onset)
    if (s.tremolo > 0.001f)
    {
        const double period = juce::jmax (16.0, t.noteToSamples (s.tremoloNote));
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = wet.getWritePointer (ch);
            for (int m = 0; m < total; ++m)
            {
                const double ph = (double) (L - m) / period;
                const float g = 1.0f - s.tremolo * (0.5f - 0.5f * (float) std::cos (twoPi * ph));
                d[m] *= g;
            }
        }
    }

    auto r = finishSwell (wet, word, L, s.includeWord, s.outputDb, fs);
    r.description = "Reverse reverb | " + barsName (s.lengthBars) + " (" + fmtSeconds (L, fs)
                  + ") | place the clip so it ENDS where the word starts";
    return r;
}

//==============================================================================
RenderResult renderStutter (const juce::AudioBuffer<float>& word, const Timing& t, const StutterSettings& s)
{
    const double fs = t.sampleRate;
    const int N = word.getNumSamples();
    const int n = juce::jmax (1, s.repeats);
    const double slot = juce::jmax (32.0, t.noteToSamples (s.rateNote));

    std::vector<double> lens;
    if (s.build && n >= 3)
    {
        const int a = n / 4 > 0 ? n / 4 : 1;
        const int b = n / 4 > 0 ? n / 4 : 1;
        const int c = juce::jmax (1, n - a - b);
        for (int i = 0; i < a; ++i) lens.push_back (slot * 2.0);
        for (int i = 0; i < b; ++i) lens.push_back (slot);
        for (int i = 0; i < c; ++i) lens.push_back (slot * 0.5);
    }
    else
    {
        for (int i = 0; i < n; ++i) lens.push_back (slot);
    }

    double totalD = 0.0;
    for (auto l : lens) totalD += l;
    const int total = (int) std::round (totalD);
    const int count = (int) lens.size();

    juce::AudioBuffer<float> stut (2, juce::jmax (1, total));
    stut.clear();

    const int att = juce::jmax (4, (int) (0.002 * fs));
    const int rel = juce::jmax (8, (int) (0.006 * fs));

    double pos = 0.0;
    for (int k = 0; k < count; ++k)
    {
        const int start = (int) std::round (pos);
        const int slotLen = (int) std::round (lens[(size_t) k]);
        const int sound = juce::jlimit (32, slotLen, (int) std::round (slotLen * s.gate));
        pos += lens[(size_t) k];

        const double semis = -s.riseSemis * (double) (count - k) / (double) count;
        const double step = std::pow (2.0, semis / 12.0);

        const float vol = (1.0f - s.fadeIn) + s.fadeIn * (float) std::pow ((k + 1.0) / count, 1.6);
        const float p = (count > 1) ? ((k % 2 == 0) ? -s.pan : s.pan) : 0.0f;
        const float angle = (p + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        const float gl = std::cos (angle) * juce::MathConstants<float>::sqrt2;
        const float gr = std::sin (angle) * juce::MathConstants<float>::sqrt2;

        const int len = juce::jmin (sound, total - start, (int) ((N - 1) / step));
        for (int i = 0; i < len; ++i)
        {
            const double sp = i * step;
            float env = juce::jmin (1.0f, (float) i / att, (float) (len - i) / rel);
            env *= vol;
            stut.addSample (0, start + i, interp (word.getReadPointer (0), N, sp) * env * gl);
            stut.addSample (1, start + i, interp (word.getReadPointer (1), N, sp) * env * gr);
        }
    }

    const float stutPeak = juce::jmax (1.0e-6f, peakOf (stut));

    if (s.phone)
    {
        applyFilter (stut, Biquad::highPass (fs, 450.0));
        applyFilter (stut, Biquad::highPass (fs, 450.0));
        applyFilter (stut, Biquad::lowPass (fs, 3200.0));
        applyFilter (stut, Biquad::lowPass (fs, 3200.0, 1.2));
        const float pre = 0.6f / juce::jmax (1.0e-6f, peakOf (stut));
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = stut.getWritePointer (ch);
            for (int i = 0; i < stut.getNumSamples(); ++i)
                d[i] = std::tanh (d[i] * pre * 3.0f);
        }
        stut.applyGain (stutPeak / juce::jmax (1.0e-6f, peakOf (stut)));
    }

    if (s.chorus)
    {
        juce::dsp::Chorus<float> chorus;
        chorus.prepare ({ fs, (juce::uint32) juce::jmax (1, stut.getNumSamples()), 2 });
        chorus.setRate (1.4f);
        chorus.setDepth (0.45f);
        chorus.setCentreDelay (8.0f);
        chorus.setFeedback (0.0f);
        chorus.setMix (0.5f);
        juce::dsp::AudioBlock<float> block (stut);
        chorus.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

    const float outGain = juce::Decibels::decibelsToGain (s.outputDb);
    RenderResult r;
    const int clipLen = total + (s.includeWord ? N : 0);
    r.clip.setSize (2, juce::jmax (1, clipLen));
    r.clip.clear();
    for (int ch = 0; ch < 2; ++ch)
    {
        r.clip.copyFrom (ch, 0, stut, ch, 0, total);
        if (s.includeWord)
            r.clip.copyFrom (ch, total, word, ch, 0, N);
    }
    r.clip.applyGain (outGain);

    r.preview.setSize (2, total + N);
    r.preview.clear();
    for (int ch = 0; ch < 2; ++ch)
    {
        r.preview.copyFrom (ch, 0, stut, ch, 0, total);
        r.preview.copyFrom (ch, total, word, ch, 0, N);
        r.preview.applyGain (ch, 0, total, outGain);
        if (s.includeWord) r.preview.applyGain (ch, total, N, outGain);
    }
    safetyLimit (r.clip);
    safetyLimit (r.preview);
    r.wordOffset = total;

    const double beats = totalD / t.noteToSamples (0.25);
    r.description = "Stutter | " + juce::String (count) + " hits | " + juce::String (beats, 2)
                  + " beats before the word (" + fmtSeconds (total, fs) + ")"
                  + (s.includeWord ? " | word included" : " | place it so it ENDS where the word starts");
    return r;
}

//==============================================================================
RenderResult renderReverseEcho (const juce::AudioBuffer<float>& word, const Timing& t, const ReverseEchoSettings& s)
{
    const double fs = t.sampleRate;
    const int N = word.getNumSamples();
    const int L = juce::jmax (64, (int) std::round (t.barToSamples (s.lengthBars)));
    const int total = N + L;
    const int D = juce::jmax (16, (int) std::round (t.noteToSamples (s.timeNote)));

    // reversed mono word
    std::vector<float> in ((size_t) total, 0.0f);
    for (int i = 0; i < N; ++i)
        in[(size_t) i] = 0.5f * (word.getSample (0, N - 1 - i) + word.getSample (1, N - 1 - i));

    // ping-pong feedback delay with a darkening filter in the loop (wet only)
    juce::AudioBuffer<float> wet (2, total);
    wet.clear();
    std::vector<float> dL ((size_t) D, 0.0f), dR ((size_t) D, 0.0f);
    int p = 0;
    const double fc = 1200.0 * std::pow (2.0, s.tone * 3.8);
    const float c = (float) std::exp (-twoPi * fc / fs);
    float lpL = 0.0f, lpR = 0.0f;
    const float w = s.width, fb = juce::jlimit (0.0f, 0.95f, s.feedback);
    auto* oL = wet.getWritePointer (0);
    auto* oR = wet.getWritePointer (1);
    for (int i = 0; i < total; ++i)
    {
        const float a = dL[(size_t) p], b = dR[(size_t) p];
        oL[i] = a;
        oR[i] = b;
        lpL = (1.0f - c) * a + c * lpL;
        lpR = (1.0f - c) * b + c * lpR;
        const float x = in[(size_t) i];
        dL[(size_t) p] = x + fb * (w * lpR + (1.0f - w) * lpL);
        dR[(size_t) p] = x * (1.0f - w) + fb * (w * lpL + (1.0f - w) * lpR);
        if (++p >= D) p = 0;
    }

    if (s.wash > 0.001f)
    {
        FDNReverb fdn;
        fdn.prepare (fs, 1.0f, 1.2f + s.wash * 3.0f, 3000.0f + s.tone * 10000.0f);
        juce::AudioBuffer<float> verb (2, total);
        fdn.process (oL, oR, verb.getWritePointer (0), verb.getWritePointer (1), total);
        wet.applyGain (1.0f - 0.45f * s.wash);
        for (int ch = 0; ch < 2; ++ch)
            wet.addFrom (ch, 0, verb, ch, 0, total, s.wash * 0.8f);
    }

    reverseBuffer (wet);
    applyFilter (wet, Biquad::highPass (fs, 180.0));
    applyWidth (wet, 0.6f + 0.4f * s.width);

    auto r = finishSwell (wet, word, L, s.includeWord, s.outputDb, fs);
    r.description = "Reverse echo | " + barsName (s.lengthBars) + " (" + fmtSeconds (L, fs)
                  + ") | place the clip so it ENDS where the word starts";
    return r;
}

//==============================================================================
RenderResult renderTapeStart (const juce::AudioBuffer<float>& word, const Timing& t, const TapeStartSettings& s)
{
    const double fs = t.sampleRate;
    const int N = word.getNumSamples();
    const double T = juce::jmax (64.0, t.noteToSamples (s.timeNote));
    const double v0 = 0.03;
    const double expo = 0.7 + s.curve * 2.8;

    std::vector<float> outL, outR;
    outL.reserve ((size_t) (N * 2));
    outR.reserve ((size_t) (N * 2));
    const auto* inL = word.getReadPointer (0);
    const auto* inR = word.getReadPointer (1);

    float lpL1 = 0, lpR1 = 0, lpL2 = 0, lpR2 = 0;
    double pos = 0.0;
    int i = 0;
    const int maxLen = (int) (N + T * 4 + fs);
    while (pos < N - 1 && i < maxLen)
    {
        const double v = (i < T) ? v0 + (1.0 - v0) * std::pow (i / T, expo) : 1.0;
        float l = interp (inL, N, pos), r = interp (inR, N, pos);
        if (s.filter && v < 0.999)
        {
            const double fc = 120.0 + v * v * 17000.0;
            const float c = (float) std::exp (-twoPi * fc / fs);
            lpL1 = (1 - c) * l + c * lpL1; lpL2 = (1 - c) * lpL1 + c * lpL2;
            lpR1 = (1 - c) * r + c * lpR1; lpR2 = (1 - c) * lpR1 + c * lpR2;
            const float mixAmt = (float) (1.0 - v);
            l = l * (1 - mixAmt) + lpL2 * mixAmt;
            r = r * (1 - mixAmt) + lpR2 * mixAmt;
        }
        else
        {
            lpL1 = lpL2 = l;
            lpR1 = lpR2 = r;
        }
        const float g = (float) std::pow (v, 0.4);
        outL.push_back (l * g);
        outR.push_back (r * g);
        pos += v;
        ++i;
    }

    RenderResult res;
    const int len = (int) outL.size();
    res.clip.setSize (2, juce::jmax (1, len));
    res.clip.clear();
    if (len > 0)
    {
        res.clip.copyFrom (0, 0, outL.data(), len);
        res.clip.copyFrom (1, 0, outR.data(), len);
    }
    fadeIn (res.clip, 0, juce::jmax (8, (int) (0.003 * fs)));
    res.clip.applyGain (juce::Decibels::decibelsToGain (s.outputDb));
    safetyLimit (res.clip);
    res.preview.makeCopyOf (res.clip);
    res.wordOffset = 0;
    res.description = "Tape start | spin-up " + fmtSeconds (T, fs)
                    + " | place the clip START on the beat where the word should begin";
    return res;
}

//==============================================================================
juce::Range<int> findNonSilentRange (const juce::AudioBuffer<float>& b, float thresholdDb)
{
    const float thr = juce::Decibels::decibelsToGain (thresholdDb);
    const int n = b.getNumSamples();
    int first = n, last = 0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        const auto* d = b.getReadPointer (ch);
        for (int i = 0; i < n; ++i)
            if (std::abs (d[i]) > thr) { first = juce::jmin (first, i); break; }
        for (int i = n - 1; i >= 0; --i)
            if (std::abs (d[i]) > thr) { last = juce::jmax (last, i + 1); break; }
    }
    if (first >= last) return { 0, 0 };
    return { first, last };
}

juce::Range<int> findWordAround (const juce::AudioBuffer<float>& b, double fs, int position)
{
    const int n = b.getNumSamples();
    if (n <= 0) return {};
    const int hop = juce::jmax (16, (int) (0.010 * fs));
    auto env = envelope (b, hop);
    const int numHops = (int) env.size();
    int h = juce::jlimit (0, numHops - 1, position / hop);

    // local loudness reference (+-1.5 s)
    const int win = (int) (1.5 * fs / hop);
    float localMax = 0.0f;
    for (int k = juce::jmax (0, h - win); k < juce::jmin (numHops, h + win); ++k)
        localMax = juce::jmax (localMax, env[(size_t) k]);
    const float thr = juce::jmax (localMax * 0.12f, 1.0e-3f);

    if (env[(size_t) h] < thr)
    {
        // snap to the nearest loud hop within 400 ms
        const int reach = (int) (0.4 * fs / hop);
        int best = -1;
        for (int d = 1; d <= reach && best < 0; ++d)
        {
            if (h + d < numHops && env[(size_t) (h + d)] >= thr) best = h + d;
            else if (h - d >= 0 && env[(size_t) (h - d)] >= thr) best = h - d;
        }
        if (best < 0) return {};
        h = best;
    }

    // expand, tolerating very short dips (consonants)
    const int maxGap = juce::jmax (1, (int) (0.035 * fs / hop));
    int lo = h, hi = h, gap = 0;
    for (int k = h - 1; k >= 0; --k)
    {
        if (env[(size_t) k] >= thr * 0.5f) { lo = k; gap = 0; }
        else if (++gap > maxGap) break;
    }
    gap = 0;
    for (int k = h + 1; k < numHops; ++k)
    {
        if (env[(size_t) k] >= thr * 0.5f) { hi = k; gap = 0; }
        else if (++gap > maxGap) break;
    }

    const int pre = (int) (0.008 * fs);
    const int start = juce::jmax (0, lo * hop - pre);
    const int end = juce::jmin (n, (hi + 1) * hop + (int) (0.02 * fs));
    return { start, end };
}

juce::Range<int> findFirstWord (const juce::AudioBuffer<float>& b, double fs)
{
    const int hop = juce::jmax (16, (int) (0.010 * fs));
    auto env = envelope (b, hop);
    float mx = 0.0f;
    for (auto e : env) mx = juce::jmax (mx, e);
    if (mx <= 1.0e-5f) return {};
    for (size_t k = 0; k < env.size(); ++k)
        if (env[k] > mx * 0.18f)
            return findWordAround (b, fs, (int) k * hop + hop / 2);
    return {};
}
} // namespace vox
