// Hold mode (0.4.0): the slew limiter. Plain C++, no plugin code.
//
// The input is a MIDI controller's value (0..1). The output follows it no faster than the Attack time (rising) and the
// Decay time (falling) allow, and the Sustain level is added on top as an upward offset (the output stops at the top).
//   - A fader's time is for a full 0..100% move; a smaller move takes less.
//   - "linear" moves at a steady speed. "shaped" follows the Shape curve: quick at first and slowing as it arrives.
//     A full-scale step draws exactly the envelope's curve and takes exactly the fader's time; how fast it moves depends
//     only on how far it still has to go, so a controller that keeps moving is followed smoothly.
//   - The stage reported (for the stage gates, following the shaped output): attack = rising, decay = falling,
//     sustain = steady. A rise or fall ends once the input has been still for 50 ms and the output has arrived.
//   - No stage is reported until the controller itself moves: switching Hold on, or choosing another input, never
//     starts a gate.
//   - After rest (stop, reset, bypass) the output is 0 until the next controller message.

#pragma once

#include "hillside/Envelope.h"

namespace hillside
{
    inline constexpr double kSlewStillSeconds = 0.050;

    struct SlewSample
    {
        double linear, shaped;       // 0 .. 1, the offset included
        Stage stage;                 // idle (no gate), attack (rising), decay (falling) or sustain (steady)
        bool cornerLin, cornerShp;   // that output arrived at the input's value at this sample
        unsigned run;                // counts every stage that starts
    };

    class Slew
    {
    public:
        void prepare (double sampleRate);                // also goes to rest
        void setSettings (const EnvSettings& s);         // attack = rise, decay = fall, sustain = offset, shape

        // Hold switched on: carry on from the levels the envelope had, towards the input. No stage yet.
        void start (double linearNow, double shapedNow, double input);
        void rest();                                     // output 0, waiting for the next controller message
        void controller (double input);                  // a message from the input controller
        void retarget (double input);                    // another input was chosen: follow it, no stage yet

        SlewSample next();                               // the values at this sample, then one sample on

        Stage stage() const     { return st; }
        unsigned runs() const   { return runCount; }
        double linear() const   { return asleep ? 0.0 : withOffset (lin); }
        double shaped() const   { return asleep ? 0.0 : withOffset (shp); }
        double input() const    { return target; }
        double progress() const;                         // 0 .. 1 through the move that is running (the panel's dot)

    private:
        double withOffset (double v) const;
        void updateRates();
        double stepShaped (double distance, bool rising) const;

        double sr = 48000.0;
        EnvSettings set;
        double lin = 0.0, shp = 0.0;        // the followed input, before the offset
        double target = 0.0, moveSize = 0.0;
        bool asleep = true, landedLin = false, landedShp = false;
        Stage st = Stage::idle;
        long long still = 0, stillNeeded = 2400;
        unsigned runCount = 0;
        double k = 0.0, c = 0.0;
        double incUp = 0.0, incDown = 0.0, ratioUp = 1.0, ratioDown = 1.0;
    };
}
