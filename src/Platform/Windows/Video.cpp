// RAD's headers define macros with the names of our integer types, so they
// come first.
#include "PlatformTypes.h"
#include <SMACK.H>
#include <bink.h>

#include "Platform/Video.h"

#include "SurfaceState.h"

namespace platform {

namespace {

Smack* native(SmackerMovie movie)
{
    return reinterpret_cast<Smack*>(movie);
}

HBINK native(BinkMovie movie)
{
    return reinterpret_cast<HBINK>(movie);
}

}

void PLATFORM_CALL prepareSmacker()
{
    SmackUseMMX(1);
}

u32 PLATFORM_CALL smackerFormat(bool sixGreenBits)
{
    return sixGreenBits ? SMACKBUFFER565 : SMACKBUFFER555;
}

i32 PLATFORM_CALL binkFormat(Surface surface)
{
    return BinkDDSurfaceType(surface->directDraw);
}

SmackerMovie PLATFORM_CALL openSmacker(FileHandle file, u32 options)
{
    const u32 flags = SMACKFILEHANDLE | SMACKLOADEXTRA | SMACKNEEDVOLUME
        | (options & smackerSound ? SMACKTRACKS : 0)
        | (options & smackerPreload ? SMACKPRELOADALL : 0);
    return reinterpret_cast<SmackerMovie>(
        SmackOpen(static_cast<const char*>(file), flags, SMACKAUTOEXTRA));
}

void PLATFORM_CALL closeMovie(SmackerMovie movie)
{
    SmackClose(native(movie));
}

u32 PLATFORM_CALL movieWidth(SmackerMovie movie)
{
    return native(movie)->Width;
}

u32 PLATFORM_CALL movieHeight(SmackerMovie movie)
{
    return native(movie)->Height;
}

u32 PLATFORM_CALL movieFrames(SmackerMovie movie)
{
    return native(movie)->Frames;
}

u32 PLATFORM_CALL movieFrame(SmackerMovie movie)
{
    return native(movie)->FrameNum;
}

bool PLATFORM_CALL frameIsEarly(SmackerMovie movie)
{
    return SmackWait(native(movie)) != 0;
}

void PLATFORM_CALL decodeFrame(SmackerMovie movie)
{
    SmackDoFrame(native(movie));
}

void PLATFORM_CALL nextFrame(SmackerMovie movie)
{
    SmackNextFrame(native(movie));
}

void PLATFORM_CALL goToFrame(SmackerMovie movie, i32 frame)
{
    SmackGoto(native(movie), frame);
}

void PLATFORM_CALL setMovieVolume(SmackerMovie movie, i32 volume)
{
    SmackVolumePan(native(movie), SMACKTRACKS, volume, 0x8000);
}

void PLATFORM_CALL setMovieBuffer(SmackerMovie movie, i32 x, i32 y, i32 pitch, i32 height,
                                  void* buffer, u32 format)
{
    SmackToBuffer(native(movie), x, y, pitch, height, buffer, format);
}

bool PLATFORM_CALL nextChangedRect(SmackerMovie movie, u32 format, MovieRect* rect)
{
    const Smack* const clip = native(movie);
    const bool more = SmackToBufferRect(native(movie), format) != 0;
    rect->left = clip->LastRectx;
    rect->top = clip->LastRecty;
    rect->width = clip->LastRectw;
    rect->height = clip->LastRecth;
    return more;
}

BinkMovie PLATFORM_CALL openBink(FileHandle file, u32 options)
{
    const u32 flags = BINKFILEHANDLE | (options & binkNoSkip ? BINKNOSKIP : 0);
    return reinterpret_cast<BinkMovie>(BinkOpen(static_cast<const char*>(file), flags));
}

void PLATFORM_CALL closeMovie(BinkMovie movie)
{
    BinkClose(native(movie));
}

u32 PLATFORM_CALL movieWidth(BinkMovie movie)
{
    return native(movie)->Width;
}

u32 PLATFORM_CALL movieHeight(BinkMovie movie)
{
    return native(movie)->Height;
}

u32 PLATFORM_CALL movieFrames(BinkMovie movie)
{
    return native(movie)->Frames;
}

u32 PLATFORM_CALL movieFrame(BinkMovie movie)
{
    return native(movie)->FrameNum;
}

bool PLATFORM_CALL frameIsEarly(BinkMovie movie)
{
    return BinkWait(native(movie)) != 0;
}

void PLATFORM_CALL decodeFrame(BinkMovie movie)
{
    BinkDoFrame(native(movie));
}

void PLATFORM_CALL nextFrame(BinkMovie movie)
{
    BinkNextFrame(native(movie));
}

void PLATFORM_CALL goToFrame(BinkMovie movie, i32 frame)
{
    BinkGoto(native(movie), frame, 1);
}

void PLATFORM_CALL pauseMovie(BinkMovie movie, bool paused)
{
    BinkPause(native(movie), paused);
}

void PLATFORM_CALL copyFrame(BinkMovie movie, void* buffer, i32 pitch, i32 height, i32 format)
{
    BinkCopyToBuffer(native(movie), buffer, pitch, height, 0, 0, format);
}

i32 PLATFORM_CALL changedRects(BinkMovie movie, i32 format)
{
    BinkGetRects(native(movie), format);
    return native(movie)->NumRects;
}

MovieRect PLATFORM_CALL changedRect(BinkMovie movie, i32 index)
{
    const BINKRECT& changed = native(movie)->FrameRects[index];
    MovieRect rect;
    rect.left = changed.Left;
    rect.top = changed.Top;
    rect.width = changed.Width;
    rect.height = changed.Height;
    return rect;
}

void PLATFORM_CALL summarize(BinkMovie movie, MovieSummary* summary)
{
    BINKSUMMARY bink;
    BinkGetSummary(native(movie), &bink);
    summary->TotalTime = bink.TotalTime;
    summary->TotalFrames = bink.TotalFrames;
    summary->FrameRate = bink.FrameRate;
    summary->TotalBlitTime = bink.TotalBlitTime;
    summary->TotalReadTime = bink.TotalReadTime;
    summary->TotalDecompTime = bink.TotalDecompTime;
}

}
