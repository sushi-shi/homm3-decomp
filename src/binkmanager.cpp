#include "va.h"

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

// Dreamcast publishes this exact name and the old 112-byte SDK type. Retail
// oldmain addresses the same object at 0x694ce8.
DATA(0x00694ce8)
BINKSUMMARY BinkSummary;

// DC namespace globals SurfaceType, updateScreen, needsUpdate and PlayingBink.
// Raw publics use namespace storage class `3` and `_N` for the three bools.
// Retail stores the surface format at 0x694ca0, gates dirty-rectangle updates
// with 0x694ca8, publishes frame changes through 0x694ce0, and gates active
// playback with 0x694d5c. The latter is distinct from the playingBINK object.
DATA(0x00694ca0)
int BinkManager::g_surfaceType;
DATA(0x00694ca8)
bool BinkManager::g_updateScreen;
DATA(0x00694ce0)
bool BinkManager::g_needsUpdate;
DATA(0x00694d5c)
bool BinkManager::g_playingBinkActive;

// DC file-static bBinkSound; retail OpenBink writes this sound-enable gate.
DATA(0x00694d58)
static int g_binkSound;

// Dreamcast BinkManager::playingBINK, type BinkManagerStruct (48 bytes).
DATA(0x00694cb0)
BinkManager::BinkManagerStruct BinkManager::playingBINK;

// DC SetPixelFormat(ulong, ulong, ulong), binkmanager.cpp:123, is a
// four-byte no-op with no Windows caller. Windows selects Bink's format with
// BinkDDSurfaceType in OpenBink and VideoRealignBuffers; display-mask
// dispatch calls only ResourceManager and SmackManager.
// E:\gamedcs\binkmanager.cpp:123
DC_ADDRESS(0x050a80, 0x4)
void BinkManager::SetPixelFormat(unsigned long redMask, unsigned long greenMask,
                                 unsigned long blueMask)
{
}

// BINKFILEHANDLE is Bink's counterpart of smackmgr's
// SMACKOPEN_FROM_ARCHIVE and makes BinkOpen take the already-open archive
// HANDLE in place of a file name.
// Four service_sounds calls; the Windows body is source-local to
// soundmgr.cpp, whose comment explains that visibility.
VA(0x0044d5a0, 0x283)
DC_ADDRESS(0x050a7c, 0x4)
MAC_ADDRESS(0x25d430, 0x27c)
HBINK BinkManager::GetBinkFilePtr(char* filename, int binkOptions)
{
    char name[40];
    int i;

    strcpy(name, filename);
    strcat(name, DATA_COMPGEN(0x00660b98, binkFileExtension, ".bik"));

    if (g_videoGameState == GAME_CONTEXT_AB) {
        for (i = 0; i < g_videoCount1; i++) {
            if (strcmpi(g_videoHeader1[i].m_name, name) == 0) {
                SetFilePointer(g_videoFile1, g_videoHeader1[i].m_offset, NULL,
                    FILE_BEGIN);
                gpSoundManager->service_sounds();
                return BinkOpen(static_cast<const char*>(g_videoFile1),
                    binkOptions | BINKFILEHANDLE);
            }
        }
    }

    for (i = 0; i < g_videoCount2; i++) {
        if (strcmpi(g_videoHeader2[i].m_name, name) == 0) {
            SetFilePointer(g_videoFile2, g_videoHeader2[i].m_offset, NULL, FILE_BEGIN);
            gpSoundManager->service_sounds();
            return BinkOpen(static_cast<const char*>(g_videoFile2),
                binkOptions | BINKFILEHANDLE);
        }
    }

    if (g_videoFile3) {
        for (i = 0; i < g_videoCount3; i++) {
            if (strcmpi(g_videoHeader3[i].m_name, name) == 0) {
                SetFilePointer(g_videoFile3, g_videoHeader3[i].m_offset, NULL,
                    FILE_BEGIN);
                gpSoundManager->service_sounds();
                return BinkOpen(static_cast<const char*>(g_videoFile3),
                    binkOptions | BINKFILEHANDLE);
            }
        }
    }

    if (g_videoGameState == GAME_CONTEXT_COMPLETE) {
        for (i = 0; i < g_videoCount1; i++) {
            if (strcmpi(g_videoHeader1[i].m_name, name) == 0) {
                SetFilePointer(g_videoFile1, g_videoHeader1[i].m_offset, NULL,
                    FILE_BEGIN);
                gpSoundManager->service_sounds();
                return BinkOpen(static_cast<const char*>(g_videoFile1),
                    binkOptions | BINKFILEHANDLE);
            }
        }
    }
    return NULL;
}

VA(0x0044D830, 0x1A3)
DC_ADDRESS(0x050a84, 0x4)
MAC_ADDRESS(0x25d6ac, 0x19c)
void BinkManager::OpenBink(int id, int x, int y, int w, int h, int loop,
                   bool useDirtyRects)
{
    if (gbNoSound == 0 && gpSoundManager->ds != NULL
        && gConfig.soundOn != 0)
        g_binkSound = 1;
    else
        g_binkSound = 0;

    VideoClose();
    g_surfaceType = BinkDDSurfaceType(g_ddsBack);
    playingBINK.m_id = id;
    playingBINK.m_paused = 0;

    if (g_videoDescriptors[id].m_smkAudioStem != "") {
        playingBINK.m_bink2 = BinkManager::GetBinkFilePtr(
            g_videoDescriptors[id].m_smkAudioStem, BINKNOSKIP);
        if (!playingBINK.m_bink2) {
            BinkManager::CloseBink();
            return;
        }
    }

    playingBINK.m_bink = BinkManager::GetBinkFilePtr(
        g_videoDescriptors[id].m_smkStem,
        g_videoDescriptors[id].m_noFrameSkip ? BINKNOSKIP : 0);
    if (!playingBINK.m_bink) {
        BinkManager::CloseBink();
        return;
    }

    g_updateScreen = useDirtyRects;
    if (w <= 0)
        w = playingBINK.m_bink->Width;
    if (h <= 0)
        h = playingBINK.m_bink->Height;
    playingBINK.m_loop = loop;
    playingBINK.m_x = x;
    playingBINK.m_y = y;
    playingBINK.m_w = w;
    playingBINK.m_h = h;
    playingBINK.m_screen = gpWindowManager->screenBitmap->GetMap(x, y);
    playingBINK.m_pitch = gpWindowManager->screenBitmap->GetPitch();
    playingBINK.m_height = gpWindowManager->screenBitmap->GetHeight();
    g_playingBinkActive = true;
}

// smackmgr.cpp's VideoDrawCurrentFrame uses this namespace-qualified call.
// Each selected-track branch keeps its own call and handle.
VA(0x0044d9e0, 0x6E)
DC_ADDRESS(0x050a88, 0x4)
MAC_ADDRESS(0x25d848, 0xe8)
void BinkManager::DrawCurrentBinkFrame()
{
    if (playingBINK.m_bink && g_playingBinkActive) {
        if (playingBINK.m_bink->FrameNum == 1)
            BinkDoFrame(playingBINK.m_bink);
        BinkCopyToBuffer(playingBINK.m_bink, playingBINK.m_screen,
            playingBINK.m_pitch, playingBINK.m_height, 0, 0, g_surfaceType);
    } else if (playingBINK.m_bink2 && g_playingBinkActive) {
        if (playingBINK.m_bink2->FrameNum == 1)
            BinkDoFrame(playingBINK.m_bink2);
        BinkCopyToBuffer(playingBINK.m_bink2, playingBINK.m_screen,
            playingBINK.m_pitch, playingBINK.m_height, 0, 0, g_surfaceType);
    }
}

VA(0x0044da50, 0x4D)
DC_ADDRESS(0x050a8c, 0x4)
MAC_ADDRESS(0x25d930, 0x78)
void BinkManager::RestartBink()
{
    if (playingBINK.m_bink) {
        BinkGoto(playingBINK.m_bink, 1, 1);
        BinkDoFrame(playingBINK.m_bink);
        BinkCopyToBuffer(playingBINK.m_bink, playingBINK.m_screen, playingBINK.m_pitch, playingBINK.m_height,
                          0, 0, g_surfaceType);
    }
}

// Like NextSmackerFrame, publish the complete readiness predicate in the
// real dirty-state byte before testing it. BinkWait precedes the store and
// paused frames remain dirty.
// E:\gamedcs\binkmanager.cpp:252
VA(0x0044DAA0, 0x21A)
DC_ADDRESS(0x050a90, 0x4)
MAC_ADDRESS(0x25d9a8, 0x278)  // dc-order-map + caller (smackmgr VideoNextFrame)
void BinkManager::NextBinkFrame()
{
    HBINK video = playingBINK.m_bink;
    if (!video)
        video = playingBINK.m_bink2;
    g_needsUpdate = video && g_playingBinkActive && !BinkWait(video);
    if (!g_needsUpdate)
        return;
    if (playingBINK.m_paused)
        return;

    BinkDoFrame(video);
    BinkCopyToBuffer(video, playingBINK.m_screen, playingBINK.m_pitch, playingBINK.m_height, 0, 0,
                      g_surfaceType);

    if (video->FrameNum == video->Frames) {
        if (playingBINK.m_loop) {
            if (playingBINK.m_bink && playingBINK.m_bink2) {
                if (g_videoDescriptors[playingBINK.m_id].m_fadeOnAbort)
                    gpWindowManager->FadeScreen(1, 4, 0);
                gpSoundManager->service_sounds();
                BinkClose(playingBINK.m_bink);
                playingBINK.m_bink = NULL;
                video = playingBINK.m_bink2;
                if (g_videoDescriptors[playingBINK.m_id].m_fadeInSecondTrack) {
                    BinkDoFrame(video);
                    BinkCopyToBuffer(video, playingBINK.m_screen,
                        playingBINK.m_pitch, playingBINK.m_height, 0, 0,
                        g_surfaceType);
                    gpWindowManager->FadeScreen(0, 4, 0);
                }
            } else {
                BinkNextFrame(video);
            }
        } else {
            BinkGetSummary(video, &BinkSummary);
            BinkManager::CloseBink();
            if (g_videoDescriptors[playingBINK.m_id].m_fadeOnAbort)
                gpWindowManager->FadeScreen(1, 4, 0);
            else
                gpWindowManager->UpdateScreen();
            return;
        }
    } else {
        BinkNextFrame(video);
    }
    if (g_updateScreen)
        VideoDrawRects();
}

// E:\gamedcs\binkmanager.cpp:345 () - namespace-qualified entry
VA(0x0044dcc0, 0x60)
DC_ADDRESS(0x050a94, 0x4)
MAC_ADDRESS(0x25dc20, 0x9c)
void BinkManager::CloseBink()
{
    if (playingBINK.m_bink) {
        BinkPause(playingBINK.m_bink, 1);
        BinkClose(playingBINK.m_bink);
    }
    if (playingBINK.m_bink2) {
        BinkPause(playingBINK.m_bink2, 1);
        BinkClose(playingBINK.m_bink2);
    }
    playingBINK.m_bink2 = NULL;
    playingBINK.m_bink = NULL;
    playingBINK.m_paused = 0;
    g_playingBinkActive = false;
    g_needsUpdate = false;
}

// E:\gamedcs\binkmanager.cpp:376 is a platform stub.
// Retail matches with the canonical playingBINK aggregate and ushort screen
// pointer. Enable sound before capturing dimensions, then publish centered
// coordinates before saving the redraw position. The aggregate and getMap
// call give the final coordinate registers.
namespace BinkManager {
static unsigned char playBinkCore(int id, int x, int y, int w, int h);
}

VA(0x0044DD20, 0x227)
DC_ADDRESS(0x050a98, 0x4)
MAC_ADDRESS(0x25dcbc, 0x50)  // dc-order-map + caller (smackmgr VideoPlay)
int BinkManager::PlayBink(int id, int x, int y, int w, int h)
{
    gpSoundManager->m_playSounds = 1;
    unsigned char result = playBinkCore(id, x, y, w, h);
    playingBINK.m_paused = 0;
    g_playingBinkActive = false;
    return result;
}

// Mac 0:0x25dd0c retains the modal loop separately from PlayBink's state wrapper.
namespace BinkManager {

MAC_ADDRESS(0x25dd0c, 0x240)
static unsigned char playBinkCore(int id, int x, int y, int w, int h)
{
    int vw, vh;
    int updateX;
    int updateY;
    unsigned char result;
    unsigned char aborted;

    vh = h;
    vw = w;
    BinkManager::OpenBink(id, x, y, vw, vh, 0, false);
    if (!playingBINK.m_bink) {
        result = 0;
    } else {
        gpMouseManager->HidePointer();
        if (vw < 0)
            vw = playingBINK.m_bink->Width;
        if (vh < 0)
            vh = playingBINK.m_bink->Height;
        if (id != VIDEO_ID_OVERLAY_BLIT) {
            playingBINK.m_x = x + (vw - playingBINK.m_bink->Width) / 2;
            playingBINK.m_y = y + (vh - playingBINK.m_bink->Height) / 2;
            updateX = playingBINK.m_x;
            updateY = playingBINK.m_y;
        } else {
            updateX = 0;
            updateY = 0;
            vw = playingBINK.m_bink->Width;
            vh = playingBINK.m_bink->Height;
        }
        playingBINK.m_screen = gpWindowManager->screenBitmap->GetMap(
            playingBINK.m_x, playingBINK.m_y);
        aborted = 0;
        gpInputManager->Flush();
        while (1) {
            if (playingBINK.m_bink == NULL)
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
                        aborted = 1;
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
            gpWindowManager->FadeScreen(1, 4, 0);
        else
            gpWindowManager->UpdateScreen(updateX, updateY, vw, vh);
        gpMouseManager->ShowPointer(false);
        result = !aborted;
    }
    return result;
}
}
