// Temporary: RAD's Smacker and Bink calls over the platform's movies. The
// game hands both an archive handle positioned at the movie. Frames are
// due at the movie's rate on the game's clock; a late frame is shown late
// rather than skipped, as Smacker does without a sound track to follow.
#define NOMINMAX
#include <windows.h>
#include <SMACK.H>
#include <bink.h>

#include "Kernel.h"

#include "../Audio.h"
#include "../Host.h"
#include "../Movie.h"

#include <cstring>
#include <map>
#include <memory>

namespace {

std::uint64_t nowMicroseconds()
{
    return static_cast<std::uint64_t>(platform::host::ticks()) * 1000;
}

// When the movie falls this far behind, its schedule starts again from now.
const std::uint64_t kResync = 1000000;

struct Clock {
    std::uint64_t start = 0;
    std::uint64_t due = 0;
    std::uint64_t pausedAt = 0;
    bool paused = false;
    std::uint32_t frame = 100000;

    void begin(std::uint32_t frameMicroseconds)
    {
        frame = frameMicroseconds;
        start = due = nowMicroseconds();
    }
    bool early() const { return paused || nowMicroseconds() < due; }
    void advance()
    {
        due += frame;
        std::uint64_t now = nowMicroseconds();
        if (now > due + kResync)
            due = now;
    }
    void pause(bool on)
    {
        if (on && !paused)
            pausedAt = nowMicroseconds();
        if (!on && paused)
            due += nowMicroseconds() - pausedAt;
        paused = on;
    }
};

struct SmackerState {
    std::unique_ptr<platform::movie::Movie> movie;
    Clock clock;
    platform::audio::SoundPointer sound;
    platform::audio::VoiceId voice = 0;
    float volume = 1;
    void* buffer = nullptr;
    u32 pitch = 0;
    u32 height = 0;
    bool rectPending = false;
};

std::map<Smack*, std::unique_ptr<SmackerState>> g_smackers;

SmackerState* stateOf(Smack* smk)
{
    std::map<Smack*, std::unique_ptr<SmackerState>>::iterator found = g_smackers.find(smk);
    return found == g_smackers.end() ? nullptr : found->second.get();
}

struct BinkState {
    std::unique_ptr<platform::movie::Movie> movie;
    Clock clock;
    platform::audio::SoundPointer sound;
    platform::audio::VoiceId voice = 0;
    u32 played = 0;
};

BinkState* stateOf(HBINK bnk)
{
    return bnk ? static_cast<BinkState*>(bnk->m_decoder) : nullptr;
}

// The movie's sound, decoded whole, as a sound of the platform's mixer.
platform::audio::SoundPointer movieSound(platform::movie::Movie& movie)
{
    const platform::movie::Audio& audio = movie.audio();
    if (audio.samples.empty())
        return nullptr;
    auto sound = std::make_shared<platform::audio::Sound>();
    sound->rate = audio.rate;
    sound->channels = audio.channels;
    sound->samples = audio.samples;
    return sound;
}

std::unique_ptr<platform::movie::Movie> openMovie(const char* name, bool fileHandle,
                                                  platform::movie::Format format)
{
    if (!fileHandle) {
        platform::host::report("movie", "%s by name; the game opens movies in its archives", name);
        return nullptr;
    }
    int descriptor = shim::fileDescriptor(const_cast<char*>(name));
    if (descriptor < 0) {
        platform::host::report("movie", "its archive is not open");
        return nullptr;
    }
    return platform::movie::open(descriptor, format);
}

}

Smack* SmackOpen(const char* name, u32 flags, u32)
{
    std::unique_ptr<platform::movie::Movie> movie =
        openMovie(name, (flags & SMACKFILEHANDLE) != 0, platform::movie::Format::Smacker);
    if (!movie)
        return nullptr;
    const platform::movie::Info& info = movie->info();
    Smack* smk = new Smack;
    std::memset(smk, 0, sizeof(*smk));
    smk->Version = 2;
    smk->Width = static_cast<u32>(info.width);
    smk->Height = static_cast<u32>(info.height);
    smk->Frames = static_cast<u32>(info.frames);
    smk->MSPerFrame = info.frameMicroseconds / 1000;
    smk->OpenFlags = flags;
    auto state = std::make_unique<SmackerState>();
    state->movie = std::move(movie);
    state->clock.begin(info.frameMicroseconds);
    if (flags & SMACKTRACKS) {
        state->sound = movieSound(*state->movie);
        state->voice = platform::audio::play(state->sound, 1, state->volume);
    }
    g_smackers[smk] = std::move(state);
    return smk;
}

void SmackClose(Smack* smk)
{
    if (SmackerState* state = stateOf(smk))
        platform::audio::stop(state->voice);
    g_smackers.erase(smk);
    delete smk;
}

void SmackToBuffer(Smack* smk, u32 left, u32 top, u32 pitch, u32 destheight, const void* buf, u32)
{
    SmackerState* state = stateOf(smk);
    if (!state)
        return;
    smk->LeftOfs = left;
    smk->TopOfs = top;
    state->buffer = const_cast<void*>(buf);
    state->pitch = pitch;
    state->height = destheight;
}

u32 SmackDoFrame(Smack* smk)
{
    SmackerState* state = stateOf(smk);
    if (!state || !state->movie->decode(static_cast<int>(smk->FrameNum)))
        return 0;
    if (state->buffer)
        state->movie->copyTo(static_cast<std::uint16_t*>(state->buffer), static_cast<int>(state->pitch),
                             static_cast<int>(state->pitch / 2), static_cast<int>(state->height),
                             static_cast<int>(smk->LeftOfs), static_cast<int>(smk->TopOfs));
    state->rectPending = true;
    return 0;
}

// The whole frame is one changed rectangle, in buffer coordinates.
u32 SmackToBufferRect(Smack* smk, u32)
{
    SmackerState* state = stateOf(smk);
    if (!state || !state->rectPending)
        return 0;
    state->rectPending = false;
    smk->LastRectx = static_cast<s32>(smk->LeftOfs);
    smk->LastRecty = static_cast<s32>(smk->TopOfs);
    smk->LastRectw = static_cast<s32>(smk->Width);
    smk->LastRecth = static_cast<s32>(smk->Height);
    return 1;
}

void SmackNextFrame(Smack* smk)
{
    SmackerState* state = stateOf(smk);
    if (!state)
        return;
    smk->FrameNum = smk->FrameNum + 1 < smk->Frames ? smk->FrameNum + 1 : 0;
    state->clock.advance();
    // A movie that loops starts its sound again with its first frame.
    if (smk->FrameNum == 0 && state->sound) {
        platform::audio::stop(state->voice);
        state->voice = platform::audio::play(state->sound, 1, state->volume);
    }
}

u32 SmackWait(Smack* smk)
{
    SmackerState* state = stateOf(smk);
    return state && state->clock.early() ? 1 : 0;
}

void SmackGoto(Smack* smk, u32 frame)
{
    if (frame < smk->Frames)
        smk->FrameNum = frame;
}

// Smacker's volume is 32768 at full.
void SmackVolumePan(Smack* smk, u32, u32 volume, u32)
{
    SmackerState* state = stateOf(smk);
    if (!state)
        return;
    state->volume = volume >= 32768 ? 1.0f : volume / 32768.0f;
    platform::audio::setVolume(state->voice, state->volume);
}

u32 SmackUseMMX(u32)
{
    return 0;
}

u8 SmackSoundUseMSS(void*)
{
    return 1;
}

HBINK BinkOpen(const char* name, u32 flags)
{
    std::unique_ptr<platform::movie::Movie> movie =
        openMovie(name, (flags & BINKFILEHANDLE) != 0, platform::movie::Format::Bink);
    if (!movie)
        return nullptr;
    const platform::movie::Info& info = movie->info();
    HBINK bnk = new BINK;
    std::memset(bnk, 0, sizeof(*bnk));
    bnk->Width = static_cast<u32>(info.width);
    bnk->Height = static_cast<u32>(info.height);
    bnk->Frames = static_cast<u32>(info.frames);
    bnk->FrameNum = 1;
    bnk->FrameRate = info.rateNumerator;
    bnk->FrameRateDiv = info.rateDenominator;
    bnk->OpenFlags = flags;
    BinkState* state = new BinkState;
    state->movie = std::move(movie);
    state->clock.begin(info.frameMicroseconds);
    state->sound = movieSound(*state->movie);
    state->voice = platform::audio::play(state->sound, 1, 1.0f);
    bnk->m_decoder = state;
    return bnk;
}

void BinkClose(HBINK bnk)
{
    if (BinkState* state = stateOf(bnk))
        platform::audio::stop(state->voice);
    delete stateOf(bnk);
    delete bnk;
}

s32 BinkDoFrame(HBINK bnk)
{
    BinkState* state = stateOf(bnk);
    if (!state || !state->movie->decode(static_cast<int>(bnk->FrameNum) - 1))
        return 0;
    ++state->played;
    return 0;
}

s32 BinkCopyToBuffer(HBINK bnk, void* dest, s32 destpitch, u32 destheight, u32 destx, u32 desty,
                     u32)
{
    BinkState* state = stateOf(bnk);
    if (!state)
        return 0;
    state->movie->copyTo(static_cast<std::uint16_t*>(dest), destpitch, destpitch / 2,
                         static_cast<int>(destheight), static_cast<int>(destx),
                         static_cast<int>(desty));
    return 0;
}

void BinkNextFrame(HBINK bnk)
{
    BinkState* state = stateOf(bnk);
    if (!state)
        return;
    bnk->FrameNum = bnk->FrameNum < bnk->Frames ? bnk->FrameNum + 1 : 1;
    state->clock.advance();
    if (bnk->FrameNum == 1 && state->sound) {
        platform::audio::stop(state->voice);
        state->voice = platform::audio::play(state->sound, 1, 1.0f);
    }
}

s32 BinkWait(HBINK bnk)
{
    BinkState* state = stateOf(bnk);
    return state && state->clock.early() ? 1 : 0;
}

s32 BinkPause(HBINK bnk, s32 pause)
{
    BinkState* state = stateOf(bnk);
    if (state) {
        state->clock.pause(pause != 0);
        platform::audio::pause(state->voice, pause != 0);
    }
    return pause;
}

void BinkGoto(HBINK bnk, u32 frame, s32)
{
    if (frame >= 1 && frame <= bnk->Frames)
        bnk->FrameNum = frame;
}

s32 BinkGetRects(HBINK bnk, u32)
{
    bnk->NumRects = 1;
    bnk->FrameRects[0].Left = 0;
    bnk->FrameRects[0].Top = 0;
    bnk->FrameRects[0].Width = static_cast<s32>(bnk->Width);
    bnk->FrameRects[0].Height = static_cast<s32>(bnk->Height);
    return 1;
}

// The playing time is measured on the game's clock; the decoder's own
// costs are reported as nothing, which the game's speed test reads as a
// machine fast enough for Bink.
void BinkGetSummary(HBINK bnk, BINKSUMMARY* summary)
{
    std::memset(summary, 0, sizeof(*summary));
    BinkState* state = stateOf(bnk);
    summary->Width = bnk->Width;
    summary->Height = bnk->Height;
    summary->FileFrameRate = bnk->FrameRate;
    summary->FileFrameRateDiv = bnk->FrameRateDiv;
    summary->FrameRate = bnk->FrameRate;
    summary->FrameRateDiv = bnk->FrameRateDiv;
    summary->TotalFrames = bnk->Frames;
    if (state) {
        summary->TotalTime = static_cast<u32>((nowMicroseconds() - state->clock.start) / 1000);
        summary->TotalPlayedFrames = state->played;
    }
}

s32 BinkDDSurfaceType(void*)
{
    return BINKSURFACE565;
}

s32 BinkSoundUseMiles(void*)
{
    return 1;
}
