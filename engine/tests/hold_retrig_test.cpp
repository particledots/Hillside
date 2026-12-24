// Retrigger and Hold mode (0.4.0), checked without Logic.

#include "hillside/Engine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <string>
#include <vector>

using namespace hillside;

namespace
{
    long long checks = 0, failures = 0;
    void expect (bool ok, const std::string& what)
    {
        ++checks;
        if (! ok) { ++failures; if (failures < 60) std::printf ("FAIL: %s\n", what.c_str()); }
    }
    std::string str (double v) { char b[64]; std::snprintf (b, sizeof (b), "%.8g", v); return b; }

    struct Msg { long long at; int ch, num, val; bool note; };
    struct Collector : MidiSink
    {
        std::vector<Msg> msgs;
        long long start = 0;
        void cc (int o, int ch, int n, int v) override   { msgs.push_back ({ start + o, ch, n, v, false }); }
        void note (int o, int ch, int n, int v) override { msgs.push_back ({ start + o, ch, n, v, true }); }
    };

    struct Ev { long long at; InputEvent::Kind kind; int number, value; };
    Ev on (long long at, int note = 60)        { return { at, InputEvent::noteOn, note, 0 }; }
    Ev off (long long at, int note = 60)       { return { at, InputEvent::noteOff, note, 0 }; }
    Ev wheel (long long at, int v, int cc = 1) { return { at, InputEvent::controller, cc, v }; }

    // A session in blocks. A block boundary is forced at every "change" sample, so that settings and buttons (applied
    // at a block's first sample) happen exactly there.
    struct Run
    {
        Engine eng;
        Collector col;
        std::vector<TracePoint> tr;
        std::function<int()> blockSize = [] { return 256; };
        std::function<Settings (long long)> settings;
        std::function<bool (long long)> manual = [] (long long) { return false; };
        std::function<bool (long long)> button = [] (long long) { return false; };
        std::function<bool (long long)> stop = [] (long long) { return false; };
        std::vector<long long> cuts;

        void go (double sr, std::vector<Ev> evs, long long total)
        {
            std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.at < b.at; });
            eng.prepare (sr);
            eng.trace = &tr;
            long long pos = 0;
            size_t ei = 0;
            std::vector<InputEvent> buf;
            while (pos < total)
            {
                long long n = std::min<long long> (blockSize(), total - pos);
                for (long long c : cuts) if (c > pos && c < pos + n) n = c - pos;
                eng.setSettings (settings (pos));
                if (stop (pos)) eng.panic();
                buf.clear();
                while (ei < evs.size() && evs[ei].at < pos + n)
                {
                    buf.push_back ({ (int) (evs[ei].at - pos), evs[ei].kind, 0, (std::uint8_t) evs[ei].number, (std::uint8_t) evs[ei].value });
                    ++ei;
                }
                col.start = pos;
                eng.render ((int) n, buf.data(), (int) buf.size(), manual (pos), col, button (pos));
                pos += n;
            }
            eng.trace = nullptr;
        }
    };

    Settings make (double a, double d, double s, double r, double shape)
    {
        Settings st;
        st.env.attack = a; st.env.decay = d; st.env.sustain = s; st.env.release = r; st.env.shape = shape;
        return st;
    }
    Settings holding (double rise, double fall, double offset, double shape)
    {
        Settings st = make (rise, fall, offset, 0.2, shape);
        st.hold = true;
        return st;
    }
    long long N (double s, double sr) { return Envelope::samplesFor (s, sr); }

    // Where each pulse output went on and off (CC form).
    std::vector<long long> ons (const Collector& c, int number)
    {
        std::vector<long long> v;
        for (auto& m : c.msgs) if (! m.note && m.num == number && m.val == 127) v.push_back (m.at);
        return v;
    }
    std::vector<long long> offs (const Collector& c, int number)
    {
        std::vector<long long> v;
        for (auto& m : c.msgs) if (! m.note && m.num == number && m.val == 0) v.push_back (m.at);
        return v;
    }
    int lastValue (const Collector& c, int coarse)
    {
        int hi = 0, v = -1;
        for (auto& m : c.msgs) { if (m.note) continue; if (m.num == coarse) hi = m.val; if (m.num == coarse + 32) v = hi * 128 + m.val; }
        return v;
    }
    bool sameTrace (const std::vector<TracePoint>& a, const std::vector<TracePoint>& b)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (a[i].linear != b[i].linear || a[i].shaped != b[i].shaped || a[i].stage != b[i].stage || a[i].started != b[i].started) return false;
        return true;
    }

    // ---------------------------------------------------------------------------------------------------- retrigger
    void testRetriggerButton()
    {
        for (double sr : { 44100.0, 48000.0, 96000.0 })
        {
            const double a = 0.1, d = 0.2, r = 0.3;
            const long long A = N (a, sr), D = N (d, sr);
            struct Case { const char* name; long long at; bool works; };
            const Case cases[] = { { "attack", A / 2, true }, { "decay", A + D / 2, true }, { "sustain", A + D + 2500, true },
                                   { "release", A + D + 4000 + 500, false }, { "rest", A + D + 4000 + N (r, sr) + 3000, false } };
            for (const auto& c : cases)
            {
                const long long keyUp = A + D + 4000, total = keyUp + N (r, sr) + 3 * A + 8000;
                const std::string tag = std::string ("retrigger button in ") + c.name + " at " + str (sr);
                Run base, hit;
                for (Run* run : { &base, &hit })
                {
                    run->settings = [=] (long long) { return make (a, d, 0.5, r, 0.7); };
                    run->cuts = { c.at, c.at + 2000 };
                }
                hit.button = [&] (long long p) { return p >= c.at && p < c.at + 2000; };   // held: one retrigger only
                base.go (sr, { on (0), off (keyUp) }, total);
                hit.go (sr, { on (0), off (keyUp) }, total);
                if (! c.works) { expect (sameTrace (base.tr, hit.tr), tag + ": does nothing without a held note"); continue; }
                const size_t t = (size_t) c.at;
                const double from = hit.tr[t - 1].linear;
                expect (hit.tr[t].stage == Stage::attack && hit.tr[t].started, tag + ": the attack starts at the press");
                expect (std::abs (hit.tr[t].linear - from) < 1e-6 && std::abs (hit.tr[t].shaped - hit.tr[t - 1].shaped) < 1e-6,
                        tag + ": from the present level, no drop");
                const long long top = c.at + std::max<long long> (1, std::llround (a * sr * (1.0 - from)));
                if (top < keyUp)
                    expect (hit.tr[(size_t) top].linear > 0.999999 && hit.tr[(size_t) top - 1].linear < 0.999999,
                            tag + ": reaches the top at the same speed");
                int restarts = 0;
                for (size_t i = t; i < (size_t) (c.at + 2000); ++i)
                    restarts += hit.tr[i].started && hit.tr[i].stage == Stage::attack ? 1 : 0;
                expect (restarts == 1, tag + ": holding the button retriggers once");
                const auto trig = ons (hit.col, 89);
                expect (std::find (trig.begin(), trig.end(), c.at) != trig.end(), tag + ": Trig fires");
            }
        }
        // Twice pressed, twice retriggered. AD envelope resting with the key held restarts too.
        Run two;
        two.settings = [] (long long) { return make (0.01, 0.02, 0.0, 0.1, 1.0); };
        two.cuts = { 9600, 9700, 19200 };
        two.button = [] (long long p) { return (p >= 9600 && p < 9700) || p >= 19200; };
        two.go (48000.0, { on (0) }, 30000);
        expect (two.tr[9599].stage == Stage::idle && two.tr[9600].stage == Stage::attack && two.tr[19200].stage == Stage::attack,
                "AD at rest with a key held: each press of Retrigger plays it again");
        expect (ons (two.col, 85).size() == 3, "Gate A came on three times");
        // Pressed with nothing held: silence. Held through a stop: nothing.
        Run none;
        none.settings = [] (long long) { return make (0.01, 0.02, 0.5, 0.1, 1.0); };
        none.cuts = { 4800, 9600 };
        none.button = [] (long long p) { return p >= 4800; };
        none.stop = [] (long long p) { return p == 9600; };
        none.go (48000.0, {}, 20000);
        bool quiet = true;
        for (auto& m : none.col.msgs) quiet = quiet && m.val == 0;
        expect (quiet, "Retrigger with nothing held sends nothing");
    }

    void testRetriggerOnNote()
    {
        const double sr = 48000.0;
        auto set = [] (bool onNote) { Settings s = make (0.1, 0.2, 0.5, 0.3, 0.7); s.retrigOnNote = onNote; return s; };
        const std::vector<Ev> two { on (0, 60), on (20000, 64), off (25000, 60), off (30000, 64) };
        const std::vector<Ev> one { on (0, 60), off (30000, 60) };
        Run offTwo, offOne, onTwo, onOne;
        offTwo.settings = offOne.settings = [&] (long long) { return set (false); };
        onTwo.settings = onOne.settings = [&] (long long) { return set (true); };
        offTwo.go (sr, two, 60000);
        offOne.go (sr, one, 60000);
        onTwo.go (sr, two, 60000);
        onOne.go (sr, one, 60000);
        expect (sameTrace (offTwo.tr, offOne.tr), "switch off: a second key does not restart");
        expect (sameTrace (onOne.tr, offOne.tr), "switch on: a single note is played as ever");
        expect (onTwo.tr[20000].stage == Stage::attack && onTwo.tr[20000].started, "switch on: a second key restarts the attack at its sample");
        expect (std::abs (onTwo.tr[20000].linear - onTwo.tr[19999].linear) < 1e-6, "from the present level");
        expect (ons (onTwo.col, 85).size() == 2, "Gate A twice");
        int starts = 0;
        for (size_t i = 24000; i < 30000; ++i) starts += onTwo.tr[i].started && onTwo.tr[i].stage == Stage::attack ? 1 : 0;
        expect (starts == 0, "letting a key go restarts nothing");
        Run chord, blip, button;
        chord.settings = blip.settings = button.settings = [&] (long long) { return set (true); };
        chord.go (sr, { on (0), on (20000, 64), on (20000, 67), on (20000, 71) }, 40000);
        expect (ons (chord.col, 85).size() == 2, "a chord on one sample restarts once");
        blip.go (sr, { on (0), on (20000, 64), off (20000, 64) }, 40000);
        expect (blip.tr[20000].stage == Stage::attack, "a zero-length note over a held one restarts");
        button.manual = [] (long long) { return true; };
        button.go (sr, { on (20000) }, 40000);
        expect (button.tr[20000].stage == Stage::attack && ons (button.col, 85).size() == 2, "a new note over the Gate button restarts");
    }

    // ---------------------------------------------------------------------------------------------------- Hold mode
    void testSlewTimes()
    {
        const int sizes[] = { 32, 64, 128, 256, 512, 1024 };
        for (double sr : { 44100.0, 48000.0, 96000.0 })
            for (double shape : { 0.0, 0.4, 1.0 })
                for (double time : { 0.003, 0.1, 2.0 })
                {
                    const double fall = time * 1.5;
                    const long long up = 1000, down = up + N (time, sr) + 5000, total = down + N (fall, sr) + 5000;
                    std::vector<TracePoint> first;
                    for (int size : sizes)
                    {
                        if (time > 1.0 && size != 32 && size != 1024) continue;
                        Run run;
                        run.blockSize = [=] { return size; };
                        run.settings = [=] (long long) { return holding (time, fall, 0.0, shape); };
                        run.go (sr, { wheel (up, 127), wheel (down, 0) }, total);
                        const std::string tag = "slew " + str (sr) + " shape " + str (shape) + " time " + str (time) + " block " + str (size);
                        if (! first.empty()) { expect (sameTrace (first, run.tr), tag + ": the same at every block size"); continue; }
                        first = run.tr;
                        auto arrives = [&] (long long from, double target, bool shaped)
                        {
                            for (size_t i = (size_t) from; i < run.tr.size(); ++i)
                                if (std::abs ((shaped ? run.tr[i].shaped : run.tr[i].linear) - target) < 1e-7) return (long long) i - from;
                            return -1LL;
                        };
                        for (bool shaped : { false, true })
                        {
                            expect (std::llabs (arrives (up, 1.0, shaped) - N (time, sr)) <= 1, tag + ": rise takes the Attack time");
                            expect (std::llabs (arrives (down, 0.0, shaped) - N (fall, sr)) <= 1, tag + ": fall takes the Decay time");
                        }
                        Curve curve;
                        curve.setShape (shape);
                        double worst = 0.0;
                        for (long long i = 0; i <= N (time, sr); i += 7)
                        {
                            const double x = (double) i / (double) N (time, sr);
                            worst = std::max (worst, std::abs (run.tr[(size_t) (up + i)].shaped - curve (x)));
                            worst = std::max (worst, std::abs (run.tr[(size_t) (up + i)].linear - x));
                        }
                        expect (worst < 1e-4, tag + ": a full step draws the envelope's curve (" + str (worst) + ")");
                        expect (lastValue (run.col, 3) == 0 && lastValue (run.col, 9) == 0, tag + ": the last value sent is exact");
                    }
                }
        // A smaller move takes less: half the range takes half the time on the linear output.
        Run half;
        half.settings = [] (long long) { return holding (1.0, 1.0, 0.0, 0.0); };
        half.go (48000.0, { wheel (100, 64) }, 60000);
        const long long want = std::llround (48000.0 * 64.0 / 127.0);
        expect (std::abs (half.tr[(size_t) (100 + want + 1)].linear - 64.0 / 127.0) < 1e-6
                && half.tr[(size_t) (100 + want - 3)].linear < 64.0 / 127.0 - 1e-6, "a move of 64/127 takes 64/127 of the time");
        expect (lastValue (half.col, 3) == toFourteenBit (64.0 / 127.0), "and the exact value arrives");
    }

    void testOffset()
    {
        Run run;
        run.settings = [] (long long) { return holding (0.01, 0.01, 0.25, 1.0); };
        run.go (48000.0, { wheel (5000, 64), wheel (10000, 127), wheel (15000, 0) }, 25000);
        expect (std::abs (run.tr[4000].shaped - 0.25) < 1e-6, "no input yet: the output holds at the Sustain level");
        expect (std::abs (run.tr[9000].shaped - (64.0 / 127.0 + 0.25)) < 1e-6, "the input plus the offset");
        expect (std::abs (run.tr[14000].shaped - 1.0) < 1e-6 && std::abs (run.tr[14000].linear - 1.0) < 1e-6, "stops at the top");
        expect (lastValue (run.col, 3) == toFourteenBit (0.25), "back to the offset");
    }

    void testHoldGates()
    {
        for (double sr : { 44100.0, 48000.0, 96000.0 })
        {
            // A wheel swept up, a pause, swept down: one rising gate, one steady, one falling, one steady.
            const long long ms = (long long) (sr / 1000.0);
            std::vector<Ev> evs;
            for (int i = 0; i <= 40; ++i) evs.push_back (wheel (100 * ms + i * 10 * ms, i * 3));
            for (int i = 0; i <= 40; ++i) evs.push_back (wheel (900 * ms + i * 10 * ms, 120 - i * 3));
            const long long lastUp = 100 * ms + 39 * 10 * ms + 10 * ms, lastDown = 900 * ms + 400 * ms;
            Run run;
            run.settings = [] (long long) { return holding (0.005, 0.005, 0.0, 1.0); };
            run.go (sr, evs, 1800 * ms);
            const std::string tag = "gates at " + str (sr);
            const auto a = ons (run.col, 85), d = ons (run.col, 86), s = ons (run.col, 87);
            expect (a.size() == 1 && d.size() == 1 && s.size() == 2 && ons (run.col, 88).empty(), tag + ": A once, D once, S twice, R never");
            expect (a.size() == 1 && a[0] == 110 * ms, tag + ": rising starts with the first move");
            expect (d.size() == 1 && d[0] == 910 * ms, tag + ": falling starts with the first move down");
            const long long still = N (kSlewStillSeconds, sr);
            expect (s.size() == 2 && std::llabs (s[0] - (lastUp + still)) <= 1 && std::llabs (s[1] - (lastDown + still)) <= 1,
                    tag + ": steady 50 ms after the last move");
            expect (ons (run.col, 89).size() == 4, tag + ": a Trig at each change");
            expect (offs (run.col, 87).size() == 1 && run.eng.pulses().isOn (2), tag + ": Gate S stays high while steady");
        }
        // A slow move: steady waits for the output, not only for the input.
        Run slow;
        slow.settings = [] (long long) { return holding (1.0, 1.0, 0.0, 0.0); };
        slow.go (48000.0, { wheel (100, 127) }, 70000);
        const auto s = ons (slow.col, 87);
        expect (s.size() == 1 && std::llabs (s[0] - (100 + 48000)) <= 1, "steady only once the output has arrived");
        // The same value sent again and again is not a move. A reversal changes gate at once.
        std::vector<Ev> evs { wheel (100, 127) };
        for (int i = 1; i < 100; ++i) evs.push_back (wheel (100 + i * 240, 127));
        evs.push_back (wheel (30000, 0));
        Run same;
        same.settings = [] (long long) { return holding (0.01, 1.0, 0.0, 0.0); };
        same.go (48000.0, evs, 40000);
        expect (ons (same.col, 85).size() == 1 && ons (same.col, 87).size() == 1 && ons (same.col, 87)[0] == 100 + 2400,
                "repeated values neither restart the rise nor delay steady");
        expect (ons (same.col, 86).size() == 1 && ons (same.col, 86)[0] == 30000, "a reversal starts the falling gate at once");
    }

    void testSwitching()
    {
        // Switching Hold on, changing the input number, moving Sustain: the output follows, no gate starts.
        Run run;
        run.settings = [] (long long p)
        {
            Settings s = holding (0.01, 0.01, p >= 30000 ? 0.1 : 0.2, 1.0);
            s.hold = p >= 10000;
            s.holdCc = p >= 20000 ? 11 : 1;
            return s;
        };
        run.cuts = { 10000, 20000, 30000 };
        run.go (48000.0, { wheel (5000, 100), wheel (6000, 30, 11), on (7000), wheel (25000, 100, 1) }, 40000);
        expect (run.tr[9999].stage != Stage::idle && run.tr[10000].stage == Stage::idle, "the envelope stops at Hold");
        expect (std::abs (run.tr[15000].shaped - std::min (1.0, 100.0 / 127.0 + 0.2)) < 1e-6, "the wheel's position is followed at once");
        expect (std::abs (run.tr[25500].shaped - (30.0 / 127.0 + 0.2)) < 1e-6, "another input: its latest value; CC 1 now ignored");
        expect (std::abs (run.tr[35000].shaped - (30.0 / 127.0 + 0.1)) < 1e-6, "Sustain moves the offset");
        int late = 0;
        for (auto& m : run.col.msgs) if (m.at >= 10000 && m.num >= 85 && m.num <= 89 && m.val == 127) ++late;
        expect (late == 0, "no gate starts from a control change");
        expect (! run.eng.pulses().anyOn(), "and none is left on");

        // Hold off: falls to 0 over the Release time with no gate; the key held meanwhile is let go.
        Run back;
        back.settings = [] (long long p) { Settings s = holding (0.01, 0.01, 0.0, 0.0); s.env.release = 0.1; s.hold = p < 10000; return s; };
        back.cuts = { 10000 };
        back.go (48000.0, { on (100), wheel (200, 127), off (20000), on (30000) }, 40000);
        expect (back.tr[10000].stage == Stage::release && std::abs (back.tr[10000].linear - 1.0) < 1e-6, "Hold off: falls from where it was");
        expect (back.tr[(size_t) (10000 + 4799)].linear > 0.0 && back.tr[(size_t) (10000 + 4800)].linear == 0.0, "in the Release time");
        int starts = 0;
        for (auto& m : back.col.msgs) if (m.at >= 10000 && m.at < 30000 && m.num >= 85 && m.num <= 89 && m.val == 127) ++starts;
        expect (starts == 0 && back.tr[25000].stage == Stage::idle, "no gate, and the held key does nothing");
        expect (back.tr[30000].stage == Stage::attack, "the next key plays");

        // Stop: 0 at once, gates end, silent until the next message (the same value wakes it).
        Run stopped;
        stopped.settings = [] (long long) { return holding (0.01, 0.01, 0.3, 1.0); };
        stopped.cuts = { 10000 };
        stopped.stop = [] (long long p) { return p == 10000; };
        stopped.go (48000.0, { wheel (100, 90), wheel (20000, 90) }, 30000);
        expect (stopped.tr[9999].stage == Stage::sustain && stopped.tr[10000].shaped == 0.0 && stopped.tr[19999].shaped == 0.0, "stop: 0 and stays");
        const auto ends = offs (stopped.col, 87);
        expect (std::find (ends.begin(), ends.end(), 10000LL) != ends.end(), "stop: Gate S ends at once");
        expect (std::abs (stopped.tr[25000].shaped - std::min (1.0, 90.0 / 127.0 + 0.3)) < 1e-6, "the next message wakes it");

        // Notes, the Gate button and Retrigger change nothing in Hold.
        Run plain, busy;
        plain.settings = busy.settings = [] (long long) { Settings s = holding (0.05, 0.08, 0.1, 1.0); s.retrigOnNote = true; return s; };
        busy.manual = [] (long long p) { return (p / 3000) % 2 == 1; };
        busy.button = [] (long long p) { return (p / 2000) % 2 == 1; };
        const std::vector<Ev> moves { wheel (1000, 127), wheel (9000, 20), wheel (9500, 80) };
        auto withNotes = moves;
        for (int i = 0; i < 20; ++i) { withNotes.push_back (on (500 + i * 1000, 60 + i % 3)); withNotes.push_back (off (900 + i * 1000, 60 + i % 3)); }
        for (Run* r : { &plain, &busy }) for (long long c = 0; c < 30000; c += 500) r->cuts.push_back (c);
        plain.go (48000.0, moves, 30000);
        busy.go (48000.0, withNotes, 30000);
        expect (sameTrace (plain.tr, busy.tr) && plain.col.msgs.size() == busy.col.msgs.size(), "notes and buttons do nothing in Hold");
    }

    // Everything changing at random, then Hold off and everything released: nothing left on, every output at 0.
    void testFuzz()
    {
        std::mt19937 rng (99);
        long long events = 0;
        for (int round = 0; round < 60; ++round)
        {
            Engine e;
            Collector col;
            e.prepare (round % 2 ? 48000.0 : 96000.0);
            Settings s = make (0.01, 0.02, 0.5, 0.03, 1.0);
            std::vector<InputEvent> buf;
            bool manual = false, button = false;
            bool noteOn[17][128] {};
            int ccVal[17][128] {};
            bool wrong = false;
            size_t seen = 0;
            auto audit = [&]
            {
                for (; seen < col.msgs.size(); ++seen)
                {
                    const auto& m = col.msgs[seen];
                    if (m.note) { wrong = wrong || (noteOn[m.ch][m.num] == (m.val > 0)); noteOn[m.ch][m.num] = m.val > 0; }
                    else if (m.num >= 85 && m.num <= 89) { wrong = wrong || ccVal[m.ch][m.num] == m.val; ccVal[m.ch][m.num] = m.val; }
                    else wrong = wrong || m.val < 0 || m.val > 127;
                }
            };
            for (int block = 0; block < 1500; ++block)
            {
                if (rng() % 8 == 0)
                {
                    const double u = (double) (rng() % 1001) / 1000.0;
                    switch (rng() % 12)
                    {
                        case 0: s.hold = ! s.hold; break;
                        case 1: s.retrigOnNote = ! s.retrigOnNote; break;
                        case 2: s.holdCc = rng() % 3 == 0 ? 11 : 1; break;
                        case 3: s.env.attack = 0.003 + 0.05 * u; break;
                        case 4: s.env.decay = 0.003 + 0.05 * u; break;
                        case 5: s.env.sustain = u; break;
                        case 6: s.env.shape = u; break;
                        case 7: s.sendAs = (int) (rng() % 3); break;
                        case 8: s.outChannel = 1 + (int) (rng() % 16); break;
                        case 9: s.pulseOn[rng() % 5] ^= true; break;
                        case 10: s.outOn[rng() % 2] ^= true; break;
                        default: s.env.trigMode = ! s.env.trigMode; break;
                    }
                }
                e.setSettings (s);
                if (rng() % 20 == 0) manual = ! manual;
                if (rng() % 10 == 0) button = ! button;
                if (rng() % 150 == 0) e.panic();
                const int n = rng() % 25 == 0 ? (int) (rng() % 2) : 1 + (int) (rng() % 700);
                buf.clear();
                int at = 0;
                for (int k = (int) (rng() % 5); k > 0; --k, ++events)
                {
                    at = n > 0 ? std::min (n - 1, at + (int) (rng() % 200)) : 0;
                    const unsigned kind = rng() % 4;
                    const auto note = (std::uint8_t) (60 + rng() % 4);
                    if (kind == 0)      buf.push_back ({ at, InputEvent::noteOn, 0, note });
                    else if (kind == 1) buf.push_back ({ at, InputEvent::noteOff, 0, note });
                    else                buf.push_back ({ at, InputEvent::controller, 0, (std::uint8_t) (rng() % 4 == 0 ? 11 : 1), (std::uint8_t) (rng() % 128) });
                }
                e.render (n, buf.data(), (int) buf.size(), manual, col, button);
                audit();
            }
            s.hold = false;
            s.outOn[0] = s.outOn[1] = true;
            s.env.release = 0.02;
            e.setSettings (s);
            buf.clear();
            buf.push_back ({ 0, InputEvent::allNotesOff, 0, 0 });
            e.render (512, buf.data(), 1, false, col, false);
            for (int k = 0; k < 400; ++k) e.render (512, nullptr, 0, false, col, false);
            audit();
            bool anything = e.pulses().anyOn();
            for (int ch = 0; ch <= 16; ++ch) for (int nt = 0; nt < 128; ++nt) anything = anything || noteOn[ch][nt] || ccVal[ch][nt] != 0;
            const std::string tag = "fuzz round " + str (round);
            expect (! wrong, tag + ": gates always alternate on and off, values in range");
            expect (! anything, tag + ": nothing left on");
            expect (e.shapedOut() == 0.0 && e.linearOut() == 0.0 && e.stageNow() == Stage::idle, tag + ": at rest");
        }
        std::printf ("retrigger and Hold fuzz: %lld random events, nothing hanging\n", events);
    }
}

int main()
{
    testRetriggerButton();
    testRetriggerOnNote();
    testSlewTimes();
    testOffset();
    testHoldGates();
    testSwitching();
    testFuzz();
    std::printf ("engine retrigger and hold tests: %lld checks, %lld failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
