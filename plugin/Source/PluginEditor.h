// The Envra ASDR window (0.3.0, the "gold sections" look, mock-up approved 2026-12-03). Sections:
//   ENVELOPE: the curve for the current settings (the linear one dashed), a moving point on the live envelope, the gate
//   bar and the four stage lamps; STAGES: the four faders; SHAPE: the knob; GATE: the Gate button, Gate | Trig and the
//   gate-in lamp; ENVELOPE OUT: Envelope and Linear with their switches, CC numbers and level bars; STAGE GATES: Gate A,
//   D, S, R and Trig with their switches, numbers and "high now" lamps, and Send as. Gold flow lines: the gate runs the
//   envelope, the stages and Shape draw the curve, the envelope feeds the two outputs and its stages the stage gates.
// A bottom strip (0.4.0): HOLD (the switch, the input controller and its level) and RETRIGGER (the button and the
// "on new note" switch). In Hold mode the display shows the slew limiter instead of the envelope, three faders are
// renamed RISE, FALL and OFFSET, and the parts Hold does not use are dimmed.
// The panel is laid out at 780 x 616 and scaled to the window (80% to 200%, proportions locked).
//
// Drawing is split in two so the panel stays light to draw: the fixed artwork (frames, titles, labels, flow lines,
// fader ticks, the knob's arc) is drawn once into a stored picture, and so is the curve until a setting changes; 30
// times a second only the live areas are redrawn.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "Style.h"

class HillsideLookAndFeel : public juce::LookAndFeel_V4
{
public:
    HillsideLookAndFeel();
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return HsStyle::font (11.0f, 1.0f); }
    juce::Font getPopupMenuFont() override { return HsStyle::font (13.0f); }
    int getSliderThumbRadius (juce::Slider&) override { return 8; }
};

// The envelope display and the four stage lights under it.
class EnvelopeView : public juce::Component, private juce::Timer
{
public:
    explicit EnvelopeView (HillsideProcessor& p);
    ~EnvelopeView() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override { curveLayer.setBounds (0, 0, kWidth, kBoxHeight); }

    static constexpr int kWidth = 445, kHeight = 238, kBoxHeight = 190;
    juce::Component& getCurveLayer() { return curveLayer; }
    juce::Point<float> point() const;               // where the moving point is (x below 0: not shown)
    // The parts that change while a note plays, in the view's own units.
    static juce::Rectangle<int> barArea()   { return { 0, kBoxHeight - 13, kWidth, 7 }; }
    static juce::Rectangle<int> lampArea()  { return { 0, kBoxHeight + 6, kWidth, kHeight - kBoxHeight - 6 }; }
    static juce::Rectangle<int> pointArea (juce::Point<float> p) { return { (int) p.x - 13, (int) p.y - 13, 27, 27 }; }
    struct Segments { float x0, a, d, s, r; };
    Segments segments() const;                      // segment widths for the current settings (for the checks too)
    bool holding() const;                           // Hold mode is on

private:
    // The curve for the current settings, kept as a stored picture until a setting changes.
    struct CurveLayer : public juce::Component
    {
        explicit CurveLayer (EnvelopeView& v) : owner (v) {}
        void paint (juce::Graphics& g) override { owner.paintCurve (g); }
        EnvelopeView& owner;
    };
    void paintCurve (juce::Graphics&);
    void paintHoldCurve (juce::Graphics&);
    void timerCallback() override;
    HillsideProcessor& proc;
    CurveLayer curveLayer { *this };
    struct Snap { int stage = -1; float progress = -1, level = -1; bool gate = false; float a = 0, d = 0, s = 0, r = 0, shape = 0;
                  bool hold = false, rose = true;
                  bool operator== (const Snap& o) const
                  {
                      using juce::exactlyEqual;
                      return stage == o.stage && gate == o.gate && hold == o.hold && rose == o.rose && exactlyEqual (progress, o.progress) && exactlyEqual (level, o.level)
                          && exactlyEqual (a, o.a) && exactlyEqual (d, o.d) && exactlyEqual (s, o.s) && exactlyEqual (r, o.r) && exactlyEqual (shape, o.shape);
                  } };
    Snap shown;
    Snap read() const;
    juce::Point<float> shownPoint { -1.0f, 0.0f };
};

// The round Gate button: held = gate high (in Gate and Trig mode, as the module's button). Glows with the envelope.
class GateButton : public juce::Component, private juce::Timer
{
public:
    explicit GateButton (HillsideProcessor& p);
    ~GateButton() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void press (bool down);                         // also used by the checks

private:
    void timerCallback() override;
    HillsideProcessor& proc;
    juce::RangedAudioParameter* param;
    bool pressed = false;
    float level = 0.0f;
    bool gateIn = false;
};

// The round Retrigger button: each press restarts the attack while a note or the Gate button is held.
class RetrigButton : public juce::Component
{
public:
    explicit RetrigButton (HillsideProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void press (bool down);                         // also used by the checks

private:
    juce::RangedAudioParameter* param;
    bool pressed = false;
};

// The level of Hold mode's input controller.
class InputBar : public juce::Component, private juce::Timer
{
public:
    explicit InputBar (HillsideProcessor& p);
    ~InputBar() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    HillsideProcessor& proc;
    float shown = -1.0f;
};

// A row of segments for a menu control (Gate | Trig, Send as CC | Note | Both).
class Segmented : public juce::Component
{
public:
    Segmented (juce::RangedAudioParameter& p, const juce::StringArray& names);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void choose (int index);                        // also used by the checks
    int selected() const { return index; }

private:
    juce::StringArray names;
    int index = 0;
    juce::ParameterAttachment attachment;
};

// A level bar for one output (the value it last sent).
class LevelBar : public juce::Component, private juce::Timer
{
public:
    LevelBar (HillsideProcessor& p, int output);
    ~LevelBar() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    HillsideProcessor& proc;
    int output;
    int shownValue = -2;
};

// The lights of the five pulse outputs (Gate A, D, S, R, Trig): lit while that output is on. A trigger shorter than
// the panel's refresh still flashes (each new start keeps the light on for about 100 ms).
class PulseLights : public juce::Component, private juce::Timer
{
public:
    explicit PulseLights (HillsideProcessor& p);
    ~PulseLights() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    static constexpr int kX = 724, kY = 335, kRowStep = 27;   // lamp centres at x 734, y 345 + 27 k on the panel
    bool lit (int k) const { return shown[k]; }               // for the checks
    void refresh() { timerCallback(); }                      // for the checks

private:
    void timerCallback() override;
    HillsideProcessor& proc;
    bool shown[hillside::kNumPulseOutputs] {};
    unsigned seenStarts[hillside::kNumPulseOutputs] {};
    int hold[hillside::kNumPulseOutputs] {};
    int sendAsShown = -1;
};

// The whole panel at its design size (780 x 616). The editor below scales it to the window.
class HillsidePanel : public juce::Component
{
public:
    explicit HillsidePanel (HillsideProcessor&);
    ~HillsidePanel() override;

    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    // For the check program: the fixed artwork layer, the curve's layer, and the areas redrawn 30 times a second.
    juce::Component& getBackdrop() { return backdrop; }
    juce::Component& getCurveLayer() { return envelopeView.getCurveLayer(); }
    // (The point moves: liveAreas() counts it twice, where it was and where it is, here at the sustain stage.)
    juce::Array<juce::Rectangle<int>> liveAreas() const;

    // For the offline checks: every control and the parameter it moves.
    struct ControlInfo { juce::Component* control; juce::String paramId; bool live; };
    std::vector<ControlInfo> controls();
    GateButton& getGateButton() { return gateButton; }
    PulseLights& getPulseLights() { return pulseLights; }
    Segmented& getModeSwitch() { return modeSwitch; }

    static constexpr int kWidth = 780, kHeight = 616;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Backdrop : public juce::Component
    {
        explicit Backdrop (HillsidePanel& p) : owner (p) {}
        void paint (juce::Graphics& g) override { owner.paintBackdrop (g); }
        HillsidePanel& owner;
    };
    void paintBackdrop (juce::Graphics&);

    HillsideProcessor& proc;
    HillsideLookAndFeel lnf;
    Backdrop backdrop { *this };

    EnvelopeView envelopeView;
    juce::Slider faders[4];                         // Attack, Decay, Sustain, Release
    juce::Slider shapeKnob;
    GateButton gateButton;
    Segmented modeSwitch;
    juce::ComboBox channelBox;
    juce::ToggleButton envOn, linOn;
    LevelBar envBar, linBar;
    juce::ToggleButton gateOn[4], trigOn;           // milestone 2 (live from 0.2.0)
    Segmented sendAs;                               // milestone 2 (live from 0.2.0)
    PulseLights pulseLights;
    juce::ToggleButton holdOn, retrigNote;          // 0.4.0
    juce::ComboBox holdCcBox;
    InputBar inputBar;
    RetrigButton retrigButton;
    bool holdShown = false;
    void showHold (bool on);

    std::unique_ptr<SliderAttachment> faderAtt[4], shapeAtt;
    std::unique_ptr<ComboAttachment> channelAtt, holdCcAtt;
    std::unique_ptr<ButtonAttachment> envOnAtt, linOnAtt, gateOnAtt[4], trigOnAtt, holdAtt, retrigNoteAtt;
    std::unique_ptr<juce::ParameterAttachment> holdWatch;   // redraws the panel when Hold changes

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HillsidePanel)
};

// The plugin window: resizable between 80% and 200% of the design size, proportions locked. The width is saved with
// the project.
class HillsideEditor : public juce::AudioProcessorEditor
{
public:
    explicit HillsideEditor (HillsideProcessor&);
    ~HillsideEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kWidth = HillsidePanel::kWidth, kHeight = HillsidePanel::kHeight;
    static constexpr int kMinWidth = 624, kMaxWidth = 1560;     // 80% and 200%
    static inline const juce::Identifier widthProperty { "editorWidth" };
    static int heightForWidth (int width) { return juce::roundToInt ((double) width * kHeight / kWidth); }

    HillsidePanel panel;

private:
    HillsideProcessor& proc;
    juce::ComponentBoundsConstrainer constrainer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HillsideEditor)
};
