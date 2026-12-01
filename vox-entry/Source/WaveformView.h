#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "VoxLookAndFeel.h"

// Shows the captured vocal (with the selected word) or the rendered clip.
class WaveformView : public juce::Component
{
public:
    WaveformView (VoxEntryProcessor& p, VoxLookAndFeel& l) : proc (p), lnf (l) {}

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    void setShowResult (bool r) { showResult = r; repaint(); }
    bool isShowingResult() const { return showResult; }
    void invalidate() { cacheKey = {}; repaint(); }

    std::function<void()> onSelectionChanged;
    std::function<void()> onEmptyClicked;

private:
    VoxEntryProcessor& proc;
    VoxLookAndFeel& lnf;
    bool showResult = false;

    enum class DragMode { none, start, end, create, move };
    DragMode dragMode = DragMode::none;
    int dragAnchor = 0;
    juce::Range<int> dragOrigSel;

    std::vector<float> peaks;      // min/max pairs per pixel
    juce::String cacheKey, frameKey;
    juce::Image waveLayer, frameLayer;   // cached neon layers (rendered at physical resolution)

    juce::Rectangle<float> waveArea() const { return getLocalBounds().toFloat().reduced (14.0f, 26.0f); }
    void computePeaks (const juce::AudioBuffer<float>&, int numSamples, int width);
    juce::Path wavePath (juce::Rectangle<float>) const;
    void drawWave (juce::Graphics&, juce::Rectangle<float>, juce::Colour top, juce::Colour bottom, bool realGlow) const;
    juce::Image renderLayer (float scale, std::function<void (juce::Graphics&)> painter) const;
    void drawFrame (juce::Graphics&, float scale);
    int xToSample (float x) const;
    float sampleToX (int s) const;
    int viewLength() const;
};
