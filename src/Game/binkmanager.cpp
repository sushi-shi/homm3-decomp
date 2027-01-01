#include <string.h>
#include <string>

#include "binkmanager.h"

#include "bitmap16.h"
#include "era_menu_list.h"
#include "expansion.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "prefs.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "wingraph.h"
#include "winmgr.h"

BINKSUMMARY BinkSummary;

i32 BinkManager::SurfaceType;
bool BinkManager::updateScreen;
bool BinkManager::needsUpdate;
static i32 bBinkSound = 0;

u8 BinkManager::PlayingBink = 0;

BinkManager::BinkManagerStruct BinkManager::playingBINK;

// Search installed clips before the disc. Armageddon's Blade checks the
// expansion archive first. BINKFILEHANDLE opens a clip at the current
// position in the selected archive.
HBINK BinkManager::GetBinkFilePtr(const char* filename, i32 binkOptions)
{
    i32 i;
    char name[40];

    strcpy(name, filename);
    strcat(name, ".bik");

    if (g_installedGameContext == GAME_CONTEXT_AB) {
        for (i = 0; i < g_armageddonSmackEntryCount; i++) {
            if (stricmp(g_armageddonSmackIndex[i].filename, name) == 0) {
                SetFilePointer(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, NULL, FILE_BEGIN);
                gpSoundManager->service_sounds();
                return BinkOpen(static_cast<const char*>(g_expansionVideoFile),
                    binkOptions | BINKFILEHANDLE);
            }
        }
    }

    for (i = 0; i < g_installedSmackCount; i++) {
        if (stricmp(g_installedSmackIndex[i].filename, name) == 0) {
            SetFilePointer(g_installedVideoFile, g_installedSmackIndex[i].offset, NULL, FILE_BEGIN);
            gpSoundManager->service_sounds();
            return BinkOpen(static_cast<const char*>(g_installedVideoFile),
                binkOptions | BINKFILEHANDLE);
        }
    }

    if (AnimFile) {
        for (i = 0; i < numAnim; i++) {
            if (stricmp(AnimHeader[i].filename, name) == 0) {
                SetFilePointer(AnimFile, AnimHeader[i].offset, NULL, FILE_BEGIN);
                gpSoundManager->service_sounds();
                return BinkOpen(static_cast<const char*>(AnimFile),
                    binkOptions | BINKFILEHANDLE);
            }
        }
    }

    if (g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        for (i = 0; i < g_armageddonSmackEntryCount; i++) {
            if (stricmp(g_armageddonSmackIndex[i].filename, name) == 0) {
                SetFilePointer(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, NULL, FILE_BEGIN);
                gpSoundManager->service_sounds();
                return BinkOpen(static_cast<const char*>(g_expansionVideoFile),
                    binkOptions | BINKFILEHANDLE);
            }
        }
    }
    return NULL;
}

// Windows gets the format from BinkDDSurfaceType when opening a clip or
// realigning its buffers.
void BinkManager::SetPixelFormat(u32 redMask, u32 greenMask,
                                 u32 blueMask)
{
}

void BinkManager::OpenBink(i32 id, i32 x, i32 y, i32 w, i32 h, i32 loop,
                   bool autoDraw)
{
    if (gbNoSound != 0 || gpSoundManager->ds == NULL
        || gConfig.soundOn == 0)
        bBinkSound = 0;
    else
        bBinkSound = 1;

    VideoClose();
    SurfaceType = BinkDDSurfaceType(lpBackBuffer);
    playingBINK.paused = 0;
    playingBINK.id = id;

    if (SmackManager::SmackOptions[id].hasLoop()) {
        playingBINK.bink2 = BinkManager::GetBinkFilePtr(
            SmackManager::SmackOptions[id].m_loopStem, BINKNOSKIP);
        if (!playingBINK.bink2) {
            BinkManager::CloseBink();
            return;
        }
    }

    i32 binkOptions = SmackManager::SmackOptions[id].m_noFrameSkip ? BINKNOSKIP : 0;
    playingBINK.bink = BinkManager::GetBinkFilePtr(
        SmackManager::SmackOptions[id].m_mainStem, binkOptions);
    if (!playingBINK.bink) {
        BinkManager::CloseBink();
        return;
    }

    updateScreen = autoDraw;
    if (w <= 0)
        w = playingBINK.bink->Width;
    if (h <= 0)
        h = playingBINK.bink->Height;
    playingBINK.x = x;
    playingBINK.y = y;
    playingBINK.w = w;
    playingBINK.h = h;
    playingBINK.loop = loop;
    playingBINK.screen = gpWindowManager->screenBitmap->GetMap(
        playingBINK.x, playingBINK.y);
    playingBINK.pitch = gpWindowManager->screenBitmap->GetPitch();
    playingBINK.height = gpWindowManager->screenBitmap->GetHeight();
    PlayingBink = 1;
}

// Decode the first frame if drawing starts before the first tick.
void BinkManager::DrawCurrentBinkFrame()
{
    if (playingBINK.bink && PlayingBink) {
        if (playingBINK.bink->FrameNum == 1)
            BinkDoFrame(playingBINK.bink);
        BinkCopyToBuffer(playingBINK.bink, playingBINK.screen,
            playingBINK.pitch, playingBINK.height, 0, 0, SurfaceType);
    } else if (playingBINK.bink2 && PlayingBink) {
        if (playingBINK.bink2->FrameNum == 1)
            BinkDoFrame(playingBINK.bink2);
        BinkCopyToBuffer(playingBINK.bink2, playingBINK.screen,
            playingBINK.pitch, playingBINK.height, 0, 0, SurfaceType);
    }
}

void BinkManager::RestartBink()
{
    if (playingBINK.bink) {
        BinkGoto(playingBINK.bink, 1, 1);
        BinkDoFrame(playingBINK.bink);
        BinkCopyToBuffer(playingBINK.bink, playingBINK.screen, playingBINK.pitch, playingBINK.height,
                          0, 0, SurfaceType);
    }
}

// A paused frame can still need repainting. Only unpaused playback advances.
//
//   last frame -- no loop --> close both clips
//       |
//       +-- loop, both open --> close the main clip and switch to the loop
//       +-- loop, one open  --> wrap that clip to frame one
void BinkManager::NextBinkFrame()
{
    HBINK video = NULL;
    if (playingBINK.bink)
        video = playingBINK.bink;
    else if (playingBINK.bink2)
        video = playingBINK.bink2;
    needsUpdate = video && PlayingBink && !BinkWait(video);
    if (needsUpdate && !playingBINK.paused) {
        Era::liftMenuList();
        BinkDoFrame(video);
        BinkCopyToBuffer(video, playingBINK.screen, playingBINK.pitch, playingBINK.height, 0, 0,
                          SurfaceType);

        if (video->FrameNum == video->Frames) {
            if (playingBINK.loop) {
                if (playingBINK.bink && playingBINK.bink2) {
                    if (SmackManager::SmackOptions[playingBINK.id].m_fadeOut)
                        gpWindowManager->FadeScreen(
                            FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);
                    gpSoundManager->service_sounds();
                    BinkClose(playingBINK.bink);
                    playingBINK.bink = NULL;
                    video = playingBINK.bink2;
                    if (SmackManager::SmackOptions[playingBINK.id].m_fadeInSecondClip) {
                        BinkDoFrame(video);
                        BinkCopyToBuffer(video, playingBINK.screen,
                            playingBINK.pitch, playingBINK.height, 0, 0,
                            SurfaceType);
                        gpWindowManager->FadeScreen(
                            FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);
                    }
                } else {
                    BinkNextFrame(video);
                }
            } else {
                BinkGetSummary(video, &BinkSummary);
                BinkManager::CloseBink();
                if (SmackManager::SmackOptions[playingBINK.id].m_fadeOut)
                    gpWindowManager->FadeScreen(
                        FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);
                else
                    gpWindowManager->UpdateScreen();
                return;
            }
        } else {
            BinkNextFrame(video);
        }
        if (updateScreen)
            VideoDrawRects();
    }
}

// Original bug (BINKW32.DLL+0x54DF): the library itself is at fault, not the game.
// BinkOpen starts a thread that reads ahead (+0x54D0), and BinkClose (+0x5E40)
// waits for its end only if it has begun. A thread that begins later writes into
// the freed clip, which stops the game. So ERA gives it the time to begin.
//
//   threadcontrol   1 started --> 2 runs --> 0 shall end --> 3 has ended
static void closeClip(HBINK clip)
{
    enum { STARTED = 1 };
    BinkPause(clip, true);
    if (HOMM3_FIX_BUGS || ResourceManager::ModsOpen()) {
        const volatile unsigned long& state = clip->threadcontrol;
        for (i32 i = 0; i < 1000 && state == STARTED; ++i)
            Sleep(1);
    }
    BinkClose(clip);
}

void BinkManager::CloseBink()
{
    if (playingBINK.bink)
        closeClip(playingBINK.bink);
    if (playingBINK.bink2)
        closeClip(playingBINK.bink2);
    playingBINK.bink = playingBINK.bink2 = NULL;
    playingBINK.paused = 0;
    PlayingBink = 0;
    needsUpdate = false;
}

namespace BinkManager {
static u8 playBinkCore(i32 id, i32 x, i32 y, i32 w, i32 h);
}

// Play one clip to the end or until the player skips it.
i32 BinkManager::PlayBink(i32 id, i32 x, i32 y, i32 w, i32 h)
{
    gpSoundManager->m_playSounds = 1;
    u8 result = playBinkCore(id, x, y, w, h);
    PlayingBink = playingBINK.paused = 0;
    return result;
}

namespace BinkManager {
static u8 playBinkCore(i32 id, i32 x, i32 y, i32 w, i32 h)
{
    message msg;
    bool aborted;

    BinkManager::OpenBink(id, x, y, w, h, 0, false);
    if (!playingBINK.bink)
        return 0;

    gpMouseManager->HidePointer();
    if (w < 0)
        w = playingBINK.bink->Width;
    if (h < 0)
        h = playingBINK.bink->Height;
    if (id != VIDEO_ID_NWC_LOGO) {
        x = playingBINK.x = x + (w - playingBINK.bink->Width) / 2;
        y = playingBINK.y = y + (h - playingBINK.bink->Height) / 2;
    } else {
        x = 0;
        y = 0;
        w = playingBINK.bink->Width;
        h = playingBINK.bink->Height;
    }
    playingBINK.screen = gpWindowManager->screenBitmap->GetMap(
        playingBINK.x, playingBINK.y);
    aborted = false;
    gpInputManager->Flush();
    while (!aborted && playingBINK.bink) {
        PollSound();
        Process1WindowsMessage();
        msg = gpInputManager->GetEvent();
        switch (msg.id) {
            case MESSAGE_KEY_DOWN:
                if (msg.codeX == KEYCODE_F4)
                    break;
                // fall through
            case MESSAGE_LEFT_BUTTON_DOWN:
            case MESSAGE_RIGHT_BUTTON_DOWN:
                if (!gbFirstTimeThrough)
                    aborted = true;
                break;
        }
        if (!aborted && VideoNeedsUpdate())
            VideoDrawRects();
    }
    BinkManager::CloseBink();
    if (aborted && SmackManager::SmackOptions[id].m_fadeOut)
        gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);
    else
        gpWindowManager->UpdateScreen(x, y, w, h);
    gpMouseManager->ShowPointer(false);
    return !aborted;
}
}
