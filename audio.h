/*
    The board's own mixer: loads sound files and plays them, any number at
    once up to one per button.

    It plays through JACK when a JACK server (or PipeWire's stand-in for one)
    is running, as a client called "OpenSoundBoard" with the outputs out_left
    and out_right, connected to the speakers to begin with.  With JACK there
    is also a microphone, mic_in, and the outputs stream_left and
    stream_right, which are for OBS: they have the mic in them, and out_left
    and out_right don't unless it's asked for.  And there's midi_in, for pads:
    those play in the audio thread, so nothing on the screen can make them late.  Otherwise, or if
    the server goes away, it plays through SDL to the default output.

    Call everything here from the main thread.  Nothing here makes the audio
    thread wait: see the top of audio.cpp.
*/

#ifndef AUDIO_H
#define AUDIO_H

#include <string>
#include <vector>

struct Sound;

// The mic's effects: see voice.h, and voice_changer.h for the pitch and robot
const float VOICE_GATE_OFF = -80.0f;
struct VOICE {
    bool on = false;
    float low_cut = 80.0f;          // Hz, 20 to 300
    float gate = -50.0f;            // dB it opens at, to -20; VOICE_GATE_OFF is always open
    float bass = 0.0f, mid = 0.0f, treble = 0.0f;   // dB, -12 to 12
    float squeeze = 0.5f;           // how much the compressor does, 0 to 1
    float pitch = 0.0f;             // semitones, -12 to 12; works with on off too
    bool robot = false;             // so does this
    float robot_note = 100.0f;      // Hz, 50 to 300
    float echo = 0.0f, reverb = 0.0f;   // how much goes to them, 0 to 1; these work with on off too
    bool operator==(const VOICE &) const = default;
};

// The echo and reverb everything shares: see echo_reverb.h
const float ECHO_LONGEST = 1.0f;
struct ECHO_SETTINGS {
    float echo_time = 0.35f;        // seconds between echoes, 0.05 to ECHO_LONGEST
    float echo_repeats = 0.4f;      // how loud each is next to the one before, 0 to 0.85
    float reverb_time = 1.8f;       // seconds it takes to fade away, 0.3 to 6
    bool operator==(const ECHO_SETTINGS &) const = default;
};

// Start playing, through JACK or else SDL.  Returns false if neither works;
// message says which it was, or why not.
bool audio_start(std::string &message);
// How many frames of sound to ask for at a time, or 0 to let the system
// choose: fewer means less delay, but too few crackles.  Before
// audio_start() this only sets it, and PIPEWIRE_LATENCY in the environment
// wins.  After it, the output is reopened, keeping its JACK connections, and
// it returns like audio_start().
bool audio_set_latency(int frames, std::string &message);
void audio_stop();

// Call this regularly.  Returns true if the output had to change, with
// message saying what happened; ok is false if there's no sound now.
bool audio_update(std::string &message, bool &ok);

// Load a wav, ogg, flac, mp3... Returns NULL if it can't, with error saying why.
Sound *sound_load(const std::string &path, std::string &error);
// Stop the sound if it's playing, and free it.
void sound_free(Sound *sound);
// What pressing a sound does if it's playing already.  Otherwise it always plays.
enum PRESS_MODE {
    PRESS_STOP = 0,     // stops it
    PRESS_RESTART,      // starts it over
    PRESS_CARRY_ON,     // nothing
    PRESS_HOLD,         // it only plays while it's held; letting go stops it
    PRESS_MODES
};
void sound_set_press(Sound *sound, PRESS_MODE mode);
// Press it, and let it go.  They take effect with the next block of sound.
void sound_press(Sound *sound);
void sound_release(Sound *sound);
void sound_stop_all();
// Whether it's playing: false once its last frame has been mixed or it's been
// stopped, or if there's no output to play it.
bool sound_playing(const Sound *sound);
// 0 silent to 1 full; one that's playing changes right away.
void sound_set_gain(Sound *sound, float gain);
// How fast it plays, 0.5 to 2: 2 is an octave up in half the time.  One
// that's playing changes right away.
void sound_set_speed(Sound *sound, float speed);
// How much of it goes to the echo and the reverb, 0 to 1, besides playing as
// usual.  One that's playing changes right away.
void sound_set_sends(Sound *sound, float echo, float reverb);
// What the echo and the reverb are like, for the sounds and the mic
void audio_set_echo(const ECHO_SETTINGS &settings);

// MIDI pads, which only work with JACK.  A pad is a number, as in triggers.h.
// Which sound, or NULL, and pad each button has; slots from 0 to 59.  Freeing
// a sound takes it off its slot.
void audio_set_pad(int slot, Sound *sound, int pad);
// The pad that stops everything, or -1; whether hitting one harder plays it
// louder; and whether to only report them, for picking one, and not play.
void audio_set_pads(int stop_pad, bool velocity, bool only_report);
struct PAD_HIT {
    int pad;
    int value;          // how hard it was hit, 1 to 127, or 0 when it's let go
};
// The next hit since the last call, if there is one.
bool audio_take_pad(PAD_HIT &hit);
// Connects MIDI devices as they're plugged in: call it regularly.  Returns
// true if it connected any, with their names.  One that's disconnected by
// hand stays that way until it's plugged in again.
bool audio_connect_midi(std::string &names);
// The names of what's connected now, "" for nothing
std::string audio_midi_devices();
bool audio_has_midi();

// The master fader, over everything the board plays: 1 leaves it as it is,
// 0 is silent.  It can go above 1.
void audio_set_master(float gain);
// The mic.  It starts out muted and not connected to anything, so nothing
// listens until it's used.
bool audio_has_mic();           // only with JACK
std::vector<std::string> audio_mic_inputs();
// Connect the mic to this input, or if it isn't there (or is "") to the
// first one, unless it's connected already.  Returns the input it's
// connected to, or "" if there is none.
std::string audio_mic_open(const std::string &input);
// Change the input it's connected to.
bool audio_mic_use(const std::string &input);
// It's multiplied by boost before its effects and by level after them; hear
// plays it on the speakers too.
void audio_set_mic(bool live, float boost, float level, bool hear);
void audio_set_voice(const VOICE &voice);
// Its highest level since the last call, after all that, even while muted.
float audio_take_mic_peak();
// For setting the effects, since the last call: the highest level that
// reached the gate, whether it's open now, and the most the compressor
// turned it down, in dB.
void audio_take_voice(float &gate_level, bool &gate_open, float &squeezed);

// The limiter, after the master fader: when it's on, nothing goes over
// ceiling, where 1 is full scale.
void audio_set_limiter(bool on, float ceiling);
// The most it turned the sound down since the last call, as a gain: 1 is not at all.
float audio_take_limiting();
// The highest level each side reached since the last call, after the
// limiter, with the mic in it if there's one: 1 is full scale, and anything above it clips at the speakers.
void audio_take_peaks(float &left, float &right);

#endif // AUDIO_H
