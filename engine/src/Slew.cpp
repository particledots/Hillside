#include "hillside/Slew.h"

#include <cmath>

namespace hillside
{
    namespace
    {
        constexpr double kArrived = 1.0e-9;
        double unit (double v) { return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v); }
    }

    void Slew::prepare (double sampleRate)
    {
        sr = sampleRate > 0.0 ? sampleRate : 48000.0;
        stillNeeded = Envelope::samplesFor (kSlewStillSeconds, sr);
        updateRates();
        rest();
    }

    void Slew::setSettings (const EnvSettings& s)
    {
        set = s;
        updateRates();
    }

    // With Shape above 0 the distance left shrinks as (d + c) e^(-k t / T) - c, which for a move of the whole range is
    // the envelope's own curve (Curve.h). With Shape at 0 it shrinks steadily.
    void Slew::updateRates()
    {
        const double upSamples = (double) Envelope::samplesFor (set.attack, sr);
        const double downSamples = (double) Envelope::samplesFor (set.decay, sr);
        incUp = 1.0 / upSamples;
        incDown = 1.0 / downSamples;
        k = unit (set.shape) * kShapeMaxK;
        if (k < 1.0e-4) { k = 0.0; c = 0.0; ratioUp = ratioDown = 1.0; return; }
        c = std::exp (-k) / (1.0 - std::exp (-k));
        ratioUp = std::exp (-k / upSamples);
        ratioDown = std::exp (-k / downSamples);
    }

    double Slew::withOffset (double v) const { return unit (v + unit (set.sustain)); }

    void Slew::start (double linearNow, double shapedNow, double input)
    {
        lin = unit (linearNow - unit (set.sustain));
        shp = unit (shapedNow - unit (set.sustain));
        target = unit (input);
        moveSize = std::abs (target - shp);
        asleep = landedLin = landedShp = false;
        st = Stage::idle;
        still = 0;
    }

    void Slew::rest()
    {
        lin = shp = moveSize = 0.0;
        asleep = true;
        landedLin = landedShp = false;
        st = Stage::idle;
        still = 0;
    }

    void Slew::retarget (double input)
    {
        target = unit (input);
        moveSize = std::abs (target - shp);
        st = Stage::idle;
        still = 0;
    }

    void Slew::controller (double input)
    {
        input = unit (input);
        const bool waking = asleep;
        asleep = false;
        if (! waking && std::abs (input - target) < kArrived) return;   // the same value again is not a move
        target = input;
        still = 0;
        moveSize = std::abs (target - shp);
        Stage to = st;
        if (target > shp + kArrived)      to = Stage::attack;
        else if (target < shp - kArrived) to = Stage::decay;
        if (to != st) { st = to; ++runCount; }
    }

    double Slew::stepShaped (double distance, bool rising) const
    {
        if (k <= 0.0) return distance - (rising ? incUp : incDown);
        return (distance + c) * (rising ? ratioUp : ratioDown) - c;
    }

    double Slew::progress() const
    {
        if (moveSize <= kArrived) return 1.0;
        return unit (1.0 - std::abs (target - shp) / moveSize);
    }

    SlewSample Slew::next()
    {
        if (asleep) return { 0.0, 0.0, Stage::idle, false, false, runCount };

        if ((st == Stage::attack || st == Stage::decay) && std::abs (target - shp) < kArrived && still >= stillNeeded)
        {
            st = Stage::sustain;
            ++runCount;
        }
        const SlewSample out { withOffset (lin), withOffset (shp), st, landedLin, landedShp, runCount };
        landedLin = landedShp = false;

        if (std::abs (target - lin) > 0.0)
        {
            const bool rising = target > lin;
            const double left = std::abs (target - lin) - (rising ? incUp : incDown);
            if (left <= kArrived) { lin = target; landedLin = true; }
            else                  lin = rising ? target - left : target + left;
        }
        if (std::abs (target - shp) > 0.0)
        {
            const bool rising = target > shp;
            const double left = stepShaped (std::abs (target - shp), rising);
            if (left <= kArrived) { shp = target; landedShp = true; }
            else                  shp = rising ? target - left : target + left;
        }
        ++still;
        return out;
    }
}
