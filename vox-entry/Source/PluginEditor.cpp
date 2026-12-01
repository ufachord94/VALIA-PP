#include "PluginEditor.h"

namespace
{
constexpr int kW = 880, kH = 600;
const char* kModeNames[] = { "REVERSE VERB", "STUTTER", "REVERSE ECHO", "TAPE START" };
const char* kTaglines[] = { "REVERSE REVERB. PERFECTLY TIMED.", "VOCAL STUTTERS. ON THE BEAT.",
                            "REVERSE ECHOES. INTO THE WORD.", "TAPE SPIN-UP. INSTANT ENTRANCE." };
} // namespace

//==============================================================================
void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto& lf = getLookAndFeel();
    lf.drawButtonBackground (g, *this, findColour (buttonColourId), over, down);

    const bool light = getProperties()["style"].toString() == "light";
    const auto col = light ? juce::Colour (0xff2a2140) : juce::Colours::white.withAlpha (isEnabled() ? 1.0f : 0.4f);
    const auto font = VoxLookAndFeel::font (juce::jmin (14.0f, getHeight() * 0.36f));

    const auto label = getButtonText();
    const float tw = juce::GlyphArrangement::getStringWidth (font, label);
    const float is = icon == Icon::none ? 0.0f : 12.0f;
    const float gap = icon == Icon::none ? 0.0f : 8.0f;
    float x = (getWidth() - (tw + is + gap)) * 0.5f;
    const float cy = getHeight() * 0.5f;

    g.setColour (icon == Icon::record ? juce::Colour (0xffff3b5c) : col);
    juce::Path p;
    switch (icon)
    {
        case Icon::record:   p.addEllipse (x, cy - 6, 12, 12); break;
        case Icon::stop:     p.addRoundedRectangle (x + 1, cy - 5, 10, 10, 2); g.setColour (juce::Colour (0xffff3b5c)); break;
        case Icon::play:     p.addTriangle (x + 1, cy - 6, x + 1, cy + 6, x + 12, cy); break;
        case Icon::download:
            p.addRectangle (x + 4.5f, cy - 7, 3, 7);
            p.addTriangle (x + 1, cy - 1, x + 11, cy - 1, x + 6, cy + 4);
            p.addRectangle (x, cy + 5, 12, 2);
            break;
        case Icon::folder:
            p.addRoundedRectangle (x, cy - 4, 12, 9, 1.5f);
            p.addRectangle (x, cy - 6, 5, 3);
            break;
        case Icon::none: break;
    }
    g.fillPath (p);

    g.setColour (col);
    g.setFont (font);
    g.drawText (label, juce::Rectangle<float> (x + is + gap, 0, tw + 4, (float) getHeight()), juce::Justification::centredLeft);
}

//==============================================================================
juce::Label* ControlPanel::makeTitle (const juce::String& t)
{
    auto* l = labels.add (new juce::Label ({}, t));
    l->setJustificationType (juce::Justification::centred);
    l->setFont (VoxLookAndFeel::font (11.5f));
    l->setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.85f));
    addAndMakeVisible (l);
    return l;
}

juce::ComboBox* ControlPanel::makeCombo (const juce::String& id)
{
    auto* c = combos.add (new juce::ComboBox());
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (id)))
        c->addItemList (p->choices, 1);
    addAndMakeVisible (c);
    cAtt.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (state, id, *c));
    return c;
}

void ControlPanel::addKnob (const juce::String& id, const juce::String& title, const juce::String& comboId)
{
    Column col { Column::Kind::knob, makeTitle (title), {} };
    auto* s = sliders.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow));
    s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    s->setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    addAndMakeVisible (s);
    sAtt.add (new juce::AudioProcessorValueTreeState::SliderAttachment (state, id, *s));
    col.items.push_back (s);
    if (comboId.isNotEmpty())
    {
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        col.items.push_back (makeCombo (comboId));
    }
    columns.push_back (col);
}

void ControlPanel::addCombo (const juce::String& id, const juce::String& title)
{
    Column col { Column::Kind::combo, makeTitle (title), {} };
    col.items.push_back (makeCombo (id));
    columns.push_back (col);
}

void ControlPanel::addToggles (const juce::StringArray& ids, const juce::StringArray& texts, const juce::String& title)
{
    Column col { Column::Kind::toggles, makeTitle (title), {} };
    for (int i = 0; i < ids.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (texts[i]));
        b->setClickingTogglesState (true);
        addAndMakeVisible (b);
        bAtt.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (state, ids[i], *b));
        col.items.push_back (b);
    }
    columns.push_back (col);
}

void ControlPanel::resized()
{
    const int n = (int) columns.size();
    if (n == 0) return;
    const int colW = juce::jmin (120, getWidth() / n);
    int x = (getWidth() - colW * n) / 2;
    const int h = getHeight();

    for (auto& c : columns)
    {
        auto area = juce::Rectangle<int> (x, 0, colW, h).reduced (3, 0);
        c.title->setBounds (area.removeFromTop (18));
        area.removeFromTop (4);
        switch (c.kind)
        {
            case Column::Kind::knob:
                if (c.items.size() > 1)
                {
                    c.items[1]->setBounds (area.removeFromBottom (22).reduced (6, 0));
                    area.removeFromBottom (2);
                }
                c.items[0]->setBounds (area);
                break;
            case Column::Kind::combo:
                c.items[0]->setBounds (area.withSizeKeepingCentre (area.getWidth() - 6, 28).translated (0, -14));
                break;
            case Column::Kind::toggles:
            {
                const int bh = 28, gap = 8;
                const int total = (int) c.items.size() * bh + ((int) c.items.size() - 1) * gap;
                auto stack = area.withSizeKeepingCentre (area.getWidth() - 6, total).translated (0, -10);
                for (auto* it : c.items) { it->setBounds (stack.removeFromTop (bh)); stack.removeFromTop (gap); }
                break;
            }
        }
        x += colW;
    }
}

//==============================================================================
VoxEntryEditor::VoxEntryEditor (VoxEntryProcessor& p)
    : AudioProcessorEditor (&p), proc (p), wave (p, lnf)
{
    setLookAndFeel (&lnf);

    for (int i = 0; i < 4; ++i)
    {
        tabs[i].setButtonText (kModeNames[i]);
        tabs[i].setClickingTogglesState (false);
        tabs[i].onClick = [this, i]
        {
            if (auto* prm = proc.apvts.getParameter ("mode"))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i));
                prm->endChangeGesture();
            }
        };
        addAndMakeVisible (tabs[i]);
    }

    viewWordBtn.onClick = [this] { wave.setShowResult (false); updateStatus(); };
    viewResultBtn.onClick = [this] { wave.setShowResult (true); updateStatus(); };
    addAndMakeVisible (viewWordBtn);
    addAndMakeVisible (viewResultBtn);

    addAndMakeVisible (wave);
    wave.onSelectionChanged = [this] { rerender(); };
    wave.onEmptyClicked = [this] { openFileChooser(); };

    captureBtn.getProperties().set ("style", "light");
    captureBtn.icon = IconButton::Icon::record;
    captureBtn.setButtonText ("CAPTURE");
    captureBtn.onClick = [this] { toggleCapture(); };

    playWordBtn.icon = IconButton::Icon::play;
    playWordBtn.setButtonText ("PLAY WORD");
    playWordBtn.onClick = [this]
    {
        if (proc.isPlayingBack() && ! proc.isPlayingPreview()) { proc.stopPlayback(); return; }
        wave.setShowResult (false);
        proc.playWord();
    };

    previewBtn.getProperties().set ("style", "primary");
    previewBtn.icon = IconButton::Icon::play;
    previewBtn.setButtonText ("PREVIEW");
    previewBtn.onClick = [this]
    {
        if (proc.isPlayingBack() && proc.isPlayingPreview()) { proc.stopPlayback(); return; }
        if (dirty.load()) rerender();
        if (! proc.hasResult()) { setTransientStatus ("Capture or load a vocal first."); return; }
        wave.setShowResult (true);
        proc.playPreview();
    };

    dragBtn.icon = IconButton::Icon::download;
    dragBtn.setButtonText ("DRAG TO DAW");
    dragBtn.onClick = [this] { if (! dragBtn.consumedByDrag) saveClip(); };
    dragBtn.onDragOut = [this] { dragClipOut(); };

    folderBtn.icon = IconButton::Icon::folder;
    folderBtn.setButtonText ("OPEN FOLDER");
    folderBtn.onClick = []
    {
        auto dir = VoxEntryProcessor::getAppFolder().getChildFile ("Renders");
        dir.createDirectory();
        dir.startAsProcess();
    };

    for (auto* b : { (juce::Component*) &captureBtn, (juce::Component*) &playWordBtn,
                     (juce::Component*) &previewBtn, (juce::Component*) &dragBtn, (juce::Component*) &folderBtn })
        addAndMakeVisible (b);

    // tempo
    bpmSlider.setSliderStyle (juce::Slider::LinearBar);
    bpmSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 26);
    bpmSlider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    bpmAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "bpm", bpmSlider);
    bpmSlider.setNumDecimalPlacesToDisplay (1);
    addChildComponent (bpmSlider);

    for (auto* l : { &bpmLabel, &sigLabel })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setFont (VoxLookAndFeel::font (14.0f));
        addAndMakeVisible (l);
    }
    syncBtn.setButtonText ("HOST SYNC");
    syncBtn.setClickingTogglesState (true);
    syncAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "sync", syncBtn);
    addAndMakeVisible (syncBtn);

    statusLabel.setFont (VoxLookAndFeel::font (12.0f, false));
    statusLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f));
    addAndMakeVisible (statusLabel);

    // per-mode controls
    auto& st = proc.apvts;
    panels[0] = std::make_unique<ControlPanel> (st);
    panels[0]->addCombo ("rv_length", "LENGTH");
    panels[0]->addKnob ("rv_size", "SIZE");
    panels[0]->addKnob ("rv_tone", "TONE");
    panels[0]->addKnob ("rv_width", "WIDTH");
    panels[0]->addKnob ("rv_trem", "TREMOLO", "rv_tremRate");
    panels[0]->addToggles ({ "rv_lowcut", "rv_word" }, { "LOW CUT", "+ WORD" }, "OPTIONS");
    panels[0]->addKnob ("rv_out", "OUTPUT");

    panels[1] = std::make_unique<ControlPanel> (st);
    panels[1]->addCombo ("st_repeats", "REPEATS");
    panels[1]->addCombo ("st_rate", "RATE");
    panels[1]->addKnob ("st_gate", "GATE");
    panels[1]->addKnob ("st_fade", "FADE IN");
    panels[1]->addKnob ("st_pan", "PAN");
    panels[1]->addKnob ("st_rise", "RISE");
    panels[1]->addToggles ({ "st_build", "st_word" }, { "BUILD", "+ WORD" }, "PATTERN");
    panels[1]->addToggles ({ "st_phone", "st_chorus" }, { "PHONE", "CHORUS" }, "EFFECTS");
    panels[1]->addKnob ("st_out", "OUTPUT");

    panels[2] = std::make_unique<ControlPanel> (st);
    panels[2]->addCombo ("re_length", "LENGTH");
    panels[2]->addCombo ("re_time", "TIME");
    panels[2]->addKnob ("re_fb", "FEEDBACK");
    panels[2]->addKnob ("re_tone", "TONE");
    panels[2]->addKnob ("re_width", "PING-PONG");
    panels[2]->addKnob ("re_wash", "WASH");
    panels[2]->addToggles ({ "re_word" }, { "+ WORD" }, "OPTIONS");
    panels[2]->addKnob ("re_out", "OUTPUT");

    panels[3] = std::make_unique<ControlPanel> (st);
    panels[3]->addCombo ("tp_time", "SPIN-UP");
    panels[3]->addKnob ("tp_curve", "CURVE");
    panels[3]->addToggles ({ "tp_filter" }, { "FILTER" }, "OPTIONS");
    panels[3]->addKnob ("tp_out", "OUTPUT");

    for (auto& pn : panels)
        addChildComponent (*pn);

    for (auto* prm : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            proc.apvts.addParameterListener (rp->getParameterID(), this);

    applyMode ((int) proc.getMode());
    setSize (kW, kH);
    if (proc.hasSource() && ! proc.hasResult())
        proc.renderNow();
    updateStatus();
    startTimerHz (30);
}

VoxEntryEditor::~VoxEntryEditor()
{
    for (auto* prm : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            proc.apvts.removeParameterListener (rp->getParameterID(), this);
    setLookAndFeel (nullptr);
}

//==============================================================================
void VoxEntryEditor::paint (juce::Graphics& g)
{
    const auto& th = lnf.theme;
    auto b = getLocalBounds().toFloat();

    juce::ColourGradient bg (th.bgTop, 0, 0, th.bgBottom, 0, b.getBottom(), false);
    g.setGradientFill (bg);
    g.fillAll();

    // nebula glows
    juce::ColourGradient glow1 (th.glow.withAlpha (0.45f), b.getWidth() * 0.78f, 40, th.glow.withAlpha (0.0f), b.getWidth() * 0.78f + 380, 40, true);
    g.setGradientFill (glow1);
    g.fillRect (b);
    juce::ColourGradient glow2 (th.accent.withAlpha (0.25f), 60, b.getBottom() - 60, th.accent.withAlpha (0.0f), 420, b.getBottom() - 60, true);
    g.setGradientFill (glow2);
    g.fillRect (b);

    juce::Random rng (7);
    for (int i = 0; i < 110; ++i)
    {
        const float x = rng.nextFloat() * b.getWidth(), y = rng.nextFloat() * b.getHeight();
        const float s = 0.8f + rng.nextFloat() * 1.6f;
        g.setColour (juce::Colours::white.withAlpha (0.08f + rng.nextFloat() * 0.35f));
        g.fillEllipse (x, y, s, s);
    }

    // logo
    const float lx = 24, ly = 18;
    juce::Path tri;
    tri.addTriangle (lx, ly, lx, ly + 44, lx + 36, ly + 22);
    g.setColour (th.accent.withAlpha (0.35f));
    g.strokePath (tri, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::ColourGradient tg (th.accentHi, lx, ly, th.accent, lx + 36, ly + 44, false);
    g.setGradientFill (tg);
    g.fillPath (tri);
    for (int i = 0; i < 4; ++i)
    {
        const float bh = 8.0f + 6.0f * (float) ((i * 7) % 4);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillRoundedRectangle (lx + 6 + i * 5.0f, ly + 22 - bh * 0.5f, 2.5f, bh, 1.0f);
    }

    g.setColour (juce::Colours::white);
    g.setFont (VoxLookAndFeel::font (32.0f));
    g.drawText ("V O X   E N T R Y", juce::Rectangle<float> (lx + 50, ly - 2, 400, 34), juce::Justification::centredLeft);
    g.setColour (th.accentHi.withAlpha (0.85f));
    g.setFont (VoxLookAndFeel::font (11.0f));
    const int m = juce::jlimit (0, 3, shownMode);
    g.drawText (kTaglines[m], juce::Rectangle<float> (lx + 52, ly + 32, 400, 16), juce::Justification::centredLeft);

    // header box captions
    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.setFont (VoxLookAndFeel::font (10.0f));
    g.drawText ("BPM", bpmLabel.getBounds().translated (0, -16).withHeight (14), juce::Justification::centred);
    g.drawText ("TIME SIG", sigLabel.getBounds().translated (0, -16).withHeight (14), juce::Justification::centred);

    // boxes behind the header labels
    for (auto* l : { (juce::Component*) &bpmLabel, (juce::Component*) &sigLabel })
    {
        if (! l->isVisible()) continue;
        auto r = l->getBounds().toFloat();
        g.setColour (juce::Colour (0x88000000));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (th.accent.withAlpha (0.7f));
        g.drawRoundedRectangle (r, 6.0f, 1.2f);
    }

    // settings divider
    auto set = panels[0]->getBounds().translated (0, -22).withHeight (16).toFloat();
    g.setColour (th.accentHi);
    g.setFont (VoxLookAndFeel::font (12.0f));
    g.drawText ("SETTINGS", set.withWidth (90), juce::Justification::centredLeft);
    g.setColour (th.accent.withAlpha (0.4f));
    g.drawHorizontalLine ((int) set.getCentreY(), set.getX() + 84, set.getRight());

    // panel card
    auto card = panels[0]->getBounds().toFloat().expanded (6, 6);
    g.setColour (juce::Colour (0x55000000));
    g.fillRoundedRectangle (card, 12.0f);
    g.setColour (th.accent.withAlpha (0.25f));
    g.drawRoundedRectangle (card, 12.0f, 1.0f);

    // outer frame
    g.setColour (th.accent.withAlpha (0.6f));
    g.drawRoundedRectangle (b.reduced (1.0f), 6.0f, 1.5f);
}

void VoxEntryEditor::resized()
{
    auto r = getLocalBounds();

    // header right side
    auto sigR = juce::Rectangle<int> (kW - 20 - 70, 34, 70, 30);
    auto bpmR = sigR.translated (-82, 0);
    sigLabel.setBounds (sigR);
    bpmLabel.setBounds (bpmR);
    bpmSlider.setBounds (bpmR);
    syncBtn.setBounds (bpmR.translated (-104, 2).withWidth (94).withHeight (26));

    // tabs
    int x = 20;
    for (auto& t : tabs) { t.setBounds (x, 96, 140, 30); x += 146; }
    viewResultBtn.setBounds (kW - 20 - 80, 96, 80, 30);
    viewWordBtn.setBounds (kW - 20 - 166, 96, 80, 30);

    wave.setBounds (20, 134, kW - 40, 206);

    auto row = juce::Rectangle<int> (20, 352, kW - 40, 46);
    const int bw = (row.getWidth() - 3 * 12) / 4;
    for (auto* b : { (juce::Component*) &captureBtn, (juce::Component*) &playWordBtn,
                     (juce::Component*) &previewBtn, (juce::Component*) &dragBtn })
    {
        b->setBounds (row.removeFromLeft (bw));
        row.removeFromLeft (12);
    }

    for (auto& p : panels)
        p->setBounds (26, 436, kW - 52, 124);

    statusLabel.setBounds (20, kH - 30, kW - 40 - 130, 22);
    folderBtn.setBounds (kW - 20 - 124, kH - 32, 124, 26);
    juce::ignoreUnused (r);
}

//==============================================================================
void VoxEntryEditor::applyMode (int mode)
{
    mode = juce::jlimit (0, 3, mode);
    shownMode = mode;
    lnf.setTheme (VoxTheme::forMode (mode));
    for (int i = 0; i < 4; ++i)
    {
        tabs[i].setToggleState (i == mode, juce::dontSendNotification);
        panels[i]->setVisible (i == mode);
    }
    sendLookAndFeelChange();
    repaint();
}

void VoxEntryEditor::parameterChanged (const juce::String&, float)
{
    dirty = true;
    lastChangeMs = juce::Time::getMillisecondCounter();
}

void VoxEntryEditor::rerender()
{
    dirty = false;
    proc.renderNow();
    wave.invalidate();
    updateStatus();
}

void VoxEntryEditor::toggleCapture()
{
    if (! proc.isCapturing())
    {
        proc.startCapture();
        captureUi = true;
        wave.setShowResult (false);
        setTransientStatus ("Capturing... press play in FL Studio so the vocal runs through Vox Entry.", 600000);
    }
    else
    {
        proc.stopCapture();
        captureUi = false;
        transientUntil = 0;
        wave.setShowResult (false);
        wave.invalidate();
        if (! proc.hasSource())
            setTransientStatus ("Nothing captured - make sure the vocal is playing through this mixer track.");
        updateStatus();
    }
}

void VoxEntryEditor::timerCallback()
{
    // capture ended by itself (buffer full)?
    if (captureUi && ! proc.isCapturing())
        toggleCapture();

    captureBtn.icon = proc.isCapturing() ? IconButton::Icon::stop : IconButton::Icon::record;
    captureBtn.setButtonText (proc.isCapturing() ? "STOP" : "CAPTURE");
    captureBtn.setToggleState (proc.isCapturing(), juce::dontSendNotification);

    const bool prevPlaying = proc.isPlayingBack() && proc.isPlayingPreview();
    previewBtn.icon = prevPlaying ? IconButton::Icon::stop : IconButton::Icon::play;
    previewBtn.setButtonText (prevPlaying ? "STOP" : "PREVIEW");
    const bool wordPlaying = proc.isPlayingBack() && ! proc.isPlayingPreview();
    playWordBtn.icon = wordPlaying ? IconButton::Icon::stop : IconButton::Icon::play;
    playWordBtn.setButtonText (wordPlaying ? "STOP" : "PLAY WORD");
    captureBtn.repaint(); previewBtn.repaint(); playWordBtn.repaint();

    const int mode = (int) proc.getMode();
    if (mode != shownMode)
        applyMode (mode);

    viewWordBtn.setToggleState (! wave.isShowingResult(), juce::dontSendNotification);
    viewResultBtn.setToggleState (wave.isShowingResult(), juce::dontSendNotification);

    // tempo display
    const bool sync = proc.apvts.getRawParameterValue ("sync")->load() > 0.5f;
    const bool hostHasTempo = proc.hostBpm.load() > 1.0;
    const bool showManual = ! (sync && hostHasTempo);
    bpmSlider.setVisible (showManual);
    bpmLabel.setVisible (! showManual);
    const double bpm = proc.getEffectiveBpm();
    bpmLabel.setText (juce::String (bpm, std::abs (bpm - std::round (bpm)) < 0.01 ? 0 : 1), juce::dontSendNotification);
    sigLabel.setText (juce::String (proc.hostNum.load()) + "/" + juce::String (proc.hostDen.load()), juce::dontSendNotification);
    if (std::abs (bpm - lastBpm) > 0.005)
    {
        lastBpm = bpm;
        dirty = true;
        lastChangeMs = juce::Time::getMillisecondCounter() - 1000;
    }

    if (dirty.load() && juce::Time::getMillisecondCounter() - lastChangeMs.load() > 120 && ! proc.isCapturing())
        rerender();

    if (proc.isCapturing() || proc.isPlayingBack() || wave.isMouseButtonDown())
        wave.repaint();

    if (transientUntil != 0 && juce::Time::getMillisecondCounter() > transientUntil)
    {
        transientUntil = 0;
        updateStatus();
    }
}

void VoxEntryEditor::setTransientStatus (const juce::String& s, int ms)
{
    transientStatus = s;
    transientUntil = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    statusLabel.setText (s, juce::dontSendNotification);
}

void VoxEntryEditor::updateStatus()
{
    if (transientUntil != 0)
        return;
    if (! proc.hasSource())
        statusLabel.setText ("1) CAPTURE your vocal  2) pick the word  3) PREVIEW  4) DRAG TO DAW", juce::dontSendNotification);
    else if (proc.hasResult())
        statusLabel.setText (proc.getResult().description, juce::dontSendNotification);
    else
        statusLabel.setText ("Select a word in the waveform.", juce::dontSendNotification);
}

//==============================================================================
void VoxEntryEditor::saveClip()
{
    if (dirty.load()) rerender();
    auto f = proc.writeResultToFile();
    if (f.existsAsFile())
        setTransientStatus ("Saved " + f.getFileName() + "  -  drag this button into the Playlist, or use OPEN FOLDER.", 7000);
    else
        setTransientStatus ("Nothing to export yet - capture a vocal and select a word.");
}

void VoxEntryEditor::dragClipOut()
{
    if (dirty.load()) rerender();
    auto f = proc.writeResultToFile();
    if (! f.existsAsFile())
    {
        setTransientStatus ("Nothing to export yet - capture a vocal and select a word.");
        return;
    }
    setTransientStatus ("Drop it in the Playlist: " + f.getFileName(), 6000);
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, &dragBtn);
}

bool VoxEntryEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg"))
            return true;
    return false;
}

void VoxEntryEditor::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files)
    {
        if (proc.loadSourceFile (juce::File (f)))
        {
            wave.setShowResult (false);
            wave.invalidate();
            transientUntil = 0;
            updateStatus();
            return;
        }
    }
    setTransientStatus ("Could not read that audio file.");
}

void VoxEntryEditor::openFileChooser()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a vocal", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f.existsAsFile())
                                  filesDropped ({ f.getFullPathName() }, 0, 0);
                          });
}
