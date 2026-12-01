#include "WaveformView.h"

namespace
{
juce::String fmtTime (double secs)
{
    const int m = (int) (secs / 60.0);
    const double s = secs - m * 60.0;
    return juce::String (m) + ":" + juce::String (s, 2).paddedLeft ('0', 5);
}
} // namespace

int WaveformView::viewLength() const
{
    if (proc.isCapturing())
        return juce::jmax (proc.getCapturedSamples(), (int) (4.0 * proc.getSampleRate()));
    if (showResult && proc.hasResult())
        return proc.getResult().clip.getNumSamples();
    return proc.getSource().getNumSamples();
}

int WaveformView::xToSample (float x) const
{
    const auto a = waveArea();
    const float t = juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth());
    return (int) (t * (float) viewLength());
}

float WaveformView::sampleToX (int s) const
{
    const auto a = waveArea();
    return a.getX() + a.getWidth() * (float) s / (float) juce::jmax (1, viewLength());
}

void WaveformView::computePeaks (const juce::AudioBuffer<float>& b, int numSamples, int width)
{
    peaks.assign ((size_t) width * 2, 0.0f);
    const int len = juce::jmax (1, viewLength());
    numSamples = juce::jmin (numSamples, b.getNumSamples());
    for (int px = 0; px < width; ++px)
    {
        const int s0 = (int) ((juce::int64) px * len / width);
        const int s1 = juce::jmin (numSamples, (int) ((juce::int64) (px + 1) * len / width));
        float mn = 0.0f, mx = 0.0f;
        for (int ch = 0; ch < juce::jmin (2, b.getNumChannels()); ++ch)
        {
            if (s1 <= s0) break;
            auto r = juce::FloatVectorOperations::findMinAndMax (b.getReadPointer (ch, s0), s1 - s0);
            mn = juce::jmin (mn, r.getStart());
            mx = juce::jmax (mx, r.getEnd());
        }
        peaks[(size_t) px * 2] = mn;
        peaks[(size_t) px * 2 + 1] = mx;
    }
}

void WaveformView::drawWave (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour top, juce::Colour bottom) const
{
    const int w = (int) peaks.size() / 2;
    if (w < 2) return;

    float norm = 0.0f;
    for (auto v : peaks) norm = juce::jmax (norm, std::abs (v));
    norm = norm > 1.0e-5f ? 0.95f / norm : 1.0f;

    const float mid = a.getCentreY(), half = a.getHeight() * 0.5f;
    juce::Path p;
    p.startNewSubPath (a.getX(), mid);
    for (int i = 0; i < w; ++i)
        p.lineTo (a.getX() + (float) i, mid - juce::jmax (0.5f, peaks[(size_t) i * 2 + 1] * norm * half));
    for (int i = w - 1; i >= 0; --i)
        p.lineTo (a.getX() + (float) i, mid - juce::jmin (-0.5f, peaks[(size_t) i * 2] * norm * half));
    p.closeSubPath();

    g.setColour (top.withAlpha (0.25f));
    g.strokePath (p, juce::PathStrokeType (3.0f));
    juce::ColourGradient grad (top, a.getX(), a.getY(), bottom, a.getRight(), a.getBottom(), false);
    grad.addColour (0.5, juce::Colours::white);
    g.setGradientFill (grad);
    g.fillPath (p);
}

void WaveformView::paint (juce::Graphics& g)
{
    const auto& th = lnf.theme;
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);

    // panel
    juce::ColourGradient bg (juce::Colour (0x99000000), bounds.getX(), bounds.getY(),
                             th.bgBottom.withAlpha (0.6f), bounds.getRight(), bounds.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (bounds, 12.0f);
    g.setColour (th.accent.withAlpha (0.45f));
    g.drawRoundedRectangle (bounds, 12.0f, 1.3f);

    // a few twinkles like a night sky
    juce::Random rng (42);
    for (int i = 0; i < 40; ++i)
    {
        const float x = bounds.getX() + rng.nextFloat() * bounds.getWidth();
        const float y = bounds.getY() + rng.nextFloat() * bounds.getHeight();
        g.setColour (juce::Colours::white.withAlpha (0.08f + 0.25f * rng.nextFloat()));
        g.fillEllipse (x, y, 1.6f, 1.6f);
    }

    const auto a = waveArea();
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());

    const double fs = proc.isCapturing() ? proc.getSampleRate() : proc.getSourceRate();
    g.setFont (VoxLookAndFeel::font (12.0f));
    auto header = getLocalBounds().reduced (14, 6).removeFromTop (16);

    // ---- live capture
    if (proc.isCapturing())
    {
        const int n = proc.getCapturedSamples();
        computePeaks (proc.getCaptureBuffer(), n, (int) a.getWidth());
        drawWave (g, a, juce::Colour (0xffff5577), juce::Colour (0xffffb0c0));
        const bool blink = (juce::Time::getMillisecondCounter() / 400) % 2 == 0;
        g.setColour (juce::Colour (0xffff3b5c).withAlpha (blink ? 1.0f : 0.4f));
        g.drawText (juce::String (juce::CharPointer_UTF8 ("CAPTURING \xe2\x80\x94 play your vocal in the DAW, press STOP when done")),
                    header, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.75f));
        g.drawText (fmtTime (n / fs), header, juce::Justification::centredRight);
        return;
    }

    if (! proc.hasSource())
    {
        g.setColour (juce::Colours::white.withAlpha (0.75f));
        g.setFont (VoxLookAndFeel::font (16.0f));
        g.drawText ("Press CAPTURE and play your vocal", a.withTrimmedBottom (a.getHeight() * 0.3f), juce::Justification::centred);
        g.setFont (VoxLookAndFeel::font (12.0f, false));
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawText ("...or drop an audio file here / click to load one", a.withTrimmedTop (a.getHeight() * 0.35f), juce::Justification::centred);
        return;
    }

    // ---- result view
    if (showResult && proc.hasResult())
    {
        const auto& res = proc.getResult();
        const int len = res.clip.getNumSamples();
        const juce::String key = "R" + juce::String (len) + "_" + juce::String ((juce::pointer_sized_int) res.clip.getReadPointer (0))
                               + "_" + juce::String ((int) a.getWidth());
        if (key != cacheKey) { computePeaks (res.clip, len, (int) a.getWidth()); cacheKey = key; }

        // beat grid aligned to the word onset
        const double beat = proc.getTiming().noteToSamples (0.25);
        if (beat > 8)
        {
            for (int k = -64; k <= 64; ++k)
            {
                const double s = res.wordOffset + k * beat;
                if (s < 0 || s > len) continue;
                const float x = sampleToX ((int) s);
                g.setColour (juce::Colours::white.withAlpha (k % 4 == 0 ? 0.16f : 0.06f));
                g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
            }
        }

        drawWave (g, a, th.accent, th.accentHi);

        if (res.wordOffset > 0 && res.wordOffset <= len)
        {
            const float x = juce::jmin (sampleToX (res.wordOffset), a.getRight() - 1.0f);
            g.setColour (juce::Colours::white);
            g.drawVerticalLine ((int) x, a.getY() - 6, a.getBottom() + 6);
            g.setFont (VoxLookAndFeel::font (10.0f));
            g.drawText ("WORD", juce::Rectangle<float> (x - 40, a.getBottom() + 4, 80, 14), juce::Justification::centred);
        }

        if (proc.isPlayingBack() && proc.isPlayingPreview())
        {
            const float x = sampleToX ((int) (proc.getPlaybackProgress() * res.preview.getNumSamples()));
            if (x <= a.getRight())
            {
                g.setColour (th.accentHi);
                g.fillRect (x - 1.0f, a.getY(), 2.0f, a.getHeight());
            }
        }

        g.setFont (VoxLookAndFeel::font (12.0f));
        g.setColour (th.accentHi);
        g.drawText ("RESULT", header, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.75f));
        g.drawText ("clip " + fmtTime (len / fs), header, juce::Justification::centredRight);
        return;
    }

    // ---- source view with selection
    const auto& src = proc.getSource();
    const juce::String key = "S" + juce::String (src.getNumSamples()) + "_" + juce::String ((juce::pointer_sized_int) src.getReadPointer (0))
                           + "_" + juce::String ((int) a.getWidth());
    if (key != cacheKey) { computePeaks (src, src.getNumSamples(), (int) a.getWidth()); cacheKey = key; }

    drawWave (g, a, th.accentHi, th.accent);

    const auto sel = proc.selection;
    if (! sel.isEmpty())
    {
        const float x0 = sampleToX (sel.getStart()), x1 = sampleToX (sel.getEnd());
        // dim outside
        g.setColour (juce::Colour (0x77000000));
        g.fillRect (juce::Rectangle<float> (a.getX(), a.getY() - 8, x0 - a.getX(), a.getHeight() + 16));
        g.fillRect (juce::Rectangle<float> (x1, a.getY() - 8, a.getRight() - x1, a.getHeight() + 16));

        auto box = juce::Rectangle<float> (x0, a.getY() - 8, juce::jmax (2.0f, x1 - x0), a.getHeight() + 16);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (th.accent.withAlpha (0.5f));
        g.drawRoundedRectangle (box.expanded (2.0f), 5.0f, 3.0f);
        g.setColour (juce::Colours::white);
        g.drawRoundedRectangle (box, 4.0f, 1.6f);
        for (float hx : { x0, x1 })
            g.fillRoundedRectangle (hx - 3.0f, box.getCentreY() - 12.0f, 6.0f, 24.0f, 3.0f);

        if (proc.isPlayingBack() && ! proc.isPlayingPreview())
        {
            const float px = x0 + (x1 - x0) * (float) proc.getPlaybackProgress();
            g.setColour (th.accentHi);
            g.fillRect (px - 1.0f, a.getY(), 2.0f, a.getHeight());
        }
    }

    g.setFont (VoxLookAndFeel::font (12.0f));
    g.setColour (th.accentHi);
    g.drawText ("WORD  -  drag to select, click a word to auto-select", header, juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.75f));
    g.drawText (fmtTime (sel.getStart() / fs) + " / " + fmtTime (sel.getLength() / fs), header, juce::Justification::centredRight);
}

//==============================================================================
void WaveformView::mouseMove (const juce::MouseEvent& e)
{
    if (showResult || ! proc.hasSource() || proc.isCapturing()) { setMouseCursor (juce::MouseCursor::NormalCursor); return; }
    const float x0 = sampleToX (proc.selection.getStart()), x1 = sampleToX (proc.selection.getEnd());
    const float x = (float) e.x;
    if (std::abs (x - x0) < 7 || std::abs (x - x1) < 7) setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    else if (x > x0 && x < x1) setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    else setMouseCursor (juce::MouseCursor::IBeamCursor);
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    dragMode = DragMode::none;
    if (proc.isCapturing()) return;
    if (! proc.hasSource()) { if (onEmptyClicked) onEmptyClicked(); return; }
    if (showResult) return;

    const float x = (float) e.x;
    const float x0 = sampleToX (proc.selection.getStart()), x1 = sampleToX (proc.selection.getEnd());
    dragOrigSel = proc.selection;
    dragAnchor = xToSample (x);
    if (std::abs (x - x0) < 7) dragMode = DragMode::start;
    else if (std::abs (x - x1) < 7) dragMode = DragMode::end;
    else if (x > x0 && x < x1) dragMode = DragMode::move;
    else dragMode = DragMode::create;
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMode == DragMode::none) return;
    const int n = proc.getSource().getNumSamples();
    const int s = xToSample ((float) e.x);
    const int minLen = (int) (0.02 * proc.getSourceRate());
    auto& sel = proc.selection;
    switch (dragMode)
    {
        case DragMode::start:  sel.setStart (juce::jlimit (0, sel.getEnd() - minLen, s)); break;
        case DragMode::end:    sel.setEnd (juce::jlimit (sel.getStart() + minLen, n, s)); break;
        case DragMode::move:
        {
            const int d = juce::jlimit (-dragOrigSel.getStart(), n - dragOrigSel.getEnd(), s - dragAnchor);
            sel = dragOrigSel + d;
            break;
        }
        case DragMode::create:
            if (e.getDistanceFromDragStartX() != 0)
                sel = { juce::jmin (dragAnchor, s), juce::jmax (dragAnchor, s) };
            break;
        case DragMode::none: break;
    }
    repaint();
}

void WaveformView::mouseUp (const juce::MouseEvent& e)
{
    if (dragMode == DragMode::none) return;
    const int minLen = (int) (0.02 * proc.getSourceRate());
    if (dragMode == DragMode::create && std::abs (e.getDistanceFromDragStartX()) < 3)
    {
        auto w = vox::findWordAround (proc.getSource(), proc.getSourceRate(), dragAnchor);
        proc.selection = w.isEmpty() ? dragOrigSel : w;
    }
    if (proc.selection.getLength() < minLen)
        proc.selection = dragOrigSel;
    dragMode = DragMode::none;
    repaint();
    if (onSelectionChanged) onSelectionChanged();
}

void WaveformView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (showResult || ! proc.hasSource() || proc.isCapturing()) return;
    auto w = vox::findWordAround (proc.getSource(), proc.getSourceRate(), xToSample ((float) e.x));
    if (! w.isEmpty())
    {
        proc.selection = w;
        repaint();
        if (onSelectionChanged) onSelectionChanged();
    }
}
