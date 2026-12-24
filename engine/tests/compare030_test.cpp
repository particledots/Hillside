// With every control added after 0.3.0 off, the engine must do exactly what the 0.3.0 engine did: the same MIDI
// messages, the same numbers, at the same samples. tests/frozen030 is a renamed, untouched copy of the 0.3.0 engine.
// Random sessions drive both with the same notes, Gate button, settings, stops and block sizes. The new engine is also
// given controller messages and every Hold input number, which must change nothing while Hold is off.

#include "hillside/Engine.h"
#include "hillside030/Engine.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <vector>

namespace
{
    struct Msg
    {
        long long at; int ch, num, val; bool note;
        bool operator== (const Msg& o) const { return at == o.at && ch == o.ch && num == o.num && val == o.val && note == o.note; }
    };

    template <class Sink>
    struct Collect : Sink
    {
        std::vector<Msg> msgs;
        long long start = 0;
        void cc (int o, int ch, int n, int v) override   { msgs.push_back ({ start + o, ch, n, v, false }); }
        void note (int o, int ch, int n, int v) override { msgs.push_back ({ start + o, ch, n, v, true }); }
    };

    template <class Settings>
    void randomSettings (Settings& s, std::mt19937& rng)
    {
        auto unit = [&] { return (double) (rng() % 1001) / 1000.0; };
        auto seconds = [&] { const unsigned k = rng() % 4; return k == 0 ? 0.003 : (k == 3 ? 0.5 + 2.0 * unit() : 0.003 + 0.08 * unit()); };
        switch (rng() % 12)
        {
            case 0: s.env.attack = seconds(); break;
            case 1: s.env.decay = seconds(); break;
            case 2: s.env.release = seconds(); break;
            case 3: s.env.sustain = rng() % 4 == 0 ? (double) (rng() % 2) : unit(); break;
            case 4: s.env.shape = rng() % 4 == 0 ? 0.0 : unit(); break;
            case 5: s.env.trigMode = rng() % 2 == 0; break;
            case 6: s.outChannel = 1 + (int) (rng() % 16); break;
            case 7: s.outOn[rng() % 2] = rng() % 3 != 0; break;
            case 8: s.pulseOn[rng() % 5] = rng() % 3 != 0; break;
            case 9: s.sendAs = (int) (rng() % 3); break;
            default: break;
        }
    }
}

int main()
{
    long long compared = 0, sessions = 0, failures = 0;
    for (unsigned seed = 1; seed <= 300; ++seed)
    {
        std::mt19937 rng (seed), extra (seed + 9000);   // "extra" feeds only the new engine
        const double rates[] = { 44100.0, 48000.0, 96000.0 };
        const double sr = rates[rng() % 3];
        hillside::Engine now;
        hillside030::Engine then;
        hillside::Settings sn;
        hillside030::Settings st;
        Collect<hillside::MidiSink> cn;
        Collect<hillside030::MidiSink> ct;
        now.prepare (sr);
        then.prepare (sr);
        bool manual = false;
        for (int block = 0; block < 600; ++block)
        {
            if (rng() % 6 == 0)
            {
                auto copy = rng;
                randomSettings (sn, rng);
                randomSettings (st, copy);
            }
            sn.holdCc = (int) (extra() % 120);
            now.setSettings (sn);
            then.setSettings (st);
            const int n = rng() % 30 == 0 ? (int) (rng() % 2) : 1 + (int) (rng() % 1024);
            if (rng() % 25 == 0) manual = ! manual;
            if (rng() % 200 == 0) { now.panic(); then.panic(); }
            if (rng() % 400 == 0) { now.prepare (sr); then.prepare (sr); }
            std::vector<hillside::InputEvent> en;
            std::vector<hillside030::InputEvent> et;
            const int count = rng() % 3 == 0 ? (int) (rng() % 6) : 0;
            std::vector<int> at;
            for (int k = 0; k < count; ++k) at.push_back (n > 0 ? (int) (rng() % (unsigned) n) : 0);
            if (count > 2) at[1] = at[0];   // things on the same sample too
            std::sort (at.begin(), at.end());
            for (int k = 0; k < count; ++k)
            {
                const int kind = (int) (rng() % 9), ch = (int) (rng() % 2), note = 60 + (int) (rng() % 4);
                const int which = kind < 4 ? 0 : (kind < 8 ? 1 : 2);
                en.push_back ({ at[(size_t) k], (hillside::InputEvent::Kind) which, (std::uint8_t) ch, (std::uint8_t) note });
                et.push_back ({ at[(size_t) k], (hillside030::InputEvent::Kind) which, (std::uint8_t) ch, (std::uint8_t) note });
                if (extra() % 2 == 0)
                    en.push_back ({ at[(size_t) k], hillside::InputEvent::controller, 0, (std::uint8_t) (extra() % 128), (std::uint8_t) (extra() % 128) });
            }
            if (extra() % 3 == 0)   // controller messages on samples of their own, and alone in a block
            {
                const hillside::InputEvent c { n > 0 ? (int) (extra() % (unsigned) n) : 0, hillside::InputEvent::controller, 0,
                                               (std::uint8_t) (extra() % 128), (std::uint8_t) (extra() % 128) };
                auto it = en.begin();
                while (it != en.end() && it->offset <= c.offset) ++it;
                en.insert (it, c);
            }
            const bool bypass = (block / 50) % 9 == 8;
            if (bypass) { now.flushOnly (n, cn); then.flushOnly (n, ct); }
            else
            {
                now.render (n, en.data(), (int) en.size(), manual, cn);
                then.render (n, et.data(), (int) et.size(), manual, ct);
            }
            cn.start += n;
            ct.start += n;
        }
        ++sessions;
        compared += (long long) ct.msgs.size();
        if (! (cn.msgs == ct.msgs))
        {
            ++failures;
            size_t i = 0;
            while (i < cn.msgs.size() && i < ct.msgs.size() && cn.msgs[i] == ct.msgs[i]) ++i;
            if (failures < 10)
                std::printf ("FAIL: seed %u differs from 0.3.0 at message %zu (%zu now, %zu then)\n", seed, i, cn.msgs.size(), ct.msgs.size());
        }
    }
    std::printf ("compare with 0.3.0: %lld sessions, %lld messages compared, %lld sessions differ\n", sessions, compared, failures);
    return failures == 0 && compared > 100000 ? 0 : 1;
}
