// The mixer of Audio.h and its outputs: SDL3's default playback device, or
// the WAV file HOMM3_AUDIO_RENDER names.
#include "../Audio.h"

#include "../Host.h"
#include "../Trace.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

namespace platform::audio {
namespace {

const int kRate = 44100;
const int kChannels = 2;

// The frames of a sound for the one voice that plays it.
class Frames {
public:
    const std::int16_t* at(const Sound& sound, std::uint64_t frame)
    {
        if (!sound.encoded)
            return &sound.samples[frame * sound.channels];
        if (!m_reader)
            m_reader = sound.encoded->reader();
        return m_reader->frame(frame);
    }

private:
    std::shared_ptr<Reader> m_reader;
};

struct Voice {
    SoundPointer sound;
    Frames frames;
    int loops = 1;
    float volume = 1;
    std::size_t start = 0;
    std::uint64_t begun = 0;
    std::uint64_t pausedFrames = 0;
    std::uint64_t pausedAt = 0;
    bool paused = false;
};

bool g_tried = false;
bool g_open = false;
SDL_AudioStream* g_device = nullptr;
std::FILE* g_file = nullptr;
std::uint32_t g_dataBytes = 0;
std::uint32_t g_openedAt = 0;
std::uint64_t g_rendered = 0;
std::map<VoiceId, Voice> g_voices;
VoiceId g_next = 1;

// What the device plays. The game reckons a voice's progress from its own
// clock (g_voices); the device mixes here when it needs samples, in SDL's
// audio thread. A voice is so heard in the next block the device asks for,
// and goes on while the game is busy. Guarded by the stream's lock, which
// SDL holds while it calls mixForDevice.
struct Playing {
    SoundPointer sound;
    Frames frames;
    int loops = 1;
    float volume = 1;
    std::size_t start = 0;
    std::uint64_t played = 0;  // output frames
    bool paused = false;
};

std::map<VoiceId, Playing> g_playing;
bool g_deviceFailed = false;

class DeviceLock {
public:
    DeviceLock() { if (g_device) SDL_LockAudioStream(g_device); }
    ~DeviceLock() { if (g_device) SDL_UnlockAudioStream(g_device); }
    DeviceLock(const DeviceLock&) = delete;
    DeviceLock& operator=(const DeviceLock&) = delete;
};

std::uint64_t now()
{
    return static_cast<std::uint64_t>(host::ticks() - g_openedAt) * kRate / 1000;
}

// The voice's frame within its sound at output frame at, and whether it
// still sounds there.
bool frameAt(const Voice& voice, std::uint64_t at, std::uint64_t& frame)
{
    std::uint64_t until = voice.paused ? voice.pausedAt : at;
    std::uint64_t elapsed = until > voice.begun + voice.pausedFrames
        ? until - voice.begun - voice.pausedFrames : 0;
    std::uint64_t total = voice.start + elapsed * voice.sound->rate / kRate;
    std::uint64_t length = voice.sound->frames();
    if (length == 0)
        return false;
    if (voice.loops > 0 && total >= length * static_cast<std::uint64_t>(voice.loops))
        return false;
    frame = total % length;
    return true;
}

// Adds one frame of a sound to a mix.
void addFrame(const Sound& sound, Frames& frames, std::uint64_t frame, float volume, float& left,
              float& right)
{
    const std::int16_t* samples = frames.at(sound, frame);
    left += samples[0] * volume;
    right += (sound.channels > 1 ? samples[1] : samples[0]) * volume;
}

std::int16_t clipped(float sample)
{
    return static_cast<std::int16_t>(std::clamp(sample, -32768.0f, 32767.0f));
}

// The log's "heard": the first sample after 30 ms of silence that is not
// silent, at the time the device begins with the block that holds it.
void traceHeard(const std::vector<std::int16_t>& mix)
{
    static std::int64_t lastLoud = 0;
    std::int64_t block = trace::now();
    for (std::size_t i = 0; i < mix.size(); ++i) {
        if (mix[i] > 8 || mix[i] < -8) {
            std::int64_t when = block + static_cast<std::int64_t>(i / kChannels) * 1000000 / kRate;
            if (when - lastLoud > 30000)
                trace::event("heard %lld", static_cast<long long>(when));
            lastLoud = when;
        }
    }
}

void SDLCALL mixForDevice(void*, SDL_AudioStream* stream, int wanted, int)
{
    std::size_t frames = static_cast<std::size_t>(wanted) / (kChannels * 2);
    if (frames == 0)
        return;
    std::vector<float> sum(frames * kChannels);
    for (auto it = g_playing.begin(); it != g_playing.end();) {
        Playing& playing = it->second;
        const Sound& sound = *playing.sound;
        std::uint64_t length = sound.frames();
        bool ended = length == 0;
        if (playing.played == 0 && !playing.paused)
            trace::event("mixed %u %zu", it->first, frames);
        for (std::size_t i = 0; i < frames && !playing.paused && !ended; ++i) {
            std::uint64_t at = playing.start + playing.played * sound.rate / kRate;
            ended = playing.loops > 0 && at >= length * static_cast<std::uint64_t>(playing.loops);
            if (!ended) {
                addFrame(sound, playing.frames, at % length, playing.volume, sum[2 * i], sum[2 * i + 1]);
                ++playing.played;
            }
        }
        if (ended)
            it = g_playing.erase(it);
        else
            ++it;
    }
    std::vector<std::int16_t> mix(sum.size());
    std::transform(sum.begin(), sum.end(), mix.begin(), clipped);
    if (trace::on())
        traceHeard(mix);
    if (!SDL_PutAudioStreamData(stream, mix.data(), static_cast<int>(mix.size() * 2)))
        g_deviceFailed = true;
}

void writeWaveHeader()
{
    unsigned char header[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E',
                                 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, kChannels, 0 };
    auto put32 = [&](int at, std::uint32_t value) {
        for (int i = 0; i < 4; ++i)
            header[at + i] = static_cast<unsigned char>(value >> (8 * i));
    };
    put32(4, 36 + g_dataBytes);
    put32(24, kRate);
    put32(28, kRate * kChannels * 2);
    header[32] = kChannels * 2;
    header[34] = 16;
    std::memcpy(header + 36, "data", 4);
    put32(40, g_dataBytes);
    std::fseek(g_file, 0, SEEK_SET);
    std::fwrite(header, 1, sizeof(header), g_file);
    std::fseek(g_file, 0, SEEK_END);
}

void forget(std::uint64_t at)
{
    for (auto it = g_voices.begin(); it != g_voices.end();) {
        std::uint64_t frame;
        if (!frameAt(it->second, at, frame) && !it->second.paused)
            it = g_voices.erase(it);
        else
            ++it;
    }
}

}

bool open()
{
    if (g_tried)
        return g_open;
    g_tried = true;
    const char* render = std::getenv("HOMM3_AUDIO_RENDER");
    if (render && *render) {
        g_file = std::fopen(render, "wb");
        if (!g_file) {
            host::report("sound output", "HOMM3_AUDIO_RENDER: cannot write %s", render);
            return false;
        }
        writeWaveHeader();
    } else {
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            host::log("no sound: %s", SDL_GetError());
            return false;
        }
#ifndef __EMSCRIPTEN__
        // About 12 ms a block: a sound starts with what is seen.
        SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
#endif
        SDL_AudioSpec spec = { SDL_AUDIO_S16, kChannels, kRate };
        g_device = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec,
                                             mixForDevice, nullptr);
        if (!g_device) {
            host::log("no sound: %s", SDL_GetError());
            return false;
        }
        SDL_ResumeAudioStreamDevice(g_device);
    }
    g_openedAt = host::ticks();
    g_rendered = 0;
    g_open = true;
    return true;
}

void close()
{
    if (g_device)
        SDL_DestroyAudioStream(g_device);
    if (g_file) {
        writeWaveHeader();
        std::fclose(g_file);
    }
    g_device = nullptr;
    g_file = nullptr;
    g_voices.clear();
    g_playing.clear();
    g_open = false;
}

VoiceId play(SoundPointer sound, int loops, float volume, std::size_t start)
{
    // Without a device the game runs silent, which open logged; without a
    // sound its decoder reported why.
    if (!g_open || !sound)
        return 0;
    service();
    Voice voice;
    voice.sound = std::move(sound);
    voice.loops = loops;
    voice.volume = volume;
    voice.start = start;
    voice.begun = now();
    VoiceId id = g_next++;
    g_voices[id] = voice;
    if (g_device) {
        Playing playing;
        playing.sound = voice.sound;
        playing.loops = loops;
        playing.volume = volume;
        playing.start = start;
        DeviceLock lock;
        g_playing[id] = playing;
    }
    return id;
}

void stop(VoiceId id)
{
    service();
    g_voices.erase(id);
    DeviceLock lock;
    g_playing.erase(id);
}

void pause(VoiceId id, bool paused)
{
    std::map<VoiceId, Voice>::iterator found = g_voices.find(id);
    if (found == g_voices.end() || found->second.paused == paused)
        return;
    service();
    Voice& voice = found->second;
    std::uint64_t at = now();
    if (paused)
        voice.pausedAt = at;
    else
        voice.pausedFrames += at - voice.pausedAt;
    voice.paused = paused;
    DeviceLock lock;
    auto playing = g_playing.find(id);
    if (playing != g_playing.end())
        playing->second.paused = paused;
}

void setVolume(VoiceId id, float volume)
{
    std::map<VoiceId, Voice>::iterator found = g_voices.find(id);
    if (found == g_voices.end())
        return;
    service();
    found->second.volume = volume;
    DeviceLock lock;
    auto playing = g_playing.find(id);
    if (playing != g_playing.end())
        playing->second.volume = volume;
}

bool active(VoiceId id)
{
    std::map<VoiceId, Voice>::iterator found = g_voices.find(id);
    std::uint64_t frame;
    return found != g_voices.end() && frameAt(found->second, now(), frame);
}

bool paused(VoiceId id)
{
    std::map<VoiceId, Voice>::iterator found = g_voices.find(id);
    return found != g_voices.end() && found->second.paused;
}

std::size_t position(VoiceId id)
{
    std::map<VoiceId, Voice>::iterator found = g_voices.find(id);
    std::uint64_t frame = 0;
    if (found != g_voices.end())
        frameAt(found->second, now(), frame);
    return static_cast<std::size_t>(frame);
}

void service()
{
    if (!g_open)
        return;
    std::uint64_t target = now();
    if (g_device) {
        bool failed;
        {
            DeviceLock lock;
            failed = g_deviceFailed;
            g_deviceFailed = false;
        }
        if (failed)
            host::report("sound output", "the device took no samples");
    }
    if (target <= g_rendered)
        return;
    if (g_file) {
        std::vector<std::int16_t> mix;
        mix.reserve(static_cast<std::size_t>(target - g_rendered) * kChannels);
        for (std::uint64_t at = g_rendered; at < target; ++at) {
            float left = 0;
            float right = 0;
            for (auto& item : g_voices) {
                std::uint64_t frame;
                if (!item.second.paused && frameAt(item.second, at, frame))
                    addFrame(*item.second.sound, item.second.frames, frame, item.second.volume,
                             left, right);
            }
            mix.push_back(clipped(left));
            mix.push_back(clipped(right));
        }
        std::fwrite(mix.data(), 2, mix.size(), g_file);
        g_dataBytes += static_cast<std::uint32_t>(mix.size() * 2);
        writeWaveHeader();
    }
    g_rendered = target;
    forget(target);
}

namespace {

// IMA ADPCM as Microsoft stores it (format 17), four bits a sample. Every
// block starts with four bytes for each channel, the first sample and the
// index of the step size, and goes on with groups of eight samples (four
// bytes, the low half of a byte first) of each channel in turn:
//
//   | s0 s0 i . | 8 samples | 8 samples | ...     mono
//   | L header | R header | L 8 | R 8 | L 8 | ... stereo
std::vector<std::int16_t> decodeImaAdpcm(const unsigned char* bytes, std::size_t size,
                                         int channels, std::size_t blockSize)
{
    static const int kIndexSteps[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
    static const int kSteps[89] = {
        7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60,
        66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371,
        408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707,
        1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132,
        7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
        27086, 29794, 32767,
    };
    std::vector<std::int16_t> samples;
    std::size_t header = 4u * static_cast<std::size_t>(channels);
    for (std::size_t block = 0; block + header <= size; block += blockSize) {
        std::size_t length = std::min(blockSize, size - block);
        std::size_t groups = (length - header) / header;
        std::size_t first = samples.size();
        samples.resize(first + (1 + groups * 8) * static_cast<std::size_t>(channels));
        for (int channel = 0; channel < channels; ++channel) {
            const unsigned char* start = bytes + block + 4 * channel;
            int value = static_cast<std::int16_t>(start[0] | (start[1] << 8));
            int index = std::min<int>(start[2], 88);
            std::size_t out = first + static_cast<std::size_t>(channel);
            samples[out] = static_cast<std::int16_t>(value);
            for (std::size_t group = 0; group < groups; ++group) {
                const unsigned char* codes = start + header * (group + 1);
                for (int i = 0; i < 8; ++i) {
                    int code = (codes[i / 2] >> (i % 2 * 4)) & 15;
                    int step = kSteps[index];
                    int change = step >> 3;
                    if (code & 1)
                        change += step >> 2;
                    if (code & 2)
                        change += step >> 1;
                    if (code & 4)
                        change += step;
                    value = std::clamp(value + (code & 8 ? -change : change), -32768, 32767);
                    index = std::clamp(index + kIndexSteps[code & 7], 0, 88);
                    out += static_cast<std::size_t>(channels);
                    samples[out] = static_cast<std::int16_t>(value);
                }
            }
        }
    }
    return samples;
}

}

SoundPointer decodeWave(const void* data, std::size_t size)
{
    const unsigned char* bytes = static_cast<const unsigned char*>(data);
    auto little = [&](std::size_t at, int count) {
        std::uint32_t value = 0;
        for (int i = count - 1; i >= 0; --i)
            value = (value << 8) | bytes[at + i];
        return value;
    };
    if (size < 12 || std::memcmp(bytes, "RIFF", 4) != 0 || std::memcmp(bytes + 8, "WAVE", 4) != 0) {
        host::report("sound file", "%zu bytes that are not a RIFF WAVE file", size);
        return nullptr;
    }
    std::size_t end = std::min<std::size_t>(size, 8 + little(4, 4));
    int format = 0;
    int channels = 1;
    int rate = 22050;
    int bits = 16;
    std::size_t blockSize = 0;
    for (std::size_t at = 12; at + 8 <= end;) {
        std::size_t length = little(at + 4, 4);
        std::size_t body = at + 8;
        if (std::memcmp(bytes + at, "fmt ", 4) == 0 && length >= 16) {
            format = static_cast<int>(little(body, 2));
            channels = static_cast<int>(little(body + 2, 2));
            rate = static_cast<int>(little(body + 4, 4));
            blockSize = little(body + 12, 2);
            bits = static_cast<int>(little(body + 14, 2));
        } else if (std::memcmp(bytes + at, "data", 4) == 0) {
            bool pcm = format == 1 && (bits == 8 || bits == 16);
            bool adpcm = format == 17 && bits == 4
                && blockSize >= 4u * static_cast<std::size_t>(channels);
            if ((!pcm && !adpcm) || channels < 1 || channels > 2) {
                host::report("sound format", "WAVE format %d, %d bits, %d channels", format, bits,
                             channels);
                return nullptr;
            }
            length = std::min(length, end - body);
            auto sound = std::make_shared<Sound>();
            sound->rate = rate;
            sound->channels = channels;
            if (adpcm) {
                sound->samples = decodeImaAdpcm(bytes + body, length, channels, blockSize);
                return sound;
            }
            std::size_t count = length / (bits / 8);
            sound->samples.resize(count);
            for (std::size_t i = 0; i < count; ++i) {
                sound->samples[i] = bits == 8
                    ? static_cast<std::int16_t>((bytes[body + i] - 128) << 8)
                    : static_cast<std::int16_t>(little(body + 2 * i, 2));
            }
            return sound;
        }
        at = body + length + (length & 1);
    }
    host::report("sound file", "a WAVE file of %zu bytes without a data chunk", size);
    return nullptr;
}

}
