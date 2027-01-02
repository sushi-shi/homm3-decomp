// Sound.h over the platform's mixer (Audio.h). Samples are the WAV files
// of the sound archives in memory; music is the MP3 files of mp3\,
// decoded as they play. Volumes scale the amplitude. Miles ignores a null handle, and so
// does this, but it says so: only a status is asked for without one, by
// the game before its first music.
#include "Platform/Sound.h"

#include "Audio.h"
#include "Files.h"
#include "Host.h"
#include "Trace.h"

#include <cstdint>
#include <optional>
#include <string>

struct _SAMPLE {
    platform::audio::SoundPointer sound;
    platform::audio::VoiceId voice = 0;
    i32 loops = 1;
    i32 volume = 127;
    bool stopped = false;
    // For the log: which handle, and the file it plays.
    i32 slot = 0;
    u32 length = 0;
    u32 checksum = 0;
};

struct _STREAM {
    platform::audio::SoundPointer sound;
    platform::audio::VoiceId voice = 0;
    i32 loops = 1;
    i32 volume = 127;
    i32 position = 0;
};

struct platform::SoundOutput {
};

namespace platform {
namespace {

SoundOutput g_output;

float gain(i32 volume)
{
    return volume <= 0 ? 0.0f : volume >= 127 ? 1.0f : volume / 127.0f;
}

void traceSample(const char* what, Sample sample)
{
    if (sample->length)
        trace::event("%s %d %u-%08x", what, sample->slot, sample->length, sample->checksum);
}

bool present(const void* handle, const char* call)
{
    if (!handle)
        host::report("sound", "%s of no sound", call);
    return handle != nullptr;
}

}

void stopSoundSystem()
{
    audio::close();
}

void serviceSound()
{
    audio::service();
}

SoundDevice openSoundDevice()
{
    return audio::open() ? &g_output : nullptr;
}

Sample allocateSample(SoundDevice device)
{
    if (!present(device, "allocateSample"))
        return nullptr;
    static i32 slots = 0;
    Sample sample = new _SAMPLE;
    sample->slot = slots++;
    return sample;
}

void resetSample(Sample sample)
{
    if (!present(sample, "resetSample"))
        return;
    audio::stop(sample->voice);
    sample->voice = 0;
    sample->sound.reset();
    sample->loops = 1;
    sample->volume = 127;
    sample->stopped = false;
}

void setSampleFile(Sample sample, const void* wave)
{
    if (!present(sample, "setSampleFile"))
        return;
    audio::stop(sample->voice);
    sample->voice = 0;
    // The RIFF header gives the file's length.
    const u8* bytes = static_cast<const u8*>(wave);
    std::size_t size = 8 + (bytes[4] | (bytes[5] << 8) | (bytes[6] << 16)
                            | (static_cast<std::size_t>(bytes[7]) << 24));
    sample->sound = audio::decodeWave(wave, size);
    if (trace::on()) {
        sample->length = static_cast<u32>(size);
        sample->checksum = 2166136261u;
        for (std::size_t i = 0; i < size && i < 2048; ++i)
            sample->checksum = (sample->checksum ^ bytes[i]) * 16777619u;
    }
    if (!sample->sound)
        host::log("a sound effect of %zu bytes cannot be decoded and stays silent", size);
}

void setSampleLoops(Sample sample, i32 count)
{
    if (!present(sample, "setSampleLoops"))
        return;
    sample->loops = count;
}

void setSampleVolume(Sample sample, i32 volume)
{
    if (!present(sample, "setSampleVolume"))
        return;
    sample->volume = volume;
    audio::setVolume(sample->voice, gain(volume));
}

i32 sampleVolume(Sample sample)
{
    if (!present(sample, "sampleVolume"))
        return 0;
    return sample->volume;
}

void startSample(Sample sample)
{
    if (!present(sample, "startSample"))
        return;
    audio::stop(sample->voice);
    traceSample("sound", sample);
    sample->voice = audio::play(sample->sound, sample->loops, gain(sample->volume));
    sample->stopped = false;
}

void pauseSample(Sample sample)
{
    if (!present(sample, "pauseSample"))
        return;
    if (audio::active(sample->voice)) {
        audio::pause(sample->voice, true);
        sample->stopped = true;
    }
}

void resumeSample(Sample sample)
{
    if (!present(sample, "resumeSample"))
        return;
    audio::pause(sample->voice, false);
    sample->stopped = false;
}

void endSample(Sample sample)
{
    if (!present(sample, "endSample"))
        return;
    traceSample("sound-end", sample);
    audio::stop(sample->voice);
    sample->voice = 0;
    sample->stopped = false;
}

i32 sampleStatus(Sample sample)
{
    if (!sample)
        return 0;
    if (!audio::active(sample->voice))
        return soundDone;
    return sample->stopped ? soundPaused : soundPlaying;
}

Music openMusic(SoundDevice device, utf8::View gamePath)
{
    if (!present(device, "openMusic"))
        return nullptr;
    const std::optional<std::string> path = files::forReading(gamePath.c_str());
    if (!path) {
        host::report("music file", "%s is not in the installed game", gamePath.c_str());
        return nullptr;
    }
    std::int64_t before = trace::now();
    audio::SoundPointer sound = audio::openMp3(path->c_str());
    trace::event("music-open %d %s", static_cast<i32>(trace::now() - before), gamePath.c_str());
    if (!sound)
        return nullptr;
    Music music = new _STREAM;
    music->sound = sound;
    return music;
}

void closeMusic(Music music)
{
    if (!present(music, "closeMusic"))
        return;
    audio::stop(music->voice);
    delete music;
}

void serviceMusic(Music)
{
    audio::service();
}

void startMusic(Music music)
{
    if (!present(music, "startMusic"))
        return;
    audio::stop(music->voice);
    trace::event("music");
    music->voice = audio::play(music->sound, music->loops, gain(music->volume),
                               static_cast<std::size_t>(music->position));
}

void pauseMusic(Music music, bool paused)
{
    if (!present(music, "pauseMusic"))
        return;
    trace::event("music-pause %d", paused);
    audio::pause(music->voice, paused);
}

i32 musicStatus(Music music)
{
    if (!music)
        return 0;
    if (!audio::active(music->voice))
        return soundDone;
    return audio::paused(music->voice) ? soundPaused : soundPlaying;
}

void setMusicVolume(Music music, i32 volume)
{
    if (!present(music, "setMusicVolume"))
        return;
    trace::event("music-volume %d", volume);
    music->volume = volume;
    audio::setVolume(music->voice, gain(volume));
}

i32 musicVolume(Music music)
{
    if (!present(music, "musicVolume"))
        return 0;
    return music->volume;
}

void setMusicLoops(Music music, i32 count)
{
    if (!present(music, "setMusicLoops"))
        return;
    music->loops = count;
}

// Positions are frames of the decoded music; the game only hands back
// what it was given.
i32 musicPosition(Music music)
{
    if (!present(music, "musicPosition"))
        return 0;
    if (audio::active(music->voice))
        return static_cast<i32>(audio::position(music->voice));
    return music->position;
}

void setMusicPosition(Music music, i32 offset)
{
    if (!present(music, "setMusicPosition"))
        return;
    music->position = offset;
    if (audio::active(music->voice)) {
        bool paused = audio::paused(music->voice);
        startMusic(music);
        audio::pause(music->voice, paused);
    }
}

}
