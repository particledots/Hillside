// The whole Hillside engine: notes in, the envelope out as 14-bit MIDI CC, sample-accurate. Plain C++, no plugin code,
// so it is tested without Logic (engine/tests) and can be reused (cnoc).
//
// Per block: the plugin passes the block's note events (with their sample offsets), the Gate button, and the
// settings; the engine works out every sample, and sends the chosen CC messages (and, from 0.2.0, the stage gates and
// the trigger as CC and/or notes) to a MidiSink at their exact samples, in sample order.
// It never touches the incoming MIDI: passing everything through is the plugin's job.

#pragma once

#include "hillside/CcStream.h"
#include "hillside/Envelope.h"
#include "hillside/Keys.h"
#include "hillside/Outputs.h"
#include "hillside/Pulses.h"
#include "hillside/Slew.h"

#include <vector>

namespace hillside
{
    struct InputEvent
    {
        enum Kind : std::uint8_t { noteOn, noteOff, allNotesOff, controller };
        int offset;            // sample within the block
        Kind kind;
        std::uint8_t channel;  // 0..15
        std::uint8_t note;     // 0..127 (ignored for allNotesOff; the controller number for controller)
        std::uint8_t value = 0;   // 0..127, controller only
    };

    struct Settings
    {
        EnvSettings env;
        int  outChannel = kDefaultChannel;          // 1..16
        bool outOn[kNumSmoothOutputs] = { true, true };   // Envelope, Linear
        bool pulseOn[kNumPulseOutputs] = { true, true, true, true, true };   // Gate A, D, S, R, Trig (0.2.0)
        int  sendAs = sendAsCc;                     // how the gates and Trig go out: CC, Note or Both (0.2.0)
        bool retrigOnNote = false;                  // 0.4.0: a new key while the gate is high restarts the attack
        bool hold = false;                          // 0.4.0: Hold mode, the slew limiter (see Slew.h)
        int  holdCc = 1;                            // 0.4.0: the controller Hold mode follows, 0..119
    };

    // One sample, for the tests and the panel.
    struct TracePoint { float linear, shaped; Stage stage; bool gate; bool corner; bool started; };   // started: a stage began here

    class Engine
    {
    public:
        Engine();

        void prepare (double sampleRate);         // also goes to rest and sends everything afresh
        void setSettings (const Settings& s);     // applied at the start of the next block
        const Settings& settings() const { return pending; }

        // Events must be in sample order. manualGate = the panel's Gate button, retrigButton = its Retrigger button (both
        // applied at the block's first sample; a retrigger happens each time the button goes down).
        void render (int numSamples, const InputEvent* events, int numEvents, bool manualGate, MidiSink& sink,
                     bool retrigButton = false);

        // A controller value that is not in the block's events (any controller but Hold's input), so that choosing it
        // as the input later finds its latest value.
        void rememberController (int number, int value);

        // Straight to rest at the start of the next rendered block (or of flushOnly): level 0, every key released, the
        // Gate button forgotten until it is let go, and 0 sent on every output that is not already at 0.
        // Used for transport stop, reset, bypass.
        void panic();

        // For the bypassed path: no notes are read and nothing moves; a pending rest is still sent.
        void flushOnly (int numSamples, MidiSink& sink);

        // What the panel shows.
        const Envelope& envelope() const { return env; }
        bool holdOn() const        { return active.hold; }
        double linearOut() const   { return active.hold ? slew.linear()   : env.linear(); }
        double shapedOut() const   { return active.hold ? slew.shaped()   : env.shaped(); }
        Stage stageNow() const     { return active.hold ? slew.stage()    : env.stage(); }
        double progressNow() const { return active.hold ? slew.progress() : env.progress(); }
        double holdInput() const   { return controllers[active.holdCc & 127] / 127.0; }
        bool gate() const { return gateNow; }
        int heldKeys() const { return keys.held(); }
        const CcStream& ccStream() const { return cc; }
        const Pulses& pulses() const { return pulse; }
        long long samplesDone() const { return abs; }

        // Tests only: when set, every sample is appended here.
        std::vector<TracePoint>* trace = nullptr;

    private:
        // Everything the engine sends in a block is collected here first, then handed on in sample order (the
        // stage gates are worked out sample by sample, the CC values at the end of the block). Never allocates while
        // running: the space is reserved once.
        struct Queue final : MidiSink
        {
            struct Item { int offset, channel, number, value; bool note; };
            std::vector<Item> items;
            void cc (int o, int ch, int n, int v) override   { items.push_back ({ o, ch, n, v, false }); }
            void note (int o, int ch, int n, int v) override { items.push_back ({ o, ch, n, v, true }); }
            void handOn (MidiSink& sink);
        };

        void applySettings (MidiSink& sink);
        void restNow (bool manualGate, MidiSink& sink);
        void apply (const InputEvent& ev);
        void renderHoldSample (int offset);

        Settings pending, active;
        bool settingsChanged = true;
        Envelope env;
        Keys keys;
        Slew slew;
        std::uint8_t controllers[128] {};                  // the latest value of each, 0 until one is seen
        unsigned lastSlewRun = 0;
        bool retrigHeld = false, retrigPending = false;
        CcStream cc;
        Pulses pulse;
        Queue queue;
        unsigned lastRun = 0;
        bool pulsesToClose = false;                        // after prepare: end whatever is on, at the next block
        long long abs = 0;
        bool manualHeld = false, manualBlocked = false;   // after a panic the button must be let go first
        bool gateNow = false;
        bool panicPending = false;
        bool blipPending = false;                          // a zero-length note: the gate falls one sample later
    };
}
