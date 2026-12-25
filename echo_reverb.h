/*
    An echo and a reverb that many sounds share: each sound sends them as much
    of itself as it likes, and what comes back is added to the mix.  The board
    has one of these for the sounds and one for the mic, because the speakers
    don't always get the mic (audio.cpp).

    - echo: the sound again after a while, and again, duller each time
    - reverb: eight delays that feed each other, so the echoes run together
      like they do in a room

    Made of parts from Cycfi Q (include/q).  Only the constructor allocates.
*/

#ifndef ECHO_REVERB_H
#define ECHO_REVERB_H

#include "audio.h"

#include <q/utility/ring_buffer.hpp>

#include <vector>

class ECHO_REVERB{
    public:
        ECHO_REVERB(int rate);
        // One block.  What was sent goes in; left and right are overwritten
        // with only the echoes.  The two sides sent can be the same buffer.
        void process(const float *const to_echo[2], const float *const to_reverb[2],
                     float *left, float *right, std::size_t frames, const ECHO_SETTINGS &want);
    private:
        typedef cycfi::q::ring_buffer<float> Line;
        static const int LINES = 8, DIFFUSERS = 4;

        float rate;
        int quiet = 0;                  // samples since there was anything to hear

        // Echo
        std::vector<Line> tape;         // left, right
        int gap, gap_before;            // samples between echoes, now and before it last changed
        int fade, fading = 0;           // samples that change takes, and that are left of it
        float repeats;
        float dull[2] = { 0.0f, 0.0f }, dull_step;

        // Reverb
        struct Diffuser { Line line; int length; float gain; float process(float in); };
        std::vector<Diffuser> diffusers[2];
        std::vector<Line> lines;
        int lengths[LINES];
        float gains[LINES], damp[LINES] = {}, damp_step;
        float rumble[2] = { 0.0f, 0.0f }, rumble_step;
        float seconds, level;
        void set_seconds(float to);
};

#endif // ECHO_REVERB_H
