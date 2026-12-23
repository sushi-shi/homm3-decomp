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

namespace platform {

struct MovieRect {
    long left;
    long top;
    long width;
    long height;
};

#ifdef _WIN32

typedef Smack* SmackerMovie;
typedef HBINK BinkMovie;
// Times in milliseconds, and FrameRate frames a second.
typedef BINKSUMMARY MovieSummary;

enum { smackerSound = SMACKTRACKS, smackerPreload = SMACKPRELOADALL, binkNoSkip = BINKNOSKIP };

inline void prepareSmacker() { SmackUseMMX(1); }

// The pixels of the game's buffers: 5:6:5 or 5:5:5.
inline unsigned long smackerFormat(bool sixGreenBits)
{
    return sixGreenBits ? SMACKBUFFER565 : SMACKBUFFER555;
}

inline int binkFormat(void* surface) { return BinkDDSurfaceType(surface); }

// Null if the clip cannot be played. options: smackerSound, smackerPreload.
inline SmackerMovie openSmacker(FileHandle file, unsigned long options)
{
    return SmackOpen(static_cast<const char*>(file),
        options | SMACKFILEHANDLE | SMACKLOADEXTRA | SMACKNEEDVOLUME, SMACKAUTOEXTRA);
}

inline void closeMovie(SmackerMovie movie) { SmackClose(movie); }
inline unsigned movieWidth(SmackerMovie movie) { return movie->Width; }
inline unsigned movieHeight(SmackerMovie movie) { return movie->Height; }
inline unsigned movieFrames(SmackerMovie movie) { return movie->Frames; }
inline unsigned movieFrame(SmackerMovie movie) { return movie->FrameNum; }
inline bool frameIsEarly(SmackerMovie movie) { return SmackWait(movie) != 0; }
inline void decodeFrame(SmackerMovie movie) { SmackDoFrame(movie); }
inline void nextFrame(SmackerMovie movie) { SmackNextFrame(movie); }
// Both kinds count this frame from 1.
inline void goToFrame(SmackerMovie movie, int frame) { SmackGoto(movie, frame); }

// 32768 is the full volume.
inline void setMovieVolume(SmackerMovie movie, int volume)
{
    SmackVolumePan(movie, SMACKTRACKS, volume, 0x8000);
}

inline void setMovieBuffer(SmackerMovie movie, int x, int y, int pitch, int height, void* buffer,
                           unsigned long format)
{
    SmackToBuffer(movie, x, y, pitch, height, buffer, format);
}

// The next rectangle of the buffer that the last frame changed; false,
// with rect the last one again, when there are no more.
inline bool nextChangedRect(SmackerMovie movie, unsigned long format, MovieRect* rect)
{
    bool more = SmackToBufferRect(movie, format) != 0;
    rect->left = movie->LastRectx;
    rect->top = movie->LastRecty;
    rect->width = movie->LastRectw;
    rect->height = movie->LastRecth;
    return more;
}

// options: binkNoSkip.
inline BinkMovie openBink(FileHandle file, unsigned long options)
{
    return BinkOpen(static_cast<const char*>(file), options | BINKFILEHANDLE);
}

inline void closeMovie(BinkMovie movie) { BinkClose(movie); }
inline unsigned movieWidth(BinkMovie movie) { return movie->Width; }
inline unsigned movieHeight(BinkMovie movie) { return movie->Height; }
inline unsigned movieFrames(BinkMovie movie) { return movie->Frames; }
inline unsigned movieFrame(BinkMovie movie) { return movie->FrameNum; }
inline bool frameIsEarly(BinkMovie movie) { return BinkWait(movie) != 0; }
inline void decodeFrame(BinkMovie movie) { BinkDoFrame(movie); }
inline void nextFrame(BinkMovie movie) { BinkNextFrame(movie); }
inline void goToFrame(BinkMovie movie, int frame) { BinkGoto(movie, frame, 1); }
inline void pauseMovie(BinkMovie movie, bool paused) { BinkPause(movie, paused); }

inline void copyFrame(BinkMovie movie, void* buffer, int pitch, int height, int format)
{
    BinkCopyToBuffer(movie, buffer, pitch, height, 0, 0, format);
}

// How many rectangles of the movie the last frame changed.
inline int changedRects(BinkMovie movie, int format)
{
    BinkGetRects(movie, format);
    return movie->NumRects;
}

inline MovieRect changedRect(BinkMovie movie, int index)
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
    unsigned TotalTime;
    unsigned TotalFrames;
    unsigned FrameRate;
    unsigned TotalBlitTime;
    unsigned TotalReadTime;
    unsigned TotalDecompTime;
};

enum { smackerSound = 1, smackerPreload = 2, binkNoSkip = 1 };

// The port's screen has 5:6:5 pixels only.
inline void prepareSmacker() {}
inline unsigned long smackerFormat(bool) { return 0; }
inline int binkFormat(void*) { return 0; }

SmackerMovie openSmacker(FileHandle file, unsigned long options);
void closeMovie(SmackerMovie movie);
unsigned movieWidth(SmackerMovie movie);
unsigned movieHeight(SmackerMovie movie);
unsigned movieFrames(SmackerMovie movie);
unsigned movieFrame(SmackerMovie movie);
bool frameIsEarly(SmackerMovie movie);
void decodeFrame(SmackerMovie movie);
void nextFrame(SmackerMovie movie);
void goToFrame(SmackerMovie movie, int frame);
void setMovieVolume(SmackerMovie movie, int volume);
void setMovieBuffer(SmackerMovie movie, int x, int y, int pitch, int height, void* buffer,
                    unsigned long format);
bool nextChangedRect(SmackerMovie movie, unsigned long format, MovieRect* rect);

BinkMovie openBink(FileHandle file, unsigned long options);
void closeMovie(BinkMovie movie);
unsigned movieWidth(BinkMovie movie);
unsigned movieHeight(BinkMovie movie);
unsigned movieFrames(BinkMovie movie);
unsigned movieFrame(BinkMovie movie);
bool frameIsEarly(BinkMovie movie);
void decodeFrame(BinkMovie movie);
void nextFrame(BinkMovie movie);
void goToFrame(BinkMovie movie, int frame);
void pauseMovie(BinkMovie movie, bool paused);
void copyFrame(BinkMovie movie, void* buffer, int pitch, int height, int format);
int changedRects(BinkMovie movie, int format);
MovieRect changedRect(BinkMovie movie, int index);
void summarize(BinkMovie movie, MovieSummary* summary);

#endif

}

#endif
