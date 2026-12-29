/*
    Sound and MIDI on Windows: see audio_system.h.

    The sound goes to the device Windows uses by default, through WASAPI, and
    follows it when that changes.  The mic and the stream are devices of their
    own.  Each device has a thread, which Windows wakes when it has room for a
    block, or has one ready:

    - The speakers' calls audio_mix().
    - The mic's writes what it hears to mic_buffer, and the speakers' reads it.
    - The stream's reads stream_buffer, which the speakers' writes.

    Those buffers also make up for the devices' clocks: see drift_buffer.h.

    MIDI comes from WinMM, on threads of its own, through a ring for each
    device to whichever thread is mixing.
*/

#include <windows.h>
#include <mmsystem.h>
#include <initguid.h>
#include <audioclient.h>
#include <avrt.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>     // after mmdeviceapi.h
#include <ksmedia.h>
#include <wrl/client.h>
#include <xmmintrin.h>

#include "audio_system.h"
#include "drift_buffer.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <future>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace {

double now()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string narrow(const wchar_t *text)
{
    int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
    std::string out(size > 0 ? size - 1 : 0, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), (int)out.size(), NULL, NULL);
    return out;
}

// What went wrong, in a few words
std::string reason(HRESULT result)
{
    switch(result){
        case E_ACCESSDENIED: return "Windows is keeping programs from using it: see Privacy in its settings";
        case AUDCLNT_E_DEVICE_IN_USE:
        case AUDCLNT_E_EXCLUSIVE_MODE_NOT_ALLOWED: return "another program has it to itself";
        case AUDCLNT_E_DEVICE_INVALIDATED: return "it was unplugged";
        case AUDCLNT_E_SERVICE_NOT_RUNNING: return "Windows' sound service isn't running";
        default: break;
    }
    char text[32];
    snprintf(text, sizeof(text), "Windows error %08lX", (unsigned long)result);
    return text;
}

// ---- The devices there are ----

struct Device {
    std::wstring id;
    std::string name;
};

// Windows calls this from its own thread, when devices come and go
class Watcher : public IMMNotificationClient {
    public:
        std::atomic<bool> default_changed{false}, devices_changed{false};
        // It's never deleted, so there's nothing to count
        ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
        ULONG STDMETHODCALLTYPE Release() override { return 1; }
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override
        {
            if(id == __uuidof(IUnknown) || id == __uuidof(IMMNotificationClient)){
                *out = this;
                return S_OK;
            }
            *out = NULL;
            return E_NOINTERFACE;
        }
        HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR) override
        {
            if(flow == eRender && role == eConsole){
                default_changed = true;
            }
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override { devices_changed = true; return S_OK; }
        HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { devices_changed = true; return S_OK; }
        HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { devices_changed = true; return S_OK; }
        HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
};
Watcher &watcher = *new Watcher;

// The main thread's way to the devices, or NULL if Windows has no sound at all
IMMDeviceEnumerator *devices()
{
    static IMMDeviceEnumerator *all = []() -> IMMDeviceEnumerator* {
        CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);     // SDL may have already
        IMMDeviceEnumerator *made = NULL;
        if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, IID_PPV_ARGS(&made)))){
            return NULL;
        }
        made->RegisterEndpointNotificationCallback(&watcher);
        return made;
    }();
    return all;
}

bool describe(IMMDevice *device, Device &out)
{
    LPWSTR id = NULL;
    if(FAILED(device->GetId(&id))){
        return false;
    }
    out.id = id;
    CoTaskMemFree(id);
    ComPtr<IPropertyStore> properties;
    PROPVARIANT name;
    PropVariantInit(&name);
    if(SUCCEEDED(device->OpenPropertyStore(STGM_READ, &properties)) &&
       SUCCEEDED(properties->GetValue(PKEY_Device_FriendlyName, &name)) && name.vt == VT_LPWSTR){
        out.name = narrow(name.pwszVal);
    }
    PropVariantClear(&name);
    return !out.name.empty();
}

bool default_device(EDataFlow flow, Device &out)
{
    ComPtr<IMMDevice> device;
    return devices() != NULL && SUCCEEDED(devices()->GetDefaultAudioEndpoint(flow, eConsole, &device)) && describe(device.Get(), out);
}

// The one Windows uses by default is first.  No two have the same name.
std::vector<Device> list_devices(EDataFlow flow)
{
    std::vector<Device> list;
    ComPtr<IMMDeviceCollection> found;
    UINT count = 0;
    if(devices() == NULL || FAILED(devices()->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, &found)) || FAILED(found->GetCount(&count))){
        return list;
    }
    for(UINT i = 0; i < count; i++){
        ComPtr<IMMDevice> device;
        Device one;
        if(SUCCEEDED(found->Item(i, &device)) && describe(device.Get(), one)){
            const std::string name = one.name;
            for(int number = 2; std::any_of(list.begin(), list.end(), [&](const Device &d){ return d.name == one.name; }); number++){
                one.name = name + " (" + std::to_string(number) + ")";
            }
            list.push_back(one);
        }
    }
    Device usual;
    if(default_device(flow, usual)){
        auto at = std::find_if(list.begin(), list.end(), [&](const Device &d){ return d.id == usual.id; });
        if(at != list.end()){
            std::rotate(list.begin(), at, at + 1);
        }
    }
    return list;
}

std::vector<std::string> names_of(const std::vector<Device> &list)
{
    std::vector<std::string> names;
    for(const Device &device : list){
        names.push_back(device.name);
    }
    return names;
}

// ---- A device that's open ----

struct Format {
    int channels = 2;
    int block = 0;              // frames Windows takes or gives at a time
    int most = 0;               // frames to keep waiting for the speakers
    int smallest = 0;           // the shortest block this device can do, or 0 if it didn't say
};

// What a thread does with each block.  It returns false if the device is gone.
typedef bool (*Work)(IAudioClient *client, IUnknown *service, const Format &format);

class Line {
    public:
        ~Line() { close(); }

        // wanted is the block size to ask for, or 0 for the device's usual one
        HRESULT open(const Device &which, bool capture, int rate, int wanted, Work work)
        {
            close();
            device = which;
            lost = false;
            quit = CreateEventW(NULL, TRUE, FALSE, NULL);
            std::promise<HRESULT> opened;
            std::future<HRESULT> result = opened.get_future();
            thread = std::thread([=, this, opened = std::move(opened)]() mutable { run(capture, rate, wanted, work, opened); });
            HRESULT how = result.get();
            if(FAILED(how)){
                close();
            }
            return how;
        }

        void close()
        {
            if(thread.joinable()){
                SetEvent(quit);
                thread.join();
            }
            if(quit != NULL){
                CloseHandle(quit);
                quit = NULL;
            }
        }

        bool is_open() const { return thread.joinable() && !lost; }
        bool was_lost() const { return thread.joinable() && lost; }
        const Device &what() const { return device; }
        const Format &how() const { return format; }

    private:
        // The device's own format, if it's the kind the mixer can fill
        static bool floats(const WAVEFORMATEX *mix)
        {
            return mix->wBitsPerSample == 32 && (mix->wFormatTag == WAVE_FORMAT_IEEE_FLOAT ||
                   (mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
                    ((const WAVEFORMATEXTENSIBLE*)mix)->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT));
        }

        // The newer way in, which can do blocks shorter than 10 ms, but not
        // much longer.  It doesn't convert, so it's only for the device's own
        // format.
        HRESULT start_short(IAudioClient3 *client, const WAVEFORMATEX *mix, int wanted)
        {
            UINT32 usual, step, least, most;
            HRESULT result = client->GetSharedModeEnginePeriod(mix, &usual, &step, &least, &most);
            if(FAILED(result)){
                return result;
            }
            UINT32 block = usual;
            if(wanted > 0 && step > 0){
                block = std::clamp((wanted + step - 1) / step * step, least, most);
            }
            result = client->InitializeSharedAudioStream(AUDCLNT_STREAMFLAGS_EVENTCALLBACK, block, mix, NULL);
            if(SUCCEEDED(result)){
                format.block = block;
                format.smallest = least;
            }
            return result;
        }

        // The usual way, where Windows converts whatever needs it
        HRESULT start_usual(IAudioClient *client, int channels, int rate, int wanted)
        {
            WAVEFORMATEXTENSIBLE want = {};
            want.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
            want.Format.nChannels = (WORD)channels;
            want.Format.nSamplesPerSec = rate;
            want.Format.wBitsPerSample = 32;
            want.Format.nBlockAlign = (WORD)(channels * 4);
            want.Format.nAvgBytesPerSec = rate * want.Format.nBlockAlign;
            want.Format.cbSize = sizeof(want) - sizeof(want.Format);
            want.Samples.wValidBitsPerSample = 32;
            want.dwChannelMask = channels == 1 ? SPEAKER_FRONT_CENTER : channels == 2 ? SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT : 0;
            want.SubFormat = KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;
            REFERENCE_TIME period = 0;
            HRESULT result = client->GetDevicePeriod(&period, NULL);
            if(FAILED(result)){
                return result;
            }
            format.block = (int)std::ceil(period * 1e-7 * rate);
            REFERENCE_TIME room = (REFERENCE_TIME)(2e7 * std::max(wanted, format.block) / rate);
            return client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK |
                AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, room, 0, &want.Format, NULL);
        }

        HRESULT start(bool capture, int rate, int wanted, HANDLE ready, ComPtr<IAudioClient> &client, ComPtr<IUnknown> &service)
        {
            ComPtr<IMMDeviceEnumerator> all;
            ComPtr<IMMDevice> endpoint;
            HRESULT result = CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, IID_PPV_ARGS(&all));
            if(FAILED(result) || FAILED(result = all->GetDevice(device.id.c_str(), &endpoint)) ||
               FAILED(result = endpoint->Activate(__uuidof(IAudioClient), CLSCTX_ALL, NULL, &client))){
                return result;
            }
            WAVEFORMATEX *mix = NULL;
            if(FAILED(result = client->GetMixFormat(&mix))){
                return result;
            }
            format = Format();
            format.channels = mix->nChannels;
            ComPtr<IAudioClient3> newer;
            result = E_FAIL;
            if(wanted < rate / 25 && (int)mix->nSamplesPerSec == rate && floats(mix) && SUCCEEDED(client.As(&newer))){
                result = start_short(newer.Get(), mix, wanted);
            }
            CoTaskMemFree(mix);
            if(FAILED(result)){
                // A client that failed to start can't be started again
                client.Reset();
                if(FAILED(result = endpoint->Activate(__uuidof(IAudioClient), CLSCTX_ALL, NULL, &client))){
                    return result;
                }
                if(!capture){
                    format.channels = 2;
                }
                if(FAILED(result = start_usual(client.Get(), format.channels, rate, wanted))){
                    return result;
                }
            }
            UINT32 room = 0;
            if(FAILED(result = client->GetBufferSize(&room)) || FAILED(result = client->SetEventHandle(ready))){
                return result;
            }
            // One block playing and one waiting: more only makes it later
            format.most = std::min((int)room, std::max(wanted, format.block * 2));
            return capture ? client->GetService(__uuidof(IAudioCaptureClient), &service)
                           : client->GetService(__uuidof(IAudioRenderClient), &service);
        }

        void run(bool capture, int rate, int wanted, Work work, std::promise<HRESULT> &opened)
        {
            CoInitializeEx(NULL, COINIT_MULTITHREADED);
            HANDLE ready = CreateEventW(NULL, FALSE, FALSE, NULL);
            {
                ComPtr<IAudioClient> client;
                ComPtr<IUnknown> service;
                HRESULT result = start(capture, rate, wanted, ready, client, service);
                if(SUCCEEDED(result)){
                    DWORD task = 0;
                    HANDLE priority = AvSetMmThreadCharacteristicsW(L"Pro Audio", &task);
                    // An echo fading to nothing would get slow to work out
                    _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
                    _mm_setcsr(_mm_getcsr() | 0x0040);      // and what comes in too small is 0
                    // Something to play from the start
                    bool there = capture || work(client.Get(), service.Get(), format);
                    result = client->Start();
                    there = there && SUCCEEDED(result);
                    opened.set_value(result);
                    HANDLE either[2] = { quit, ready };
                    while(there){
                        DWORD woke = WaitForMultipleObjects(2, either, FALSE, 500);
                        if(woke == WAIT_OBJECT_0){
                            break;
                        }
                        // A device that's gone may never wake it, so ask after a while
                        there = work(client.Get(), service.Get(), format);
                    }
                    lost = !there;
                    client->Stop();
                    if(priority != NULL){
                        AvRevertMmThreadCharacteristics(priority);
                    }
                } else {
                    opened.set_value(result);
                }
            }
            CloseHandle(ready);
            CoUninitialize();
        }

        Device device;
        Format format;          // set before open() returns, and then left alone
        HANDLE quit = NULL;
        std::thread thread;
        std::atomic<bool> lost{false};
};

// The buffers first: the threads that use them have to go before they do
DRIFT_BUFFER mic_buffer, stream_buffer;
std::atomic<bool> mic_on{false}, stream_on{false};      // whether the threads may use them
std::atomic<unsigned> mixes{0};                         // blocks it has started and finished: odd while in one
Line speakers, mic_line, stream_line;
std::string mic_wanted, stream_wanted;      // "" for none.  They stay when the device is unplugged.
int speakers_latency = 0;
bool started = false;                       // between system_start() and system_stop()

// ---- MIDI ----

const unsigned MIDI_RING = 256;             // a power of 2
struct MidiInput {
    HMIDIIN handle = NULL;
    std::string name;
    std::atomic<unsigned> in{0};            // only WinMM's thread changes this
    std::atomic<unsigned> out{0};           // only the one that mixes changes this
    DWORD ring[MIDI_RING];
};
const int MIDI_INPUTS = 16;
MidiInput midi[MIDI_INPUTS];
std::vector<std::string> midi_there;        // the devices the last time it looked
double midi_looked = -100.0;

void CALLBACK midi_came(HMIDIIN, UINT what, DWORD_PTR input, DWORD_PTR message, DWORD_PTR)
{
    // Notes and controls.  Clocks and so on would only fill the ring.
    DWORD kind = message & 0xF0;
    if(what != MIM_DATA || kind < 0x80 || kind > 0xB0){
        return;
    }
    MidiInput &from = *(MidiInput*)input;
    unsigned in = from.in.load();
    if(in - from.out.load() < MIDI_RING){
        from.ring[in % MIDI_RING] = (DWORD)message;
        from.in.store(in + 1);
    }
}

void close_midi()
{
    for(MidiInput &input : midi){
        if(input.handle != NULL){
            midiInReset(input.handle);
            midiInClose(input.handle);
            input.handle = NULL;
        }
    }
}

std::vector<std::string> list_midi()
{
    std::vector<std::string> names;
    UINT count = std::min(midiInGetNumDevs(), (UINT)MIDI_INPUTS);
    for(UINT i = 0; i < count; i++){
        MIDIINCAPSW about;
        names.push_back(midiInGetDevCapsW(i, &about, sizeof(about)) == MMSYSERR_NOERROR ? narrow(about.szPname) : "");
    }
    return names;
}

// Opens the devices that aren't yet.  Another program may have one: then it's
// tried again the next time.  Returns the names of those it opened.
std::vector<std::string> open_midi(const std::vector<std::string> &names)
{
    std::vector<std::string> opened;
    for(std::size_t i = 0; i < names.size(); i++){
        MidiInput &input = midi[i];
        if(input.handle != NULL || names[i].empty()){
            continue;
        }
        HMIDIIN handle = NULL;
        if(midiInOpen(&handle, (UINT)i, (DWORD_PTR)midi_came, (DWORD_PTR)&input, CALLBACK_FUNCTION) != MMSYSERR_NOERROR){
            continue;
        }
        input.out.store(input.in.load());
        if(midiInStart(handle) != MMSYSERR_NOERROR){
            midiInClose(handle);
            continue;
        }
        input.handle = handle;
        input.name = names[i];
        opened.push_back(names[i]);
    }
    return opened;
}

std::string join(const std::vector<std::string> &names)
{
    std::string all;
    for(std::size_t i = 0; i < names.size(); i++){
        if(std::find(names.begin(), names.begin() + i, names[i]) == names.begin() + i){
            all += (all.empty() ? "" : ", ") + names[i];
        }
    }
    return all;
}

// ---- The devices' threads ----

const int MOST = 4096;                      // frames in one go

// Fills whatever room there is up to format.most, with fill(frames, count, when)
template<typename Fill>
bool fill_output(IAudioClient *client, IUnknown *service, const Format &format, Fill fill)
{
    IAudioRenderClient *output = static_cast<IAudioRenderClient*>(service);
    UINT32 waiting = 0;
    if(FAILED(client->GetCurrentPadding(&waiting))){
        return false;
    }
    while((int)waiting < format.most){
        UINT32 count = (UINT32)std::min(format.most - (int)waiting, MOST);
        BYTE *to = NULL;
        if(FAILED(output->GetBuffer(count, &to))){
            return false;
        }
        fill((float*)to, count);
        if(FAILED(output->ReleaseBuffer(count, 0))){
            return false;
        }
        waiting += count;
    }
    return true;
}

bool play_speakers(IAudioClient *client, IUnknown *service, const Format &format)
{
    static float left[MOST], right[MOST], mic[MOST], stream_left[MOST], stream_right[MOST], stream[MOST * 2];
    return fill_output(client, service, format, [&](float *to, std::size_t count){
        mixes.fetch_add(1);
        double when = now();
        if(mic_on.load()){
            mic_buffer.read(mic, count, when);
        } else {
            std::fill_n(mic, count, 0.0f);
        }
        MIDI_EVENT events[64];
        std::size_t event_count = system_take_midi(events, 64);
        audio_mix(left, right, 1, count, mic, stream_left, stream_right, events, event_count);
        if(stream_on.load()){
            for(std::size_t i = 0; i < count; i++){
                stream[i * 2] = stream_left[i];
                stream[i * 2 + 1] = stream_right[i];
            }
            stream_buffer.write(stream, count, when);
        }
        mixes.fetch_add(1);
        for(std::size_t i = 0; i < count; i++){
            float *frame = to + i * format.channels;
            if(format.channels == 1){
                frame[0] = (left[i] + right[i]) * 0.5f;
                continue;
            }
            frame[0] = left[i];
            frame[1] = right[i];
            std::fill_n(frame + 2, format.channels - 2, 0.0f);
        }
    });
}

bool play_stream(IAudioClient *client, IUnknown *service, const Format &format)
{
    static float stereo[MOST * 2];
    return fill_output(client, service, format, [&](float *to, std::size_t count){
        if(stream_on.load()){
            stream_buffer.read(stereo, count, now());
        } else {
            std::fill_n(stereo, count * 2, 0.0f);
        }
        for(std::size_t i = 0; i < count; i++){
            float *frame = to + i * format.channels;
            if(format.channels == 1){
                frame[0] = (stereo[i * 2] + stereo[i * 2 + 1]) * 0.5f;
                continue;
            }
            frame[0] = stereo[i * 2];
            frame[1] = stereo[i * 2 + 1];
            std::fill_n(frame + 2, format.channels - 2, 0.0f);
        }
    });
}

// How much of each of the mic's channels to use.  An interface often has a
// mic on one side of a pair and nothing, or something else, on the other:
// weigh them by how loud they are, so that one isn't at half its level.
const int MIC_CHANNELS = 32;
double mic_power[MIC_CHANNELS];

bool record_mic(IAudioClient *, IUnknown *service, const Format &format)
{
    static float mono[MOST];
    IAudioCaptureClient *input = static_cast<IAudioCaptureClient*>(service);
    for(;;){
        UINT32 size = 0;
        if(FAILED(input->GetNextPacketSize(&size))){
            return false;
        }
        if(size == 0){
            return true;
        }
        BYTE *data = NULL;
        DWORD flags = 0;
        if(FAILED(input->GetBuffer(&data, &size, &flags, NULL, NULL))){
            return false;
        }
        double when = now();
        const float *from = (const float*)data;
        const int channels = std::min(format.channels, MIC_CHANNELS);
        for(UINT32 done = 0; done < size; ){
            UINT32 count = std::min(size - done, (UINT32)MOST);
            if(flags & AUDCLNT_BUFFERFLAGS_SILENT){
                std::fill_n(mono, count, 0.0f);
            } else {
                double total = 0.0;
                float weight[MIC_CHANNELS];
                for(int c = 0; c < channels; c++){
                    double power = 0.0;
                    for(UINT32 i = 0; i < count; i++){
                        double x = from[(done + i) * format.channels + c];
                        power += x * x;
                    }
                    // Over about a third of a second
                    mic_power[c] += (power / count - mic_power[c]) * std::min(3.0 * count / audio_rate(), 1.0);
                    total += mic_power[c];
                }
                for(int c = 0; c < channels; c++){
                    weight[c] = total > 1e-14 ? (float)(mic_power[c] / total) : 1.0f / channels;
                }
                for(UINT32 i = 0; i < count; i++){
                    float sum = 0.0f;
                    for(int c = 0; c < channels; c++){
                        sum += from[(done + i) * format.channels + c] * weight[c];
                    }
                    mono[i] = sum;
                }
            }
            if(mic_on.load()){
                mic_buffer.write(mono, count, when);
            }
            done += count;
        }
        if(FAILED(input->ReleaseBuffer(size))){
            return false;
        }
    }
}

// ---- Opening them, in the main thread ----

// Waits until the speakers' thread can't be using a buffer that was just
// taken from it
void let_go(std::atomic<bool> &on)
{
    on = false;
    unsigned was = mixes.load();
    for(int i = 0; i < 1000 && was % 2 != 0 && mixes.load() == was && speakers.is_open(); i++){
        Sleep(1);
    }
}

bool find_device(EDataFlow flow, const std::string &name, Device &out)
{
    for(const Device &device : list_devices(flow)){
        if(device.name == name){
            out = device;
            return true;
        }
    }
    return false;
}

void close_mic()
{
    let_go(mic_on);
    mic_line.close();
}

void close_stream()
{
    let_go(stream_on);
    stream_line.close();
}

HRESULT open_mic(const Device &device)
{
    close_mic();
    std::fill_n(mic_power, MIC_CHANNELS, 0.0);
    HRESULT result = mic_line.open(device, true, audio_rate(), speakers.how().block, record_mic);
    if(SUCCEEDED(result)){
        mic_buffer.reset(1, audio_rate());
        mic_on = true;
    }
    return result;
}

HRESULT open_stream(const Device &device)
{
    close_stream();
    // Nobody plays along with the stream, so it can wait longer than the
    // speakers and be safe
    HRESULT result = stream_line.open(device, false, audio_rate(), audio_rate() / 25, play_stream);
    if(SUCCEEDED(result)){
        stream_buffer.reset(2, audio_rate());
        stream_on = true;
    }
    return result;
}

// Opens the mic and the stream that were asked for, if they're there
void open_wanted()
{
    Device device;
    if(!mic_wanted.empty() && !mic_line.is_open() && find_device(eCapture, mic_wanted, device)){
        open_mic(device);
    }
    if(!stream_wanted.empty() && !stream_line.is_open() && find_device(eRender, stream_wanted, device)){
        open_stream(device);
    }
}

// The rate the device runs at, or 0
int device_rate(const Device &device)
{
    ComPtr<IMMDevice> endpoint;
    ComPtr<IAudioClient> client;
    WAVEFORMATEX *mix = NULL;
    if(FAILED(devices()->GetDevice(device.id.c_str(), &endpoint)) ||
       FAILED(endpoint->Activate(__uuidof(IAudioClient), CLSCTX_ALL, NULL, &client)) || FAILED(client->GetMixFormat(&mix))){
        return 0;
    }
    int rate = mix->nSamplesPerSec;
    CoTaskMemFree(mix);
    return rate;
}

bool open_speakers(std::string &message)
{
    Device device;
    if(!default_device(eRender, device)){
        message = "there's no sound device";
        return false;
    }
    int rate = device_rate(device);
    if(rate > 0){
        audio_use_rate(rate);       // if it can't change any more, Windows converts
    }
    HRESULT result = speakers.open(device, false, audio_rate(), speakers_latency, play_speakers);
    if(FAILED(result)){
        message = device.name + ": " + reason(result);
        return false;
    }
    const Format &format = speakers.how();
    char text[128];
    snprintf(text, sizeof(text), ", %d Hz, %d samples (%.1f ms)", audio_rate(), format.block, format.block * 1000.0 / audio_rate());
    message = "Sound: " + device.name + text;
    if(speakers_latency > 0 && format.block > speakers_latency){
        message += "; wanted " + std::to_string(speakers_latency) + ", but this device can't go lower";
    }
    return true;
}

} // namespace

// ---- What audio.cpp calls ----

const char *system_name()
{
    return "Windows sound";
}

bool system_start(int latency, std::string &message)
{
    speakers_latency = latency;
    started = true;
    watcher.default_changed = false;
    open_midi(midi_there);
    if(!open_speakers(message)){
        return false;
    }
    open_wanted();
    return true;
}

void system_stop()
{
    started = false;
    speakers.close();       // first, so the others' buffers aren't in use
    close_mic();
    close_stream();
    close_midi();
}

bool system_running()
{
    return speakers.is_open();
}

bool system_update(std::string &message)
{
    if(!started){
        return false;
    }
    double when = now();
    static double gone = 0.0, tried = 0.0;      // when the speakers were lost, and last tried; 0 if they weren't
    if(speakers.was_lost() && gone == 0.0){
        gone = when;
    }
    bool changed = watcher.default_changed.exchange(false);
    Device usual;
    if(gone != 0.0 ? changed || when - tried > 0.25
                   : changed && !(default_device(eRender, usual) && speakers.is_open() && usual.id == speakers.what().id)){
        tried = when;
        const std::string before = speakers.what().name;
        const bool was_open = speakers.is_open() || gone != 0.0;
        speakers.close();
        close_mic();
        close_stream();
        if(open_speakers(message)){
            gone = 0.0;
            open_wanted();
            return true;
        }
        // One whose settings were changed comes back in a moment
        if(was_open && gone == 0.0){
            gone = when;
        } else if(was_open && when - gone > 2.0){
            gone = 0.0;
            message = before + " stopped";
            return true;
        }
        return false;
    }
    // The mic or the stream was unplugged, or came back
    static double looked = 0.0;
    for(Line *line : { &mic_line, &stream_line }){
        if(line->was_lost()){
            message = line->what().name + " was unplugged";
            line == &mic_line ? close_mic() : close_stream();
            return true;
        }
    }
    if(speakers.is_open() && (watcher.devices_changed.exchange(false) || when - looked > 2.0)){
        looked = when;
        open_wanted();
    }
    return false;
}

std::vector<std::string> system_mic_inputs()
{
    return names_of(list_devices(eCapture));
}

std::string system_mic()
{
    return mic_line.is_open() ? mic_line.what().name : "";
}

bool system_mic_use(const std::string &input, std::string &trouble)
{
    if(mic_line.is_open() && mic_line.what().name == input){
        return true;
    }
    Device device;
    if(!speakers.is_open() || !find_device(eCapture, input, device)){
        trouble = speakers.is_open() ? "it isn't there" : "there's no sound";
        return false;
    }
    mic_wanted = input;
    HRESULT result = open_mic(device);
    if(FAILED(result)){
        mic_wanted.clear();
        trouble = reason(result);
        return false;
    }
    return true;
}

std::vector<std::string> system_stream_outputs()
{
    return names_of(list_devices(eRender));
}

std::string system_stream()
{
    return stream_line.is_open() ? stream_line.what().name : "";
}

bool system_stream_use(const std::string &output)
{
    if(output.empty()){
        stream_wanted.clear();
        close_stream();
        return true;
    }
    if(stream_line.is_open() && stream_line.what().name == output){
        return true;
    }
    stream_wanted = output;     // even if it isn't there now: it may be later
    Device device;
    if(!speakers.is_open() || !find_device(eRender, output, device)){
        close_stream();
        return false;
    }
    return SUCCEEDED(open_stream(device));
}

bool system_has_midi()
{
    return true;
}

bool system_connect_midi(std::string &names)
{
    // WinMM doesn't say when a device comes or goes, so look now and then
    double when = now();
    if(when - midi_looked < 1.0){
        return false;
    }
    midi_looked = when;
    std::vector<std::string> there = list_midi();
    if(there != midi_there){
        // Their numbers have moved, so start over, without saying again that
        // the ones that were open are
        std::vector<std::string> had;
        for(MidiInput &input : midi){
            if(input.handle != NULL){
                had.push_back(input.name);
            }
        }
        close_midi();
        midi_there = there;
        std::vector<std::string> fresh;
        for(const std::string &name : open_midi(there)){
            auto at = std::find(had.begin(), had.end(), name);
            if(at != had.end()){
                had.erase(at);
            } else {
                fresh.push_back(name);
            }
        }
        names = join(fresh);
        return !fresh.empty();
    }
    std::vector<std::string> opened = open_midi(there);
    names = join(opened);
    return !opened.empty();
}

std::string system_midi_devices()
{
    std::vector<std::string> open;
    for(const MidiInput &input : midi){
        if(input.handle != NULL){
            open.push_back(input.name);
        }
    }
    return join(open);
}

// Called by whichever thread is mixing
std::size_t system_take_midi(MIDI_EVENT *events, std::size_t most)
{
    std::size_t count = 0;
    for(MidiInput &input : midi){
        unsigned out = input.out.load(), in = input.in.load();
        for(; out != in && count < most; out++){
            DWORD message = input.ring[out % MIDI_RING];
            events[count++] = { 0, 3, { (unsigned char)message, (unsigned char)(message >> 8), (unsigned char)(message >> 16) } };
        }
        input.out.store(out);
    }
    return count;
}
