// The game's Smacker and Bink movies, decoded by FFmpeg. C++17, platform
// only. A movie is read from an open file at its current position, which
// is how the game hands over an entry of its .vid archives.
#ifndef HOMM3_PLATFORM_MOVIE_H
#define HOMM3_PLATFORM_MOVIE_H

#include "Audio.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace platform::movie {

enum class Format { Smacker, Bink };

struct Info {
    int width = 0;
    int height = 0;
    // Without Smacker's ring frame, which repeats the first one.
    int frames = 0;
    // Frame duration in microseconds.
    std::uint32_t frameMicroseconds = 100000;
    // Frames per second as the file states it.
    std::uint32_t rateNumerator = 10;
    std::uint32_t rateDenominator = 1;
};

// Interleaved signed 16-bit samples of the movie's first audio track.
struct Audio {
    int rate = 22050;
    int channels = 1;
    std::vector<std::int16_t> samples;
};

class Movie {
public:
    virtual ~Movie() = default;
    virtual const Info& info() const = 0;
    // Decodes frame index (from 0). Going back starts again from the
    // beginning; false when the frame cannot be decoded.
    virtual bool decode(int index) = 0;
    // Writes the decoded frame as 5:6:5 RGB at x, y of a destination of
    // the given pitch and height, clipped to it.
    virtual void copyTo(std::uint16_t* destination, int pitchBytes, int width, int height, int x,
                        int y) const = 0;
    // The audio of the whole movie, decoded once.
    virtual const Audio& audio() = 0;
    // The same, decoded as it plays, from a descriptor of its own; null for
    // a movie without sound. It counts silence after its end as sound.
    virtual audio::SoundPointer sound() = 0;
};

// Opens the movie that starts at the current position of descriptor. The
// descriptor stays the caller's.
std::unique_ptr<Movie> open(int descriptor, Format format);

}

#endif
