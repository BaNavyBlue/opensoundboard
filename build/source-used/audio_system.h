#ifndef AUDIO_SYSTEM_H
#define AUDIO_SYSTEM_H
#include <cstddef>
#include <string>
#include <vector>
// In audio.cpp, for the system's file to call
struct MIDI_EVENT { std::size_t at; std::size_t size; unsigned char data[3]; };
void audio_mix(float *left, float *right, int step, std::size_t frames, const float *mic = NULL, float *stream_left = NULL,
               float *stream_right = NULL, const MIDI_EVENT *events = NULL, std::size_t event_count = 0);
bool audio_use_rate(int rate);
int audio_rate();
// In the system's file
const char *system_name();
bool system_start(int latency, std::string &message);
void system_stop();
bool system_running();
bool system_update(std::string &message);
std::vector<std::string> system_mic_inputs();
std::string system_mic();
bool system_mic_use(const std::string &input, std::string &trouble);
std::vector<std::string> system_stream_outputs();
std::string system_stream();
bool system_stream_use(const std::string &output);
bool system_has_midi();
bool system_connect_midi(std::string &names);
std::string system_midi_devices();
std::size_t system_take_midi(MIDI_EVENT *events, std::size_t most);
#endif
