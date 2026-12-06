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

BINKSUMMARY BinkSummary;

int BinkManager::SurfaceType;
bool BinkManager::updateScreen;
static int gbPlayedThrough;
static char bBinkNum;
static char bMainDone;
bool BinkManager::needsUpdate;
// It and PlayingBink are defined with a zero.
static int bBinkSound = 0;

bool BinkManager::PlayingBink = false;

BinkManager::BinkManagerStruct BinkManager::playingBINK;

// Windows selects Bink's format with BinkDDSurfaceType in OpenBink and
// VideoRealignBuffers; display-mask dispatch calls only ResourceManager and
// SmackManager.
void BinkManager::SetPixelFormat(unsigned long redMask, unsigned long greenMask,
                                 unsigned long blueMask)
{
}

// Four service_sounds calls; the Windows body is source-local to
// soundmgr.cpp, whose comment explains that visibility.
HBINK BinkManager::GetBinkFilePtr(char* filename, int binkOptions)
{
    char name[40];
    int i;

    strcpy(name, filename);
    strcat(name, ".bik");

    if (g_installedGameContext == GAME_CONTEXT_AB) {
        for (i = 0; i < g_expansionVideoEntryCount; i++) {
            if (strcmpi(g_expansionVideoHeaders[i].filename, name) == 0) {
                SetFilePointer(g_expansionVideoFile, g_expansionVideoHeaders[i].offset, NULL,
                    FILE_BEGIN);
                gpSoundManager->service_sounds();
                return BinkOpen(static_cast<const char*>(g_expansionVideoFile),
                    binkOptions | BINKFILEHANDLE);
            }
        }
    }

    for (i = 0; i < g_installedVideoEntryCount; i++) {
        if (strcmpi(g_installedVideoHeaders[i].filename, name) == 0) {
            SetFilePointer(g_installedVideoFile, g_installedVideoHeaders[i].offset, NULL, FILE_BEGIN);
            gpSoundManager->service_sounds();
            return BinkOpen(static_cast<const char*>(g_installedVideoFile),
                binkOptions | BINKFILEHANDLE);
        }
    }

    if (g_discVideoFile) {
        for (i = 0; i < g_discVideoEntryCount; i++) {
            if (strcmpi(g_discVideoHeaders[i].filename, name) == 0) {
                SetFilePointer(g_discVideoFile, g_discVideoHeaders[i].offset, NULL,
                    FILE_BEGIN);
                gpSoundManager->service_sounds();
                return BinkOpen(static_cast<const char*>(g_discVideoFile),
                    binkOptions | BINKFILEHANDLE);
            }
        }
    }

    if (g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        for (i = 0; i < g_expansionVideoEntryCount; i++) {
            if (strcmpi(g_expansionVideoHeaders[i].filename, name) == 0) {
                SetFilePointer(g_expansionVideoFile, g_expansionVideoHeaders[i].offset, NULL,
                    FILE_BEGIN);
                gpSoundManager->service_sounds();
                return BinkOpen(static_cast<const char*>(g_expansionVideoFile),
                    binkOptions | BINKFILEHANDLE);
            }
        }
    }
    return NULL;
}

void BinkManager::OpenBink(int id, int x, int y, int w, int h, int loop,
                   bool useDirtyRects)
{
    if (gbNoSound == 0 && gpSoundManager->ds != NULL
        && gConfig.soundOn != 0)
        bBinkSound = 1;
    else
        bBinkSound = 0;

    VideoClose();
    SurfaceType = BinkDDSurfaceType(lpBackBuffer);
    playingBINK.id = id;
    playingBINK.paused = 0;

    if (g_videoDescriptors[id].m_smkAudioStem != "") {
        playingBINK.bink2 = BinkManager::GetBinkFilePtr(
            g_videoDescriptors[id].m_smkAudioStem, BINKNOSKIP);
        if (!playingBINK.bink2) {
            BinkManager::CloseBink();
            return;
        }
    }

    playingBINK.bink = BinkManager::GetBinkFilePtr(
        g_videoDescriptors[id].m_smkStem,
        g_videoDescriptors[id].m_noFrameSkip ? BINKNOSKIP : 0);
    if (!playingBINK.bink) {
        BinkManager::CloseBink();
        return;
    }

    updateScreen = useDirtyRects;
    if (w <= 0)
        w = playingBINK.bink->Width;
    if (h <= 0)
        h = playingBINK.bink->Height;
    playingBINK.loop = loop;
    playingBINK.x = x;
    playingBINK.y = y;
    playingBINK.w = w;
    playingBINK.h = h;
    playingBINK.screen = gpWindowManager->screenBitmap->GetMap(x, y);
    playingBINK.pitch = gpWindowManager->screenBitmap->GetPitch();
    playingBINK.height = gpWindowManager->screenBitmap->GetHeight();
    PlayingBink = true;
}

// Each selected-track branch keeps its own call and handle.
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

// Like NextSmackerFrame, publish the complete readiness predicate in the
// real dirty-state byte before testing it. BinkWait precedes the store and
// paused frames remain dirty.
void BinkManager::NextBinkFrame()
{
    HBINK video = playingBINK.bink;
    if (!video)
        video = playingBINK.bink2;
    needsUpdate = video && PlayingBink && !BinkWait(video);
    if (!needsUpdate)
        return;
    if (playingBINK.paused)
        return;

    BinkDoFrame(video);
    BinkCopyToBuffer(video, playingBINK.screen, playingBINK.pitch, playingBINK.height, 0, 0,
                      SurfaceType);

    if (video->FrameNum == video->Frames) {
        if (playingBINK.loop) {
            if (playingBINK.bink && playingBINK.bink2) {
                if (g_videoDescriptors[playingBINK.id].m_fadeOnAbort)
                    gpWindowManager->FadeScreen(1, 4, false);
                gpSoundManager->service_sounds();
                BinkClose(playingBINK.bink);
                playingBINK.bink = NULL;
                video = playingBINK.bink2;
                if (g_videoDescriptors[playingBINK.id].m_fadeInSecondTrack) {
                    BinkDoFrame(video);
                    BinkCopyToBuffer(video, playingBINK.screen,
                        playingBINK.pitch, playingBINK.height, 0, 0,
                        SurfaceType);
                    gpWindowManager->FadeScreen(0, 4, false);
                }
            } else {
                BinkNextFrame(video);
            }
        } else {
            BinkGetSummary(video, &BinkSummary);
            BinkManager::CloseBink();
            if (g_videoDescriptors[playingBINK.id].m_fadeOnAbort)
                gpWindowManager->FadeScreen(1, 4, false);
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

// () - namespace-qualified entry
void BinkManager::CloseBink()
{
    if (playingBINK.bink) {
        BinkPause(playingBINK.bink, 1);
        BinkClose(playingBINK.bink);
    }
    if (playingBINK.bink2) {
        BinkPause(playingBINK.bink2, 1);
        BinkClose(playingBINK.bink2);
    }
    playingBINK.bink2 = NULL;
    playingBINK.bink = NULL;
    playingBINK.paused = 0;
    PlayingBink = false;
    needsUpdate = false;
}

namespace BinkManager {
static unsigned char playBinkCore(int id, int x, int y, int w, int h);
}

int BinkManager::PlayBink(int id, int x, int y, int w, int h)
{
    gpSoundManager->m_playSounds = 1;
    unsigned char result = playBinkCore(id, x, y, w, h);
    playingBINK.paused = 0;
    PlayingBink = false;
    return result;
}

namespace BinkManager {
static unsigned char playBinkCore(int id, int x, int y, int w, int h)
{
    int vw, vh;
    int updateX;
    int updateY;
    unsigned char result;
    bool aborted;

    vh = h;
    vw = w;
    BinkManager::OpenBink(id, x, y, vw, vh, 0, false);
    if (!playingBINK.bink) {
        result = 0;
    } else {
        gpMouseManager->HidePointer();
        if (vw < 0)
            vw = playingBINK.bink->Width;
        if (vh < 0)
            vh = playingBINK.bink->Height;
        if (id != VIDEO_ID_OVERLAY_BLIT) {
            playingBINK.x = x + (vw - playingBINK.bink->Width) / 2;
            playingBINK.y = y + (vh - playingBINK.bink->Height) / 2;
            updateX = playingBINK.x;
            updateY = playingBINK.y;
        } else {
            updateX = 0;
            updateY = 0;
            vw = playingBINK.bink->Width;
            vh = playingBINK.bink->Height;
        }
        playingBINK.screen = gpWindowManager->screenBitmap->GetMap(
            playingBINK.x, playingBINK.y);
        aborted = false;
        gpInputManager->Flush();
        while (1) {
            if (playingBINK.bink == NULL)
                break;
            PollSound();
            Process1WindowsMessage();
            message msg = gpInputManager->GetEvent();
            switch (msg.id) {
                case MESSAGE_KEY_DOWN:
                    if (msg.codeX == KEYCODE_F4)
                        break;
                    // fall through
                case MESSAGE_LEFT_BUTTON_DOWN:
                case MESSAGE_RIGHT_BUTTON_DOWN:
                    if (!gbFirstTimeThrough) {
                        aborted = true;
                        break;
                    }
                    break;
            }
            if (aborted)
                break;
            if (VideoNeedsUpdate())
                VideoDrawRects();
        }
        BinkManager::CloseBink();
        if (aborted && g_videoDescriptors[id].m_fadeOnAbort)
            gpWindowManager->FadeScreen(1, 4, false);
        else
            gpWindowManager->UpdateScreen(updateX, updateY, vw, vh);
        gpMouseManager->ShowPointer(false);
        result = !aborted;
    }
    return result;
}
}
