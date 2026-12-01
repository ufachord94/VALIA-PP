#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr double kMaxCaptureSeconds = 90.0;

const double kLengthBars[] = { 0.25, 0.5, 1.0, 2.0 };
const double kTremNotes[] = { 1.0 / 8, 1.0 / 16, 1.0 / 32 };
const int kRepeats[] = { 2, 3, 4, 6, 8, 12, 16 };
const double kStutterRates[] = { 1.0 / 32, 1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 24, 1.0 / 12 };
const double kEchoTimes[] = { 1.0 / 4, 3.0 / 16, 1.0 / 8, 1.0 / 16 };
const double kTapeTimes[] = { 1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 2, 1.0 };

template <typename T, size_t N>
T pick (const T (&arr)[N], int idx) { return arr[(size_t) juce::jlimit (0, (int) N - 1, idx)]; }
} // namespace

VoxEntryProcessor::VoxEntryProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VoxEntry", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout VoxEntryProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto pid = [] (const char* id) { return ParameterID { id, 1 }; };
    auto pct = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (pid (id), name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v * 10.0f, 2); })));
    };
    auto outDb = [&] (const char* id, const char* name)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (pid (id), name, NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
            AudioParameterFloatAttributes().withLabel ("dB")));
    };
    auto choice = [&] (const char* id, const char* name, StringArray items, int def)
    { p.push_back (std::make_unique<AudioParameterChoice> (pid (id), name, items, def)); };
    auto toggle = [&] (const char* id, const char* name, bool def)
    { p.push_back (std::make_unique<AudioParameterBool> (pid (id), name, def)); };

    choice ("mode", "Mode", { "Reverse Verb", "Stutter", "Reverse Echo", "Tape Start" }, 0);
    toggle ("sync", "Sync To Host", true);
    p.push_back (std::make_unique<AudioParameterFloat> (pid ("bpm"), "Manual BPM",
                                                        NormalisableRange<float> (40.0f, 220.0f, 0.01f), 120.0f));

    const StringArray lengths { "1/4 Bar", "1/2 Bar", "1 Bar", "2 Bars" };

    // Reverse verb
    choice ("rv_length", "Verb Length", lengths, 2);
    pct ("rv_size", "Verb Size", 0.6f);
    pct ("rv_tone", "Verb Tone", 0.5f);
    pct ("rv_width", "Verb Width", 0.8f);
    pct ("rv_trem", "Verb Tremolo", 0.0f);
    choice ("rv_tremRate", "Verb Tremolo Rate", { "1/8", "1/16", "1/32" }, 1);
    toggle ("rv_lowcut", "Verb Low Cut", true);
    toggle ("rv_word", "Verb Include Word", false);
    outDb ("rv_out", "Verb Output");

    // Stutter
    choice ("st_repeats", "Stutter Repeats", { "2", "3", "4", "6", "8", "12", "16" }, 2);
    choice ("st_rate", "Stutter Rate", { "1/32", "1/16", "1/8", "1/4", "1/16T", "1/8T" }, 1);
    p.push_back (std::make_unique<AudioParameterFloat> (pid ("st_gate"), "Stutter Gate",
                                                        NormalisableRange<float> (0.1f, 1.0f, 0.001f), 0.75f));
    pct ("st_fade", "Stutter Fade In", 0.5f);
    pct ("st_pan", "Stutter Pan", 0.3f);
    p.push_back (std::make_unique<AudioParameterFloat> (pid ("st_rise"), "Stutter Rise",
                                                        NormalisableRange<float> (0.0f, 12.0f, 0.1f), 0.0f,
                                                        AudioParameterFloatAttributes().withLabel ("st")));
    toggle ("st_build", "Stutter Build", false);
    toggle ("st_phone", "Stutter Phone", false);
    toggle ("st_chorus", "Stutter Chorus", false);
    toggle ("st_word", "Stutter Include Word", true);
    outDb ("st_out", "Stutter Output");

    // Reverse echo
    choice ("re_length", "Echo Length", lengths, 2);
    choice ("re_time", "Echo Time", { "1/4", "1/8D", "1/8", "1/16" }, 2);
    p.push_back (std::make_unique<AudioParameterFloat> (pid ("re_fb"), "Echo Feedback",
                                                        NormalisableRange<float> (0.0f, 0.95f, 0.001f), 0.6f));
    pct ("re_tone", "Echo Tone", 0.5f);
    pct ("re_width", "Echo Ping-Pong", 0.7f);
    pct ("re_wash", "Echo Wash", 0.3f);
    toggle ("re_word", "Echo Include Word", false);
    outDb ("re_out", "Echo Output");

    // Tape start
    choice ("tp_time", "Tape Time", { "1/16", "1/8", "1/4", "1/2", "1 Bar" }, 2);
    pct ("tp_curve", "Tape Curve", 0.5f);
    toggle ("tp_filter", "Tape Filter", true);
    outDb ("tp_out", "Tape Output");

    return { p.begin(), p.end() };
}

//==============================================================================
void VoxEntryProcessor::prepareToPlay (double sampleRate, int)
{
    currentRate = sampleRate;
    capturing = false;
    capturePos = 0;
    captureBuf.setSize (2, (int) (kMaxCaptureSeconds * sampleRate), false, true, false);
    captureBuf.clear();
}

bool VoxEntryProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void VoxEntryProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) hostBpm = *bpm;
            if (auto ts = pos->getTimeSignature()) { hostNum = ts->numerator; hostDen = ts->denominator; }
            hostPlaying = pos->getIsPlaying();
        }
    }

    // ---- capture the incoming vocal (input passes through untouched)
    if (capturing.load() && numCh > 0)
    {
        int cp = capturePos.load();
        bool silent = true;
        for (int ch = 0; ch < numCh && silent; ++ch)
            silent = buffer.getMagnitude (ch, 0, numSamples) < 1.0e-5f;

        if (! (cp == 0 && silent))   // don't fill the buffer with silence before the vocal arrives
        {
            const int n = juce::jmin (numSamples, captureBuf.getNumSamples() - cp);
            if (n > 0)
            {
                captureBuf.copyFrom (0, cp, buffer, 0, 0, n);
                captureBuf.copyFrom (1, cp, buffer, numCh > 1 ? 1 : 0, 0, n);
                capturePos = cp + n;
            }
            if (capturePos.load() >= captureBuf.getNumSamples())
                capturing = false;   // full: the editor finalises it
        }
    }

    // ---- preview playback, mixed on top of the input
    const juce::SpinLock::ScopedTryLockType lock (playLock);
    if (lock.isLocked() && playing.load() && playBuf != nullptr)
    {
        const int len = playBuf->getNumSamples();
        const double step = playRate / currentRate;
        const auto* pl = playBuf->getReadPointer (0);
        const auto* pr = playBuf->getReadPointer (1);
        for (int i = 0; i < numSamples; ++i)
        {
            const int idx = (int) playPos;
            if (idx >= len - 1) { playing = false; break; }
            const float frac = (float) (playPos - idx);
            const float l = pl[idx] + (pl[idx + 1] - pl[idx]) * frac;
            const float r = pr[idx] + (pr[idx + 1] - pr[idx]) * frac;
            if (numCh == 1)
                buffer.addSample (0, i, 0.5f * (l + r));
            else
            {
                buffer.addSample (0, i, l);
                buffer.addSample (1, i, r);
            }
            playPos += step;
        }
        playProgress = (float) (playPos / juce::jmax (1, len));
    }
}

//==============================================================================
void VoxEntryProcessor::startCapture()
{
    stopPlayback();
    capturePos = 0;
    capturing = true;
}

void VoxEntryProcessor::stopCapture()
{
    capturing = false;
    const int n = capturePos.exchange (0);
    if (n <= 0)
        return;

    juce::AudioBuffer<float> raw (2, n);
    raw.copyFrom (0, 0, captureBuf, 0, 0, n);
    raw.copyFrom (1, 0, captureBuf, 1, 0, n);

    auto range = vox::findNonSilentRange (raw, -60.0f);
    if (range.isEmpty())
        return;
    const int pad = (int) (0.05 * currentRate);
    const int s = juce::jmax (0, range.getStart() - pad);
    const int e = juce::jmin (n, range.getEnd() + pad);

    auto trimmed = vox::extractStereo (raw, s, e);
    sourceFile = saveCaptureFile (trimmed, currentRate);
    setSource (std::move (trimmed), currentRate);
}

void VoxEntryProcessor::setSource (juce::AudioBuffer<float>&& audio, double rate)
{
    stopPlayback();
    source = std::move (audio);
    sourceRate = rate;
    selection = vox::findFirstWord (source, sourceRate);
    if (selection.isEmpty())
        selection = { 0, juce::jmin (source.getNumSamples(), (int) (0.5 * sourceRate)) };
    renderNow();
}

bool VoxEntryProcessor::loadSourceFile (const juce::File& f)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    const int len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (300.0 * reader->sampleRate));
    juce::AudioBuffer<float> tmp ((int) juce::jmax (1u, reader->numChannels), len);
    reader->read (&tmp, 0, len, 0, true, true);
    sourceFile = f;
    setSource (vox::extractStereo (tmp, 0, len), reader->sampleRate);
    return true;
}

juce::File VoxEntryProcessor::getAppFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Vox Entry");
}

static bool writeWavFile (const juce::File& f, const juce::AudioBuffer<float>& b, double rate)
{
    f.getParentDirectory().createDirectory();
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (os == nullptr) return false;
    auto opts = juce::AudioFormatWriterOptions{}.withSampleRate (rate)
                                                .withNumChannels (b.getNumChannels())
                                                .withBitsPerSample (24);
    auto writer = wav.createWriterFor (os, opts);
    return writer != nullptr && writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

juce::File VoxEntryProcessor::saveCaptureFile (const juce::AudioBuffer<float>& b, double rate)
{
    auto f = getAppFolder().getChildFile ("Captures")
                 .getChildFile ("Capture_" + juce::Time::getCurrentTime().formatted ("%Y%m%d_%H%M%S") + ".wav");
    return writeWavFile (f, b, rate) ? f : juce::File();
}

//==============================================================================
double VoxEntryProcessor::getEffectiveBpm() const
{
    const bool sync = apvts.getRawParameterValue ("sync")->load() > 0.5f;
    const double hb = hostBpm.load();
    if (sync && hb > 1.0)
        return hb;
    return apvts.getRawParameterValue ("bpm")->load();
}

vox::Timing VoxEntryProcessor::getTiming() const
{
    vox::Timing t;
    t.sampleRate = sourceRate;
    t.bpm = getEffectiveBpm();
    t.numerator = juce::jmax (1, hostNum.load());
    t.denominator = juce::jmax (1, hostDen.load());
    return t;
}

vox::Mode VoxEntryProcessor::getMode() const
{
    return (vox::Mode) juce::jlimit (0, 3, (int) apvts.getRawParameterValue ("mode")->load());
}

bool VoxEntryProcessor::renderNow()
{
    if (! hasSource() || selection.getLength() < 32)
    {
        result = {};
        return false;
    }

    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto idx = [&] (const char* id) { return (int) v (id); };
    auto on = [&] (const char* id) { return v (id) > 0.5f; };

    const auto word = vox::extractStereo (source, selection.getStart(), selection.getEnd());
    const auto t = getTiming();

    switch (getMode())
    {
        case vox::Mode::ReverseVerb:
        {
            vox::ReverseVerbSettings s;
            s.lengthBars = pick (kLengthBars, idx ("rv_length"));
            s.size = v ("rv_size");
            s.tone = v ("rv_tone");
            s.width = v ("rv_width");
            s.tremolo = v ("rv_trem");
            s.tremoloNote = pick (kTremNotes, idx ("rv_tremRate"));
            s.lowCut = on ("rv_lowcut");
            s.includeWord = on ("rv_word");
            s.outputDb = v ("rv_out");
            result = vox::renderReverseVerb (word, t, s);
            break;
        }
        case vox::Mode::Stutter:
        {
            vox::StutterSettings s;
            s.repeats = pick (kRepeats, idx ("st_repeats"));
            s.rateNote = pick (kStutterRates, idx ("st_rate"));
            s.gate = v ("st_gate");
            s.fadeIn = v ("st_fade");
            s.pan = v ("st_pan");
            s.riseSemis = v ("st_rise");
            s.build = on ("st_build");
            s.phone = on ("st_phone");
            s.chorus = on ("st_chorus");
            s.includeWord = on ("st_word");
            s.outputDb = v ("st_out");
            result = vox::renderStutter (word, t, s);
            break;
        }
        case vox::Mode::ReverseEcho:
        {
            vox::ReverseEchoSettings s;
            s.lengthBars = pick (kLengthBars, idx ("re_length"));
            s.timeNote = pick (kEchoTimes, idx ("re_time"));
            s.feedback = v ("re_fb");
            s.tone = v ("re_tone");
            s.width = v ("re_width");
            s.wash = v ("re_wash");
            s.includeWord = on ("re_word");
            s.outputDb = v ("re_out");
            result = vox::renderReverseEcho (word, t, s);
            break;
        }
        case vox::Mode::TapeStart:
        {
            vox::TapeStartSettings s;
            s.timeNote = pick (kTapeTimes, idx ("tp_time"));
            s.curve = v ("tp_curve");
            s.filter = on ("tp_filter");
            s.outputDb = v ("tp_out");
            result = vox::renderTapeStart (word, t, s);
            break;
        }
    }
    return hasResult();
}

juce::File VoxEntryProcessor::writeResultToFile()
{
    if (! hasResult())
        return {};
    static const char* names[] = { "ReverseVerb", "Stutter", "ReverseEcho", "TapeStart" };
    const auto name = juce::String ("VoxEntry_") + names[(int) getMode()] + "_"
                    + juce::String (juce::roundToInt (getEffectiveBpm())) + "BPM_"
                    + juce::Time::getCurrentTime().formatted ("%Y%m%d_%H%M%S") + ".wav";
    auto f = getAppFolder().getChildFile ("Renders").getChildFile (name);
    return writeWavFile (f, result.clip, sourceRate) ? f : juce::File();
}

//==============================================================================
void VoxEntryProcessor::startPlayback (const juce::AudioBuffer<float>& b, double rate, int what)
{
    auto copy = std::make_shared<juce::AudioBuffer<float>> (b);
    const juce::SpinLock::ScopedLockType lock (playLock);
    playBuf = copy;
    playRate = rate;
    playPos = 0.0;
    playProgress = 0.0f;
    playingWhat = what;
    playing = true;
}

void VoxEntryProcessor::playPreview()
{
    if (hasResult())
        startPlayback (result.preview, sourceRate, 1);
}

void VoxEntryProcessor::playWord()
{
    if (hasSource() && ! selection.isEmpty())
        startPlayback (vox::extractStereo (source, selection.getStart(), selection.getEnd()), sourceRate, 2);
}

void VoxEntryProcessor::stopPlayback()
{
    const juce::SpinLock::ScopedLockType lock (playLock);
    playing = false;
    playingWhat = 0;
}

double VoxEntryProcessor::getPlaybackProgress() const
{
    return playProgress.load();
}

//==============================================================================
void VoxEntryProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("sourceFile", sourceFile.getFullPathName(), nullptr);
    state.setProperty ("selStart", selection.getStart(), nullptr);
    state.setProperty ("selEnd", selection.getEnd(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VoxEntryProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    apvts.replaceState (state);

    const juce::String path = state.getProperty ("sourceFile").toString();
    const int s = state.getProperty ("selStart", 0);
    const int e = state.getProperty ("selEnd", 0);
    if (path.isNotEmpty() && juce::File::isAbsolutePath (path))
    {
        juce::File f (path);
        if (f.existsAsFile() && loadSourceFile (f) && e > s && e <= source.getNumSamples())
        {
            selection = { s, e };
            renderNow();
        }
    }
}

juce::AudioProcessorEditor* VoxEntryProcessor::createEditor()
{
    return new VoxEntryEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoxEntryProcessor();
}
