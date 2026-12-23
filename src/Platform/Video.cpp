// Video.h over the FFmpeg movies (Movie.h) and the mixer (Audio.h). Frames
// are due at the movie's rate on the game's clock; a late frame is shown
// late rather than skipped, as Smacker does without a sound track to
// follow. A movie's sound plays as a voice of the mixer from the same
// moment.
#include "Platform/Video.h"

#include "Audio.h"
#include "Files.h"
#include "Host.h"
#include "Movie.h"
#include "Trace.h"

#include <cstdint>
#include <memory>

namespace platform {
namespace {

std::uint64_t nowMicroseconds()
{
    return static_cast<std::uint64_t>(host::ticks()) * 1000;
}

// When a silent movie falls this far behind, its schedule starts again from
// now. One with sound catches up, since the sound has gone on.
const std::uint64_t kResync = 1000000;

}

// What both kinds of clip are made of.
struct Clip {
    std::unique_ptr<movie::Movie> movie;
    int frame = 0;
    std::uint64_t opened = 0;
    std::uint64_t due = 0;
    std::uint64_t pausedAt = 0;
    bool paused = false;
    audio::SoundPointer sound;
    audio::VoiceId voice = 0;
    float volume = 1;

    explicit Clip(std::unique_ptr<movie::Movie> source)
        : movie(std::move(source)), opened(nowMicroseconds()), due(opened)
    {
    }
    ~Clip()
    {
        trace::event("movie-end");
        audio::stop(voice);
    }

    void startSound()
    {
        audio::stop(voice);
        voice = audio::play(sound, 1, volume);
    }
    void openSound()
    {
        std::int64_t before = trace::now();
#ifdef __EMSCRIPTEN__
        // The page's sound cannot wait for a piece of a file.
        const movie::Audio& decoded = movie->audio();
        if (!decoded.samples.empty()) {
            auto whole = std::make_shared<audio::Sound>();
            whole->rate = decoded.rate;
            whole->channels = decoded.channels;
            whole->samples = decoded.samples;
            sound = whole;
        }
        // The pictures start with the sound, not with its decoding.
        opened = due = nowMicroseconds();
#else
        sound = movie->sound();
#endif
        trace::event("movie-sound %d", static_cast<int>(trace::now() - before));
        if (sound)
            startSound();
    }
    // The picture stays at the frame before it, as in RAD's players.
    bool decode(int index)
    {
        trace::event("movie-frame %d", index);
        if (movie->decode(index))
            return true;
        host::report("movie", "frame %d of %d cannot be decoded", index, movie->info().frames);
        return false;
    }
    void goTo(int next, int first)
    {
        if (next >= first && next < first + movie->info().frames)
            frame = next;
        else
            host::report("movie", "one of %d frames has no frame %d", movie->info().frames, next);
    }
    bool early() const { return paused || nowMicroseconds() < due; }
    void advance(int next, int first)
    {
        frame = next;
        due += movie->info().frameMicroseconds;
        std::uint64_t now = nowMicroseconds();
        if (!sound && now > due + kResync)
            due = now;
        // A movie that loops starts its sound again with its first frame.
        if (frame == first && sound)
            startSound();
    }
    void pause(bool on)
    {
        if (on && !paused)
            pausedAt = nowMicroseconds();
        if (!on && paused)
            due += nowMicroseconds() - pausedAt;
        paused = on;
        audio::pause(voice, on);
    }
};

struct SmackerClip : Clip {
    using Clip::Clip;
    std::uint16_t* buffer = nullptr;
    int x = 0;
    int y = 0;
    int pitch = 0;
    int height = 0;
    bool rectPending = false;
    MovieRect rect = { 0, 0, 0, 0 };
};

struct BinkClip : Clip {
    using Clip::Clip;
};

namespace {

std::unique_ptr<movie::Movie> openMovie(FileHandle file, movie::Format format)
{
    int descriptor = files::descriptor(file);
    if (descriptor < 0) {
        host::report("movie", "one of an archive that is not open");
        return nullptr;
    }
    std::unique_ptr<movie::Movie> movie = movie::open(descriptor, format);
    if (movie)
        trace::event("movie %d %d %d %u", movie->info().width, movie->info().height,
                     movie->info().frames, static_cast<unsigned>(movie->info().frameMicroseconds));
    return movie;
}

}

SmackerMovie openSmacker(FileHandle file, unsigned long options)
{
    std::unique_ptr<movie::Movie> movie = openMovie(file, movie::Format::Smacker);
    if (!movie)
        return nullptr;
    SmackerMovie clip = new SmackerClip(std::move(movie));
    if (options & smackerSound)
        clip->openSound();
    return clip;
}

void closeMovie(SmackerMovie movie)
{
    delete movie;
}

unsigned movieWidth(SmackerMovie movie)
{
    return static_cast<unsigned>(movie->movie->info().width);
}

unsigned movieHeight(SmackerMovie movie)
{
    return static_cast<unsigned>(movie->movie->info().height);
}

unsigned movieFrames(SmackerMovie movie)
{
    return static_cast<unsigned>(movie->movie->info().frames);
}

unsigned movieFrame(SmackerMovie movie)
{
    return static_cast<unsigned>(movie->frame);
}

bool frameIsEarly(SmackerMovie movie)
{
    return movie->early();
}

void decodeFrame(SmackerMovie movie)
{
    if (!movie->decode(movie->frame))
        return;
    if (movie->buffer)
        movie->movie->copyTo(movie->buffer, movie->pitch, movie->pitch / 2, movie->height,
                             movie->x, movie->y);
    movie->rectPending = true;
}

void nextFrame(SmackerMovie movie)
{
    movie->advance(movie->frame + 1 < movie->movie->info().frames ? movie->frame + 1 : 0, 0);
}

// SmackGoto counts from 1, unlike SmackTag's FrameNum, and takes 0 for the
// first frame too (SMACKW32.DLL 0x10007280).
void goToFrame(SmackerMovie movie, int frame)
{
    movie->goTo(frame > 0 ? frame - 1 : 0, 0);
}

void setMovieVolume(SmackerMovie movie, int volume)
{
    movie->volume = volume >= 32768 ? 1.0f : volume / 32768.0f;
    audio::setVolume(movie->voice, movie->volume);
}

void setMovieBuffer(SmackerMovie movie, int x, int y, int pitch, int height, void* buffer,
                    unsigned long)
{
    movie->x = x;
    movie->y = y;
    movie->pitch = pitch;
    movie->height = height;
    movie->buffer = static_cast<std::uint16_t*>(buffer);
}

// The whole frame is one changed rectangle, in buffer coordinates.
bool nextChangedRect(SmackerMovie movie, unsigned long, MovieRect* rect)
{
    bool more = movie->rectPending;
    movie->rectPending = false;
    if (more)
        movie->rect = { movie->x, movie->y, movie->movie->info().width,
                        movie->movie->info().height };
    *rect = movie->rect;
    return more;
}

BinkMovie openBink(FileHandle file, unsigned long)
{
    std::unique_ptr<movie::Movie> movie = openMovie(file, movie::Format::Bink);
    if (!movie)
        return nullptr;
    BinkMovie clip = new BinkClip(std::move(movie));
    clip->frame = 1;
    clip->openSound();
    return clip;
}

void closeMovie(BinkMovie movie)
{
    delete movie;
}

unsigned movieWidth(BinkMovie movie)
{
    return static_cast<unsigned>(movie->movie->info().width);
}

unsigned movieHeight(BinkMovie movie)
{
    return static_cast<unsigned>(movie->movie->info().height);
}

unsigned movieFrames(BinkMovie movie)
{
    return static_cast<unsigned>(movie->movie->info().frames);
}

unsigned movieFrame(BinkMovie movie)
{
    return static_cast<unsigned>(movie->frame);
}

bool frameIsEarly(BinkMovie movie)
{
    return movie->early();
}

void decodeFrame(BinkMovie movie)
{
    movie->decode(movie->frame - 1);
}

void nextFrame(BinkMovie movie)
{
    movie->advance(movie->frame < movie->movie->info().frames ? movie->frame + 1 : 1, 1);
}

void goToFrame(BinkMovie movie, int frame)
{
    movie->goTo(frame, 1);
}

// The campaign window pauses its preview even when none could be opened,
// which openBink has reported; Bink ignores a null movie too.
void pauseMovie(BinkMovie movie, bool paused)
{
    if (movie)
        movie->pause(paused);
}

void copyFrame(BinkMovie movie, void* buffer, int pitch, int height, int)
{
    movie->movie->copyTo(static_cast<std::uint16_t*>(buffer), pitch, pitch / 2, height, 0, 0);
}

int changedRects(BinkMovie, int)
{
    return 1;
}

MovieRect changedRect(BinkMovie movie, int)
{
    return { 0, 0, movie->movie->info().width, movie->movie->info().height };
}

// The playing time is measured on the game's clock; the decoder's own
// costs are reported as nothing, which the game's speed test reads as a
// machine fast enough for Bink.
void summarize(BinkMovie movie, MovieSummary* summary)
{
    *summary = MovieSummary();
    summary->TotalTime = static_cast<unsigned>((nowMicroseconds() - movie->opened) / 1000);
    summary->TotalFrames = movieFrames(movie);
    summary->FrameRate = movie->movie->info().rateNumerator;
}

}
