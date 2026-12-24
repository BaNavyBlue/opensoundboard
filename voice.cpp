#include "voice.h"

#include <algorithm>
#include <cmath>

namespace q = cycfi::q;
using namespace q::literals;

namespace {

const int EVERY = 8;                    // samples between looks at the sliders
const float BASS_HZ = 200, MID_HZ = 1500, TREBLE_HZ = 5000;
const float HYSTERESIS = 6;             // dB the gate closes below where it opens
// Two filters with these make one steep one, 24 dB an octave
const double CUT_Q1 = 0.541, CUT_Q2 = 1.307;

// How far to go each sample to be 63% of the way after some seconds
float step_for(float seconds, float rate)
{
    return 1.0f - std::exp(-1.0f / (seconds * rate));
}

// What's left in a filter after the sound stops fades forever, and such tiny
// numbers are slow
void settle(q::biquad &filter)
{
    if(std::fabs(filter.y1) < 1e-15f && std::fabs(filter.y2) < 1e-15f){
        filter.y1 = filter.y2 = 0.0f;
    }
}

} // namespace

VOICE_EFFECTS::VOICE_EFFECTS(int hz)
    : rate(hz),
      cut_1(80_Hz, hz, CUT_Q1),
      cut_2(80_Hz, hz, CUT_Q2),
      gate_level(200_ms, hz),
      gate(-50_dB, -56_dB),
      bass(0, q::frequency(BASS_HZ), hz),
      mid(0, q::frequency(MID_HZ), hz),
      treble(0, q::frequency(TREBLE_HZ), hz),
      loudness(5_ms, 200_ms, hz),
      compressor(0_dB, 10_dB, 1.0f),
      follow_step(step_for(0.02f, rate / EVERY)),
      wet_step(1.0f / (0.01f * rate)),
      open_step(step_for(0.001f, rate)),
      close_step(step_for(0.05f, rate))
{
    follow(true);
}

void VOICE_EFFECTS::follow(bool jump)
{
    auto slide = [&](float &value, float to, float near){
        if(value == to){
            return false;
        }
        value = jump || std::fabs(to - value) < near ? to : value + (to - value) * follow_step;
        return true;
    };
    if(slide(now.low_cut, want.low_cut, 0.1f) || jump){
        cut_1.config(q::frequency(now.low_cut), rate, CUT_Q1);
        cut_2.config(q::frequency(now.low_cut), rate, CUT_Q2);
    }
    if(slide(now.bass, want.bass, 0.01f) || jump){
        bass.config(now.bass, q::frequency(BASS_HZ), rate);
    }
    if(slide(now.mid, want.mid, 0.01f) || jump){
        mid.config(now.mid, q::frequency(MID_HZ), rate);
    }
    if(slide(now.treble, want.treble, 0.01f) || jump){
        treble.config(now.treble, q::frequency(TREBLE_HZ), rate);
    }
    if(slide(now.squeeze, want.squeeze, 0.001f) || jump){
        // One slider for all of it: from nothing, to 4:1 over -35 dB
        float threshold = -10.0f - 25.0f * now.squeeze, slope = 0.75f * now.squeeze;
        compressor.threshold(q::dB(threshold));
        compressor.ratio(1.0f - slope);
        // Half of what it takes from the loudest sound
        makeup = -threshold * slope / 2;
    }
    now.gate = want.gate;               // its gain slides anyway
    gate.onset_threshold(q::dB(now.gate));
    gate.release_threshold(q::dB(now.gate - HYSTERESIS));

    for(q::biquad *filter : { (q::biquad*)&cut_1, (q::biquad*)&cut_2, (q::biquad*)&bass, (q::biquad*)&mid, (q::biquad*)&treble }){
        settle(*filter);
    }
    if(gate_level() < 1e-9f){
        gate_level = 0.0f;
    }
    if(loudness() < 1e-9f){
        loudness = 0.0f;
    }
}

float VOICE_EFFECTS::process(float in)
{
    if(tick == 0){
        follow(false);
    }
    tick = (tick + 1) % EVERY;

    // A broken sample would stay in the filters
    float s = std::isfinite(in) ? std::clamp(in, -100.0f, 100.0f) : 0.0f;
    s = cut_2(cut_1(s));

    float level = std::fabs(s);
    high = std::max(high, level);
    open = gate(gate_level(level)) || now.gate <= VOICE_GATE_OFF;
    float target = open ? 1.0f : 0.0f;
    gate_gain += (target - gate_gain) * (open ? open_step : close_step);
    if(std::fabs(target - gate_gain) < 1e-5f){
        gate_gain = target;
    }
    s *= gate_gain;

    s = treble(mid(bass(s)));

    float loud = loudness(std::fabs(s));
    float gain = loud > 1e-6f ? (float)compressor(q::lin_to_db(loud)).rep : 0.0f;
    most = std::max(most, -gain);
    s *= q::lin_float(q::dB(gain + makeup));

    wet = want.on ? std::min(wet + wet_step, 1.0f) : std::max(wet - wet_step, 0.0f);
    return wet == 0.0f ? in : wet == 1.0f ? s : in + (s - in) * wet;
}

void VOICE_EFFECTS::take(float &level, float &squeezed)
{
    level = high;
    squeezed = most;
    high = most = 0.0f;
}
