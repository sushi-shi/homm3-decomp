#ifndef HOMM3_PLATFORM_VIDEO_H
#define HOMM3_PLATFORM_VIDEO_H

#include "fixed_ints.h"
#include "PlatformTypes.h"
#include "Platform/OpenFile.h"
#include "Platform/Surface.h"

// The game's movies, Smacker and Bink clips inside its .vid archives. A
// clip is opened at the current position of an archive's handle
// (OpenFile.h), and its frames are due at the clip's rate. smackmgr.cpp
// and binkmanager.cpp keep the two players' separate ways. Smacker counts
// frames from 0, though goToFrame takes them from 1, and decodes into a
// buffer set beforehand; Bink counts from 1 and copies the decoded frame.
// On Windows RAD's libraries play them, elsewhere FFmpeg.
namespace platform {

struct MovieRect {
    i32 left;
    i32 top;
    i32 width;
    i32 height;
};

struct SmackerClip;
struct BinkClip;
typedef SmackerClip* SmackerMovie;
typedef BinkClip* BinkMovie;

// Times in milliseconds, and FrameRate frames a second.
struct MovieSummary {
    u32 TotalTime;
    u32 TotalFrames;
    u32 FrameRate;
    u32 TotalBlitTime;
    u32 TotalReadTime;
    u32 TotalDecompTime;
};

enum { smackerSound = 1, smackerPreload = 2, binkNoSkip = 1 };

void PLATFORM_CALL prepareSmacker();
// The pixels of the game's buffers, 5:6:5 or 5:5:5, and of a surface, in
// the players' own numbers.
u32 PLATFORM_CALL smackerFormat(bool sixGreenBits);
i32 PLATFORM_CALL binkFormat(Surface surface);

// Null if the clip cannot be played. options: smackerSound, smackerPreload.
SmackerMovie PLATFORM_CALL openSmacker(FileHandle file, u32 options);
void PLATFORM_CALL closeMovie(SmackerMovie movie);
u32 PLATFORM_CALL movieWidth(SmackerMovie movie);
u32 PLATFORM_CALL movieHeight(SmackerMovie movie);
u32 PLATFORM_CALL movieFrames(SmackerMovie movie);
u32 PLATFORM_CALL movieFrame(SmackerMovie movie);
bool PLATFORM_CALL frameIsEarly(SmackerMovie movie);
void PLATFORM_CALL decodeFrame(SmackerMovie movie);
void PLATFORM_CALL nextFrame(SmackerMovie movie);
// Both kinds count this frame from 1.
void PLATFORM_CALL goToFrame(SmackerMovie movie, i32 frame);
// 32768 is the full volume.
void PLATFORM_CALL setMovieVolume(SmackerMovie movie, i32 volume);
void PLATFORM_CALL setMovieBuffer(SmackerMovie movie, i32 x, i32 y, i32 pitch, i32 height,
                                  void* buffer, u32 format);
// The next rectangle of the buffer that the last frame changed; false,
// with rect the last one again, when there are no more.
bool PLATFORM_CALL nextChangedRect(SmackerMovie movie, u32 format, MovieRect* rect);

// options: binkNoSkip.
BinkMovie PLATFORM_CALL openBink(FileHandle file, u32 options);
void PLATFORM_CALL closeMovie(BinkMovie movie);
u32 PLATFORM_CALL movieWidth(BinkMovie movie);
u32 PLATFORM_CALL movieHeight(BinkMovie movie);
u32 PLATFORM_CALL movieFrames(BinkMovie movie);
u32 PLATFORM_CALL movieFrame(BinkMovie movie);
bool PLATFORM_CALL frameIsEarly(BinkMovie movie);
void PLATFORM_CALL decodeFrame(BinkMovie movie);
void PLATFORM_CALL nextFrame(BinkMovie movie);
void PLATFORM_CALL goToFrame(BinkMovie movie, i32 frame);
void PLATFORM_CALL pauseMovie(BinkMovie movie, bool paused);
void PLATFORM_CALL copyFrame(BinkMovie movie, void* buffer, i32 pitch, i32 height, i32 format);
// How many rectangles of the movie the last frame changed.
i32 PLATFORM_CALL changedRects(BinkMovie movie, i32 format);
MovieRect PLATFORM_CALL changedRect(BinkMovie movie, i32 index);
void PLATFORM_CALL summarize(BinkMovie movie, MovieSummary* summary);

}

#endif
