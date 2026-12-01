// voxentry-cli <input.wav> <outDir> [bpm] [startSec endSec]
// Renders every Vox Entry mode for the first detected word (or the given range)
// so the DSP can be checked without a DAW.
#include <juce_audio_formats/juce_audio_formats.h>
#include "EntryDSP.h"

static void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double fs)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    auto opts = juce::AudioFormatWriterOptions{}.withSampleRate (fs).withNumChannels (2).withBitsPerSample (24);
    auto writer = wav.createWriterFor (os, opts);
    if (writer != nullptr)
        writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::printf ("usage: voxentry-cli input.wav outDir [bpm] [startSec endSec]\n");
        return 1;
    }
    juce::File in (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    juce::File outDir (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    outDir.createDirectory();
    const double bpm = argc > 3 ? std::atof (argv[3]) : 120.0;

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (in));
    if (reader == nullptr) { std::printf ("cannot read %s\n", argv[1]); return 1; }

    juce::AudioBuffer<float> src ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&src, 0, (int) reader->lengthInSamples, 0, true, true);
    const double fs = reader->sampleRate;

    juce::Range<int> sel;
    if (argc > 5)
        sel = { (int) (std::atof (argv[4]) * fs), (int) (std::atof (argv[5]) * fs) };
    else
        sel = vox::findFirstWord (src, fs);
    if (sel.isEmpty()) { std::printf ("no word found\n"); return 1; }
    std::printf ("word: %.3f s -> %.3f s (%.3f s)\n", sel.getStart() / fs, sel.getEnd() / fs, sel.getLength() / fs);

    auto word = vox::extractStereo (src, sel.getStart(), sel.getEnd());
    vox::Timing t { fs, bpm, 4, 4 };

    auto dump = [&] (const char* name, const vox::RenderResult& r)
    {
        writeWav (outDir.getChildFile (juce::String (name) + "_clip.wav"), r.clip, fs);
        writeWav (outDir.getChildFile (juce::String (name) + "_preview.wav"), r.preview, fs);
        float pk = 0;
        for (int ch = 0; ch < 2; ++ch) pk = juce::jmax (pk, r.clip.getMagnitude (ch, 0, r.clip.getNumSamples()));
        std::printf ("%-14s clip %7d smp (%.3f s) peak %.3f wordOffset %d | %s\n", name, r.clip.getNumSamples(),
                     r.clip.getNumSamples() / fs, pk, r.wordOffset, r.description.toRawUTF8());
    };

    writeWav (outDir.getChildFile ("00_word.wav"), word, fs);
    vox::ReverseVerbSettings rv;
    dump ("01_reverb", vox::renderReverseVerb (word, t, rv));
    rv.tremolo = 0.8f; rv.lengthBars = 0.5;
    dump ("02_reverb_trem", vox::renderReverseVerb (word, t, rv));
    vox::StutterSettings st;
    dump ("03_stutter", vox::renderStutter (word, t, st));
    st.repeats = 8; st.build = true; st.riseSemis = 5; st.phone = true; st.pan = 0.6f;
    dump ("04_stutter_fx", vox::renderStutter (word, t, st));
    st = {}; st.chorus = true; st.rateNote = 1.0 / 8.0;
    dump ("05_stutter_ch", vox::renderStutter (word, t, st));
    vox::ReverseEchoSettings re;
    dump ("06_rev_echo", vox::renderReverseEcho (word, t, re));
    vox::TapeStartSettings tp;
    dump ("07_tape", vox::renderTapeStart (word, t, tp));
    return 0;
}
