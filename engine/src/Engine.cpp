#include "hillside/Engine.h"

#include <utility>

namespace hillside
{
    Engine::Engine()
    {
        cc.setLane (outEnvelope, kEnvelopeCoarseCc, kEnvelopeFineCc);
        cc.setLane (outLinear,   kLinearCoarseCc,   kLinearFineCc);
        queue.items.reserve (4096);
        prepare (48000.0);
    }

    void Engine::prepare (double sampleRate)
    {
        env.prepare (sampleRate);
        env.setSettings (active.env);
        slew.prepare (sampleRate);
        slew.setSettings (active.env);
        for (auto& v : controllers) v = 0;
        lastSlewRun = slew.runs();
        retrigHeld = retrigPending = false;
        cc.prepare (sampleRate);
        pulse.prepare (sampleRate);
        pulsesToClose = pulse.anyOn();   // a gate note left on is ended at the start of the next block
        lastRun = env.runs();
        keys.clear();
        abs = 0;
        gateNow = false;
        manualHeld = manualBlocked = false;
        panicPending = false;
        settingsChanged = true;
    }

    void Engine::setSettings (const Settings& s)
    {
        pending = s;
        if (pending.outChannel < 1) pending.outChannel = 1;
        if (pending.outChannel > 16) pending.outChannel = 16;
        if (pending.sendAs < sendAsCc || pending.sendAs > sendAsBoth) pending.sendAs = sendAsCc;
        if (pending.holdCc < 0) pending.holdCc = 0;
        if (pending.holdCc > 119) pending.holdCc = 119;
        settingsChanged = true;
    }

    void Engine::rememberController (int number, int value)
    {
        if (number >= 0 && number < 128) controllers[number] = (std::uint8_t) (value < 0 ? 0 : (value > 127 ? 127 : value));
    }

    void Engine::panic() { panicPending = true; }

    void Engine::Queue::handOn (MidiSink& sink)
    {
        // Stable insertion sort by sample (the list is short and nearly in order already).
        for (std::size_t a = 1; a < items.size(); ++a)
            for (std::size_t b = a; b > 0 && items[b].offset < items[b - 1].offset; --b)
                std::swap (items[b], items[b - 1]);
        for (const auto& it : items)
        {
            if (it.note) sink.note (it.offset, it.channel, it.number, it.value);
            else         sink.cc (it.offset, it.channel, it.number, it.value);
        }
        items.clear();
    }

    void Engine::applySettings (MidiSink& sink)
    {
        settingsChanged = false;
        if (pending.outChannel != active.outChannel)
            cc.moveChannel (active.outChannel, 0, sink);
        for (int i = 0; i < kNumSmoothOutputs; ++i)
            if (pending.outOn[i] != cc.isEnabled (i))
                cc.setEnabled (i, pending.outOn[i], abs, 0);
        pulse.configure (pending.pulseOn, pending.outChannel, pending.sendAs, 0, sink);
        const bool wasHold = active.hold;
        const int wasCc = active.holdCc;
        active = pending;
        env.setSettings (active.env);
        slew.setSettings (active.env);
        if (active.hold && ! wasHold)
        {   // Hold on: every gate ends; the slew limiter carries on from where the envelope was
            pulse.closeAll (0, sink);
            slew.start (env.linear(), env.shaped(), holdInput());
            env.reset();
            gateNow = retrigPending = false;
            lastRun = env.runs();
            lastSlewRun = slew.runs();
        }
        else if (! active.hold && wasHold)
        {   // Hold off: every gate ends; the output falls to 0 over the Release time; keys held now are let go
            pulse.closeAll (0, sink);
            env.fadeOut (slew.linear(), slew.shaped());
            slew.rest();
            keys.clear();
            gateNow = false;
            manualBlocked = true;   // a Gate button still held must be pressed again
            lastRun = env.runs();   // the fall starts no gate
        }
        else if (active.hold && active.holdCc != wasCc)
            slew.retarget (holdInput());
    }

    void Engine::restNow (bool manualGate, MidiSink& sink)
    {
        panicPending = false;
        env.reset();
        slew.rest();
        retrigPending = false;
        lastSlewRun = slew.runs();
        keys.clear();
        gateNow = false;
        manualBlocked = manualGate;   // a button held through a stop must be let go and pressed again
        pulse.closeAll (0, sink);
        lastRun = env.runs();
        for (int i = 0; i < kNumSmoothOutputs; ++i) cc.force (i, abs, 0, 0);
    }

    void Engine::flushOnly (int numSamples, MidiSink& sink)
    {
        queue.items.clear();
        if (pulsesToClose) { pulse.closeAll (0, queue); pulsesToClose = false; }
        if (settingsChanged) applySettings (queue);
        if (panicPending) restNow (manualHeld, queue);
        cc.flush (active.outChannel, queue);
        queue.handOn (sink);
        if (numSamples > 0) abs += numSamples;
    }

    void Engine::apply (const InputEvent& ev)
    {
        switch (ev.kind)
        {
            case InputEvent::noteOn:      keys.press (ev.channel, ev.note); break;
            case InputEvent::noteOff:     keys.release (ev.channel, ev.note); break;
            case InputEvent::allNotesOff: keys.releaseChannel (ev.channel); break;
            case InputEvent::controller:
                rememberController (ev.note, ev.value);
                if (active.hold && ev.note == active.holdCc) slew.controller (holdInput());
                break;
        }
    }

    // One sample of Hold mode: the keys, the Gate button and the Retrigger button do nothing here.
    void Engine::renderHoldSample (int i)
    {
        const SlewSample s = slew.next();
        const bool started = s.run != lastSlewRun;
        lastSlewRun = s.run;
        pulse.step (abs, i, s.stage, started, queue);
        cc.consider (outEnvelope, abs, i, toFourteenBit (s.shaped), s.cornerShp);
        cc.consider (outLinear,   abs, i, toFourteenBit (s.linear), s.cornerLin);
        if (trace != nullptr) trace->push_back ({ (float) s.linear, (float) s.shaped, s.stage, false, s.cornerShp, started });
        ++abs;
    }

    void Engine::render (int numSamples, const InputEvent* events, int numEvents, bool manualGate, MidiSink& sink,
                         bool retrigButton)
    {
        queue.items.clear();
        if (pulsesToClose) { pulse.closeAll (0, queue); pulsesToClose = false; }
        if (settingsChanged) applySettings (queue);
        manualHeld = manualGate;
        if (retrigButton && ! retrigHeld) retrigPending = true;
        retrigHeld = retrigButton;
        if (panicPending) restNow (manualGate, queue);
        if (! manualGate) manualBlocked = false;
        if (active.hold) retrigPending = false;
        const bool manual = manualGate && ! manualBlocked;

        if (numSamples <= 0)
        {   // a block of no samples: its key events still count (a release must never be lost)
            if (numEvents > 0)
            {
                keys.beginSample (abs);
                bool keyed = false;   // controller messages alone never touch the gate
                for (int k = 0; k < numEvents; ++k)
                {
                    apply (events[k]);
                    keyed = keyed || events[k].kind != InputEvent::controller;
                }
                if (! active.hold && keyed)
                {
                    const bool want = keys.held() > 0 || manual;
                    if (want && ! gateNow)       env.gateRise();
                    else if (! want && gateNow)  env.gateFall();
                    else if (want && active.retrigOnNote && keys.newPress()) retrigPending = true;
                    gateNow = want;
                }
            }
            cc.flush (active.outChannel, queue);
            queue.handOn (sink);
            return;
        }

        int e = 0;
        const int last = numSamples - 1;
        for (int i = 0; i < numSamples; ++i)
        {
            const bool keyEvents = e < numEvents && (events[e].offset <= i || i == last);
            if (keyEvents)
            {
                keys.beginSample (abs);
                while (e < numEvents && (events[e].offset <= i || i == last))
                    apply (events[e++]);
            }

            if (active.hold) { renderHoldSample (i); continue; }

            bool want = keys.held() > 0 || manual;
            const bool restart = keyEvents && ! manual && gateNow && want && keys.backToBack();
            // Retrigger: only while the gate is already high (the button, or a new key with the switch on).
            const bool again = gateNow && want
                               && (retrigPending || (active.retrigOnNote && keyEvents && keys.newPress()));
            retrigPending = false;
            if (keyEvents && ! want && ! gateNow && keys.blip())
                want = true;   // a zero-length note: high for this one sample, falls at the next

            if (restart)                 { env.gateFall(); env.gateRise(); }
            else if (want && ! gateNow)  env.gateRise();
            else if (! want && gateNow)  env.gateFall();
            if (again && ! restart)      env.retrigger();
            gateNow = want;

            const EnvSample s = env.next();
            const bool started = s.run != lastRun;
            lastRun = s.run;
            pulse.step (abs, i, s.stage, started, queue);
            cc.consider (outEnvelope, abs, i, toFourteenBit (s.shaped), s.corner);
            cc.consider (outLinear,   abs, i, toFourteenBit (s.linear), s.corner);
            if (trace != nullptr) trace->push_back ({ (float) s.linear, (float) s.shaped, s.stage, gateNow, s.corner, started });
            ++abs;
        }
        cc.flush (active.outChannel, queue);
        queue.handOn (sink);
    }
}
