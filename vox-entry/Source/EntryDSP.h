#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

// Offline "vocal entrance" renderers. Everything here is pure and runs on the
// message thread: take a source recording + a selected word, return a clip
// that is exactly grid-length so it can be dropped straight into the DAW.
namespace vox
{
enum class Mode { ReverseVerb = 0, Stutter, ReverseEcho, TapeStart };

struct Timing
{
    double sampleRate = 44100.0;
    double bpm = 120.0;
    int numerator = 4;
    int denominator = 4;

    // fraction of a whole note (1/4 = one quarter note) -> samples
    double noteToSamples (double wholeNoteFraction) const
    {
        return wholeNoteFraction * 4.0 * 60.0 / juce::jmax (1.0, bpm) * sampleRate;
    }
    double barToSamples (double bars) const
    {
        const double quarterBeatsPerBar = numerator * 4.0 / juce::jmax (1, denominator);
        return bars * quarterBeatsPerBar * 60.0 / juce::jmax (1.0, bpm) * sampleRate;
    }
};

struct ReverseVerbSettings
{
    double lengthBars = 1.0;   // swell length
    float size = 0.6f;         // 0..1  -> decay time
    float tone = 0.5f;         // 0 dark .. 1 bright
    float width = 0.8f;        // 0 mono .. 1 wide
    float tremolo = 0.0f;      // depth 0..1
    double tremoloNote = 1.0 / 16.0;
    bool lowCut = true;
    bool includeWord = false;
    float outputDb = 0.0f;
};

struct StutterSettings
{
    int repeats = 4;
    double rateNote = 1.0 / 16.0;   // slot length as whole-note fraction
    float gate = 0.75f;             // portion of slot that sounds
    float fadeIn = 0.5f;            // 0..1 volume build
    float pan = 0.3f;               // alternating L/R amount
    float riseSemis = 0.0f;         // pitch rise into the word
    bool build = false;             // accelerating pattern (long -> short)
    bool phone = false;
    bool chorus = false;
    bool includeWord = true;
    float outputDb = 0.0f;
};

struct ReverseEchoSettings
{
    double lengthBars = 1.0;
    double timeNote = 1.0 / 8.0;
    float feedback = 0.6f;
    float tone = 0.5f;
    float width = 0.7f;   // ping-pong amount
    float wash = 0.3f;    // reverb on the echoes
    bool includeWord = false;
    float outputDb = 0.0f;
};

struct TapeStartSettings
{
    double timeNote = 1.0 / 4.0;   // spin-up duration
    float curve = 0.5f;            // 0 linear .. 1 slow start
    bool filter = true;
    float outputDb = 0.0f;
};

struct RenderResult
{
    juce::AudioBuffer<float> clip;      // what gets exported / dragged
    juce::AudioBuffer<float> preview;   // clip in context (with the dry word after it)
    int wordOffset = 0;                 // sample where the word starts inside 'clip' (or clip end)
    juce::String description;
};

// Extract [start, end) of src as a stereo buffer
juce::AudioBuffer<float> extractStereo (const juce::AudioBuffer<float>& src, int start, int end);

RenderResult renderReverseVerb (const juce::AudioBuffer<float>& word, const Timing&, const ReverseVerbSettings&);
RenderResult renderStutter     (const juce::AudioBuffer<float>& word, const Timing&, const StutterSettings&);
RenderResult renderReverseEcho (const juce::AudioBuffer<float>& word, const Timing&, const ReverseEchoSettings&);
RenderResult renderTapeStart   (const juce::AudioBuffer<float>& word, const Timing&, const TapeStartSettings&);

// Analysis helpers ---------------------------------------------------------
// Trim leading/trailing silence; returns {start, end}
juce::Range<int> findNonSilentRange (const juce::AudioBuffer<float>&, float thresholdDb = -55.0f);
// Find the word/phrase around a sample position (energy based)
juce::Range<int> findWordAround (const juce::AudioBuffer<float>&, double sampleRate, int position);
// First word in the buffer
juce::Range<int> findFirstWord (const juce::AudioBuffer<float>&, double sampleRate);

// 8-line feedback delay network reverb (wet only), used by the reverse modes.
class FDNReverb
{
public:
    void prepare (double sampleRate, float sizeScale, float t60Seconds, float dampingHz);
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples);

private:
    struct Delay
    {
        std::vector<float> buf;
        int pos = 0;
        float read() const { return buf[(size_t) pos]; }
        void write (float v) { buf[(size_t) pos] = v; if (++pos >= (int) buf.size()) pos = 0; }
    };
    struct Allpass
    {
        std::vector<float> buf;
        int pos = 0;
        float g = 0.6f;
        float process (float x)
        {
            const float d = buf[(size_t) pos];
            const float y = -g * x + d;
            buf[(size_t) pos] = x + g * y;
            if (++pos >= (int) buf.size()) pos = 0;
            return y;
        }
    };
    static constexpr int numLines = 8;
    Delay lines[numLines];
    float gains[numLines] {};
    float lpState[numLines] {};
    float lpCoef = 0.5f;
    Allpass diffL[4], diffR[4];
};
} // namespace vox
