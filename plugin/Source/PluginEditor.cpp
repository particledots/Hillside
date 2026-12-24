#include "PluginEditor.h"
#include "Parameters.h"

#include <HsFontData.h>
#include <cmath>

using namespace HsStyle;

// ================================================================================================ fonts
namespace
{
    juce::Typeface::Ptr loadFace (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); }
    juce::Font makeFont (const juce::Typeface::Ptr& face, float size, float spacing)
    {
        // If a font could not be read for any reason, fall back to the system font rather than draw nothing.
        juce::FontOptions o = face != nullptr ? juce::FontOptions (face) : juce::FontOptions();
        juce::Font f (o.withPointHeight (size));
        if (spacing > 0.0f) f = f.withExtraKerningFactor (spacing / f.getHeight());
        return f;
    }
}

juce::Font HsStyle::font (float size, float spacing)
{
    static const auto face = loadFace (HsFontData::SpaceGroteskRegular_ttf, HsFontData::SpaceGroteskRegular_ttfSize);
    return makeFont (face, size, spacing);
}

juce::Font HsStyle::titleFont()
{
    static const auto face = loadFace (HsFontData::MarcellusRegular_ttf, HsFontData::MarcellusRegular_ttfSize);
    return makeFont (face, titleSize, 8.0f);
}

namespace
{
    constexpr auto kLeft = juce::Justification::centredLeft;
    constexpr auto kRight = juce::Justification::centredRight;
    constexpr auto kMid = juce::Justification::centred;

    constexpr float kFaderX[4] = { 62.0f, 148.0f, 235.0f, 322.0f };
    constexpr float kTrackTop = 372.0f, kTrackBottom = 466.0f;
    constexpr float kKnobX = 435.0f, kKnobY = 420.0f, kRing = 31.0f;
    constexpr int kOutY[2] = { 220, 256 };
    constexpr int kGateY = 345, kGateStep = 27;
    constexpr int kStripY = 576;                    // the middle of the bottom strip (Hold, Retrigger)

    // A path with softly rounded corners through the given points.
    juce::Path run (std::initializer_list<juce::Point<float>> pts)
    {
        juce::Path p;
        std::vector<juce::Point<float>> v (pts);
        p.startNewSubPath (v[0]);
        for (size_t i = 1; i < v.size(); ++i) p.lineTo (v[i]);
        return p.createPathWithRoundedCorners (4.0f);
    }
    void dashedStroke (juce::Graphics& g, const juce::Path& p, float w, float on, float off)
    {
        juce::Path d;
        const float dash[2] = { on, off };
        juce::PathStrokeType (w).createDashedStroke (d, p, dash, 2);
        g.fillPath (d);
    }
    void node (juce::Graphics& g, float x, float y)
    {
        g.setColour (HsStyle::panel());
        g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
        g.setColour (HsStyle::gold());
        g.drawEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f, 0.9f);
    }

    float param (const HillsideProcessor& p, const char* id)
    {
        return const_cast<HillsideProcessor&> (p).getValueTreeState().getRawParameterValue (id)->load();
    }

    // Width of a stage on the display for its time: 24 px at 3 ms to 120 px at 12 s, on a log scale.
    float stageWidth (float ms)
    {
        const float x = std::log (juce::jlimit (3.0f, 12000.0f, ms) / 3.0f) / std::log (4000.0f);
        return 24.0f + 96.0f * x;
    }
}

// ================================================================================================ look and feel
HillsideLookAndFeel::HillsideLookAndFeel()
{
    setColour (juce::ComboBox::textColourId, HsStyle::text());
    setColour (juce::ComboBox::arrowColourId, gold());
    setColour (juce::PopupMenu::backgroundColourId, menu());
    setColour (juce::PopupMenu::textColourId, HsStyle::text());
    setColour (juce::PopupMenu::highlightedBackgroundColourId, lampFill());
    setColour (juce::PopupMenu::highlightedTextColourId, HsStyle::text());
    setColour (juce::Label::textColourId, HsStyle::text());
}

// A fader: a gold-edged slot with a cream cap and a dark mark (the ticks beside it are part of the fixed artwork).
void HillsideLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                            juce::Slider::SliderStyle, juce::Slider&)
{
    const float cx = (float) x + (float) w * 0.5f;
    const juce::Rectangle<float> slot (cx - 2.5f, (float) y, 5.0f, (float) h);
    g.setColour (skirt());
    g.fillRoundedRectangle (slot, 2.5f);
    g.setColour (gold());
    g.drawRoundedRectangle (slot, 2.5f, 0.8f);
    g.setColour (cap());
    g.fillRoundedRectangle (cx - 15.0f, pos - 8.0f, 30.0f, 16.0f, 4.0f);
    g.setColour (capLine());
    g.drawRoundedRectangle (cx - 15.0f, pos - 8.0f, 30.0f, 16.0f, 4.0f, 0.8f);
    g.setColour (HsStyle::pointer());
    g.drawLine (cx - 9.0f, pos, cx + 9.0f, pos, 2.0f);
}

// The knob: a black skirt with a cream cap and a dark pointer (its gold range arc is part of the fixed artwork).
void HillsideLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float u = juce::jmin (r.getWidth(), r.getHeight()) / 62.0f;
    const auto c = r.getCentre();
    auto disc = [&] (float radius, juce::Colour fill, juce::Colour edge, float lw)
    {
        g.setColour (fill);
        g.fillEllipse (c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f);
        g.setColour (edge);
        g.drawEllipse (c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f, lw);
    };
    disc (22.0f * u, skirt(), skirtLine(), 1.2f * u);
    disc (16.0f * u, cap(), capLine(), 0.8f * u);
    const float a = start + pos * (end - start);
    const float sx = std::sin (a), sy = -std::cos (a);
    juce::Path p;
    p.startNewSubPath (c.x + 5.0f * u * sx, c.y + 5.0f * u * sy);
    p.lineTo (c.x + 15.0f * u * sx, c.y + 15.0f * u * sy);
    g.setColour (HsStyle::pointer());
    g.strokePath (p, juce::PathStrokeType (2.0f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// An output's on/off switch: a lamp (blue = this output is sent) and its name.
void HillsideLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    const bool on = b.getToggleState();
    const float cy = (float) b.getHeight() * 0.5f;
    drawLamp (g, 9.0f, cy, on, on ? 3.2f : 3.0f);
    textIn (g, b.getButtonText(), HsStyle::font (11.0f, 1.3f), 20.0f, cy + 4.0f, on ? HsStyle::text() : soft(), kLeft,
            (float) b.getWidth() - 20.0f);
}

void HillsideLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    g.setColour (gold());
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 0.8f);
    juce::Path chevron;
    const float cx = (float) w - 13.0f, cy = (float) h * 0.5f;
    chevron.startNewSubPath (cx - 4.0f, cy - 2.5f);
    chevron.lineTo (cx, cy + 2.5f);
    chevron.lineTo (cx + 4.0f, cy - 2.5f);
    g.strokePath (chevron, juce::PathStrokeType (0.9f));
}

void HillsideLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBorderSize (juce::BorderSize<int> (0));
    label.setBounds (4, 0, box.getWidth() - 22, box.getHeight());
    label.setJustificationType (juce::Justification::centred);
    label.setMinimumHorizontalScale (1.0f);
    label.setFont (getComboBoxFont (box));
}

// ================================================================================================ envelope display
EnvelopeView::EnvelopeView (HillsideProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    curveLayer.setInterceptsMouseClicks (false, false);
    curveLayer.setBufferedToImage (true);
    addAndMakeVisible (curveLayer);
    shown = read();
    startTimerHz (30);
}

EnvelopeView::Snap EnvelopeView::read() const
{
    const auto& d = proc.getDisplay();
    Snap s;
    s.stage = d.stage.load();
    s.progress = std::round (d.progress.load() * 400.0f) / 400.0f;
    s.level = std::round (d.shaped.load() * 400.0f) / 400.0f;
    s.gate = d.gate.load();
    s.a = param (proc, HsParams::attack); s.d = param (proc, HsParams::decay); s.s = param (proc, HsParams::sustain);
    s.r = param (proc, HsParams::release); s.shape = param (proc, HsParams::shape);
    s.hold = holding();
    s.rose = d.holdRose.load();
    return s;
}

bool EnvelopeView::holding() const { return param (proc, HsParams::hold) >= 0.5f; }

void EnvelopeView::timerCallback()
{
    using juce::exactlyEqual;
    const Snap now = read();
    if (now == shown) return;
    const bool settings = now.hold != shown.hold || ! (exactlyEqual (now.a, shown.a) && exactlyEqual (now.d, shown.d) && exactlyEqual (now.s, shown.s)
                             && exactlyEqual (now.r, shown.r) && exactlyEqual (now.shape, shown.shape));
    const bool gate = now.gate != shown.gate, stage = now.stage != shown.stage;
    shown = now;
    const auto p = point();
    if (settings) { curveLayer.repaint(); repaint(); }
    else
    {   // only what moved: the point (where it was and where it is), the gate bar, the stage lamps
        if (shownPoint.x >= 0.0f) repaint (pointArea (shownPoint));
        if (p.x >= 0.0f)          repaint (pointArea (p));
        if (gate)                 repaint (barArea());
        if (stage)                repaint (lampArea());
    }
    shownPoint = p;
}

EnvelopeView::Segments EnvelopeView::segments() const
{
    Segments sg { 20.0f, stageWidth (param (proc, HsParams::attack)), stageWidth (param (proc, HsParams::decay)), 90.0f,
                  stageWidth (param (proc, HsParams::release)) };
    // Drawn a little wider than the stage widths themselves, and never wider than the display.
    const float total = sg.a + sg.d + sg.s + sg.r, room = (float) kWidth - 40.0f;
    const float k = juce::jmin (1.35f, room / total);
    sg.a *= k; sg.d *= k; sg.s *= k; sg.r *= k;
    return sg;
}

namespace
{
    constexpr float kBase = 172.0f, kTop = 22.0f;
    float yOf (double level) { return kBase - (float) level * (kBase - kTop); }

    // Hold mode's example picture: the input steps up to 70 % and back to 10 %, and the output follows.
    constexpr float kHoldX0 = 20.0f, kHoldUp = 82.0f, kHoldDown = 262.0f, kHoldEnd = 424.0f;
    constexpr double kExampleTop = 0.7, kExampleBottom = 0.1;

    float holdWidth (float ms) { return 1.35f * stageWidth (ms); }   // the fader's time for a full-range move

    // How far a move of this size has got after the part t of the fader's time (as Slew.cpp moves).
    double slewed (double size, double t, double shape)
    {
        const double k = shape * hillside::kShapeMaxK;
        if (k < 1.0e-4) return juce::jmin (size, t);
        const double c = std::exp (-k) / (1.0 - std::exp (-k));
        return juce::jmin (size, size - ((size + c) * std::exp (-k * t) - c));
    }
    // And the part of the fader's time at which it has got this far.
    double slewTime (double size, double gone, double shape)
    {
        const double k = shape * hillside::kShapeMaxK;
        if (k < 1.0e-4) return gone;
        const double c = std::exp (-k) / (1.0 - std::exp (-k));
        return -std::log ((size - gone + c) / (size + c)) / k;
    }
}

// The panel behind the curve is plain: nothing to draw under the stored picture.
void EnvelopeView::paint (juce::Graphics&) {}

// Hold mode: the example input (dotted gold) and what the outputs make of it, offset included.
void EnvelopeView::paintHoldCurve (juce::Graphics& g)
{
    const Snap s = read();
    const double off = s.s / 100.0, shape = s.shape / 100.0;
    const float up = holdWidth (s.a), down = holdWidth (s.d);
    auto out = [off] (double input) { return yOf (juce::jmin (1.0, input + off)); };

    g.setColour (gold().withAlpha (0.3f));
    for (float x : { kHoldUp, kHoldUp + up, kHoldDown, kHoldDown + down })
    {
        juce::Path p;
        p.startNewSubPath (x, 8.0f);
        p.lineTo (x, (float) kBoxHeight - 8.0f);
        dashedStroke (g, p, 0.8f, 2.0f, 3.0f);
    }

    juce::Path in;
    in.startNewSubPath (kHoldX0, yOf (0.0));
    in.lineTo (kHoldUp, yOf (0.0));
    in.lineTo (kHoldUp, yOf (kExampleTop));
    in.lineTo (kHoldDown, yOf (kExampleTop));
    in.lineTo (kHoldDown, yOf (kExampleBottom));
    in.lineTo (kHoldEnd, yOf (kExampleBottom));
    g.setColour (gold().withAlpha (0.9f));
    dashedStroke (g, in, 1.0f, 1.0f, 2.5f);

    auto build = [&] (bool shaped)
    {
        juce::Path p;
        p.startNewSubPath (kHoldX0, out (0.0));
        p.lineTo (kHoldUp, out (0.0));
        for (int i = 1; i <= 60; ++i)
        {
            const double t = i / 60.0;
            p.lineTo (kHoldUp + (float) t * up, out (slewed (kExampleTop, t, shaped ? shape : 0.0)));
        }
        p.lineTo (kHoldDown, out (kExampleTop));
        for (int i = 1; i <= 60; ++i)
        {
            const double t = i / 60.0;
            p.lineTo (kHoldDown + (float) t * down,
                      out (kExampleTop - slewed (kExampleTop - kExampleBottom, t, shaped ? shape : 0.0)));
        }
        p.lineTo (kHoldEnd, out (kExampleBottom));
        return p;
    };
    g.setColour (muted());
    dashedStroke (g, build (false), 1.0f, 3.0f, 3.0f);
    g.setColour (HsStyle::text());
    g.strokePath (build (true), juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    textIn (g, "INPUT", HsStyle::font (10.0f, 1.0f), 402.0f, 52.0f, goldText(), kRight, 60.0f);
    juce::Path key;
    key.startNewSubPath (408.0f, 48.5f);
    key.lineTo (434.0f, 48.5f);
    g.setColour (gold());
    dashedStroke (g, key, 1.0f, 1.0f, 2.5f);
}

void EnvelopeView::paintCurve (juce::Graphics& g)
{
    const Snap s = read();
    g.setColour (gold().withAlpha (0.6f));
    g.drawRoundedRectangle (0.5f, 0.5f, 443.0f, (float) kBoxHeight - 1.0f, 5.0f, 0.6f);

    // The key, top right.
    textIn (g, "SHAPED", HsStyle::font (10.0f, 1.0f), 402.0f, 22.0f, HsStyle::text(), kRight, 60.0f);
    textIn (g, "LINEAR", HsStyle::font (10.0f, 1.0f), 402.0f, 37.0f, muted(), kRight, 60.0f);
    g.setColour (HsStyle::text());
    g.fillRect (408.0f, 17.8f, 26.0f, 1.4f);
    juce::Path lin;
    lin.startNewSubPath (408.0f, 33.5f);
    lin.lineTo (434.0f, 33.5f);
    g.setColour (muted());
    dashedStroke (g, lin, 1.0f, 3.0f, 3.0f);

    if (s.hold) { paintHoldCurve (g); return; }

    const Segments sg = segments();
    const float xa = sg.x0, xd = xa + sg.a, xs = xd + sg.d, xr = xs + sg.s;
    const double sus = s.s / 100.0;

    // Stage separators.
    g.setColour (gold().withAlpha (0.3f));
    for (float x : { xd, xs, xr })
    {
        juce::Path p;
        p.startNewSubPath (x, 8.0f);
        p.lineTo (x, (float) kBoxHeight - 8.0f);
        dashedStroke (g, p, 0.8f, 2.0f, 3.0f);
    }

    // The curve for the current settings: linear dashed, shaped solid.
    hillside::Curve curve;
    curve.setShape (s.shape / 100.0);
    auto build = [&] (bool shaped)
    {
        juce::Path p;
        auto f = [&] (double x) { return shaped ? curve (x) : x; };
        p.startNewSubPath (xa, yOf (0.0));
        for (int i = 1; i <= 40; ++i) { const double t = i / 40.0; p.lineTo (xa + (float) t * sg.a, yOf (f (t))); }
        for (int i = 1; i <= 40; ++i) { const double t = i / 40.0; p.lineTo (xd + (float) t * sg.d, yOf (1.0 + (sus - 1.0) * f (t))); }
        p.lineTo (xr, yOf (sus));
        for (int i = 1; i <= 40; ++i) { const double t = i / 40.0; p.lineTo (xr + (float) t * sg.r, yOf (sus * (1.0 - f (t)))); }
        return p;
    };
    g.setColour (muted());
    dashedStroke (g, build (false), 1.0f, 3.0f, 3.0f);
    g.setColour (HsStyle::text());
    g.strokePath (build (true), juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Point<float> EnvelopeView::point() const
{
    const Snap s = read();
    if (s.hold)
    {   // the point rides the example picture: rising, falling, steady after the last move, or waiting at the start
        const double off = s.s / 100.0, shape = s.shape / 100.0, progress = s.progress;
        const bool rose = s.stage == (int) hillside::Stage::attack || (s.stage != (int) hillside::Stage::decay && s.rose);
        const double size = rose ? kExampleTop : kExampleTop - kExampleBottom;
        double input = 0.0;
        float x = 0.5f * (kHoldX0 + kHoldUp);
        if (s.stage == (int) hillside::Stage::attack)
        {
            x = kHoldUp + (float) slewTime (size, size * progress, shape) * holdWidth (s.a);
            input = size * progress;
        }
        else if (s.stage == (int) hillside::Stage::decay)
        {
            x = kHoldDown + (float) slewTime (size, size * progress, shape) * holdWidth (s.d);
            input = kExampleTop - size * progress;
        }
        else if (s.stage == (int) hillside::Stage::sustain)
        {
            x = rose ? kHoldDown - 6.0f : kHoldEnd - 6.0f;
            input = rose ? kExampleTop : kExampleBottom;
        }
        return { x, yOf (juce::jmin (1.0, input + off)) };
    }
    const Segments sg = segments();
    const float xa = sg.x0, xd = xa + sg.a, xs = xd + sg.d, xr = xs + sg.s;
    float px = -1.0f;
    switch ((hillside::Stage) s.stage)
    {
        case hillside::Stage::attack:  px = xa + s.progress * sg.a; break;
        case hillside::Stage::decay:   px = xd + s.progress * sg.d; break;
        case hillside::Stage::sustain: px = xs + sg.s * 0.5f; break;
        case hillside::Stage::release: px = xr + s.progress * sg.r; break;
        case hillside::Stage::idle:    if (s.gate) px = xs; break;   // AD envelope resting while the key is held
    }
    return { px, yOf (s.level) };
}

// The live parts: the gate bar, the moving point and the four stage lamps.
void EnvelopeView::paintOverChildren (juce::Graphics& g)
{
    const Snap s = read();
    const Segments sg = segments();
    const float xa = sg.x0, xd = xa + sg.a, xs = xd + sg.d, xr = xs + sg.s;

    if (s.hold)
    {
        const auto p = point();
        drawLamp (g, p.x, p.y, true, 5.0f);
        const float lx[3] = { 115.0f, 215.0f, 322.0f };
        const char* words[3] = { "RISE", "STEADY", "FALL" };
        const int lampStage[3] = { (int) hillside::Stage::attack, (int) hillside::Stage::sustain, (int) hillside::Stage::decay };
        for (int i = 0; i < 3; ++i)
        {
            const bool lit = s.stage == lampStage[i];
            drawLamp (g, lx[i], 208.0f, lit, 4.2f);
            textIn (g, words[i], HsStyle::font (12.0f, 1.0f), lx[i], 231.0f, lit ? HsStyle::text() : muted(), kMid, 70.0f);
        }
        return;
    }
    if (s.gate)
    {
        g.setColour (lamp());
        g.fillRoundedRectangle (xa, (float) kBoxHeight - 11.0f, xr - xa, 3.0f, 1.5f);
    }
    if (const auto p = point(); p.x >= 0.0f) drawLamp (g, p.x, p.y, true, 5.0f);

    // The four stage lamps, under their part of the curve.
    const float lx[4] = { xa + sg.a * 0.5f, xd + sg.d * 0.5f, xs + sg.s * 0.5f, xr + sg.r * 0.5f };
    const char* letters[4] = { "A", "D", "S", "R" };
    for (int i = 0; i < 4; ++i)
    {
        const bool lit = s.stage == i + 1;
        drawLamp (g, lx[i], 208.0f, lit, 4.2f);
        textIn (g, letters[i], HsStyle::font (12.0f), lx[i], 231.0f, lit ? HsStyle::text() : muted(), kMid, 20.0f);
    }
}

// ================================================================================================ Gate button
GateButton::GateButton (HillsideProcessor& p)
    : proc (p), param (p.getValueTreeState().getParameter (HsParams::manualGate))
{
    startTimerHz (30);
}

void GateButton::press (bool down)
{
    if (down == pressed) return;
    pressed = down;
    if (down) { param->beginChangeGesture(); param->setValueNotifyingHost (1.0f); }
    else      { param->setValueNotifyingHost (0.0f); param->endChangeGesture(); }
    repaint();
}

void GateButton::mouseDown (const juce::MouseEvent&) { press (true); }
void GateButton::mouseUp (const juce::MouseEvent&)   { press (false); }

void GateButton::timerCallback()
{
    const float lv = std::round (proc.getDisplay().shaped.load() * 100.0f) / 100.0f;
    const bool gi = proc.getDisplay().gate.load();
    if (gi != gateIn)
        if (auto* parent = getParentComponent()) parent->repaint (598, 122, 20, 20);   // the gate-in lamp
    if (! juce::exactlyEqual (lv, level) || gi != gateIn) { level = lv; gateIn = gi; repaint(); }
}

void GateButton::paint (juce::Graphics& g)
{
    // The button: lights up blue with the envelope, as the module's button glows.
    const bool hold = param != nullptr && proc.getValueTreeState().getRawParameterValue (HsParams::hold)->load() >= 0.5f;
    const float glow = hold ? 0.0f : pressed ? 1.0f : juce::jlimit (0.0f, 1.0f, proc.getDisplay().shaped.load());
    const float r = 24.0f, cx = 36.0f, cy = 36.0f;
    if (glow > 0.0f)
    {
        g.setColour (lamp().withAlpha (0.16f * glow));
        g.fillEllipse (cx - 30.0f, cy - 30.0f, 60.0f, 60.0f);
    }
    g.setColour (skirt().interpolatedWith (lampFill(), glow));
    g.fillEllipse (cx - r, cy - r, 2.0f * r, 2.0f * r);
    g.setColour (glow > 0.0f ? lamp().withAlpha (0.55f + 0.45f * glow) : gold());
    g.drawEllipse (cx - r, cy - r, 2.0f * r, 2.0f * r, 1.1f + 0.5f * glow);
}

// ================================================================================================ Retrigger button
RetrigButton::RetrigButton (HillsideProcessor& p)
    : param (p.getValueTreeState().getParameter (HsParams::retrigger)) {}

void RetrigButton::press (bool down)
{
    if (down == pressed) return;
    pressed = down;
    if (down) { param->beginChangeGesture(); param->setValueNotifyingHost (1.0f); }
    else      { param->setValueNotifyingHost (0.0f); param->endChangeGesture(); }
    repaint();
}

void RetrigButton::mouseDown (const juce::MouseEvent&) { press (true); }
void RetrigButton::mouseUp (const juce::MouseEvent&)   { press (false); }

void RetrigButton::paint (juce::Graphics& g)
{
    const float r = 16.0f, cx = 20.0f, cy = 20.0f;
    if (pressed)
    {
        g.setColour (lamp().withAlpha (0.16f));
        g.fillEllipse (cx - 20.0f, cy - 20.0f, 40.0f, 40.0f);
    }
    g.setColour (pressed ? lampFill() : skirt());
    g.fillEllipse (cx - r, cy - r, 2.0f * r, 2.0f * r);
    g.setColour (pressed ? lamp() : gold());
    g.drawEllipse (cx - r, cy - r, 2.0f * r, 2.0f * r, pressed ? 1.6f : 1.1f);
}

// ================================================================================================ Hold input bar
InputBar::InputBar (HillsideProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void InputBar::timerCallback()
{
    const float v = proc.getDisplay().holdInput.load();
    if (! juce::exactlyEqual (v, shown)) { shown = v; repaint(); }
}

void InputBar::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (gold());
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 0.7f);
    const float level = juce::jlimit (0.0f, 1.0f, proc.getDisplay().holdInput.load());
    if (level > 0.0f)
    {
        const auto in = r.reduced (1.5f);
        g.setColour (HsStyle::text());
        g.fillRoundedRectangle (in.withWidth (juce::jmax (in.getHeight(), in.getWidth() * level)), in.getHeight() * 0.5f);
    }
}

// ================================================================================================ segmented switch
Segmented::Segmented (juce::RangedAudioParameter& p, const juce::StringArray& n)
    : names (n), attachment (p, [this] (float v) { index = juce::roundToInt (v); repaint(); })
{
    attachment.sendInitialUpdate();
}

void Segmented::choose (int i)
{
    i = juce::jlimit (0, names.size() - 1, i);
    attachment.setValueAsCompleteGesture ((float) i);
}

void Segmented::mouseDown (const juce::MouseEvent& e)
{
    if (! isEnabled()) return;
    choose ((int) ((float) e.x / ((float) getWidth() / (float) names.size())));
}

// A row of choices in a gold pill; the chosen one is lit by a blue lamp.
void Segmented::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (gold());
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 0.7f);
    const float w = r.getWidth() / (float) names.size();
    for (int i = 1; i < names.size(); ++i)
        g.fillRect (r.getX() + w * (float) i - 0.35f, r.getY() + 0.5f, 0.7f, r.getHeight() - 1.0f);
    const auto f = HsStyle::font (11.0f, 1.2f);
    for (int i = 0; i < names.size(); ++i)
    {
        const bool on = i == index;
        const auto name = names[i].toUpperCase();
        const float cx = r.getX() + w * ((float) i + 0.5f) + (on ? 4.0f : 0.0f), cy = r.getCentreY();
        textIn (g, name, f, cx, cy + 4.0f, on ? HsStyle::text() : muted(), kMid, w - 16.0f);
        if (on) drawLamp (g, cx - widthOf (name, f) * 0.5f - 7.0f, cy, true, 2.2f);
    }
}

// ================================================================================================ level bar
LevelBar::LevelBar (HillsideProcessor& p, int o) : proc (p), output (o)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void LevelBar::timerCallback()
{
    const int v = proc.getDisplay().sent[output].load();
    if (v != shownValue) { shownValue = v; repaint(); }
}

void LevelBar::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (gold());
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 0.7f);
    const int v = proc.getDisplay().sent[output].load();
    const float level = v > 0 ? (float) v / 16383.0f : 0.0f;
    if (level > 0.0f)
    {
        const auto in = r.reduced (1.5f);
        g.setColour (HsStyle::text());
        g.fillRoundedRectangle (in.withWidth (juce::jmax (in.getHeight(), in.getWidth() * level)), in.getHeight() * 0.5f);
    }
}

// ================================================================================================ pulse lights
PulseLights::PulseLights (HillsideProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    for (int k = 0; k < hillside::kNumPulseOutputs; ++k)
    {
        seenStarts[k] = proc.getDisplay().pulseStarts[k].load();
        shown[k] = proc.getDisplay().pulseOn[k].load();
    }
    startTimerHz (30);
}

void PulseLights::timerCallback()
{
    bool changed = false;
    for (int k = 0; k < hillside::kNumPulseOutputs; ++k)
    {
        const unsigned st = proc.getDisplay().pulseStarts[k].load();
        if (st != seenStarts[k]) { seenStarts[k] = st; hold[k] = 3; }
        else if (hold[k] > 0) --hold[k];
        const bool on = proc.getDisplay().pulseOn[k].load() || hold[k] > 0;
        if (on != shown[k]) { shown[k] = on; changed = true; }
    }
    if (changed) repaint();
    // The numbers beside the switches follow Send as (CC 85, E1, or both).
    const int mode = juce::roundToInt (proc.getValueTreeState().getRawParameterValue (HsParams::sendAs)->load());
    if (mode != sendAsShown)
    {
        sendAsShown = mode;
        if (auto* parent = getParentComponent()) parent->repaint (618, 332, 104, 136);
    }
}

void PulseLights::paint (juce::Graphics& g)
{
    for (int k = 0; k < hillside::kNumPulseOutputs; ++k)
        drawLamp (g, 10.0f, 10.0f + (float) (k * kRowStep), shown[k], 4.2f);
}

// ================================================================================================ panel
HillsidePanel::HillsidePanel (HillsideProcessor& p)
    : proc (p), envelopeView (p), gateButton (p),
      modeSwitch (*p.getValueTreeState().getParameter (HsParams::gateMode), HsParams::gateModeNames),
      envBar (p, hillside::outEnvelope), linBar (p, hillside::outLinear),
      sendAs (*p.getValueTreeState().getParameter (HsParams::sendAs), HsParams::sendAsNames),
      pulseLights (p), inputBar (p), retrigButton (p)
{
    setLookAndFeel (&lnf);
    auto& vts = proc.getValueTreeState();

    // The fixed artwork, drawn once into a stored picture.
    backdrop.setInterceptsMouseClicks (false, false);
    backdrop.setBufferedToImage (true);
    addAndMakeVisible (backdrop);

    addAndMakeVisible (envelopeView);
    const char* faderIds[4] = { HsParams::attack, HsParams::decay, HsParams::sustain, HsParams::release };
    for (int i = 0; i < 4; ++i)
    {
        auto& f = faders[i];
        f.setSliderStyle (juce::Slider::LinearVertical);
        f.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        f.setName (faderIds[i]);
        f.onValueChange = [this] { repaint (20, 478, 346, 40); };
        addAndMakeVisible (f);
        faderAtt[i] = std::make_unique<SliderAttachment> (vts, faderIds[i], f);
    }
    shapeKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    shapeKnob.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    shapeKnob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    shapeKnob.onValueChange = [this] { repaint (390, 498, 92, 20); };
    addAndMakeVisible (shapeKnob);
    shapeAtt = std::make_unique<SliderAttachment> (vts, HsParams::shape, shapeKnob);

    addAndMakeVisible (gateButton);
    addAndMakeVisible (modeSwitch);

    for (int ch = 1; ch <= 16; ++ch) channelBox.addItem (juce::String (ch), ch);
    addAndMakeVisible (channelBox);
    channelAtt = std::make_unique<ComboAttachment> (vts, HsParams::outChannel, channelBox);

    envOn.setButtonText ("ENVELOPE");
    linOn.setButtonText ("LINEAR");
    for (auto* b : { &envOn, &linOn }) addAndMakeVisible (*b);
    envOnAtt = std::make_unique<ButtonAttachment> (vts, HsParams::outEnvOn, envOn);
    linOnAtt = std::make_unique<ButtonAttachment> (vts, HsParams::outLinOn, linOn);
    addAndMakeVisible (envBar);
    addAndMakeVisible (linBar);

    const char* gateNames[4] = { "GATE A", "GATE D", "GATE S", "GATE R" };
    for (int i = 0; i < 4; ++i)
    {
        gateOn[i].setButtonText (gateNames[i]);
        addAndMakeVisible (gateOn[i]);
        gateOnAtt[i] = std::make_unique<ButtonAttachment> (vts, HsParams::gateOnIds[i], gateOn[i]);
    }
    trigOn.setButtonText ("TRIG");
    addAndMakeVisible (trigOn);
    trigOnAtt = std::make_unique<ButtonAttachment> (vts, HsParams::trigOn, trigOn);
    addAndMakeVisible (sendAs);
    addAndMakeVisible (pulseLights);

    holdOn.setButtonText ("HOLD");
    addAndMakeVisible (holdOn);
    holdAtt = std::make_unique<ButtonAttachment> (vts, HsParams::hold, holdOn);
    for (int cc = 0; cc <= HsParams::kHoldCcMax; ++cc) holdCcBox.addItem ("CC " + juce::String (cc), cc + 1);
    addAndMakeVisible (holdCcBox);
    holdCcAtt = std::make_unique<ComboAttachment> (vts, HsParams::holdCc, holdCcBox);
    addAndMakeVisible (inputBar);
    addAndMakeVisible (retrigButton);
    retrigNote.setButtonText ("ON NEW NOTE");
    addAndMakeVisible (retrigNote);
    retrigNoteAtt = std::make_unique<ButtonAttachment> (vts, HsParams::retrigNote, retrigNote);

    holdWatch = std::make_unique<juce::ParameterAttachment> (*vts.getParameter (HsParams::hold),
                                                             [this] (float v) { showHold (v >= 0.5f); });
    holdWatch->sendInitialUpdate();
}

void HillsidePanel::showHold (bool on)
{
    holdShown = on;
    holdCcBox.setColour (juce::ComboBox::textColourId, on ? HsStyle::text() : muted());
    backdrop.repaint();
    gateButton.repaint();
    repaint();
}

HillsidePanel::~HillsidePanel() { setLookAndFeel (nullptr); }

std::vector<HillsidePanel::ControlInfo> HillsidePanel::controls()
{
    std::vector<ControlInfo> v {
        { &faders[0], HsParams::attack, true }, { &faders[1], HsParams::decay, true },
        { &faders[2], HsParams::sustain, true }, { &faders[3], HsParams::release, true },
        { &shapeKnob, HsParams::shape, true }, { &modeSwitch, HsParams::gateMode, true },
        { &gateButton, HsParams::manualGate, true }, { &channelBox, HsParams::outChannel, true },
        { &envOn, HsParams::outEnvOn, true }, { &linOn, HsParams::outLinOn, true },
    };
    for (int i = 0; i < 4; ++i) v.push_back ({ &gateOn[i], HsParams::gateOnIds[i], true });
    v.push_back ({ &trigOn, HsParams::trigOn, true });
    v.push_back ({ &sendAs, HsParams::sendAs, true });
    v.push_back ({ &retrigNote, HsParams::retrigNote, true });
    v.push_back ({ &retrigButton, HsParams::retrigger, true });
    v.push_back ({ &holdOn, HsParams::hold, true });
    v.push_back ({ &holdCcBox, HsParams::holdCc, true });
    return v;
}

void HillsidePanel::resized()
{
    backdrop.setBounds (0, 0, kWidth, kHeight);
    envelopeView.setBounds (28, 72, EnvelopeView::kWidth, EnvelopeView::kHeight);
    for (int i = 0; i < 4; ++i)
        faders[i].setBounds ((int) kFaderX[i] - 22, (int) kTrackTop - 8, 44, (int) (kTrackBottom - kTrackTop) + 16);
    shapeKnob.setBounds ((int) (kKnobX - kRing), (int) (kKnobY - kRing), 62, 62);

    gateButton.setBounds (516, 68, 72, 72);
    modeSwitch.setBounds (600, 80, 150, 24);
    channelBox.setBounds (678, 14, 48, 22);

    envOn.setBounds (518, kOutY[0] - 11, 100, 22);
    linOn.setBounds (518, kOutY[1] - 11, 100, 22);
    envBar.setBounds (692, kOutY[0] - 4, 61, 8);
    linBar.setBounds (692, kOutY[1] - 4, 61, 8);
    for (int i = 0; i < 4; ++i) gateOn[i].setBounds (518, kGateY + kGateStep * i - 11, 96, 22);
    trigOn.setBounds (518, kGateY + kGateStep * 4 - 11, 96, 22);
    sendAs.setBounds (594, 492, 158, 22);
    pulseLights.setBounds (PulseLights::kX, PulseLights::kY, 20, 20 + 4 * PulseLights::kRowStep);

    holdOn.setBounds (25, kStripY - 11, 64, 22);
    holdCcBox.setBounds (134, kStripY - 11, 66, 22);
    inputBar.setBounds (208, kStripY - 4, 60, 8);
    retrigButton.setBounds (516, kStripY - 20, 40, 40);
    retrigNote.setBounds (613, kStripY - 11, 130, 22);
}

juce::Array<juce::Rectangle<int>> HillsidePanel::liveAreas() const
{
    juce::Array<juce::Rectangle<int>> a;
    const juce::Point<int> at (28, 72);
    a.add (EnvelopeView::barArea() + at);                                 // the gate bar
    a.add (EnvelopeView::lampArea() + at);                                // the stage lamps
    const auto p = envelopeView.point();                                  // the moving point, old and new place
    if (p.x >= 0.0f) { a.add (EnvelopeView::pointArea (p) + at); a.add (EnvelopeView::pointArea (p.translated (-9.0f, 0.0f)) + at); }
    a.add ({ 516, 68, 72, 72 });                                          // the Gate button
    a.add ({ 598, 122, 20, 20 });                                         // the gate-in lamp
    a.add ({ 692, kOutY[0] - 4, 61, 8 });                                 // the level bars
    a.add ({ 692, kOutY[1] - 4, 61, 8 });
    a.add ({ PulseLights::kX, PulseLights::kY, 20, 20 + 4 * PulseLights::kRowStep });
    a.add ({ 208, kStripY - 4, 60, 8 });                                  // the Hold input's level
    return a;
}

// ------------------------------------------------------------------------------------------------ fixed artwork
void HillsidePanel::paintBackdrop (juce::Graphics& g)
{
    g.fillAll (HsStyle::panel());
    const auto caps = HsStyle::font (11.0f, 2.0f), small = HsStyle::font (9.0f, 1.0f);

    // Header
    textIn (g, kTitle, titleFont(), 390.0f, titleBaseline, goldText(), kMid, titleRight - titleLeft);
    g.setColour (gold());
    g.fillRect (ornamentLeftStart, 24.6f, ornamentLeftEnd - ornamentLeftStart, 0.8f);
    g.fillRect (ornamentRightStart, 24.6f, ornamentRightEnd - ornamentRightStart, 0.8f);
    g.fillEllipse (ornamentLeftStart - 1.8f, 23.2f, 3.6f, 3.6f);
    g.fillEllipse (ornamentRightEnd - 1.8f, 23.2f, 3.6f, 3.6f);
    textIn (g, "PARTICLEDOTS", HsStyle::font (11.0f, 2.5f), 22.0f, 29.0f, muted(), kLeft, 126.0f);
    textIn (g, "CH", HsStyle::font (11.0f, 1.5f), 672.0f, 29.0f, muted(), kRight, 40.0f);
    textIn (g, JucePlugin_VersionString, HsStyle::font (10.0f), 766.0f, 29.0f, faint(), kRight, 38.0f);

    // Section frames, each with its title set into the top line
    struct Frame { float x, y, w, h; const char* title; };
    const Frame frames[] = { { 14.5f, 54.5f, 472, 262, "ENVELOPE" }, { 14.5f, 346.5f, 356, 180, "STAGES" },
                             { 384.5f, 346.5f, 102, 180, "SHAPE" },  { 508.5f, 54.5f, 258, 116, "GATE" },
                             { 508.5f, 186.5f, 258, 98, "ENVELOPE OUT" }, { 508.5f, 300.5f, 258, 226, "STAGE GATES" },
                             { 14.5f, 546.5f, 472, 56, "HOLD \xc2\xb7 SLEW LIMITER" }, { 508.5f, 546.5f, 258, 56, "RETRIGGER" } };
    for (const auto& f : frames)
    {
        g.setColour (gold());
        g.drawRoundedRectangle (f.x, f.y, f.w, f.h, 10.0f, 0.9f);
        const juce::String title = juce::String::fromUTF8 (f.title);
        const float tw = widthOf (title, caps);
        g.setColour (HsStyle::panel());
        g.fillRect (f.x + 12.0f, f.y - 5.0f, tw + 12.0f, 10.0f);
        textIn (g, title, caps, f.x + 18.0f, f.y + 4.0f, goldText(), kLeft, f.w - 36.0f);
    }

    // Stages: fader ticks and names
    const char* names[4] = { holdShown ? "RISE" : "ATTACK", holdShown ? "FALL" : "DECAY", holdShown ? "OFFSET" : "SUSTAIN", "RELEASE" };
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (gold().withAlpha (0.7f));
        for (int k = 0; k < 5; ++k)
        {
            const float y = kTrackTop + (kTrackBottom - kTrackTop) * (float) k / 4.0f;
            g.fillRect (kFaderX[i] - 22.0f, y - 0.35f, 6.0f, 0.7f);
            g.fillRect (kFaderX[i] + 16.0f, y - 0.35f, 6.0f, 0.7f);
        }
        textIn (g, names[i], caps, kFaderX[i], 492.0f, HsStyle::text(), kMid, 82.0f);
    }

    // Shape: the knob's range arc (7:30 round to 4:30) with a dot at each end
    {
        juce::Path arc;
        arc.addCentredArc (kKnobX, kKnobY, kRing, kRing, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (gold());
        g.strokePath (arc, juce::PathStrokeType (0.9f));
        const float d = kRing * 0.70710678f;
        g.fillEllipse (kKnobX - d - 1.8f, kKnobY + d - 1.8f, 3.6f, 3.6f);
        g.fillEllipse (kKnobX + d - 1.8f, kKnobY + d - 1.8f, 3.6f, 3.6f);
        textIn (g, "LIN", small, 405.0f, 462.0f, muted(), kMid, 30.0f);
        textIn (g, "LOG/EXP", HsStyle::font (9.0f, 0.5f), 461.0f, 462.0f, muted(), kMid, 48.0f);
        textIn (g, "SHAPE", caps, kKnobX, 492.0f, HsStyle::text(), kMid, 92.0f);
    }

    // Gate
    textIn (g, "HOLD TO PLAY", small, 552.0f, 153.0f, muted(), kMid, 80.0f);
    textIn (g, "GATE IN", HsStyle::font (11.0f, 1.5f), 620.0f, 136.0f, HsStyle::text(), kLeft, 136.0f);
    textIn (g, "NOTES + BUTTON", small, 620.0f, 153.0f, muted(), kLeft, 136.0f);

    // Stage gates
    textIn (g, "SEND", small, 527.0f, 324.0f, goldText(), kMid, 36.0f);
    textIn (g, "HIGH NOW", small, 752.0f, 324.0f, goldText(), kRight, 90.0f);
    g.setColour (gold().withAlpha (0.5f));
    g.fillRect (522.0f, 480.2f, 230.0f, 0.6f);
    textIn (g, "SEND AS", HsStyle::font (11.0f, 1.5f), 522.0f, 507.0f, goldText(), kLeft, 66.0f);

    // The bottom strip
    textIn (g, "INPUT", small, 98.0f, (float) kStripY + 4.0f, goldText(), kLeft, 34.0f);
    const auto help = HsStyle::font (8.5f, 0.3f);
    textIn (g, juce::String::fromUTF8 ("ATTACK RISE \xc2\xb7 DECAY FALL \xc2\xb7 SUSTAIN OFFSET"), help, 282.0f, (float) kStripY - 4.0f,
            muted(), kLeft, 200.0f);
    textIn (g, juce::String::fromUTF8 ("GATE A RISING \xc2\xb7 D FALLING \xc2\xb7 S STEADY"), help, 282.0f, (float) kStripY + 11.0f,
            muted(), kLeft, 200.0f);
    textIn (g, "PRESS", small, 560.0f, (float) kStripY + 4.0f, muted(), kLeft, 46.0f);

    // Flow lines: only what is true of the plugin
    auto line = [&] (std::initializer_list<juce::Point<float>> pts, bool dotted = false)
    {
        const auto p = run (pts);
        g.setColour (gold());
        if (dotted) dashedStroke (g, p, 0.9f, 2.0f, 2.5f);
        else        g.strokePath (p, juce::PathStrokeType (0.9f));
        node (g, pts.begin()->x, pts.begin()->y);
        node (g, (pts.end() - 1)->x, (pts.end() - 1)->y);
    };
    line ({ { 192.0f, 546.5f }, { 192.0f, 526.5f } });                     // Hold works on the stage faders
    line ({ { 508.5f, 92.0f }, { 486.5f, 92.0f } });                       // the gate runs the envelope
    line ({ { 192.0f, 346.5f }, { 192.0f, 316.5f } });                     // the stages draw the curve
    line ({ { 466.5f, 346.5f }, { 466.5f, 316.5f } });                     // and so does Shape
    line ({ { 486.5f, 220.0f }, { 508.5f, 220.0f } });                     // the envelope out
    line ({ { 486.5f, 256.0f }, { 508.5f, 256.0f } }, true);               // the linear out (the dashed curve)
    line ({ { 486.5f, 296.0f }, { 497.0f, 296.0f }, { 497.0f, 345.0f }, { 508.5f, 345.0f } });   // its stages: the gates
}

// ------------------------------------------------------------------------------------------------ over the picture
void HillsidePanel::paintOverChildren (juce::Graphics& g)
{
    const auto clip = g.getClipBounds();
    auto& vts = proc.getValueTreeState();
    const auto value = HsStyle::font (11.0f);

    // Values under the faders and the knob
    if (clip.intersects (juce::Rectangle<int> (20, 498, 466, 20)))
    {
        const char* ids[4] = { HsParams::attack, HsParams::decay, HsParams::sustain, HsParams::release };
        for (int i = 0; i < 4; ++i)
            textIn (g, vts.getParameter (ids[i])->getCurrentValueAsText(), value, kFaderX[i], 511.0f, muted(), kMid, 82.0f);
        textIn (g, vts.getParameter (HsParams::shape)->getCurrentValueAsText(), value, kKnobX, 511.0f, muted(), kMid, 92.0f);
    }

    // The outputs' numbers; a gate or Trig row's number follows Send as
    if (clip.intersects (juce::Rectangle<int> (618, 208, 104, 260)))
    {
        textIn (g, "CC 3 / 35", value, 622.0f, (float) kOutY[0] + 4.0f, muted(), kLeft, 66.0f);
        textIn (g, "CC 9 / 41", value, 622.0f, (float) kOutY[1] + 4.0f, muted(), kLeft, 66.0f);
        static const char* const noteNames[] = { "E1", "F1", "F#1", "G1", "G#1" };
        const int mode = juce::roundToInt (vts.getRawParameterValue (HsParams::sendAs)->load());
        for (int k = 0; k < 5; ++k)
        {
            juce::String number = "CC " + juce::String (85 + k);
            if (mode == hillside::sendAsNote)      number = juce::String ("note ") + noteNames[k];
            else if (mode == hillside::sendAsBoth) number << " + " << noteNames[k];
            textIn (g, number, value, 622.0f, (float) (kGateY + kGateStep * k) + 4.0f, muted(), kLeft, 100.0f);
        }
    }

    // The gate-in lamp (also lit while the Gate button is held)
    if (clip.intersects (juce::Rectangle<int> (598, 122, 20, 20)))
        drawLamp (g, 608.0f, 132.0f, proc.getDisplay().gate.load(), 3.4f);

    if (holdShown)
    {   // dim what Hold mode does not use: Release, the gate section, the Gate R row and Retrigger
        g.setColour (HsStyle::panel().withAlpha (0.68f));
        for (const auto& r : { juce::Rectangle<int> (282, 362, 80, 154), juce::Rectangle<int> (510, 62, 255, 107),
                               juce::Rectangle<int> (515, kGateY + 3 * kGateStep - 11, 250, 22), juce::Rectangle<int> (511, 554, 254, 46) })
            g.fillRect (r);
    }
}

// ================================================================================================ editor
HillsideEditor::HillsideEditor (HillsideProcessor& p)
    : AudioProcessorEditor (&p), panel (p), proc (p)
{
    addAndMakeVisible (panel);
    constrainer.setFixedAspectRatio ((double) kWidth / (double) kHeight);
    constrainer.setSizeLimits (kMinWidth, heightForWidth (kMinWidth), kMaxWidth, heightForWidth (kMaxWidth));
    setConstrainer (&constrainer);
    setResizable (true, true);                       // with the drag corner

    const int saved = (int) proc.getValueTreeState().state.getProperty (widthProperty, kWidth);
    const int width = juce::jlimit (kMinWidth, kMaxWidth, saved);
    setSize (width, heightForWidth (width));
}

HillsideEditor::~HillsideEditor() = default;

void HillsideEditor::paint (juce::Graphics& g) { g.fillAll (HsStyle::panel()); }

void HillsideEditor::resized()
{
    const double scale = juce::jmin ((double) getWidth() / kWidth, (double) getHeight() / kHeight);
    panel.setTransform (juce::AffineTransform::scale ((float) scale));
    panel.setBounds (0, 0, kWidth, kHeight);

    auto& state = proc.getValueTreeState().state;
    if ((int) state.getProperty (widthProperty, -1) != getWidth())
        state.setProperty (widthProperty, getWidth(), nullptr);
}
