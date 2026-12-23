#include <string.h>
#include <string>

#include "binkmanager.h"

#include "bitmap16.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "prefs.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "wingraph.h"
#include "winmgr.h"
#include "Platform/OpenFile.h"
#include "Platform/Video.h"

platform::MovieSummary BinkSummary;

int BinkManager::SurfaceType;
bool BinkManager::updateScreen;
bool BinkManager::needsUpdate;
static int bBinkSound = 0;

unsigned char BinkManager::PlayingBink = 0;

BinkManager::BinkManagerStruct BinkManager::playingBINK;

// Search installed clips before the disc. Armageddon's Blade checks the
// expansion archive first. openBink opens a clip at the current
// position in the selected archive.
platform::BinkMovie BinkManager::GetBinkFilePtr(const char* filename, int binkOptions)
{
    int i;
    char name[40];

    strcpy(name, filename);
    strcat(name, ".bik");

    if (g_installedGameContext == GAME_CONTEXT_AB) {
        for (i = 0; i < g_armageddonSmackEntryCount; i++) {
            if (stricmp(g_armageddonSmackIndex[i].filename, name) == 0) {
                platform::seekFile(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, platform::seekBegin);
                gpSoundManager->service_sounds();
                return platform::openBink(g_expansionVideoFile, binkOptions);
            }
        }
    }

    for (i = 0; i < g_installedSmackCount; i++) {
        if (stricmp(g_installedSmackIndex[i].filename, name) == 0) {
            platform::seekFile(g_installedVideoFile, g_installedSmackIndex[i].offset, platform::seekBegin);
            gpSoundManager->service_sounds();
            return platform::openBink(g_installedVideoFile, binkOptions);
        }
    }

    if (AnimFile) {
        for (i = 0; i < numAnim; i++) {
            if (stricmp(AnimHeader[i].filename, name) == 0) {
                platform::seekFile(AnimFile, AnimHeader[i].offset, platform::seekBegin);
                gpSoundManager->service_sounds();
                return platform::openBink(AnimFile, binkOptions);
            }
        }
    }

    if (g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        for (i = 0; i < g_armageddonSmackEntryCount; i++) {
            if (stricmp(g_armageddonSmackIndex[i].filename, name) == 0) {
                platform::seekFile(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, platform::seekBegin);
                gpSoundManager->service_sounds();
                return platform::openBink(g_expansionVideoFile, binkOptions);
            }
        }
    }
    return NULL;
}

// Windows gets the format from BinkDDSurfaceType when opening a clip or
// realigning its buffers.
void BinkManager::SetPixelFormat(unsigned long redMask, unsigned long greenMask,
                                 unsigned long blueMask)
{
}

void BinkManager::OpenBink(int id, int x, int y, int w, int h, int loop,
                   bool autoDraw)
{
    if (gbNoSound != 0 || gpSoundManager->ds == NULL
        || gConfig.soundOn == 0)
        bBinkSound = 0;
    else
        bBinkSound = 1;

    VideoClose();
    SurfaceType = platform::binkFormat(lpBackBuffer);
    playingBINK.paused = 0;
    playingBINK.id = id;

    if (SmackManager::SmackOptions[id].hasLoop()) {
        playingBINK.bink2 = BinkManager::GetBinkFilePtr(
            SmackManager::SmackOptions[id].m_loopStem, platform::binkNoSkip);
        if (!playingBINK.bink2) {
            BinkManager::CloseBink();
            return;
        }
    }

    int binkOptions = SmackManager::SmackOptions[id].m_noFrameSkip ? platform::binkNoSkip : 0;
    playingBINK.bink = BinkManager::GetBinkFilePtr(
        SmackManager::SmackOptions[id].m_mainStem, binkOptions);
    if (!playingBINK.bink) {
        BinkManager::CloseBink();
        return;
    }

    updateScreen = autoDraw;
    if (w <= 0)
        w = platform::movieWidth(playingBINK.bink);
    if (h <= 0)
        h = platform::movieHeight(playingBINK.bink);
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
        if (platform::movieFrame(playingBINK.bink) == 1)
            platform::decodeFrame(playingBINK.bink);
        platform::copyFrame(playingBINK.bink, playingBINK.screen, playingBINK.pitch,
            playingBINK.height, SurfaceType);
    } else if (playingBINK.bink2 && PlayingBink) {
        if (platform::movieFrame(playingBINK.bink2) == 1)
            platform::decodeFrame(playingBINK.bink2);
        platform::copyFrame(playingBINK.bink2, playingBINK.screen, playingBINK.pitch,
            playingBINK.height, SurfaceType);
    }
}

void BinkManager::RestartBink()
{
    if (playingBINK.bink) {
        platform::goToFrame(playingBINK.bink, 1);
        platform::decodeFrame(playingBINK.bink);
        platform::copyFrame(playingBINK.bink, playingBINK.screen, playingBINK.pitch,
            playingBINK.height, SurfaceType);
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
    platform::BinkMovie video = NULL;
    if (playingBINK.bink)
        video = playingBINK.bink;
    else if (playingBINK.bink2)
        video = playingBINK.bink2;
    needsUpdate = video && PlayingBink && !platform::frameIsEarly(video);
    if (needsUpdate && !playingBINK.paused) {
        platform::decodeFrame(video);
        platform::copyFrame(video, playingBINK.screen, playingBINK.pitch,
            playingBINK.height, SurfaceType);

        if (platform::movieFrame(video) == platform::movieFrames(video)) {
            if (playingBINK.loop) {
                if (playingBINK.bink && playingBINK.bink2) {
                    if (SmackManager::SmackOptions[playingBINK.id].m_fadeOut)
                        gpWindowManager->FadeScreen(
                            FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);
                    gpSoundManager->service_sounds();
                    platform::closeMovie(playingBINK.bink);
                    playingBINK.bink = NULL;
                    video = playingBINK.bink2;
                    if (SmackManager::SmackOptions[playingBINK.id].m_fadeInSecondClip) {
                        platform::decodeFrame(video);
                        platform::copyFrame(video, playingBINK.screen, playingBINK.pitch,
            playingBINK.height, SurfaceType);
                        gpWindowManager->FadeScreen(
                            FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);
                    }
                } else {
                    platform::nextFrame(video);
                }
            } else {
                platform::summarize(video, &BinkSummary);
                BinkManager::CloseBink();
                if (SmackManager::SmackOptions[playingBINK.id].m_fadeOut)
                    gpWindowManager->FadeScreen(
                        FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);
                else
                    gpWindowManager->UpdateScreen();
                return;
            }
        } else {
            platform::nextFrame(video);
        }
        if (updateScreen)
            VideoDrawRects();
    }
}

void BinkManager::CloseBink()
{
    if (playingBINK.bink) {
        platform::pauseMovie(playingBINK.bink, true);
        platform::closeMovie(playingBINK.bink);
    }
    if (playingBINK.bink2) {
        platform::pauseMovie(playingBINK.bink2, true);
        platform::closeMovie(playingBINK.bink2);
    }
    playingBINK.bink = playingBINK.bink2 = NULL;
    playingBINK.paused = 0;
    PlayingBink = 0;
    needsUpdate = false;
}

namespace BinkManager {
static unsigned char playBinkCore(int id, int x, int y, int w, int h);
}

// Play one clip to the end or until the player skips it.
int BinkManager::PlayBink(int id, int x, int y, int w, int h)
{
    gpSoundManager->m_playSounds = 1;
    unsigned char result = playBinkCore(id, x, y, w, h);
    PlayingBink = playingBINK.paused = 0;
    return result;
}

namespace BinkManager {
static unsigned char playBinkCore(int id, int x, int y, int w, int h)
{
    message msg;
    bool aborted;

    BinkManager::OpenBink(id, x, y, w, h, 0, false);
    if (!playingBINK.bink)
        return 0;

    gpMouseManager->HidePointer();
    if (w < 0)
        w = platform::movieWidth(playingBINK.bink);
    if (h < 0)
        h = platform::movieHeight(playingBINK.bink);
    if (id != VIDEO_ID_NWC_LOGO) {
        x = playingBINK.x = x + (w - platform::movieWidth(playingBINK.bink)) / 2;
        y = playingBINK.y = y + (h - platform::movieHeight(playingBINK.bink)) / 2;
    } else {
        x = 0;
        y = 0;
        w = platform::movieWidth(playingBINK.bink);
        h = platform::movieHeight(playingBINK.bink);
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
