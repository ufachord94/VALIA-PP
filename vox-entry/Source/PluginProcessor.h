#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "EntryDSP.h"

class VoxEntryProcessor : public juce::AudioProcessor
{
public:
    VoxEntryProcessor();
    ~VoxEntryProcessor() override = default;

    // AudioProcessor -----------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Vox Entry"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Vox Entry ------------------------------------------------------------------
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // capture (audio thread writes, message thread reads after stop)
    void startCapture();
    void stopCapture();            // finalises the captured audio into the source
    bool isCapturing() const { return capturing.load(); }
    int getCapturedSamples() const { return capturePos.load(); }
    const juce::AudioBuffer<float>& getCaptureBuffer() const { return captureBuf; }

    // source audio (message thread only)
    bool loadSourceFile (const juce::File&);
    void setSource (juce::AudioBuffer<float>&& audio, double sampleRate);
    const juce::AudioBuffer<float>& getSource() const { return source; }
    double getSourceRate() const { return sourceRate; }
    bool hasSource() const { return source.getNumSamples() > 0; }
    juce::File getSourceFile() const { return sourceFile; }

    juce::Range<int> selection;   // in source samples

    // rendering
    vox::Timing getTiming() const;
    vox::Mode getMode() const;
    bool renderNow();             // renders current mode from selection
    const vox::RenderResult& getResult() const { return result; }
    bool hasResult() const { return result.clip.getNumSamples() > 1; }
    juce::File writeResultToFile();   // WAV in Documents/Vox Entry/Renders

    // preview playback
    void playPreview();   // rendered clip in context
    void playWord();      // dry selection
    void stopPlayback();
    bool isPlayingBack() const { return playing.load(); }
    double getPlaybackProgress() const;
    bool isPlayingPreview() const { return playingWhat.load() == 1; }

    // host info
    std::atomic<double> hostBpm { 0.0 };
    std::atomic<int> hostNum { 4 }, hostDen { 4 };
    std::atomic<bool> hostPlaying { false };
    double getEffectiveBpm() const;

    static juce::File getAppFolder();

private:
    juce::AudioBuffer<float> captureBuf;
    std::atomic<int> capturePos { 0 };
    std::atomic<bool> capturing { false };
    double currentRate = 44100.0;

    juce::AudioBuffer<float> source;
    double sourceRate = 44100.0;
    juce::File sourceFile;

    vox::RenderResult result;

    juce::SpinLock playLock;
    std::shared_ptr<juce::AudioBuffer<float>> playBuf;
    double playRate = 44100.0;
    double playPos = 0.0;
    std::atomic<bool> playing { false };
    std::atomic<int> playingWhat { 0 };
    std::atomic<float> playProgress { 0.0f };

    void startPlayback (const juce::AudioBuffer<float>&, double rate, int what);
    juce::File saveCaptureFile (const juce::AudioBuffer<float>&, double rate);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxEntryProcessor)
};
