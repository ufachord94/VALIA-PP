#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

struct VoxTheme
{
    juce::Colour accent, accentHi, bgTop, bgBottom, glow;

    static VoxTheme forMode (int mode)
    {
        switch (mode)
        {
            case 1:  return { juce::Colour (0xff2fa8ff), juce::Colour (0xff9fe0ff), juce::Colour (0xff04122a), juce::Colour (0xff0b3a78), juce::Colour (0xff1e6bff) };
            case 2:  return { juce::Colour (0xff19e3c0), juce::Colour (0xffa8fff0), juce::Colour (0xff031a1c), juce::Colour (0xff0a4a4a), juce::Colour (0xff0fb8a0) };
            case 3:  return { juce::Colour (0xffff9a3c), juce::Colour (0xffffd8a8), juce::Colour (0xff1e0d04), juce::Colour (0xff5a2a0c), juce::Colour (0xffff6a1e) };
            default: return { juce::Colour (0xffb04bff), juce::Colour (0xffe9c6ff), juce::Colour (0xff150626), juce::Colour (0xff3c1170), juce::Colour (0xff8a2be2) };
        }
    }
};

// Neon / LED drawing helpers ----------------------------------------------------
namespace led
{
// Real blurred glow around a filled path (use for static / cached layers)
inline void glowFill (juce::Graphics& g, const juce::Path& p, juce::Colour c, int radius)
{
    juce::DropShadow (c, radius, {}).drawForPath (g, p);
}

// Real blurred glow around the outline of a path
inline void glowStroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, int radius, float thickness = 2.0f)
{
    juce::Path stroked;
    juce::PathStrokeType (thickness).createStrokedPath (stroked, p);
    juce::DropShadow (c, radius, {}).drawForPath (g, stroked);
}

// Cheap fake glow around a rounded rectangle (layered strokes, fine for live repaints)
inline void rimGlow (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour c, float strength, int layers = 4)
{
    for (int i = layers; i >= 1; --i)
    {
        g.setColour (c.withAlpha (juce::jlimit (0.0f, 1.0f, strength * 0.22f / (float) i)));
        g.drawRoundedRectangle (r.expanded ((float) i * 1.3f), radius + (float) i * 1.3f, 1.6f);
    }
}

// Horizontal LED light streak with a white-hot core, fading out at both ends
inline void streak (juce::Graphics& g, float x1, float x2, float cy, juce::Colour c, float intensity, float height = 14.0f)
{
    if (x2 <= x1 || intensity <= 0.0f) return;
    const float w = x2 - x1;
    for (int i = 0; i < 4; ++i)
    {
        const float h = height * (1.0f - (float) i * 0.24f);
        const float a = juce::jlimit (0.0f, 1.0f, intensity * (0.05f + (float) i * 0.07f));
        juce::ColourGradient gr (c.withAlpha (0.0f), x1, cy, c.withAlpha (0.0f), x2, cy, false);
        gr.addColour (0.25, c.withAlpha (a * 0.55f));
        gr.addColour (0.5, c.withAlpha (a));
        gr.addColour (0.75, c.withAlpha (a * 0.55f));
        g.setGradientFill (gr);
        g.fillRoundedRectangle (x1, cy - h * 0.5f, w, h, h * 0.5f);
    }
    juce::ColourGradient core (juce::Colours::white.withAlpha (0.0f), x1, cy, juce::Colours::white.withAlpha (0.0f), x2, cy, false);
    core.addColour (0.3, c.brighter (0.6f).withAlpha (juce::jmin (1.0f, 0.55f * intensity)));
    core.addColour (0.5, juce::Colours::white.withAlpha (juce::jmin (1.0f, 0.95f * intensity)));
    core.addColour (0.7, c.brighter (0.6f).withAlpha (juce::jmin (1.0f, 0.55f * intensity)));
    g.setGradientFill (core);
    g.fillRect (x1, cy - 0.8f, w, 1.6f);
}

// Round glowing spark (LED chase highlight)
inline void spark (juce::Graphics& g, float x, float y, juce::Colour c, float size, float intensity)
{
    juce::ColourGradient gr (juce::Colours::white.withAlpha (juce::jmin (1.0f, intensity)), x, y,
                             c.withAlpha (0.0f), x + size, y, true);
    gr.addColour (0.25, c.withAlpha (0.6f * intensity));
    g.setGradientFill (gr);
    g.fillEllipse (x - size, y - size * 0.45f, size * 2.0f, size * 0.9f);
}

// Small LED indicator
inline void dot (juce::Graphics& g, float cx, float cy, float r, juce::Colour c, bool lit)
{
    if (lit)
    {
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (c.withAlpha (0.12f * (float) (4 - i)));
            const float rr = r + (float) i * 2.2f;
            g.fillEllipse (cx - rr, cy - rr, rr * 2, rr * 2);
        }
        juce::ColourGradient gr (juce::Colours::white, cx - r * 0.3f, cy - r * 0.3f, c, cx + r, cy + r, true);
        g.setGradientFill (gr);
    }
    else
    {
        g.setColour (juce::Colour (0xff1a1622));
    }
    g.fillEllipse (cx - r, cy - r, r * 2, r * 2);
    g.setColour (juce::Colours::white.withAlpha (lit ? 0.5f : 0.15f));
    g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 0.8f);
}
} // namespace led

class VoxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VoxTheme theme = VoxTheme::forMode (0);

    VoxLookAndFeel()
    {
        setColour (juce::Label::textColourId, juce::Colours::white);
        setColour (juce::Slider::textBoxTextColourId, juce::Colours::white.withAlpha (0.85f));
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::textColourId, juce::Colours::white);
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0x66000000));
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff141020));
        setColour (juce::PopupMenu::textColourId, juce::Colours::white);
        setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff141020));
        setColour (juce::TextEditor::textColourId, juce::Colours::white);
        setColour (juce::CaretComponent::caretColourId, juce::Colours::white);
    }

    void setTheme (const VoxTheme& t)
    {
        theme = t;
        setColour (juce::PopupMenu::highlightedBackgroundColourId, t.accent.withAlpha (0.6f));
    }

    static juce::Font font (float size, bool bold = true)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::Font getLabelFont (juce::Label&) override { return font (12.0f); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (14.0f, h * 0.42f)); }
    juce::Font getPopupMenuFont() override { return font (14.0f, false); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startA, float endA, juce::Slider& s) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const float a = startA + pos * (endA - startA);
        const bool on = s.isEnabled();
        const float ar = r - 3.0f;

        // dim LED track
        juce::Path track;
        track.addCentredArc (c.x, c.y, ar, ar, 0, startA, endA, true);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // lit LED arc: layered bloom + bright core + white-hot centre line
        juce::Path val;
        val.addCentredArc (c.x, c.y, ar, ar, 0, startA, a, true);
        if (on)
        {
            const float widths[] = { 18.0f, 13.0f, 9.0f };
            const float alphas[] = { 0.06f, 0.12f, 0.22f };
            for (int i = 0; i < 3; ++i)
            {
                g.setColour (theme.accent.withAlpha (alphas[i]));
                g.strokePath (val, juce::PathStrokeType (widths[i], juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }
        g.setColour (on ? theme.accent.brighter (0.3f) : theme.accent.withAlpha (0.4f));
        g.strokePath (val, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white.withAlpha (on ? 0.85f : 0.3f));
        g.strokePath (val, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // knob body with glowing rim
        const float kr = r - 11.0f;
        juce::ColourGradient body (juce::Colour (0xff3a3550), c.x, c.y - kr, juce::Colour (0xff0b0912), c.x, c.y + kr, false);
        g.setGradientFill (body);
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
        g.setColour (theme.accent.withAlpha (0.25f));
        g.drawEllipse (c.x - kr - 1.5f, c.y - kr - 1.5f, kr * 2 + 3, kr * 2 + 3, 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);

        // pointer LED
        led::dot (g, c.x + std::sin (a) * (kr - 6), c.y - std::cos (a) * (kr - 6), 2.6f, theme.accentHi, on);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float, float, float,
                           juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style == juce::Slider::LinearBar)
        {
            auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (0.5f);
            led::rimGlow (g, r, 6.0f, theme.accent, 0.9f, 3);
            g.setColour (juce::Colour (0xaa000000));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (theme.accent.withAlpha (0.9f));
            g.drawRoundedRectangle (r, 6.0f, 1.2f);
            return;
        }
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, 0, 0, 0, style, s);
    }

    static bool isLedToggle (juce::Button& b) { return b.getClickingTogglesState() && b.getProperties()["style"].toString().isEmpty(); }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                               bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (4.0f);
        const float rad = juce::jmin (8.0f, r.getHeight() * 0.3f);
        const auto style = b.getProperties()["style"].toString();
        const bool on = b.getToggleState();
        const bool ledToggle = isLedToggle (b);

        if (style == "light")         // big white "glass" button (CAPTURE)
        {
            led::rimGlow (g, r, rad, on ? juce::Colour (0xffff3b5c) : juce::Colours::white, on ? 1.4f : 0.9f);
            juce::ColourGradient gr (juce::Colours::white.withAlpha (0.97f), r.getX(), r.getY(),
                                     juce::Colour (0xffd9d4ea), r.getX(), r.getBottom(), false);
            g.setGradientFill (gr);
            g.fillRoundedRectangle (r, rad);
            if (on)
            {
                g.setColour (juce::Colour (0xffff3b5c));
                g.drawRoundedRectangle (r.reduced (1.0f), rad, 2.5f);
            }
        }
        else if (style == "primary" || (on && ! ledToggle))
        {
            led::rimGlow (g, r, rad, theme.accent, 1.5f);
            juce::ColourGradient gr (theme.accent.brighter (0.25f), r.getX(), r.getY(),
                                     theme.accent.darker (0.5f), r.getX(), r.getBottom(), false);
            g.setGradientFill (gr);
            g.fillRoundedRectangle (r, rad);
            g.setColour (theme.accentHi);
            g.drawRoundedRectangle (r, rad, 1.3f);
        }
        else
        {
            led::rimGlow (g, r, rad, theme.accent, on ? 1.3f : 0.6f, 3);
            g.setColour (juce::Colour (0x88000000));
            g.fillRoundedRectangle (r, rad);
            g.setColour (theme.accent.withAlpha (on ? 1.0f : 0.6f));
            g.drawRoundedRectangle (r, rad, 1.2f);
        }

        // glass reflection: thin LED line along the top edge
        led::streak (g, r.getX() + rad, r.getRight() - rad, r.getY() + 1.0f,
                     style == "light" ? juce::Colours::white : theme.accentHi, style == "light" ? 0.5f : 0.45f, 5.0f);

        if (ledToggle)
            led::dot (g, r.getX() + 10.0f, r.getCentreY(), 3.4f, theme.accentHi, on);

        if (over || down)
        {
            g.setColour (juce::Colours::white.withAlpha (down ? 0.16f : 0.07f));
            g.fillRoundedRectangle (r, rad);
        }
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const bool light = b.getProperties()["style"].toString() == "light";
        auto area = b.getLocalBounds().reduced (4, 2);
        const bool ledT = isLedToggle (b);
        if (ledT)
            area.removeFromLeft (16);
        g.setFont (ledT ? font (12.0f) : getTextButtonFont (b, b.getHeight()));
        g.setColour (light ? juce::Colour (0xff2a2140)
                           : juce::Colours::white.withAlpha (! b.isEnabled() ? 0.4f : (isLedToggle (b) && ! b.getToggleState() ? 0.65f : 1.0f)));
        g.drawFittedText (b.getButtonText(), area, juce::Justification::centred, 1);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (3.0f);
        led::rimGlow (g, r, 6.0f, theme.accent, 0.7f, 3);
        g.setColour (juce::Colour (0xaa000000));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (theme.accent.withAlpha (0.85f));
        g.drawRoundedRectangle (r, 6.0f, 1.2f);
        juce::Path arrow;
        const float ax = (float) w - 15.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour (theme.accentHi);
        g.fillPath (arrow);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (5, 2, box.getWidth() - 24, box.getHeight() - 4);
        label.setFont (getComboBoxFont (box));
        label.setJustificationType (juce::Justification::centred);
    }
};
