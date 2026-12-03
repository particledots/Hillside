// Envra ASDR's look (0.3.0, mock-up approved 2026-12-03): the "gold sections" look of the Anamnesis panel. Black
// panel, gold hairline frames and flow lines, cream caps, blue lamps as the only colour (meaning on or chosen), spaced
// capitals, the title in Marcellus between two ornament lines. Colours, fonts and drawing helpers are taken from the
// Anamnesis plugin (also particledots). The code keeps the project's first name, Hillside, inside.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace HsStyle
{
    inline juce::Colour panel()    { return juce::Colour (0xFF0B0B0C); }
    inline juce::Colour gold()     { return juce::Colour (0xFFB08D57); }   // frames, lines, outlines
    inline juce::Colour goldText() { return juce::Colour (0xFFD4B27A); }   // the title and section titles
    inline juce::Colour text()     { return juce::Colour (0xFFE8E1D0); }   // labels, chosen settings
    inline juce::Colour soft()     { return juce::Colour (0xFFB5AC98); }   // labels of switches that are off
    inline juce::Colour muted()    { return juce::Colour (0xFFA39886); }   // values, choices not chosen
    inline juce::Colour faint()    { return juce::Colour (0xFF5E574B); }
    inline juce::Colour lamp()     { return juce::Colour (0xFF4C9BFF); }
    inline juce::Colour lampFill() { return juce::Colour (0xFF1B3A66); }   // a lit round button
    inline juce::Colour skirt()    { return juce::Colour (0xFF121212); }
    inline juce::Colour skirtLine(){ return juce::Colour (0xFF2E2A22); }
    inline juce::Colour cap()      { return juce::Colour (0xFFE9E2D2); }
    inline juce::Colour capLine()  { return juce::Colour (0xFFBFB6A2); }
    inline juce::Colour pointer()  { return juce::Colour (0xFF161514); }
    inline juce::Colour menu()     { return juce::Colour (0xFF16161A); }

    // The title is centred and must stay between these two x positions at every window size (inside the two gold
    // ornament lines; checked by HillsideCheck, also in the drawn pixels).
    inline constexpr const char* kTitle = "ENVRA ASDR";
    inline constexpr float titleLeft = 262.0f, titleRight = 518.0f, titleSize = 29.0f, titleBaseline = 33.0f;
    inline constexpr float ornamentLeftStart = 152.0f, ornamentLeftEnd = 254.0f,
                           ornamentRightStart = 526.0f, ornamentRightEnd = 628.0f;

    // Space Grotesk and Marcellus, built in, so every Mac and the check measure the same.
    juce::Font font (float size, float spacing = 0.0f);
    juce::Font titleFont();

    inline float widthOf (const juce::String& s, const juce::Font& f)
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, s, 0.0f, 0.0f);
        return ga.getBoundingBox (0, -1, true).getWidth();
    }

    // Every text the panel draws goes through textIn with the room it has; the check records them and verifies that
    // each fits.
    struct DrawnText { juce::String text; float width, room; };
    inline std::vector<DrawnText>* textLog = nullptr;       // set by HillsideCheck only
    inline void noteText (const juce::String& s, const juce::Font& f, float room)
    {
        if (textLog != nullptr) textLog->push_back ({ s, widthOf (s, f), room });
    }

    // Text centred on x (or starting / ending at x), with y as its baseline.
    inline void textIn (juce::Graphics& g, const juce::String& s, const juce::Font& f, float x, float y, juce::Colour c,
                        juce::Justification just, float room)
    {
        noteText (s, f, room);
        g.setColour (c);
        g.setFont (f);
        const float asc = f.getAscent(), h = f.getHeight(), w = 600.0f;
        juce::Rectangle<float> r;
        if (just == juce::Justification::centredLeft)       r = { x, y - asc, w, h };
        else if (just == juce::Justification::centredRight) r = { x - w, y - asc, w, h };
        else                                                 r = { x - w * 0.5f, y - asc, w, h };
        g.drawText (s, r, just, false);
    }

    // A lamp: lit = blue with a soft halo; off = a thin ring.
    inline void drawLamp (juce::Graphics& g, float cx, float cy, bool lit, float r = 3.2f)
    {
        if (lit)
        {
            g.setColour (lamp().withAlpha (0.22f));
            g.fillEllipse (cx - r * 2.2f, cy - r * 2.2f, r * 4.4f, r * 4.4f);
            g.setColour (lamp());
            g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        }
        else
        {
            g.setColour (muted());
            g.drawEllipse (cx - r + 0.3f, cy - r + 0.3f, r * 2.0f - 0.6f, r * 2.0f - 0.6f, 0.9f);
        }
    }
}
