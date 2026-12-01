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
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const float a = startA + pos * (endA - startA);
        const bool on = s.isEnabled();

        // outer glow ring
        juce::Path track;
        track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, startA, endA, true);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path val;
        val.addCentredArc (c.x, c.y, r - 3, r - 3, 0, startA, a, true);
        g.setColour (theme.accent.withAlpha (on ? 0.35f : 0.1f));
        g.strokePath (val, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (on ? theme.accentHi : theme.accent.withAlpha (0.4f));
        g.strokePath (val, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // knob body
        const float kr = r - 10.0f;
        juce::ColourGradient body (juce::Colour (0xff3a3550), c.x, c.y - kr, juce::Colour (0xff0b0912), c.x, c.y + kr, false);
        g.setGradientFill (body);
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);

        // pointer
        const float px = c.x + std::sin (a) * (kr - 5), py = c.y - std::cos (a) * (kr - 5);
        g.setColour (theme.accentHi);
        g.fillEllipse (px - 3, py - 3, 6, 6);
        g.setColour (theme.accent.withAlpha (0.4f));
        g.fillEllipse (px - 6, py - 6, 12, 12);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float, float, float,
                           juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style == juce::Slider::LinearBar)
        {
            auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (0.5f);
            g.setColour (juce::Colour (0x88000000));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (theme.accent.withAlpha (0.7f));
            g.drawRoundedRectangle (r, 6.0f, 1.2f);
            return;
        }
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, 0, 0, 0, style, s);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                               bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const float rad = juce::jmin (8.0f, r.getHeight() * 0.3f);
        const auto style = b.getProperties()["style"].toString();
        const bool on = b.getToggleState();

        if (style == "light")         // big white-ish button (CAPTURE)
        {
            juce::ColourGradient gr (juce::Colours::white.withAlpha (0.95f), r.getX(), r.getY(),
                                     juce::Colour (0xffd9d4ea), r.getX(), r.getBottom(), false);
            g.setGradientFill (gr);
            g.fillRoundedRectangle (r, rad);
            if (on)
            {
                g.setColour (juce::Colour (0xffff3b5c));
                g.drawRoundedRectangle (r.reduced (1.0f), rad, 2.5f);
            }
        }
        else if (style == "primary" || on)
        {
            juce::ColourGradient gr (theme.accent.brighter (0.2f), r.getX(), r.getY(),
                                     theme.accent.darker (0.5f), r.getX(), r.getBottom(), false);
            g.setGradientFill (gr);
            g.fillRoundedRectangle (r, rad);
            g.setColour (theme.accentHi.withAlpha (0.8f));
            g.drawRoundedRectangle (r, rad, 1.2f);
        }
        else
        {
            g.setColour (juce::Colour (0x66000000));
            g.fillRoundedRectangle (r, rad);
            g.setColour (theme.accent.withAlpha (0.55f));
            g.drawRoundedRectangle (r, rad, 1.2f);
        }

        if (over || down)
        {
            g.setColour (juce::Colours::white.withAlpha (down ? 0.18f : 0.08f));
            g.fillRoundedRectangle (r, rad);
        }
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const bool light = b.getProperties()["style"].toString() == "light";
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.setColour (light ? juce::Colour (0xff2a2140) : juce::Colours::white.withAlpha (b.isEnabled() ? 1.0f : 0.4f));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 2), juce::Justification::centred, 1);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (juce::Colour (0x88000000));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (theme.accent.withAlpha (0.7f));
        g.drawRoundedRectangle (r, 6.0f, 1.2f);
        juce::Path arrow;
        const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.fillPath (arrow);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (4, 1, box.getWidth() - 22, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setJustificationType (juce::Justification::centred);
    }
};
