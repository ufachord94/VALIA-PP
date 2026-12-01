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

juce::Path WaveformView::wavePath (juce::Rectangle<float> a) const
{
    juce::Path p;
    const int w = (int) peaks.size() / 2;
    if (w < 2) return p;

    float norm = 0.0f;
    for (auto v : peaks) norm = juce::jmax (norm, std::abs (v));
    norm = norm > 1.0e-5f ? 0.92f / norm : 1.0f;

    const float mid = a.getCentreY(), half = a.getHeight() * 0.5f;
    p.startNewSubPath (a.getX(), mid);
    for (int i = 0; i < w; ++i)
        p.lineTo (a.getX() + (float) i, mid - juce::jmax (0.6f, peaks[(size_t) i * 2 + 1] * norm * half));
    for (int i = w - 1; i >= 0; --i)
        p.lineTo (a.getX() + (float) i, mid - juce::jmin (-0.6f, peaks[(size_t) i * 2] * norm * half));
    p.closeSubPath();
    return p;
}

void WaveformView::drawWave (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour top, juce::Colour bottom, bool realGlow) const
{
    const auto p = wavePath (a);
    if (p.isEmpty()) return;

    if (realGlow)
    {
        led::glowFill (g, p, top.withAlpha (0.95f), 14);   // wide neon bloom
        led::glowFill (g, p, bottom.withAlpha (0.9f), 5);  // tight inner bloom
    }
    else
    {
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (top.withAlpha (0.10f * (float) (4 - i)));
            g.strokePath (p, juce::PathStrokeType ((float) i * 3.0f));
        }
    }
    // white-hot core fading to the accent at the edges (like a lit LED strip)
    juce::ColourGradient grad (bottom, a.getX(), a.getY(), bottom, a.getX(), a.getBottom(), false);
    grad.addColour (0.35, juce::Colours::white);
    grad.addColour (0.5, juce::Colours::white);
    grad.addColour (0.65, juce::Colours::white);
    g.setGradientFill (grad);
    g.fillPath (p);
}

juce::Image WaveformView::renderLayer (float scale, std::function<void (juce::Graphics&)> painter) const
{
    juce::Image img (juce::Image::ARGB, juce::jmax (1, juce::roundToInt (getWidth() * scale)),
                     juce::jmax (1, juce::roundToInt (getHeight() * scale)), true);
    juce::Graphics ig (img);
    ig.addTransform (juce::AffineTransform::scale (scale));
    painter (ig);
    return img;
}

void WaveformView::drawFrame (juce::Graphics& g, float scale)
{
    const auto& th = lnf.theme;
    const juce::String key = juce::String (getWidth()) + "x" + juce::String (getHeight()) + "_" + th.accent.toString() + "_" + juce::String (scale);
    if (key != frameKey || frameLayer.isNull())
    {
        frameKey = key;
        frameLayer = renderLayer (scale, [this, &th] (juce::Graphics& fg)
        {
            auto bounds = getLocalBounds().toFloat().reduced (2.0f);
            juce::ColourGradient bg (juce::Colour (0xb0000000), bounds.getX(), bounds.getY(),
                                     th.bgBottom.withAlpha (0.65f), bounds.getRight(), bounds.getBottom(), false);
            fg.setGradientFill (bg);
            fg.fillRoundedRectangle (bounds, 12.0f);

            // inner glow along the edges (LED rim)
            juce::Path rim;
            rim.addRoundedRectangle (bounds, 12.0f);
            {
                juce::Graphics::ScopedSaveState ss (fg);
                fg.reduceClipRegion (rim);
                led::glowStroke (fg, rim, th.accent.withAlpha (0.9f), 16, 3.0f);
            }

            juce::Random rng (42);
            for (int i = 0; i < 46; ++i)
            {
                const float x = bounds.getX() + rng.nextFloat() * bounds.getWidth();
                const float y = bounds.getY() + rng.nextFloat() * bounds.getHeight();
                fg.setColour (juce::Colours::white.withAlpha (0.08f + 0.3f * rng.nextFloat()));
                fg.fillEllipse (x, y, 1.6f, 1.6f);
            }

            fg.setColour (th.accentHi.withAlpha (0.9f));
            fg.drawRoundedRectangle (bounds, 12.0f, 1.3f);
            led::streak (fg, bounds.getX() + 30, bounds.getRight() - 30, bounds.getY() + 0.5f, th.accentHi, 0.8f, 8.0f);
            led::streak (fg, bounds.getX() + 60, bounds.getRight() - 60, bounds.getBottom() - 0.5f, th.accentHi, 0.6f, 8.0f);
        });
    }
    g.setOpacity (1.0f);
    g.drawImage (frameLayer, getLocalBounds().toFloat());
}

void WaveformView::paint (juce::Graphics& g)
{
    const auto& th = lnf.theme;
    const float scale = juce::jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    drawFrame (g, scale);

    const auto a = waveArea();
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());

    const double fs = proc.isCapturing() ? proc.getSampleRate() : proc.getSourceRate();
    g.setFont (VoxLookAndFeel::font (12.0f));
    auto header = getLocalBounds().reduced (14, 6).removeFromTop (16);

    // ---- live capture (no cache, cheap glow)
    if (proc.isCapturing())
    {
        const int n = proc.getCapturedSamples();
        computePeaks (proc.getCaptureBuffer(), n, (int) a.getWidth());
        cacheKey = {};
        drawWave (g, a, juce::Colour (0xffff3b5c), juce::Colour (0xffff9db0), false);
        const bool blink = (juce::Time::getMillisecondCounter() / 400) % 2 == 0;
        led::dot (g, (float) header.getX() + 5.0f, (float) header.getCentreY(), 4.0f, juce::Colour (0xffff3b5c), blink);
        g.setColour (juce::Colour (0xffff7088));
        g.drawText ("REC  -  play your vocal in the DAW, press STOP when done", header.withTrimmedLeft (16), juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawText (fmtTime (n / fs), header, juce::Justification::centredRight);
        return;
    }

    if (! proc.hasSource())
    {
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.setFont (VoxLookAndFeel::font (16.0f));
        g.drawText ("Press CAPTURE and play your vocal", a.withTrimmedBottom (a.getHeight() * 0.3f), juce::Justification::centred);
        g.setFont (VoxLookAndFeel::font (12.0f, false));
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawText ("...or drop an audio file here / click to load one", a.withTrimmedTop (a.getHeight() * 0.35f), juce::Justification::centred);
        return;
    }

    const bool resultView = showResult && proc.hasResult();
    const auto& buf = resultView ? proc.getResult().clip : proc.getSource();
    const juce::Colour cTop = resultView ? th.accent : th.accentHi;
    const juce::Colour cBottom = resultView ? th.accentHi : th.accent;
    const juce::String key = juce::String (resultView ? "R" : "S") + juce::String (buf.getNumSamples()) + "_"
                           + juce::String ((juce::pointer_sized_int) buf.getReadPointer (0)) + "_" + juce::String ((int) a.getWidth())
                           + "_" + th.accent.toString() + "_" + juce::String (scale);
    if (key != cacheKey || waveLayer.isNull())
    {
        computePeaks (buf, buf.getNumSamples(), (int) a.getWidth());
        cacheKey = key;
        waveLayer = renderLayer (scale, [&] (juce::Graphics& wg) { drawWave (wg, a, cTop, cBottom, true); });
    }

    // ---- result view
    if (resultView)
    {
        const auto& res = proc.getResult();
        const int len = res.clip.getNumSamples();

        // beat grid aligned to the word onset
        const double beat = proc.getTiming().noteToSamples (0.25);
        if (beat > 8)
        {
            for (int k = -64; k <= 64; ++k)
            {
                const double s = res.wordOffset + k * beat;
                if (s < 0 || s > len) continue;
                const float x = sampleToX ((int) s);
                g.setColour (th.accentHi.withAlpha (k % 4 == 0 ? 0.22f : 0.08f));
                g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
            }
        }

        g.setOpacity (1.0f);
        g.drawImage (waveLayer, getLocalBounds().toFloat());

        if (res.wordOffset > 0 && res.wordOffset <= len)
        {
            const float x = juce::jmin (sampleToX (res.wordOffset), a.getRight() - 1.0f);
            for (int i = 3; i >= 1; --i)
            {
                g.setColour (th.accentHi.withAlpha (0.12f * (float) (4 - i)));
                g.fillRect (x - (float) i * 1.5f, a.getY() - 6, (float) i * 3.0f, a.getHeight() + 12);
            }
            g.setColour (juce::Colours::white);
            g.fillRect (x - 0.6f, a.getY() - 6, 1.2f, a.getHeight() + 12);
            g.setFont (VoxLookAndFeel::font (10.0f));
            g.drawText ("WORD", juce::Rectangle<float> (x - 40, a.getBottom() + 5, 80, 14), juce::Justification::centred);
        }

        if (proc.isPlayingBack() && proc.isPlayingPreview())
        {
            const float x = sampleToX ((int) (proc.getPlaybackProgress() * res.preview.getNumSamples()));
            if (x <= a.getRight())
            {
                for (int i = 3; i >= 1; --i)
                {
                    g.setColour (th.accentHi.withAlpha (0.15f * (float) (4 - i)));
                    g.fillRect (x - (float) i * 2.0f, a.getY(), (float) i * 4.0f, a.getHeight());
                }
                g.setColour (juce::Colours::white);
                g.fillRect (x - 1.0f, a.getY(), 2.0f, a.getHeight());
            }
        }

        g.setFont (VoxLookAndFeel::font (12.0f));
        g.setColour (th.accentHi);
        g.drawText ("RESULT", header, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawText ("clip " + fmtTime (len / fs), header, juce::Justification::centredRight);
        return;
    }

    // ---- source view with selection
    g.setOpacity (1.0f);
        g.drawImage (waveLayer, getLocalBounds().toFloat());

    const auto sel = proc.selection;
    if (! sel.isEmpty())
    {
        const float x0 = sampleToX (sel.getStart()), x1 = sampleToX (sel.getEnd());
        g.setColour (juce::Colour (0x88000000));
        g.fillRect (juce::Rectangle<float> (a.getX(), a.getY() - 8, x0 - a.getX(), a.getHeight() + 16));
        g.fillRect (juce::Rectangle<float> (x1, a.getY() - 8, a.getRight() - x1, a.getHeight() + 16));

        auto box = juce::Rectangle<float> (x0, a.getY() - 8, juce::jmax (2.0f, x1 - x0), a.getHeight() + 16);
        juce::ColourGradient fill (th.accent.withAlpha (0.28f), box.getX(), box.getY(), th.accent.withAlpha (0.10f), box.getX(), box.getBottom(), false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (box, 4.0f);
        led::rimGlow (g, box, 4.0f, th.accentHi, 2.2f, 5);
        g.setColour (juce::Colours::white);
        g.drawRoundedRectangle (box, 4.0f, 1.8f);
        for (float hx : { x0, x1 })
        {
            led::rimGlow (g, { hx - 3.0f, box.getCentreY() - 12.0f, 6.0f, 24.0f }, 3.0f, th.accentHi, 2.0f, 3);
            g.setColour (juce::Colours::white);
            g.fillRoundedRectangle (hx - 3.0f, box.getCentreY() - 12.0f, 6.0f, 24.0f, 3.0f);
        }
        if (box.getWidth() > 90)
        {
            g.setFont (VoxLookAndFeel::font (9.5f));
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawText ("SELECTED WORD", box.withHeight (16).translated (0, 3), juce::Justification::centred);
        }

        if (proc.isPlayingBack() && ! proc.isPlayingPreview())
        {
            const float px = x0 + (x1 - x0) * (float) proc.getPlaybackProgress();
            for (int i = 3; i >= 1; --i)
            {
                g.setColour (th.accentHi.withAlpha (0.15f * (float) (4 - i)));
                g.fillRect (px - (float) i * 2.0f, a.getY(), (float) i * 4.0f, a.getHeight());
            }
            g.setColour (juce::Colours::white);
            g.fillRect (px - 1.0f, a.getY(), 2.0f, a.getHeight());
        }
    }

    g.setFont (VoxLookAndFeel::font (12.0f));
    g.setColour (th.accentHi);
    g.drawText ("WORD  -  drag to select, click a word to auto-select", header, juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.8f));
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
