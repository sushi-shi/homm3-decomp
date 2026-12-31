// The game's Smacker and Bink movies, decoded by FFmpeg. C++17, platform
// only. A movie is read from an open file at its current position, which
// is how the game hands over an entry of its .vid archives.
#ifndef HOMM3_PLATFORM_MOVIE_H
#define HOMM3_PLATFORM_MOVIE_H

#include "fixed_ints.h"
#include "Audio.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace platform::movie {

enum class Format { Smacker, Bink };

struct Info {
    i32 width = 0;
    i32 height = 0;
    // Without Smacker's ring frame, which repeats the first one.
    i32 frames = 0;
    // Frame duration in microseconds.
    std::uint32_t frameMicroseconds = 100000;
    // Frames per second as the file states it.
    std::uint32_t rateNumerator = 10;
    std::uint32_t rateDenominator = 1;
};

// Interleaved signed 16-bit samples of the movie's first audio track.
struct Audio {
    i32 rate = 22050;
    i32 channels = 1;
    std::vector<std::int16_t> samples;
};

class Movie {
public:
    virtual ~Movie() = default;
    virtual const Info& info() const = 0;
    // Decodes frame index (from 0). Going back starts again from the
    // beginning; false when the frame cannot be decoded.
    virtual bool decode(i32 index) = 0;
    // Writes the decoded frame at x, y of a destination of the given pitch
    // and height, clipped to it. A pixel is 16 bits, 5:6:5 RGB, or with
    // trueColor 32 bits, 0xffRRGGBB.
    virtual void copyTo(void* destination, bool trueColor, i32 pitchBytes, i32 width, i32 height,
                        i32 x, i32 y) const = 0;
    // The audio of the whole movie, decoded once.
    virtual const Audio& audio() = 0;
    // The same, decoded as it plays, from a descriptor of its own; null for
    // a movie without sound. It counts silence after its end as sound.
    virtual audio::SoundPointer sound() = 0;
};

// Opens the movie that starts at the current position of descriptor. The
// descriptor stays the caller's.
std::unique_ptr<Movie> open(i32 descriptor, Format format);

}

#endif
