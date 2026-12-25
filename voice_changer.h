/*
    Makes the mic sound like someone else, after its other effects (voice.h):

    - pitch: up to an octave higher or lower, at the same speed.  It plays the
      last few hundredths of a second faster or slower, and when it runs out
      of them, or falls behind, jumps by whole cycles of the voice.  That
      delays the mic by 5 to 20 ms, only while it's on.
    - robot: a vocoder.  A buzz on one note gets the loudness that the voice
      has in each of 20 bands, so it says the words without the melody.

    Nothing here allocates once it's made.
*/

#ifndef VOICE_CHANGER_H
#define VOICE_CHANGER_H

#include "audio.h"

#include <q/fx/biquad.hpp>
#include <q/fx/envelope.hpp>

#include <cstdint>
#include <vector>

class VOICE_CHANGER{
    public:
        VOICE_CHANGER(int rate);
        // Changes are followed smoothly, so they don't click
        void set(const VOICE &voice);
        // The next sample.  With both off it comes back as it was.
        float process(float in);
    private:
        float noise();
        void set_smooth(float speed);
        float shift(float in);
        float robot(float in);
        float past(int age) const { return ring[(newest - age) & mask]; }
        float read(float age) const;
        int best_jump(int near, int direction) const;

        float rate;
        float slide_step, wet_step;
        std::uint32_t seed = 1;

        // Pitch.  Ages are in samples: 0 is the newest one.
        std::vector<float> ring;
        unsigned mask, newest = 0;
        bool pitch_on = false;
        float pitch_wet = 0.0f;                 // 0 off to 1 on
        float speed = 1.0f, speed_want = 1.0f;
        float age = 0.0f, age_before = 0.0f;    // where it reads, and did before the last jump
        int fade, fading = 0;                   // samples a jump takes, and that are left of it
        int shortest, longest, window;          // jumps, and how much is compared to choose one
        int tick = 0;
        cycfi::q::lowpass smooth_1, smooth_2;   // take out what would go over the highest pitch there is

        // Robot
        struct Band {
            Band(cycfi::q::frequency f, float rate);
            cycfi::q::bandpass_cpg voice_1, voice_2, buzz_1, buzz_2;
            cycfi::q::ar_envelope_follower loudness;
            float buzz_power = 0.01f;
        };
        std::vector<Band> bands;
        bool robot_on = false;
        float robot_wet = 0.0f;
        float note = 100.0f, note_want = 100.0f;    // Hz
        float phase = 0.0f;
        float power_step, power_in = 0.0f, power_out = 0.0f;
};

#endif // VOICE_CHANGER_H
