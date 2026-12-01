#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "VoxLookAndFeel.h"
#include "WaveformView.h"

// Button with a small vector icon in front of the text
class IconButton : public juce::TextButton
{
public:
    enum class Icon { none, record, stop, play, download, folder };
    Icon icon = Icon::none;

    void paintButton (juce::Graphics&, bool over, bool down) override;
};

// "DRAG TO DAW": click saves the clip, dragging it out starts an OS file drag
class DragButton : public IconButton
{
public:
    std::function<void()> onDragOut;
    bool consumedByDrag = false;

    void mouseDown (const juce::MouseEvent& e) override { consumedByDrag = false; IconButton::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! consumedByDrag && e.getDistanceFromDragStart() > 6)
        {
            consumedByDrag = true;
            if (onDragOut) onDragOut();
        }
    }
};

// A row of labelled controls bound to parameters
class ControlPanel : public juce::Component
{
public:
    explicit ControlPanel (juce::AudioProcessorValueTreeState& s) : state (s) {}

    void addKnob (const juce::String& id, const juce::String& title, const juce::String& comboId = {});
    void addCombo (const juce::String& id, const juce::String& title);
    void addToggles (const juce::StringArray& ids, const juce::StringArray& texts, const juce::String& title);
    void resized() override;

private:
    struct Column
    {
        enum class Kind { knob, combo, toggles } kind;
        juce::Label* title = nullptr;
        std::vector<juce::Component*> items;
    };
    juce::AudioProcessorValueTreeState& state;
    std::vector<Column> columns;
    juce::OwnedArray<juce::Label> labels;
    juce::OwnedArray<juce::Slider> sliders;
    juce::OwnedArray<juce::ComboBox> combos;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> bAtt;

    juce::Label* makeTitle (const juce::String&);
    juce::ComboBox* makeCombo (const juce::String& id);
};

class VoxEntryEditor : public juce::AudioProcessorEditor,
                       public juce::DragAndDropContainer,
                       public juce::FileDragAndDropTarget,
                       private juce::AudioProcessorValueTreeState::Listener,
                       private juce::Timer
{
public:
    explicit VoxEntryEditor (VoxEntryProcessor&);
    ~VoxEntryEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    VoxEntryProcessor& proc;
    VoxLookAndFeel lnf;
    WaveformView wave;

    juce::TextButton tabs[4];
    juce::TextButton viewWordBtn { "WORD" }, viewResultBtn { "RESULT" };
    IconButton captureBtn, playWordBtn, previewBtn, folderBtn;
    DragButton dragBtn;

    juce::Slider bpmSlider;
    juce::Label bpmLabel, sigLabel, statusLabel;
    juce::TextButton syncBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bpmAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAtt;

    std::unique_ptr<ControlPanel> panels[4];
    std::unique_ptr<juce::FileChooser> chooser;

    std::atomic<bool> dirty { false };
    std::atomic<juce::uint32> lastChangeMs { 0 };
    int shownMode = -1;
    double lastBpm = 0.0;
    bool captureUi = false;
    juce::String transientStatus;

    // neon / LED rendering
    juce::Image bgCache;
    juce::String bgKey;
    float ledPhase = 0.0f;
    void renderBackground (juce::Graphics&, float scale);
    void paintLeds (juce::Graphics&);
    juce::Array<juce::Rectangle<int>> ledAreas() const;
    float settingsLineY() const { return (float) panels[0]->getY() - 20.0f; }
    juce::uint32 transientUntil = 0;

    void parameterChanged (const juce::String&, float) override;
    void timerCallback() override;

    void applyMode (int mode);
    void toggleCapture();
    void rerender();
    void updateStatus();
    void setTransientStatus (const juce::String&, int ms = 5000);
    void openFileChooser();
    void saveClip();
    void dragClipOut();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxEntryEditor)
};
