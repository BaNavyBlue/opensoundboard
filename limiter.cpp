#include "limiter.h"

#include <algorithm>
#include <cmath>

namespace q = cycfi::q;
using namespace q::literals;

LIMITER::LIMITER(int rate)
    : look(std::max((int)std::lround(LIMITER_LOOK * rate), 2)),
      highest(look),
      release(250_ms, rate),
      smooth(look),
      wait_left(look),
      wait_right(look)
{
    wait_left.clear();
    wait_right.clear();
}

/*
    "Cut" is how much of the sound to take away: 1 - gain.  A peak needs some
    cut.  highest holds at least that for as long as the peak is in the delay,
    and release never goes below highest, so when the peak comes out,
    everything smooth averages is at least the cut it needs.
*/
float LIMITER::process(float *left, float *right, int step, std::size_t frames, bool on, float ceiling)
{
    float most = 0.0f;
    for(std::size_t i = 0; i < frames; i++){
        float &l = left[i * step], &r = right[i * step];
        // A broken sample (a file can hold infinity) would stay in the average
        if(!std::isfinite(l)) l = 0.0f;
        if(!std::isfinite(r)) r = 0.0f;
        float peak = std::max(std::fabs(l), std::fabs(r));
        float need = on && peak > ceiling ? 1.0f - ceiling / peak : 0.0f;
        float held = release(highest(need));
        if(held < 1e-6f){
            release = held = 0.0f;      // don't creep toward 0 forever: tiny numbers are slow
        }
        float cut = std::clamp(smooth(held), 0.0f, 1.0f);

        wait_left.push(l);
        wait_right.push(r);
        l = wait_left[look - 1] * (1.0f - cut);
        r = wait_right[look - 1] * (1.0f - cut);
        if(on){
            // Only for rounding, and for what was already waiting when it
            // was switched on or the ceiling came down
            l = std::clamp(l, -ceiling, ceiling);
            r = std::clamp(r, -ceiling, ceiling);
        }
        most = std::max(most, cut);
    }
    return most;
}
