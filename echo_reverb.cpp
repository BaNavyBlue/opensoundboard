#include "echo_reverb.h"

#include <algorithm>
#include <cmath>

namespace {

const float DULL_HZ = 4500;         // an echo loses what's above this each time
const float DAMP_HZ = 6000;         // so does the reverb, each time around
const float RUMBLE_HZ = 120;        // the reverb doesn't get what's below this: it's mud
const float REVERB_LEVEL = 1.0f;
// Milliseconds.  No two have a common beat, which would ring.
const float LINE_MS[] = { 29.7f, 34.3f, 37.1f, 41.1f, 43.7f, 53.3f, 61.3f, 71.9f };
const float DIFFUSER_MS[2][4] = { { 4.77f, 3.59f, 12.73f, 9.31f }, { 5.21f, 3.31f, 11.93f, 10.07f } };
const float DIFFUSER_GAIN[] = { 0.7f, 0.7f, 0.6f, 0.6f };
// Far too quiet to hear.  Added where the sound goes around, because in
// silence the numbers would get so tiny that they're slow.
const float TINY = 1e-15f;
const float SILENT = 1e-6f;         // -120 dB

float step_for(float hz, float rate)
{
    return 1.0f - std::exp(-2.0f * 3.14159265f * hz / rate);
}

} // namespace

ECHO_REVERB::ECHO_REVERB(int hz)
    : rate(hz), quiet(10 * hz),
      gap(ECHO_SETTINGS().echo_time * hz), gap_before(gap), fade(0.05f * hz),
      repeats(ECHO_SETTINGS().echo_repeats),
      dull_step(step_for(DULL_HZ, hz)), damp_step(step_for(DAMP_HZ, hz)), rumble_step(step_for(RUMBLE_HZ, hz))
{
    for(int side = 0; side < 2; side++){
        tape.emplace_back((std::size_t)(ECHO_LONGEST * rate) + 2);
        for(int i = 0; i < DIFFUSERS; i++){
            int length = DIFFUSER_MS[side][i] / 1000 * rate;
            diffusers[side].push_back({ Line(length + 1), length, DIFFUSER_GAIN[i] });
        }
    }
    for(int i = 0; i < LINES; i++){
        lengths[i] = LINE_MS[i] / 1000 * rate;
        lines.emplace_back(lengths[i] + 1);
    }
    // They aren't all empty to begin with
    for(Line &line : tape) line.clear();
    for(Line &line : lines) line.clear();
    for(auto &side : diffusers) for(Diffuser &d : side) d.line.clear();
    set_seconds(ECHO_SETTINGS().reverb_time);
}

// How long the reverb takes to fade by 60 dB
void ECHO_REVERB::set_seconds(float to)
{
    seconds = to;
    float power = 0.0f;
    for(int i = 0; i < LINES; i++){
        gains[i] = std::pow(10.0f, -3.0f * lengths[i] / (seconds * rate));
        power += gains[i] * gains[i] / LINES;
    }
    // A longer one piles up more: this keeps it about as loud
    level = REVERB_LEVEL * std::sqrt(1.0f - power);
}

float ECHO_REVERB::Diffuser::process(float in)
{
    float late = line[length - 1];
    float s = in + late * gain;
    line.push(s);
    return late - s * gain;
}

void ECHO_REVERB::process(const float *const to_echo[2], const float *const to_reverb[2],
                          float *left, float *right, std::size_t frames, const ECHO_SETTINGS &want)
{
    bool sent = false;
    for(int side = 0; side < 2; side++){
        for(std::size_t i = 0; i < frames && !sent; i++){
            sent = to_echo[side][i] != 0.0f || to_reverb[side][i] != 0.0f;
        }
    }
    // Rest once nothing has come out for longer than any echo takes
    if(sent){
        quiet = 0;
    } else if(quiet > (ECHO_LONGEST + 0.5f) * rate){
        std::fill(left, left + frames, 0.0f);
        std::fill(right, right + frames, 0.0f);
        return;
    }

    int gap_want = std::clamp((int)(want.echo_time * rate), 1, (int)(ECHO_LONGEST * rate));
    float repeats_slope = (want.echo_repeats - repeats) / frames;
    if(seconds != want.reverb_time){
        float along = std::min(frames / (0.05f * rate), 1.0f);
        float next = seconds + (want.reverb_time - seconds) * along;
        set_seconds(std::fabs(next - want.reverb_time) < 0.01f ? want.reverb_time : next);
    }

    float high = 0.0f;
    for(std::size_t i = 0; i < frames; i++){
        float out[2];

        // Echo.  A new gap fades in, instead of bending the pitch.
        if(fading == 0 && gap != gap_want){
            gap_before = gap;
            gap = gap_want;
            fading = fade;
        }
        repeats += repeats_slope;
        for(int side = 0; side < 2; side++){
            float late = tape[side][gap - 1];
            if(fading > 0){
                late += (tape[side][gap_before - 1] - late) * fading / fade;
            }
            dull[side] += (late - dull[side]) * dull_step;
            tape[side].push(to_echo[side][i] + dull[side] * repeats + TINY);
            out[side] = late;
        }
        if(fading > 0){
            fading--;
        }

        // Reverb
        float in[2];
        for(int side = 0; side < 2; side++){
            float s = to_reverb[side][i];
            rumble[side] += (s - rumble[side]) * rumble_step + TINY;
            s = (s - rumble[side]) * level;
            for(Diffuser &d : diffusers[side]){
                s = d.process(s);
            }
            in[side] = s;
        }
        float late[LINES], sum = 0.0f;
        for(int k = 0; k < LINES; k++){
            damp[k] += (lines[k][lengths[k] - 1] - damp[k]) * damp_step;
            late[k] = damp[k] * gains[k];
            sum += late[k];
        }
        sum *= 2.0f / LINES;
        for(int k = 0; k < LINES; k++){
            lines[k].push(in[k & 1] + late[k] - sum + TINY);
            // Half of them upside down, so they don't add up to a thump
            out[k & 1] += k & 2 ? -late[k] : late[k];
        }

        left[i] = out[0];
        right[i] = out[1];
        high = std::max(high, std::max(std::fabs(out[0]), std::fabs(out[1])));
    }
    repeats = want.echo_repeats;
    quiet = high > SILENT || sent ? 0 : quiet + (int)frames;
}
