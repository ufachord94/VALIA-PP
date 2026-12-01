// Renders the editor of every mode to PNG (dev tool, needs a display / Xvfb)
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) return 1;
    juce::File vocal (argv[1]), outDir (argv[2]);
    outDir.createDirectory();

    VoxEntryProcessor proc;

    // --- audio-thread path: capture the vocal through processBlock, then stop
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (vocal));
        juce::AudioBuffer<float> v (2, (int) r->lengthInSamples);
        r->read (&v, 0, v.getNumSamples(), 0, true, true);
        proc.setPlayConfigDetails (2, 2, r->sampleRate, 512);
        proc.prepareToPlay (r->sampleRate, 512);
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> block (2, 512);
        auto feed = [&] (const juce::AudioBuffer<float>* src, int total)
        {
            for (int pos = 0; pos < total; pos += 512)
            {
                block.clear();
                if (src) for (int ch = 0; ch < 2; ++ch) block.copyFrom (ch, 0, *src, ch, pos, juce::jmin (512, total - pos));
                proc.processBlock (block, midi);
            }
        };
        proc.startCapture();
        feed (nullptr, 44100);           // silence before the vocal must be skipped
        feed (&v, v.getNumSamples());
        feed (nullptr, 22050);
        proc.stopCapture();
        std::printf ("captured source: %.3f s (vocal %.3f s), selection %.3f-%.3f s, result %d samples\n",
                     proc.getSource().getNumSamples() / proc.getSourceRate(), v.getNumSamples() / r->sampleRate,
                     proc.selection.getStart() / proc.getSourceRate(), proc.selection.getEnd() / proc.getSourceRate(),
                     proc.getResult().clip.getNumSamples());
        proc.playPreview();
        juce::AudioBuffer<float> silent (2, proc.getResult().preview.getNumSamples() + 1024);
        silent.clear();
        float peak = 0;
        for (int pos = 0; pos + 512 <= silent.getNumSamples(); pos += 512)
        {
            block.clear(); proc.processBlock (block, midi);
            peak = juce::jmax (peak, block.getMagnitude (0, 0, 512));
        }
        std::printf ("preview playback peak %.3f, still playing: %d\n", peak, (int) proc.isPlayingBack());
        auto f = proc.writeResultToFile();
        std::printf ("export: %s (%d bytes)\n", f.getFullPathName().toRawUTF8(), (int) f.getSize());
        juce::MemoryBlock state; proc.getStateInformation (state);
        VoxEntryProcessor p2; p2.setStateInformation (state.getData(), (int) state.getSize());
        std::printf ("state restore: source %d samples, selection %d-%d (orig %d-%d)\n", p2.getSource().getNumSamples(),
                     p2.selection.getStart(), p2.selection.getEnd(), proc.selection.getStart(), proc.selection.getEnd());
    }
    proc.loadSourceFile (vocal);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setVisible (true);
    auto* mm = juce::MessageManager::getInstance();

    for (int mode = 0; mode < 4; ++mode)
    {
        auto* p = proc.apvts.getParameter ("mode");
        p->setValueNotifyingHost (p->convertTo0to1 ((float) mode));
        for (bool result : { false, true })
        {
            for (auto* c : ed->getChildren())
                if (auto* b = dynamic_cast<juce::TextButton*> (c))
                    if (b->getButtonText() == (result ? "RESULT" : "WORD")) b->triggerClick();
            mm->runDispatchLoopUntil (400);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::PNGImageFormat png;
            auto f = outDir.getChildFile ("mode" + juce::String (mode) + (result ? "_result" : "_word") + ".png");
            f.deleteFile();
            juce::FileOutputStream os (f);
            png.writeImageToStream (img, os);
        }
    }
    ed = nullptr;
    return 0;
}
