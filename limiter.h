/*
    The limiter at the end of the mixer: it turns the sound down just enough,
    just in time, that no peak goes over the ceiling.

    It sees peaks coming by delaying the sound by LIMITER_LOOK seconds.  Over
    that time it slides down to the gain the peak needs, so there's no
    click, and it comes back up more slowly.  Both sides get the same gain,
    so sounds don't move left or right.

    Made of parts from Cycfi Q (include/q).  Only the constructor allocates.
*/

#ifndef LIMITER_H
#define LIMITER_H

#include <q/fx/envelope.hpp>
#include <q/fx/moving_average.hpp>
#include <q/fx/moving_maximum.hpp>
#include <q/utility/ring_buffer.hpp>

const float LIMITER_LOOK = 0.0015f;

class LIMITER{
    public:
        LIMITER(int rate);
        // Limit one block in place; left and right are step floats apart.
        // When it's off the sound is only delayed, so that switching it
        // doesn't click.  Returns how far down it turned the sound at most:
        // 0 not at all, to 1 for silence.
        float process(float *left, float *right, int step, std::size_t frames, bool on, float ceiling);
    private:
        std::size_t look;                               // frames
        cycfi::q::moving_maximum<float> highest;        // the most any peak in sight needs
        cycfi::q::peak_envelope_follower release;       // up at once, down slowly
        cycfi::q::moving_average smooth;
        cycfi::q::ring_buffer<float> wait_left, wait_right;
};

#endif // LIMITER_H
