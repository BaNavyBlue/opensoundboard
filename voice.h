/*
    The mic's effects, in the order the sound goes through them:

    - low cut: takes out rumble, thumps and hum under a frequency
    - noise gate: silence when you aren't talking
    - bass, mid and treble
    - compressor: turns loud words down and everything up, so the voice stays even

    Made of parts from Cycfi Q (include/q).  Nothing here allocates.
*/

#ifndef VOICE_H
#define VOICE_H

#include "audio.h"

#include <q/fx/biquad.hpp>
#include <q/fx/dynamic.hpp>
#include <q/fx/envelope.hpp>
#include <q/fx/noise_gate.hpp>

class VOICE_EFFECTS{
    public:
        VOICE_EFFECTS(int rate);
        // Sliders are followed smoothly, so moving one doesn't click
        void set(const VOICE &voice) { want = voice; }
        // The next sample.  When they're off it comes back as it was.
        float process(float in);
        // Since the last call: the highest level that reached the gate, and
        // the most the compressor turned it down, in dB
        void take(float &gate_level, float &squeezed);
        bool gate_open() const { return open; }
    private:
        void follow(bool jump);
        float rate;
        VOICE want, now;                // now slides to want
        int tick = 0;                   // samples since follow()
        float wet = 0.0f;               // 0 off to 1 on
        cycfi::q::highpass cut_1, cut_2;
        cycfi::q::peak_envelope_follower gate_level;
        cycfi::q::noise_gate gate;
        bool open = false;
        float gate_gain = 0.0f;
        cycfi::q::lowshelf bass;
        cycfi::q::peaking mid;
        cycfi::q::highshelf treble;
        cycfi::q::ar_envelope_follower loudness;
        cycfi::q::soft_knee_compressor compressor;
        float makeup = 0.0f;            // dB
        float follow_step, wet_step, open_step, close_step;
        float high = 0.0f, most = 0.0f;
};

#endif // VOICE_H
