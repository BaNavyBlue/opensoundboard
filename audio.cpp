/*
    The audio thread (JACK's or SDL's) runs mix() for each block of sound.
    With small blocks it has a few milliseconds, so it must never wait for
    the main thread: no locks, no allocating, no files, no printing.

    - Presses go to it through a ring buffer, and MIDI pads straight from JACK.
      It tells the main thread about the pads through another.
    - A sound's gain, speed, sends, press mode and "stopped", the master gain, and the
      limiter's, the echo's and the mic's settings are atomics it reads once a block.
    - It leaves the levels for the meter in atomics.
    - A freed sound is only marked stopped.  The main thread deletes it later,
      once a whole block has been mixed since, when nothing can be using it.
*/

#include "audio.h"
#include "echo_reverb.h"
#include "limiter.h"
#include "voice.h"
#include "voice_changer.h"

#include <SDL3/SDL.h>
#include <jack/jack.h>
#include <jack/midiport.h>
#include <samplerate.h>
#include <sndfile.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <vector>

struct Sound {
    std::vector<float> samples;     // left, right, left, right... at the mixer's rate
    std::size_t frames = 0;
    std::atomic<float> gain{1.0f}, speed{1.0f}, echo{0.0f}, reverb{0.0f};
    std::atomic<bool> stopped{false};
    std::atomic<int> press{PRESS_STOP};
    std::atomic<bool> playing{false};   // only the audio thread changes this
};

namespace {

const int SDL_SMALLEST = 256;       // frames: it isn't built for less
const int SDL_DEFAULT = 1024;
const int DEFAULT_RATE = 48000;

int rate = DEFAULT_RATE;            // set once, before anything is loaded
bool rate_set = false;
int latency = 0;                    // frames, or 0 for the system's choice

// ---- Shared with the audio thread ----

const unsigned RING_SIZE = 256;     // a power of 2
enum { PRESS, RELEASE, STOP };
struct Command { int what; Sound *sound; };     // STOP is for every sound
Command ring[RING_SIZE];
std::atomic<unsigned> ring_in{0};   // only the main thread changes this
std::atomic<unsigned> ring_out{0};  // only the audio thread changes this
const int SLOTS = 60;               // the buttons
struct Slot { std::atomic<Sound*> sound{NULL}; std::atomic<int> pad{-1}; };
Slot slots[SLOTS];
std::atomic<int> stop_pad{-1};
std::atomic<bool> pad_velocity{false}, pads_only_report{false};
PAD_HIT hits[RING_SIZE];            // the other way: from the audio thread to the main one
std::atomic<unsigned> hits_in{0}, hits_out{0};
std::atomic<unsigned> blocks{0};    // blocks mixed so far
std::atomic<float> master{1.0f};
std::atomic<bool> mic_live{false}, mic_hear{false};
std::atomic<float> mic_boost{1.0f}, mic_level{1.0f};
std::atomic<bool> voice_on{false};
std::atomic<float> voice_low_cut{80.0f}, voice_gate{VOICE_GATE_OFF}, voice_bass{0.0f}, voice_mid{0.0f},
                   voice_treble{0.0f}, voice_squeeze{0.0f}, voice_pitch{0.0f}, voice_robot_note{100.0f};
std::atomic<bool> voice_robot{false};
std::atomic<float> voice_echo{0.0f}, voice_reverb{0.0f};
std::atomic<float> echo_time{0.35f}, echo_repeats{0.4f}, reverb_time{1.8f};
std::atomic<float> gate_peak{0.0f}, squeeze_most{0.0f};     // since the main thread last took them
std::atomic<bool> gate_open{false};
std::atomic<float> mic_peak{0.0f};
std::atomic<bool> limit{true};
std::atomic<float> limit_ceiling{0.891f};
std::atomic<float> limit_most{0.0f};    // the most the limiter cut since the main thread last took it
std::atomic<float> peak_left{0.0f}, peak_right{0.0f};   // since the main thread last took them

// ---- The audio thread's own ----

struct Voice {
    Sound *sound;
    double at;                      // the next frame to play; between two if its speed isn't 1
    float gain, speed, echo, reverb;    // where the last block's ended
    float hit;                      // how hard it was hit, times the sound's gain
    std::size_t wait;               // frames into its first block to start at
    bool ending;                    // fading out over the next block
};
const int MAX_VOICES = 128;         // one for each button, and more fading out
Voice voices[MAX_VOICES];
int voice_count = 0;
float master_now = 1.0f;            // where the last block's master gain ended
float boost_now = 1.0f, mic_now = 0.0f, hear_now = 0.0f;  // the same for the mic, and for hearing it
std::unique_ptr<LIMITER> limiter, stream_limiter;   // made before the thread starts, once the rate is known
std::unique_ptr<VOICE_EFFECTS> effects;             // so is this
std::unique_ptr<VOICE_CHANGER> changer;             // and this
std::unique_ptr<ECHO_REVERB> sound_echo, mic_echo;  // and these

const std::size_t MOST_FRAMES = 1024;               // mix() does longer blocks in pieces
float sent_echo[2][MOST_FRAMES], sent_reverb[2][MOST_FRAMES];           // by the sounds
float mic_sent_echo[MOST_FRAMES], mic_sent_reverb[MOST_FRAMES], mic_hears[MOST_FRAMES];
float back_left[MOST_FRAMES], back_right[MOST_FRAMES];                  // from the echo and reverb
float mic_echo_now = 0.0f, mic_reverb_now = 0.0f;   // where the last block's ended

// Reads a sound between its frames, to play it at other speeds.  It weighs the
// frames around the place with a windowed sinc.  Above speed 1 that gets wider,
// which takes out what would end up over the highest pitch there is, and come
// back down as false notes.
const int SINC_REACH = 8;           // frames each way, at speed 1
const int SINC_STEPS = 512;         // table entries for each of them
float sinc_table[SINC_REACH * SINC_STEPS + 2];

void make_sinc()
{
    const double pi = 3.14159265358979323846;
    for(int i = 0; i <= SINC_REACH * SINC_STEPS; i++){
        double x = (double)i / SINC_STEPS, along = x / SINC_REACH;
        // Blackman's window
        double window = 0.42 + 0.5 * std::cos(pi * along) + 0.08 * std::cos(2 * pi * along);
        sinc_table[i] = i == 0 ? 1.0 : std::sin(pi * x) / (pi * x) * window;
    }
    sinc_table[SINC_REACH * SINC_STEPS + 1] = 0.0f;
}

void read_between(const Sound &sound, double at, float speed, float &left, float &right)
{
    float narrow = 1.0f / std::max(speed, 1.0f);
    double reach = SINC_REACH / narrow;
    long first = std::max((long)std::ceil(at - reach), 0L);
    long last = std::min((long)std::floor(at + reach), (long)sound.frames - 1);
    const float *from = sound.samples.data();
    left = right = 0.0f;
    for(long i = first; i <= last; i++){
        float place = std::min((float)std::fabs(at - i) * narrow, (float)SINC_REACH) * SINC_STEPS;
        int entry = (int)place;
        float weight = sinc_table[entry] + (sinc_table[entry + 1] - sinc_table[entry]) * (place - entry);
        left += from[i * 2] * weight;
        right += from[i * 2 + 1] * weight;
    }
    left *= narrow;
    right *= narrow;
}

void make_effects()
{
    if(!limiter){
        make_sinc();
        limiter.reset(new LIMITER(rate));
        stream_limiter.reset(new LIMITER(rate));
        effects.reset(new VOICE_EFFECTS(rate));
        changer.reset(new VOICE_CHANGER(rate));
        sound_echo.reset(new ECHO_REVERB(rate));
        mic_echo.reset(new ECHO_REVERB(rate));
    }
}

void raise_peak(std::atomic<float> &peak, float level)
{
    // Only tries again if the main thread took the peak just now
    float was = peak.load();
    while(level > was && !peak.compare_exchange_weak(was, level)){
    }
}

// ---- Presses, in the audio thread ----

int find_voice(const Sound *sound)
{
    for(int v = 0; v < voice_count; v++){
        if(voices[v].sound == sound && !voices[v].ending){
            return v;
        }
    }
    return -1;
}

void end_voice(int v)
{
    voices[v].ending = true;
    voices[v].sound->playing.store(false);
}

void press_sound(Sound *sound, float hit, std::size_t wait)
{
    if(sound->stopped.load()){
        return;
    }
    int v = find_voice(sound), mode = sound->press.load();
    if(v >= 0 && mode == PRESS_CARRY_ON){
        return;
    }
    if(v >= 0){
        end_voice(v);
        if(mode == PRESS_STOP){
            return;
        }
    }
    if(voice_count < MAX_VOICES){
        voices[voice_count++] = { sound, 0.0, sound->gain.load() * hit, sound->speed.load(),
                                  sound->echo.load(), sound->reverb.load(), hit, wait, false };
        sound->playing.store(true);
    }
}

void release_sound(Sound *sound)
{
    int v = find_voice(sound);
    if(v >= 0 && sound->press.load() == PRESS_HOLD){
        end_voice(v);
    }
}

void stop_sounds()
{
    for(int v = 0; v < voice_count; v++){
        if(!voices[v].ending){
            end_voice(v);
        }
    }
}

// wait is how many frames into the block it was hit
void hit_pad(const PAD_HIT &hit, std::size_t wait)
{
    unsigned in = hits_in.load();
    if(in - hits_out.load() < RING_SIZE){
        hits[in % RING_SIZE] = hit;
        hits_in.store(in + 1);
    }
    if(pads_only_report.load()){
        return;
    }
    float hard = hit.value / 127.0f;
    float gain = pad_velocity.load() ? hard * hard : 1.0f;
    for(Slot &slot : slots){
        if(slot.pad.load() == hit.pad){
            Sound *sound = slot.sound.load();
            if(sound != NULL && hit.value > 0){
                press_sound(sound, gain, wait);
            } else if(sound != NULL){
                release_sound(sound);
            }
        }
    }
    if(hit.value > 0 && stop_pad.load() == hit.pad){
        stop_sounds();
    }
}

// Does the work of mix(), below, for at most MOST_FRAMES
void mix_piece(float *left, float *right, int step, std::size_t frames,
               const float *mic, float *stream_left, float *stream_right)
{
    for(int side = 0; side < 2; side++){
        std::fill_n(sent_echo[side], frames, 0.0f);
        std::fill_n(sent_reverb[side], frames, 0.0f);
    }
    for(std::size_t i = 0; i < frames; i++){
        left[i * step] = right[i * step] = 0.0f;
    }

    unsigned out = ring_out.load();
    unsigned in = ring_in.load();
    for(; out != in; out++){
        const Command &command = ring[out % RING_SIZE];
        if(command.what == STOP){
            stop_sounds();
        } else if(command.what == PRESS){
            press_sound(command.sound, 1.0f, 0);
        } else {
            release_sound(command.sound);
        }
    }
    ring_out.store(out);

    for(int v = 0; v < voice_count; ){
        Voice &voice = voices[v];
        const Sound &sound = *voice.sound;
        // Slide to a new gain (or to silence, when stopped) over the block:
        // a jump would click
        bool stopped = sound.stopped.load() || voice.ending;
        float target = stopped ? 0.0f : sound.gain.load() * voice.hit;
        float slope = (target - voice.gain) / frames;
        float speed_target = sound.speed.load();
        float echo_target = sound.echo.load(), echo_slope = (echo_target - voice.echo) / frames;
        float reverb_target = sound.reverb.load(), reverb_slope = (reverb_target - voice.reverb) / frames;
        bool sends = echo_target != 0.0f || voice.echo != 0.0f || reverb_target != 0.0f || voice.reverb != 0.0f;
        auto add = [&](std::size_t i, float l, float r){
            left[i * step] += l;
            right[i * step] += r;
            if(sends){
                float echo = voice.echo + echo_slope * (i + 1), reverb = voice.reverb + reverb_slope * (i + 1);
                sent_echo[0][i] += l * echo;
                sent_echo[1][i] += r * echo;
                sent_reverb[0][i] += l * reverb;
                sent_reverb[1][i] += r * reverb;
            }
        };
        std::size_t whole = (std::size_t)voice.at;
        if(speed_target == 1.0f && voice.speed == 1.0f && voice.at == whole){
            // As it is
            std::size_t count = std::min(frames - voice.wait, sound.frames - whole);
            const float *from = sound.samples.data() + whole * 2;
            for(std::size_t i = 0; i < count; i++){
                float gain = voice.gain + slope * (voice.wait + i + 1);
                add(voice.wait + i, from[i * 2] * gain, from[i * 2 + 1] * gain);
            }
            voice.at += count;
        } else {
            float speed_slope = (speed_target - voice.speed) / frames;
            for(std::size_t i = voice.wait; i < frames && voice.at < sound.frames; i++){
                float gain = voice.gain + slope * (i + 1);
                float speed = voice.speed + speed_slope * (i + 1);
                float l, r;
                read_between(sound, voice.at, speed, l, r);
                add(i, l * gain, r * gain);
                voice.at += speed;
            }
            voice.speed = speed_target;
        }
        voice.gain = target;
        voice.echo = echo_target;
        voice.reverb = reverb_target;
        voice.wait = 0;
        if(stopped || voice.at >= sound.frames){
            if(!voice.ending){      // else it may be playing again already
                voice.sound->playing.store(false);
            }
            voice = voices[--voice_count];
        } else {
            v++;
        }
    }

    // The echo and reverb of the sounds go wherever the sounds do
    const ECHO_SETTINGS echo_settings = { echo_time.load(), echo_repeats.load(), reverb_time.load() };
    const float *const sounds_echo[2] = { sent_echo[0], sent_echo[1] };
    const float *const sounds_reverb[2] = { sent_reverb[0], sent_reverb[1] };
    sound_echo->process(sounds_echo, sounds_reverb, back_left, back_right, frames, echo_settings);
    for(std::size_t i = 0; i < frames; i++){
        left[i * step] += back_left[i];
        right[i * step] += back_right[i];
    }

    // The mic goes in the middle, sliding to a new gain like the sounds do.
    // From here on the stream has its own copy of everything.
    if(stream_left != NULL){
        VOICE voice;
        voice.on = voice_on.load();
        voice.low_cut = voice_low_cut.load();
        voice.gate = voice_gate.load();
        voice.bass = voice_bass.load();
        voice.mid = voice_mid.load();
        voice.treble = voice_treble.load();
        voice.squeeze = voice_squeeze.load();
        voice.pitch = voice_pitch.load();
        voice.robot = voice_robot.load();
        voice.robot_note = voice_robot_note.load();
        effects->set(voice);
        changer->set(voice);
        float boost_target = mic_boost.load(), boost_slope = (boost_target - boost_now) / frames;
        float level = mic_level.load();
        float mic_target = mic_live.load() ? level : 0.0f, hear_target = mic_hear.load() ? 1.0f : 0.0f;
        float mic_slope = (mic_target - mic_now) / frames, hear_slope = (hear_target - hear_now) / frames;
        float echo_target = voice_echo.load(), echo_slope = (echo_target - mic_echo_now) / frames;
        float reverb_target = voice_reverb.load(), reverb_slope = (reverb_target - mic_reverb_now) / frames;
        float high = 0.0f;
        for(std::size_t i = 0; i < frames; i++){
            float clean = changer->process(effects->process(mic[i] * (boost_now + boost_slope * (i + 1))));
            float voice = clean * (mic_now + mic_slope * (i + 1));
            mic_hears[i] = hear_now + hear_slope * (i + 1);
            float heard = voice * mic_hears[i];
            mic_sent_echo[i] = voice * (mic_echo_now + echo_slope * (i + 1));
            mic_sent_reverb[i] = voice * (mic_reverb_now + reverb_slope * (i + 1));
            high = std::max(high, std::fabs(clean));
            stream_left[i] = left[i * step] + voice;
            stream_right[i] = right[i * step] + voice;
            left[i * step] += heard;
            right[i * step] += heard;
        }
        // And its echo and reverb, which carry on when it's muted
        const float *const to_echo[2] = { mic_sent_echo, mic_sent_echo };
        const float *const to_reverb[2] = { mic_sent_reverb, mic_sent_reverb };
        mic_echo->process(to_echo, to_reverb, back_left, back_right, frames, echo_settings);
        for(std::size_t i = 0; i < frames; i++){
            stream_left[i] += back_left[i];
            stream_right[i] += back_right[i];
            left[i * step] += back_left[i] * mic_hears[i];
            right[i * step] += back_right[i] * mic_hears[i];
        }
        mic_echo_now = echo_target;
        mic_reverb_now = reverb_target;
        boost_now = boost_target;
        mic_now = mic_target;
        hear_now = hear_target;
        raise_peak(mic_peak, high * level);
        float into_gate, squeezed;
        effects->take(into_gate, squeezed);
        raise_peak(gate_peak, into_gate);
        raise_peak(squeeze_most, squeezed);
        gate_open.store(effects->gate_open());
    }

    float master_target = master.load();
    float master_slope = (master_target - master_now) / frames;
    for(std::size_t i = 0; i < frames; i++){
        float gain = master_now + master_slope * (i + 1);
        left[i * step] *= gain;
        right[i * step] *= gain;
        if(stream_left != NULL){
            stream_left[i] *= gain;
            stream_right[i] *= gain;
        }
    }
    bool limiting = limit.load();
    float ceiling = limit_ceiling.load();
    raise_peak(limit_most, limiter->process(left, right, step, frames, limiting, ceiling));
    if(stream_left != NULL){
        raise_peak(limit_most, stream_limiter->process(stream_left, stream_right, 1, frames, limiting, ceiling));
        // The meter shows the stream: it has everything in it
        left = stream_left;
        right = stream_right;
        step = 1;
    }

    float high_left = 0.0f, high_right = 0.0f;
    for(std::size_t i = 0; i < frames; i++){
        high_left = std::max(high_left, std::fabs(left[i * step]));
        high_right = std::max(high_right, std::fabs(right[i * step]));
    }
    master_now = master_target;
    raise_peak(peak_left, high_left);
    raise_peak(peak_right, high_right);
    blocks.fetch_add(1);
}

// A pad hit or let go, from a MIDI message.  Returns false if it isn't one.
bool read_midi(const unsigned char *message, std::size_t size, PAD_HIT &hit)
{
    static bool control_down[128];
    if(size < 3){
        return false;
    }
    int number = message[1] & 0x7F, value = message[2] & 0x7F;
    switch(message[0] & 0xF0){
        case 0x90: hit = { number, value }; return true;    // a note that starts at 0 is one that ends
        case 0x80: hit = { number, 0 }; return true;
        case 0xB0:
            // A button sends its control once as it goes down and once coming
            // up; a knob sends lots, and only counts when it leaves 0
            if((value > 0) == control_down[number]){
                return false;
            }
            control_down[number] = value > 0;
            hit = { 128 + number, value };
            return true;
        default: return false;
    }
}

// Fill left and right, which are step floats apart, with one block of
// everything playing: 1 for JACK's separate buffers, 2 for SDL's interleaved
// one.  With JACK there's also the mic, the stream's outputs, and MIDI.
void mix(float *left, float *right, int step, std::size_t frames,
         const float *mic = NULL, float *stream_left = NULL, float *stream_right = NULL, void *midi = NULL)
{
    unsigned events = midi != NULL ? jack_midi_get_event_count(midi) : 0, next = 0;
    for(std::size_t at = 0; at < frames; at += MOST_FRAMES){
        std::size_t count = std::min(frames - at, MOST_FRAMES);
        jack_midi_event_t event;
        for(; next < events; next++){
            if(jack_midi_event_get(&event, midi, next) != 0){
                continue;
            }
            if(event.time >= at + count && at + count < frames){
                break;      // it's in a later piece
            }
            PAD_HIT hit;
            if(read_midi(event.buffer, event.size, hit)){
                hit_pad(hit, std::min(event.time > at ? event.time - at : 0, count - 1));
            }
        }
        if(stream_left != NULL){
            mix_piece(left + at * step, right + at * step, step, count, mic + at, stream_left + at, stream_right + at);
        } else {
            mix_piece(left + at * step, right + at * step, step, count, NULL, NULL, NULL);
        }
    }
}

// ---- JACK ----

jack_client_t *jack = NULL;
jack_port_t *jack_left = NULL, *jack_right = NULL;
jack_port_t *jack_mic = NULL, *jack_stream_left = NULL, *jack_stream_right = NULL;
jack_port_t *jack_midi = NULL;      // NULL if the server won't have it: the board works without
std::atomic<bool> ports_changed{false};
std::set<std::string> midi_seen;    // devices connected once already, and still there
std::atomic<bool> jack_gone{false};

int jack_process(jack_nframes_t frames, void *)
{
    float *left = (float*)jack_port_get_buffer(jack_left, frames);
    float *right = (float*)jack_port_get_buffer(jack_right, frames);
    const float *mic = (const float*)jack_port_get_buffer(jack_mic, frames);
    float *stream_left = (float*)jack_port_get_buffer(jack_stream_left, frames);
    float *stream_right = (float*)jack_port_get_buffer(jack_stream_right, frames);
    if(left != NULL && right != NULL && mic != NULL && stream_left != NULL && stream_right != NULL && frames > 0){
        mix(left, right, 1, frames, mic, stream_left, stream_right,
            jack_midi != NULL ? jack_port_get_buffer(jack_midi, frames) : NULL);
    }
    return 0;
}

void jack_shutdown(void *)
{
    jack_gone = true;
}

void jack_ports(jack_port_id_t, int, void *)
{
    ports_changed = true;
}

void quiet(const char *) {}

// What each port is connected to
struct Connections {
    std::vector<std::string> left, right, mic, stream_left, stream_right, midi;
};

std::vector<std::string> connected_to(jack_port_t *port)
{
    std::vector<std::string> names;
    if(port == NULL){
        return names;
    }
    const char **ports = jack_port_get_connections(port);
    for(const char **p = ports; p != NULL && *p != NULL; p++){
        names.push_back(*p);
    }
    if(ports != NULL){
        jack_free(ports);
    }
    return names;
}

// Connects to the speakers, or to what it was connected to before
bool start_jack(std::string &message, const Connections *before = NULL)
{
    // No server is normal, so don't let the library print a page about it
    jack_set_error_function(quiet);
    jack_set_info_function(quiet);
    jack_status_t status;
    jack = jack_client_open("OpenSoundBoard", JackNoStartServer, &status);
    if(jack == NULL){
        return false;
    }
    int jack_rate = jack_get_sample_rate(jack);
    if(rate_set && jack_rate != rate){
        // The sounds are already converted to the old rate
        printf("JACK changed from %d to %d Hz; restart the board to use it\n", rate, jack_rate);
        jack_client_close(jack);
        jack = NULL;
        return false;
    }
    rate = jack_rate;
    make_effects();
    jack_gone = false;
    jack_set_process_callback(jack, jack_process, NULL);
    jack_on_shutdown(jack, jack_shutdown, NULL);
    jack_set_port_registration_callback(jack, jack_ports, NULL);
    ports_changed = true;       // look at the ones there are
    if(before == NULL){
        midi_seen.clear();
    }
    jack_midi = jack_port_register(jack, "midi_in", JACK_DEFAULT_MIDI_TYPE, JackPortIsInput | JackPortIsTerminal, 0);
    jack_left = jack_port_register(jack, "out_left", JACK_DEFAULT_AUDIO_TYPE, JackPortIsOutput | JackPortIsTerminal, 0);
    jack_right = jack_port_register(jack, "out_right", JACK_DEFAULT_AUDIO_TYPE, JackPortIsOutput | JackPortIsTerminal, 0);
    jack_mic = jack_port_register(jack, "mic_in", JACK_DEFAULT_AUDIO_TYPE, JackPortIsInput | JackPortIsTerminal, 0);
    jack_stream_left = jack_port_register(jack, "stream_left", JACK_DEFAULT_AUDIO_TYPE, JackPortIsOutput | JackPortIsTerminal, 0);
    jack_stream_right = jack_port_register(jack, "stream_right", JACK_DEFAULT_AUDIO_TYPE, JackPortIsOutput | JackPortIsTerminal, 0);
    if(jack_left == NULL || jack_right == NULL || jack_mic == NULL || jack_stream_left == NULL || jack_stream_right == NULL ||
       jack_activate(jack) != 0){
        printf("JACK is running, but the board can't join it\n");
        jack_client_close(jack);
        jack = NULL;
        return false;
    }

    bool connected = false;
    const char **speakers = NULL;
    if(before != NULL){
        for(const std::string &port : before->left){
            jack_connect(jack, jack_port_name(jack_left), port.c_str());
        }
        for(const std::string &port : before->right){
            jack_connect(jack, jack_port_name(jack_right), port.c_str());
        }
        for(const std::string &port : before->mic){
            jack_connect(jack, port.c_str(), jack_port_name(jack_mic));
        }
        for(const std::string &port : before->stream_left){
            jack_connect(jack, jack_port_name(jack_stream_left), port.c_str());
        }
        for(const std::string &port : before->stream_right){
            jack_connect(jack, jack_port_name(jack_stream_right), port.c_str());
        }
        for(const std::string &port : before->midi){
            jack_connect(jack, port.c_str(), jack_port_name(jack_midi));
        }
        connected = true;
    } else {
        speakers = jack_get_ports(jack, NULL, JACK_DEFAULT_AUDIO_TYPE, JackPortIsPhysical | JackPortIsInput);
    }
    if(speakers != NULL && speakers[0] != NULL){
        const char *second = speakers[1] != NULL ? speakers[1] : speakers[0];
        connected = jack_connect(jack, jack_port_name(jack_left), speakers[0]) == 0;
        connected = jack_connect(jack, jack_port_name(jack_right), second) == 0 && connected;
    }
    if(speakers != NULL){
        jack_free(speakers);
    }

    int block = jack_get_buffer_size(jack);
    char text[128];
    snprintf(text, sizeof(text), "Sound: JACK, %d Hz, %d samples (%.1f ms)%s", rate, block,
             block * 1000.0 / rate, connected ? "" : ", not connected to speakers");
    message = text;
    if(latency > 0 && block > latency){
        // PipeWire keeps the size while another JACK program is running
        message += "; wanted " + std::to_string(latency) + ", but another program holds it";
    }
    return true;
}

// ---- SDL ----

SDL_AudioStream *output = NULL;

// SDL wants this many bytes more
void SDLCALL sdl_callback(void *, SDL_AudioStream *stream, int bytes, int)
{
    const int FRAME = 2 * sizeof(float);
    static float block[MOST_FRAMES * 2];
    for(int frames = bytes / FRAME; frames > 0; ){
        int count = std::min(frames, (int)MOST_FRAMES);
        mix(block, block + 1, 2, count);
        SDL_PutAudioStreamData(stream, block, count * FRAME);
        frames -= count;
    }
}

void stop_sdl()
{
    SDL_DestroyAudioStream(output);     // and closes the device
    output = NULL;
}

bool start_sdl(std::string &message)
{
    make_effects();
    SDL_AudioSpec want = { SDL_AUDIO_F32, 2, rate };
    int samples = latency > 0 ? std::max(latency, SDL_SMALLEST) : SDL_DEFAULT;
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, std::to_string(samples).c_str());
    if(SDL_InitSubSystem(SDL_INIT_AUDIO)){
        // SDL converts if the device wants another format
        output = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &want, sdl_callback, NULL);
    }
    if(output == NULL){
        message = std::string("No sound: ") + SDL_GetError();
        return false;
    }
    // What it really got
    SDL_AudioSpec have = want;
    SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(output), &have, &samples);
    SDL_ResumeAudioStreamDevice(output);    // it starts paused
    char text[128];
    snprintf(text, sizeof(text), "Sound: default output, no JACK server (%.1f ms)", samples * 1000.0 / have.freq);
    message = text;
    return true;
}

// ---- The main thread's own ----

struct Freed {
    Sound *sound;
    unsigned block;                 // blocks when it was marked stopped
};
std::vector<Freed> freed;

void delete_freed()
{
    unsigned now = blocks.load();
    for(std::size_t i = 0; i < freed.size(); ){
        // The first block to finish may have started before the mark; the
        // second can't have
        if(now - freed[i].block >= 2){
            delete freed[i].sound;
            freed[i] = freed.back();
            freed.pop_back();
        } else {
            i++;
        }
    }
}

} // namespace

// PipeWire's JACK reads this when a client opens.  Other JACK servers have
// one size for everybody, and ignore it.
static void request_latency()
{
    if(latency > 0){
        std::string text = std::to_string(latency) + "/" + std::to_string(rate);
        setenv("PIPEWIRE_LATENCY", text.c_str(), 1);
    } else {
        unsetenv("PIPEWIRE_LATENCY");
    }
}

bool audio_set_latency(int frames, std::string &message)
{
    latency = frames;
    if(!rate_set){
        if(getenv("PIPEWIRE_LATENCY") == NULL){
            request_latency();
        }
        return true;
    }
    request_latency();
    bool ok;
    if(jack != NULL && !jack_gone){
        Connections before = { connected_to(jack_left), connected_to(jack_right), connected_to(jack_mic),
                               connected_to(jack_stream_left), connected_to(jack_stream_right), connected_to(jack_midi) };
        jack_client_close(jack);
        jack = NULL;
        ok = start_jack(message, &before) || start_sdl(message);
    } else {
        if(jack != NULL){
            jack_client_close(jack);
            jack = NULL;
        }
        stop_sdl();
        ok = start_jack(message) || start_sdl(message);
    }
    printf("%s\n", message.c_str());
    return ok;
}

bool audio_start(std::string &message)
{
    bool ok = start_jack(message) || start_sdl(message);
    rate_set = true;
    printf("%s\n", message.c_str());
    return ok;
}

void audio_stop()
{
    if(jack != NULL){
        jack_client_close(jack);
        jack = NULL;
    }
    stop_sdl();
    // Nothing is mixing now
    voice_count = 0;
    ring_out.store(ring_in.load());
    for(const Freed &f : freed){
        delete f.sound;
    }
    freed.clear();
}

bool audio_update(std::string &message, bool &ok)
{
    delete_freed();
    if(jack == NULL || !jack_gone){
        return false;
    }
    // Carry on through SDL, at the rate the sounds were loaded for
    jack_client_close(jack);
    jack = NULL;
    ok = start_sdl(message);
    if(ok){
        message = "The JACK server stopped; playing to the default output";
    }
    printf("%s\n", message.c_str());
    return true;
}

Sound *sound_load(const std::string &path, std::string &error)
{
    // Open it here first: libsndfile only says "System error"
    FILE *test = fopen(path.c_str(), "rb");
    if(test == NULL){
        error = strerror(errno);
        return NULL;
    }
    fclose(test);

    SF_INFO info;
    memset(&info, 0, sizeof(info));
    SNDFILE *file = sf_open(path.c_str(), SFM_READ, &info);
    if(file == NULL){
        error = sf_strerror(NULL);
        return NULL;
    }

    // Read to the end instead of trusting info.frames, a guess for some mp3s
    std::vector<float> stereo;
    const int channels = info.channels;
    const int CHUNK = 4096;
    std::vector<float> chunk((std::size_t)CHUNK * channels);
    sf_count_t got;
    while((got = sf_readf_float(file, chunk.data(), CHUNK)) > 0){
        for(sf_count_t i = 0; i < got; i++){
            const float *frame = &chunk[i * channels];
            float left = frame[0];
            float right = channels > 1 ? frame[1] : frame[0];
            if(channels >= 5){
                // Surround: speech is mostly in the center
                left = 0.6f * left + 0.4f * frame[2];
                right = 0.6f * right + 0.4f * frame[2];
            }
            stereo.push_back(left);
            stereo.push_back(right);
        }
    }
    sf_close(file);
    if(stereo.empty()){
        error = "there's no sound in it";
        return NULL;
    }

    if(info.samplerate != rate){
        double ratio = (double)rate / info.samplerate;
        std::vector<float> converted(((std::size_t)(stereo.size() / 2 * ratio) + 16) * 2);
        SRC_DATA data;
        memset(&data, 0, sizeof(data));
        data.data_in = stereo.data();
        data.input_frames = stereo.size() / 2;
        data.data_out = converted.data();
        data.output_frames = converted.size() / 2;
        data.src_ratio = ratio;
        int failed = src_simple(&data, SRC_SINC_MEDIUM_QUALITY, 2);
        if(failed || data.output_frames_gen == 0){
            error = failed ? src_strerror(failed) : "it's too short";
            return NULL;
        }
        converted.resize(data.output_frames_gen * 2);
        stereo.swap(converted);
    }

    // Converting can find peaks between the file's samples that go over full
    // scale.  Turn those sounds down to just reach it, so they don't distort.
    float peak = 0.0f;
    for(float sample : stereo){
        peak = std::max(peak, std::fabs(sample));
    }
    if(peak > 1.0f){
        for(float &sample : stereo){
            sample /= peak;
        }
    }

    Sound *sound = new Sound;
    sound->samples.swap(stereo);
    sound->samples.shrink_to_fit();
    sound->frames = sound->samples.size() / 2;
    return sound;
}

void sound_free(Sound *sound)
{
    if(sound == NULL){
        return;
    }
    for(Slot &slot : slots){
        if(slot.sound == sound){
            slot.sound = NULL;      // before the mark: see delete_freed()
        }
    }
    sound->stopped = true;
    freed.push_back({ sound, blocks.load() });
}

static bool have_output()
{
    return (jack != NULL && !jack_gone) || output != NULL;
}

static void send(int what, Sound *sound)
{
    unsigned in = ring_in.load();
    // Full only if the output has stopped taking them
    if(have_output() && in - ring_out.load() < RING_SIZE){
        ring[in % RING_SIZE] = { what, sound };
        ring_in.store(in + 1);
    }
}

void sound_press(Sound *sound)
{
    send(PRESS, sound);
}

void sound_release(Sound *sound)
{
    send(RELEASE, sound);
}

void sound_stop_all()
{
    send(STOP, NULL);
}

void sound_set_press(Sound *sound, PRESS_MODE mode)
{
    sound->press = mode;
}

void audio_set_pad(int slot, Sound *sound, int pad)
{
    slots[slot].sound = sound;
    slots[slot].pad = pad;
}

void audio_set_pads(int stop, bool velocity, bool only_report)
{
    stop_pad = stop;
    pad_velocity = velocity;
    pads_only_report = only_report;
}

bool audio_take_pad(PAD_HIT &hit)
{
    unsigned out = hits_out.load();
    if(out == hits_in.load()){
        return false;
    }
    hit = hits[out % RING_SIZE];
    hits_out.store(out + 1);
    return true;
}

bool audio_has_midi()
{
    return jack != NULL && !jack_gone && jack_midi != NULL;
}

// "Midi-Bridge:Launchpad X: LPX MIDI (capture)", as PipeWire has it, is the
// Launchpad X.  Other names are the program's, before the colon.
static std::string device_name(const std::string &port)
{
    const std::string bridge = "Midi-Bridge:";
    std::string name = port.compare(0, bridge.size(), bridge) == 0 ? port.substr(bridge.size()) : port;
    return name.substr(0, name.find(':'));
}

static std::string device_names(const std::vector<std::string> &ports)
{
    std::string names;
    std::set<std::string> had;
    for(const std::string &port : ports){
        std::string name = device_name(port);
        if(had.insert(name).second){        // a device can have a few ports
            names += (names.empty() ? "" : ", ") + name;
        }
    }
    return names;
}

std::string audio_midi_devices()
{
    return audio_has_midi() ? device_names(connected_to(jack_midi)) : "";
}

bool audio_connect_midi(std::string &names)
{
    if(!audio_has_midi() || !ports_changed.exchange(false)){
        return false;
    }
    std::set<std::string> there;
    std::vector<std::string> connected;
    const char **ports = jack_get_ports(jack, NULL, JACK_DEFAULT_MIDI_TYPE, JackPortIsPhysical | JackPortIsOutput);
    for(const char **p = ports; p != NULL && *p != NULL; p++){
        // Not the system's own, which aren't devices
        if(strstr(*p, "Midi Through") != NULL || strstr(*p, "bluez_midi.server") != NULL){
            continue;
        }
        there.insert(*p);
        if(midi_seen.count(*p) == 0){
            int result = jack_connect(jack, *p, jack_port_name(jack_midi));
            if(result == 0 || result == EEXIST){
                connected.push_back(*p);
            }
        }
    }
    if(ports != NULL){
        jack_free(ports);
    }
    midi_seen = there;
    names = device_names(connected);
    return !connected.empty();
}

void sound_set_gain(Sound *sound, float gain)
{
    sound->gain = gain;
}

void sound_set_speed(Sound *sound, float speed)
{
    sound->speed = std::clamp(speed, 0.5f, 2.0f);
}

void sound_set_sends(Sound *sound, float echo, float reverb)
{
    sound->echo = echo;
    sound->reverb = reverb;
}

void audio_set_echo(const ECHO_SETTINGS &settings)
{
    echo_time = settings.echo_time;
    echo_repeats = settings.echo_repeats;
    reverb_time = settings.reverb_time;
}

bool sound_playing(const Sound *sound)
{
    return have_output() && sound->playing;
}

void audio_set_master(float gain)
{
    master = gain;
}

bool audio_has_mic()
{
    return jack != NULL && !jack_gone;
}

std::vector<std::string> audio_mic_inputs()
{
    std::vector<std::string> names;
    if(!audio_has_mic()){
        return names;
    }
    const char **ports = jack_get_ports(jack, NULL, JACK_DEFAULT_AUDIO_TYPE, JackPortIsPhysical | JackPortIsOutput);
    for(const char **p = ports; p != NULL && *p != NULL; p++){
        // Not what the speakers are playing: that would feed back
        if(strstr(*p, ":monitor") == NULL){
            names.push_back(*p);
        }
    }
    if(ports != NULL){
        jack_free(ports);
    }
    return names;
}

bool audio_mic_use(const std::string &input)
{
    if(!audio_has_mic()){
        return false;
    }
    jack_port_disconnect(jack, jack_mic);
    return jack_connect(jack, input.c_str(), jack_port_name(jack_mic)) == 0;
}

std::string audio_mic_open(const std::string &input)
{
    if(!audio_has_mic()){
        return "";
    }
    std::vector<std::string> now = connected_to(jack_mic);
    if(!now.empty()){
        return now[0];
    }
    std::vector<std::string> inputs = audio_mic_inputs();
    if(inputs.empty()){
        return "";
    }
    bool there = std::find(inputs.begin(), inputs.end(), input) != inputs.end();
    const std::string &name = there ? input : inputs[0];
    return audio_mic_use(name) ? name : "";
}

void audio_set_mic(bool live, float boost, float level, bool hear)
{
    mic_live = live;
    mic_boost = boost;
    mic_level = level;
    mic_hear = hear;
}

void audio_set_voice(const VOICE &voice)
{
    voice_on = voice.on;
    voice_low_cut = voice.low_cut;
    voice_gate = voice.gate;
    voice_bass = voice.bass;
    voice_mid = voice.mid;
    voice_treble = voice.treble;
    voice_squeeze = voice.squeeze;
    voice_pitch = voice.pitch;
    voice_robot = voice.robot;
    voice_robot_note = voice.robot_note;
    voice_echo = voice.echo;
    voice_reverb = voice.reverb;
}

void audio_take_voice(float &level, bool &open, float &squeezed)
{
    level = gate_peak.exchange(0.0f);
    open = gate_open.load();
    squeezed = squeeze_most.exchange(0.0f);
}

float audio_take_mic_peak()
{
    return mic_peak.exchange(0.0f);
}

void audio_set_limiter(bool on, float ceiling)
{
    limit = on;
    limit_ceiling = ceiling;
}

float audio_take_limiting()
{
    return 1.0f - limit_most.exchange(0.0f);
}

void audio_take_peaks(float &left, float &right)
{
    left = peak_left.exchange(0.0f);
    right = peak_right.exchange(0.0f);
}
