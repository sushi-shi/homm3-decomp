// Temporary: the Miles Sound System calls of soundmgr.cpp over the
// platform's mixer (src/Platform/Audio.h). Samples are the WAV files of
// the sound archives in memory; streams are the MP3 files of mp3\.
// Volumes run from 0 to 127, as in Miles, and scale the amplitude. As
// in Miles, a null handle is ignored.
#define NOMINMAX
#include <windows.h>
#include <Mss.h>

#include "../Audio.h"
#include "../Files.h"
#include "../Host.h"

#include <cstring>
#include <string>

struct _SAMPLE {
    platform::audio::SoundPointer sound;
    platform::audio::VoiceId voice = 0;
    int loops = 1;
    S32 volume = 127;
    bool stopped = false;
};

struct _STREAM {
    platform::audio::SoundPointer sound;
    platform::audio::VoiceId voice = 0;
    int loops = 1;
    S32 volume = 127;
    S32 position = 0;
};

namespace {

DIG_DRIVER g_driver = { nullptr };

float gain(S32 volume)
{
    return volume <= 0 ? 0.0f : volume >= 127 ? 1.0f : volume / 127.0f;
}

}

S32 AIL_preference[N_PREFS];

S32 AIL_set_preference(U32 number, S32 value)
{
    S32 previous = AIL_preference[number];
    AIL_preference[number] = value;
    return previous;
}

S32 AIL_startup(void)
{
    return 1;
}

void AIL_shutdown(void)
{
    platform::audio::close();
}

HWND AIL_HWND(void)
{
    return nullptr;
}

void AIL_serve(void)
{
    platform::audio::service();
}

S32 AIL_waveOutOpen(HDIGDRIVER* driver, void*, S32, LPWAVEFORMAT)
{
    if (!platform::audio::open()) {
        *driver = nullptr;
        return -1;
    }
    *driver = &g_driver;
    return 0;
}

void AIL_waveOutClose(HDIGDRIVER)
{
}

void AIL_digital_configuration(HDIGDRIVER, S32* rate, S32* format, char* string)
{
    if (rate)
        *rate = 44100;
    if (format)
        *format = 3;
    if (string)
        std::strcat(string, "SDL3 audio");
}

HSAMPLE AIL_allocate_sample_handle(HDIGDRIVER driver)
{
    return driver ? new _SAMPLE : nullptr;
}

void AIL_init_sample(HSAMPLE sample)
{
    if (!sample)
        return;
    platform::audio::stop(sample->voice);
    sample->voice = 0;
    sample->sound.reset();
    sample->loops = 1;
    sample->volume = 127;
    sample->stopped = false;
}

S32 AIL_set_sample_file(HSAMPLE sample, const void* fileImage, S32)
{
    platform::audio::stop(sample->voice);
    sample->voice = 0;
    // The RIFF header gives the file's length.
    const unsigned char* bytes = static_cast<const unsigned char*>(fileImage);
    std::size_t size = 8 + (bytes[4] | (bytes[5] << 8) | (bytes[6] << 16)
                            | (static_cast<std::size_t>(bytes[7]) << 24));
    sample->sound = platform::audio::decodeWave(fileImage, size);
    return sample->sound ? 1 : 0;
}

void AIL_set_sample_loop_count(HSAMPLE sample, S32 count)
{
    if (!sample)
        return;
    sample->loops = count;
}

void AIL_set_sample_volume(HSAMPLE sample, S32 volume)
{
    if (!sample)
        return;
    sample->volume = volume;
    platform::audio::setVolume(sample->voice, gain(volume));
}

S32 AIL_sample_volume(HSAMPLE sample)
{
    if (!sample)
        return 0;
    return sample->volume;
}

void AIL_start_sample(HSAMPLE sample)
{
    if (!sample)
        return;
    platform::audio::stop(sample->voice);
    sample->voice = platform::audio::play(sample->sound, sample->loops, gain(sample->volume));
    sample->stopped = false;
}

void AIL_stop_sample(HSAMPLE sample)
{
    if (!sample)
        return;
    if (platform::audio::active(sample->voice)) {
        platform::audio::pause(sample->voice, true);
        sample->stopped = true;
    }
}

void AIL_resume_sample(HSAMPLE sample)
{
    if (!sample)
        return;
    platform::audio::pause(sample->voice, false);
    sample->stopped = false;
}

void AIL_end_sample(HSAMPLE sample)
{
    if (!sample)
        return;
    platform::audio::stop(sample->voice);
    sample->voice = 0;
    sample->stopped = false;
}

U32 AIL_sample_status(HSAMPLE sample)
{
    if (!sample)
        return SMP_FREE;
    if (!platform::audio::active(sample->voice))
        return SMP_DONE;
    return sample->stopped ? SMP_STOPPED : SMP_PLAYING;
}

HSTREAM AIL_open_stream(HDIGDRIVER driver, char* filename, S32)
{
    if (!driver)
        return nullptr;
    std::string path = platform::files::forReading(filename);
    if (path.empty()) {
        platform::host::report("music file", "%s is not in the installed game", filename);
        return nullptr;
    }
    platform::audio::SoundPointer sound = platform::audio::decodeFile(path.c_str());
    if (!sound)
        return nullptr;
    HSTREAM stream = new _STREAM;
    stream->sound = sound;
    return stream;
}

void AIL_close_stream(HSTREAM stream)
{
    if (!stream)
        return;
    platform::audio::stop(stream->voice);
    delete stream;
}

S32 AIL_service_stream(HSTREAM, S32)
{
    platform::audio::service();
    return 0;
}

void AIL_start_stream(HSTREAM stream)
{
    if (!stream)
        return;
    platform::audio::stop(stream->voice);
    stream->voice = platform::audio::play(stream->sound, stream->loops, gain(stream->volume),
                                          static_cast<std::size_t>(stream->position));
}

void AIL_pause_stream(HSTREAM stream, S32 onoff)
{
    if (!stream)
        return;
    platform::audio::pause(stream->voice, onoff != 0);
}

S32 AIL_stream_status(HSTREAM stream)
{
    if (!stream)
        return 0;
    if (!platform::audio::active(stream->voice))
        return SMP_DONE;
    return platform::audio::paused(stream->voice) ? SMP_STOPPED : SMP_PLAYING;
}

void AIL_set_stream_volume(HSTREAM stream, S32 volume)
{
    if (!stream)
        return;
    stream->volume = volume;
    platform::audio::setVolume(stream->voice, gain(volume));
}

S32 AIL_stream_volume(HSTREAM stream)
{
    if (!stream)
        return 0;
    return stream->volume;
}

void AIL_set_stream_loop_count(HSTREAM stream, S32 count)
{
    if (!stream)
        return;
    stream->loops = count;
}

// Positions are frames of the decoded music; the game only hands back
// what it was given.
S32 AIL_stream_position(HSTREAM stream)
{
    if (!stream)
        return 0;
    if (platform::audio::active(stream->voice))
        return static_cast<S32>(platform::audio::position(stream->voice));
    return stream->position;
}

void AIL_set_stream_position(HSTREAM stream, S32 offset)
{
    if (!stream)
        return;
    stream->position = offset;
    if (platform::audio::active(stream->voice)) {
        bool paused = platform::audio::paused(stream->voice);
        AIL_start_stream(stream);
        platform::audio::pause(stream->voice, paused);
    }
}
