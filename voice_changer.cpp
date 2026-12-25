#include "voice_changer.h"

#include <algorithm>
#include <cmath>

namespace q = cycfi::q;
using namespace q::literals;

namespace {

const int EVERY = 8;                    // samples between changes to the filter
const int BANDS = 20;
const float LOWEST_BAND = 120, HIGHEST_BAND = 7500;     // Hz
const double BAND_Q = 3.5;              // each band overlaps the next a little
const double SMOOTH = 0.4;               // of the sample rate
// Two filters with these make one steep one, 24 dB an octave
const double SMOOTH_Q1 = 0.541, SMOOTH_Q2 = 1.307;
const float HISS = 0.12f;               // noise in the buzz, for s, f and t
const float MOST_GAIN = 8.0f;           // when matching the robot's loudness to the voice

// How far to go each sample to be 63% of the way after some seconds
float step_for(float seconds, float rate)
{
    return 1.0f - std::exp(-1.0f / (seconds * rate));
}

// Takes the corner off a sawtooth's jump, which would add false notes.
// phase and step are in cycles.
float corner(float phase, float step)
{
    if(phase < step){
        float t = phase / step;
        return t + t - t * t - 1.0f;
    }
    if(phase > 1.0f - step){
        float t = (phase - 1.0f) / step;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

void move_wet(float &wet, bool on, float step)
{
    wet = on ? std::min(wet + step, 1.0f) : std::max(wet - step, 0.0f);
}

} // namespace

VOICE_CHANGER::Band::Band(q::frequency f, float rate)
    : voice_1(f, rate, BAND_Q), voice_2(f, rate, BAND_Q),
      buzz_1(f, rate, BAND_Q), buzz_2(f, rate, BAND_Q),
      loudness(3_ms, 15_ms, rate)
{
}

VOICE_CHANGER::VOICE_CHANGER(int hz)
    : rate(hz),
      slide_step(step_for(0.02f, rate)),
      wet_step(1.0f / (0.01f * rate)),
      fade(0.004f * rate),
      shortest(0.005f * rate),
      longest(0.016f * rate),
      window(0.012f * rate),
      smooth_1(q::frequency(SMOOTH * hz), hz, SMOOTH_Q1),
      smooth_2(q::frequency(SMOOTH * hz), hz, SMOOTH_Q2),
      power_step(step_for(0.05f, rate))
{
    unsigned size = 1024;
    while(size < (unsigned)(2 * longest + window + 2 * fade + 64)){
        size *= 2;
    }
    ring.assign(size, 0.0f);
    mask = size - 1;
    for(int i = 0; i < BANDS; i++){
        double along = (double)i / (BANDS - 1);
        bands.emplace_back(q::frequency(LOWEST_BAND * std::pow(HIGHEST_BAND / LOWEST_BAND, along)), rate);
    }
}

void VOICE_CHANGER::set(const VOICE &voice)
{
    pitch_on = voice.pitch != 0.0f;
    if(pitch_on){                       // else it fades out at the pitch it had
        speed_want = std::exp2(std::clamp(voice.pitch, -12.0f, 12.0f) / 12.0f);
    }
    robot_on = voice.robot;
    note_want = voice.robot_note;
}

// From -1 to 1
float VOICE_CHANGER::noise()
{
    seed = seed * 1664525u + 1013904223u;
    return (std::int32_t)seed / 2147483648.0f;
}

void VOICE_CHANGER::set_smooth(float at_speed)
{
    q::frequency f(SMOOTH * rate / std::max(at_speed, 1.0f));
    smooth_1.config(f, rate, SMOOTH_Q1);
    smooth_2.config(f, rate, SMOOTH_Q2);
}

// Between two samples, on a curve through the four around it
float VOICE_CHANGER::read(float at) const
{
    at = std::clamp(at, 1.0f, (float)(mask - 2));
    int i = (int)at;
    float t = at - i;
    float a = past(i - 1), b = past(i), c = past(i + 1), d = past(i + 2);
    float c1 = 0.5f * (c - a);
    float c2 = a - 2.5f * b + 2.0f * c - 0.5f * d;
    float c3 = 0.5f * (d - a) + 1.5f * (b - c);
    return ((c3 * t + c2) * t + c1) * t + b;
}

// The jump, back in time (direction 1) or forward (-1), after which the sound
// goes on most like it was going, judging by the window from age near on
int VOICE_CHANGER::best_jump(int near, int direction) const
{
    auto alike = [&](int jump, int stride){
        float both = 0.0f, power = 1e-12f;
        for(int i = near; i < near + window; i += stride){
            float there = past(i + direction * jump);
            both += past(i) * there;
            power += there * there;
        }
        return both / std::sqrt(power);
    };
    // Roughly first: this has to be done within one block of sound
    int stride = std::max((int)(rate / 12000), 1), best = longest;
    float most = 0.0f;
    for(int jump = shortest; jump <= longest; jump += stride){
        float score = alike(jump, stride);
        if(score > most){
            most = score;
            best = jump;
        }
    }
    int from = std::max(best - stride + 1, shortest), to = std::min(best + stride - 1, longest);
    most = 0.0f;
    for(int jump = from; jump <= to; jump++){
        float score = alike(jump, 1);
        if(score > most){
            most = score;
            best = jump;
        }
    }
    return best;
}

float VOICE_CHANGER::shift(float in)
{
    // Always kept, so there's something to play when it's turned on
    ring[++newest & mask] = smooth_2(smooth_1(in));
    if(!pitch_on && pitch_wet == 0.0f){
        return in;
    }

    // The least it can be behind and still have enough left to fade out with
    float least = std::max(std::max(speed, speed_want) - 1.0f, 0.0f) * fade + 4.0f;
    bool start = pitch_wet == 0.0f;
    if(start){
        speed = speed_want;
        age = fade + shortest;
        fading = 0;
    }
    speed += (speed_want - speed) * slide_step;
    if(start || tick == 0){
        set_smooth(speed);
    }
    tick = (tick + 1) % EVERY;

    if(fading == 0){
        int jump = 0;
        if(speed > 1.0f && age < least){
            jump = best_jump(1, 1);
        } else if(speed < 1.0f && age > longest + fade + 4){
            jump = -best_jump(longest + 1, -1);
        }
        if(jump != 0){
            age_before = age;
            age += jump;
            fading = fade;
        }
    }
    float s = read(age);
    if(fading > 0){
        s += (read(age_before) - s) * fading / fade;
        age_before += 1.0f - speed;
        fading--;
    }
    age += 1.0f - speed;

    move_wet(pitch_wet, pitch_on, wet_step);
    if(pitch_wet == 0.0f){
        set_smooth(1.0f);
    }
    return in + (s - in) * pitch_wet;
}

float VOICE_CHANGER::robot(float in)
{
    if(!robot_on && robot_wet == 0.0f){
        return in;
    }
    if(robot_wet == 0.0f){
        note = note_want;
        power_in = power_out = 0.0f;
        for(Band &band : bands){
            band.loudness = 0.0f;
        }
    }
    note += (note_want - note) * slide_step;
    float step = note / rate;
    phase += step;
    if(phase >= 1.0f){
        phase -= 1.0f;
    }
    float buzz = 2.0f * phase - 1.0f - corner(phase, step) + HISS * noise();

    float s = 0.0f;
    for(Band &band : bands){
        float loud = band.loudness(std::fabs(band.voice_2(band.voice_1(in))));
        float tone = band.buzz_2(band.buzz_1(buzz));
        // The buzz is made as loud in every band
        band.buzz_power += (tone * tone - band.buzz_power) * power_step;
        s += loud * tone / std::sqrt(band.buzz_power + 1e-6f);
    }
    // As loud as the voice was
    power_in += (in * in - power_in) * power_step;
    power_out += (s * s - power_out) * power_step;
    s *= std::min(std::sqrt(power_in / (power_out + 1e-12f)), MOST_GAIN);

    move_wet(robot_wet, robot_on, wet_step);
    return in + (s - in) * robot_wet;
}

float VOICE_CHANGER::process(float in)
{
    // A broken sample would stay in the filters, and so would the tiny
    // numbers they fade to in silence, which are slow: the noise, far too
    // quiet to hear, keeps them bigger
    float s = std::isfinite(in) ? std::clamp(in, -100.0f, 100.0f) : 0.0f;
    s = robot(shift(s + 1e-9f * noise()));
    return pitch_wet == 0.0f && robot_wet == 0.0f ? in : s;
}
