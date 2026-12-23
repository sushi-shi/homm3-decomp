#ifndef HOMM3_PLATFORM_VIDEO_H
#define HOMM3_PLATFORM_VIDEO_H

// The game's movies, Smacker and Bink clips inside its .vid archives. A
// clip is opened at the current position of an archive's handle
// (OpenFile.h), and its frames are due at the clip's rate. smackmgr.cpp
// and binkmanager.cpp keep the two players' separate ways. Smacker counts
// frames from 0, though goToFrame takes them from 1, and decodes into a
// buffer set beforehand; Bink counts from 1 and copies the decoded frame.
// On Windows each function is the original RAD call or field, unsigned as
// RAD has them, inline here; elsewhere FFmpeg decodes them
// (src/Platform/Video.cpp).
#include "Platform/OpenFile.h"

#ifdef _WIN32
#include <SMACK.H>
#include <bink.h>
#endif
// After RAD's headers, whose macros have the names of these types.
#include "fixed_ints.h"

namespace platform {

struct MovieRect {
    i32 left;
    i32 top;
    i32 width;
    i32 height;
};

#ifdef _WIN32

typedef Smack* SmackerMovie;
typedef HBINK BinkMovie;
// Times in milliseconds, and FrameRate frames a second.
typedef BINKSUMMARY MovieSummary;

enum { smackerSound = SMACKTRACKS, smackerPreload = SMACKPRELOADALL, binkNoSkip = BINKNOSKIP };

inline void prepareSmacker() { SmackUseMMX(1); }

// The pixels of the game's buffers: 5:6:5 or 5:5:5.
inline u32 smackerFormat(bool sixGreenBits)
{
    return sixGreenBits ? SMACKBUFFER565 : SMACKBUFFER555;
}

inline i32 binkFormat(void* surface) { return BinkDDSurfaceType(surface); }

// Null if the clip cannot be played. options: smackerSound, smackerPreload.
inline SmackerMovie openSmacker(FileHandle file, u32 options)
{
    return SmackOpen(static_cast<const char*>(file),
        options | SMACKFILEHANDLE | SMACKLOADEXTRA | SMACKNEEDVOLUME, SMACKAUTOEXTRA);
}

inline void closeMovie(SmackerMovie movie) { SmackClose(movie); }
inline u32 movieWidth(SmackerMovie movie) { return movie->Width; }
inline u32 movieHeight(SmackerMovie movie) { return movie->Height; }
inline u32 movieFrames(SmackerMovie movie) { return movie->Frames; }
inline u32 movieFrame(SmackerMovie movie) { return movie->FrameNum; }
inline bool frameIsEarly(SmackerMovie movie) { return SmackWait(movie) != 0; }
inline void decodeFrame(SmackerMovie movie) { SmackDoFrame(movie); }
inline void nextFrame(SmackerMovie movie) { SmackNextFrame(movie); }
// Both kinds count this frame from 1.
inline void goToFrame(SmackerMovie movie, i32 frame) { SmackGoto(movie, frame); }

// 32768 is the full volume.
inline void setMovieVolume(SmackerMovie movie, i32 volume)
{
    SmackVolumePan(movie, SMACKTRACKS, volume, 0x8000);
}

inline void setMovieBuffer(SmackerMovie movie, i32 x, i32 y, i32 pitch, i32 height, void* buffer,
                           u32 format)
{
    SmackToBuffer(movie, x, y, pitch, height, buffer, format);
}

// The next rectangle of the buffer that the last frame changed; false,
// with rect the last one again, when there are no more.
inline bool nextChangedRect(SmackerMovie movie, u32 format, MovieRect* rect)
{
    bool more = SmackToBufferRect(movie, format) != 0;
    rect->left = movie->LastRectx;
    rect->top = movie->LastRecty;
    rect->width = movie->LastRectw;
    rect->height = movie->LastRecth;
    return more;
}

// options: binkNoSkip.
inline BinkMovie openBink(FileHandle file, u32 options)
{
    return BinkOpen(static_cast<const char*>(file), options | BINKFILEHANDLE);
}

inline void closeMovie(BinkMovie movie) { BinkClose(movie); }
inline u32 movieWidth(BinkMovie movie) { return movie->Width; }
inline u32 movieHeight(BinkMovie movie) { return movie->Height; }
inline u32 movieFrames(BinkMovie movie) { return movie->Frames; }
inline u32 movieFrame(BinkMovie movie) { return movie->FrameNum; }
inline bool frameIsEarly(BinkMovie movie) { return BinkWait(movie) != 0; }
inline void decodeFrame(BinkMovie movie) { BinkDoFrame(movie); }
inline void nextFrame(BinkMovie movie) { BinkNextFrame(movie); }
inline void goToFrame(BinkMovie movie, i32 frame) { BinkGoto(movie, frame, 1); }
inline void pauseMovie(BinkMovie movie, bool paused) { BinkPause(movie, paused); }

inline void copyFrame(BinkMovie movie, void* buffer, i32 pitch, i32 height, i32 format)
{
    BinkCopyToBuffer(movie, buffer, pitch, height, 0, 0, format);
}

// How many rectangles of the movie the last frame changed.
inline i32 changedRects(BinkMovie movie, i32 format)
{
    BinkGetRects(movie, format);
    return movie->NumRects;
}

inline MovieRect changedRect(BinkMovie movie, i32 index)
{
    MovieRect rect;
    rect.left = movie->FrameRects[index].Left;
    rect.top = movie->FrameRects[index].Top;
    rect.width = movie->FrameRects[index].Width;
    rect.height = movie->FrameRects[index].Height;
    return rect;
}

inline void summarize(BinkMovie movie, MovieSummary* summary) { BinkGetSummary(movie, summary); }

#else

struct SmackerClip;
struct BinkClip;
typedef SmackerClip* SmackerMovie;
typedef BinkClip* BinkMovie;

struct MovieSummary {
    u32 TotalTime;
    u32 TotalFrames;
    u32 FrameRate;
    u32 TotalBlitTime;
    u32 TotalReadTime;
    u32 TotalDecompTime;
};

enum { smackerSound = 1, smackerPreload = 2, binkNoSkip = 1 };

// The port's screen has 5:6:5 pixels only.
inline void prepareSmacker() {}
inline u32 smackerFormat(bool) { return 0; }
inline i32 binkFormat(void*) { return 0; }

SmackerMovie openSmacker(FileHandle file, u32 options);
void closeMovie(SmackerMovie movie);
u32 movieWidth(SmackerMovie movie);
u32 movieHeight(SmackerMovie movie);
u32 movieFrames(SmackerMovie movie);
u32 movieFrame(SmackerMovie movie);
bool frameIsEarly(SmackerMovie movie);
void decodeFrame(SmackerMovie movie);
void nextFrame(SmackerMovie movie);
void goToFrame(SmackerMovie movie, i32 frame);
void setMovieVolume(SmackerMovie movie, i32 volume);
void setMovieBuffer(SmackerMovie movie, i32 x, i32 y, i32 pitch, i32 height, void* buffer,
                    u32 format);
bool nextChangedRect(SmackerMovie movie, u32 format, MovieRect* rect);

BinkMovie openBink(FileHandle file, u32 options);
void closeMovie(BinkMovie movie);
u32 movieWidth(BinkMovie movie);
u32 movieHeight(BinkMovie movie);
u32 movieFrames(BinkMovie movie);
u32 movieFrame(BinkMovie movie);
bool frameIsEarly(BinkMovie movie);
void decodeFrame(BinkMovie movie);
void nextFrame(BinkMovie movie);
void goToFrame(BinkMovie movie, i32 frame);
void pauseMovie(BinkMovie movie, bool paused);
void copyFrame(BinkMovie movie, void* buffer, i32 pitch, i32 height, i32 format);
i32 changedRects(BinkMovie movie, i32 format);
MovieRect changedRect(BinkMovie movie, i32 index);
void summarize(BinkMovie movie, MovieSummary* summary);

#endif

}

#endif
