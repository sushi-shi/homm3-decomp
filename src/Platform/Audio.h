// The game's sound: voices mixed on the game's clock. C++17, platform
// only.
//
// A voice's progress is reckoned from the game's clock, not from what
// the host has played, so that the game, which waits for its sounds to
// end, does the same thing whether or not anyone listens, and a replay
// stays the same run. The host's audio device mixes the voices on its
// own, block by block, so that a sound is heard at once and goes on while
// the game is busy. With HOMM3_AUDIO_RENDER the mix goes to a WAV file
// instead, rendered up to the game's clock whenever the game services its
// sound or pumps its input.
#ifndef HOMM3_PLATFORM_AUDIO_H
#define HOMM3_PLATFORM_AUDIO_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "fixed_ints.h"

namespace platform::audio {

// Reads the frames of a sound that is decoded as it plays. Reading on is
// cheap; going elsewhere starts the decoder again a little before it.
class Reader {
public:
    virtual ~Reader() = default;
    // The samples of a frame below the sound's frames(), one per channel;
    // valid until the next call.
    virtual const std::int16_t* frame(std::size_t index) = 0;
};

// A sound's file in memory, whose frames are counted but not decoded.
class Encoded {
public:
    virtual ~Encoded() = default;
    virtual std::size_t frames() const = 0;
    virtual std::unique_ptr<Reader> reader() const = 0;
};

// Interleaved signed 16-bit frames, or a file that holds them.
struct Sound {
    i32 rate = 22050;
    i32 channels = 1;
    std::vector<std::int16_t> samples;
    std::shared_ptr<const Encoded> encoded;
    std::size_t frames() const
    {
        return encoded ? encoded->frames() : channels ? samples.size() / channels : 0;
    }
};

using SoundPointer = std::shared_ptr<const Sound>;
using VoiceId = std::uint32_t;

// Starts the output; false when the host has no audio device. Opening
// again returns the first answer.
bool open();
void close();

// Plays sound from frame start, loops times through (0: until stopped),
// at volume 0 to 1. Returns 0 if audio is not open.
VoiceId play(SoundPointer sound, i32 loops, float volume, std::size_t start = 0);
void stop(VoiceId voice);
void pause(VoiceId voice, bool paused);
void setVolume(VoiceId voice, float volume);
// Whether the voice still sounds on the game's clock, paused or not.
bool active(VoiceId voice);
bool paused(VoiceId voice);
// The frame the voice is at within its sound.
std::size_t position(VoiceId voice);

// Brings the voices, and a rendered file, up to the game's clock.
void service();

// A RIFF WAVE file in memory: PCM, 8 or 16 bits, or IMA ADPCM, which
// all the game's sounds are. Null, with a report, for anything else.
SoundPointer decodeWave(const void* data, std::size_t size);
// A file the host can decode, decoded whole, by host path.
SoundPointer decodeFile(const char* hostPath);
// The game's MP3 music, by host path: decoded as it plays, so that the
// game does not stand still while a track opens.
SoundPointer openMp3(const char* hostPath);

}

#endif
