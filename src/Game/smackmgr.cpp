// Each movie has a main clip and may have a second clip that loops.
// The two codecs keep separate playback state.

#include "platform.h"
#include <ddraw.h>
#include <string>
#include <string.h>

#include "smackmgr.h"

#include "binkmanager.h"
#include "bitmap16.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "message.h"
#include "misc.h"
#include "era_menu_list.h"
#include "era_display.h"
#include "era_profile.h"
#include "mousemgr.h"
#include "prefs.h"
#include "resourcemanager_archive.h"
#include "screen.h"
#include "soundmgr.h"
#include "textresource.h"
#include "wingraph.h"
#include "winmgr.h"

// The install scan tries each candidate drive here.
char g_archiveDriveLetter = 'd';
const SVideoDescriptor SmackManager::SmackOptions[141] = {
    { "Win3", "", true, false, false, false, { 0 } },
    { "LoseCstl", "LoseCslp", true, false, false, false, { 0 } },
    { "rtstart", "rtloop", true, false, false, false, { 0 } },
    { "Surrender", "", true, false, false, false, { 0 } },
    { "Defendall", "defendloop", true, false, false, false, { 0 } },
    { "lbstart", "lbloop", true, false, false, false, { 0 } },
    { "Tavern", "", true, false, false, false, { 0 } },
    { "cgood1", "", true, false, false, true, { 0 } },
    { "cgood2", "", true, false, false, true, { 0 } },
    { "cgood3", "", true, false, false, true, { 0 } },
    { "cneutral", "", true, false, false, true, { 0 } },
    { "cevil1", "", true, false, false, true, { 0 } },
    { "cevil2", "", true, false, false, true, { 0 } },
    { "csecret", "", true, false, false, true, { 0 } },
    { "C1ab7", "", true, false, false, true, { 0 } },
    { "C1db2", "", true, false, false, true, { 0 } },
    { "C1ds1", "", true, false, false, true, { 0 } },
    { "C1fl3", "", true, false, false, true, { 0 } },
    { "C1fw1", "", true, false, false, true, { 0 } },
    { "C1pf2", "", true, false, false, true, { 0 } },
    { "hack", "", true, false, false, true, { 0 } },
    { "birth", "", true, false, false, true, { 0 } },
    { "new", "", true, false, false, true, { 0 } },
    { "elixir", "", true, false, false, true, { 0 } },
    { "rise", "", true, false, false, true, { 0 } },
    { "unholy", "", true, false, false, true, { 0 } },
    { "spectre", "", true, false, false, true, { 0 } },
    { "Testing", "", true, false, false, false, { 0 } },
    { "3DOLogo", "", false, false, true, false, { 0 } },
    { "NWCLogo", "", true, false, true, false, { 0 } },
    { "H3Intro", "", true, false, true, false, { 0 } },
    { "H3x1intr", "", true, false, true, false, { 0 } },
    { "Endgame", "", true, false, false, false, { 0 } },
    { "Credits", "", false, false, false, false, { 0 } },
    { "LoseGame", "", false, false, false, false, { 0 } },
    { "hsAnim", "hsloop", false, false, false, false, { 0 } },
    { "PgTrnLft", "", false, false, false, false, { 0 } },
    { "PgTrnRgh", "", false, false, false, false, { 0 } },
    { "Good1A", "", false, false, false, false, { 0 } },
    { "Good1B", "", false, false, false, false, { 0 } },
    { "Good1C", "", false, false, false, false, { 0 } },
    { "NeutralA", "", false, false, false, false, { 0 } },
    { "NeutralB", "", false, false, false, false, { 0 } },
    { "NeutralC", "", false, false, false, false, { 0 } },
    { "NeutralC", "", false, false, false, false, { 0 } },
    { "Evil1A", "", false, false, false, false, { 0 } },
    { "Evil1B", "", false, false, false, false, { 0 } },
    { "Evil1C", "", false, false, false, false, { 0 } },
    { "Good2A", "", false, false, false, false, { 0 } },
    { "Good2B", "", false, false, false, false, { 0 } },
    { "Good2C", "", false, false, false, false, { 0 } },
    { "Good2D", "", false, false, false, false, { 0 } },
    { "Good3A", "", false, false, false, false, { 0 } },
    { "Good3B", "", false, false, false, false, { 0 } },
    { "Good3C", "", false, false, false, false, { 0 } },
    { "Evil2A", "", false, false, false, false, { 0 } },
    { "Evil2B", "", false, false, false, false, { 0 } },
    { "Evil2C", "", false, false, false, false, { 0 } },
    { "Evil2D", "", false, false, false, false, { 0 } },
    { "SecretA", "", false, false, false, false, { 0 } },
    { "SecretB", "", false, false, false, false, { 0 } },
    { "SecretC", "", false, false, false, false, { 0 } },
    { "Evil2ap1", "Evil2ap2", false, true, true, false, { 0 } },
    { "ProgressBar", "", false, false, false, true, { 0 } },
    { "h3abab1", "", false, false, false, false, { 0 } },
    { "h3abab2", "", false, false, false, false, { 0 } },
    { "h3abab3", "", false, false, false, false, { 0 } },
    { "h3abab4", "", false, false, false, false, { 0 } },
    { "h3abab5", "", false, false, false, false, { 0 } },
    { "h3abab6", "", false, false, false, false, { 0 } },
    { "h3abab7", "", false, false, false, false, { 0 } },
    { "h3abab8", "", false, false, false, false, { 0 } },
    { "h3abab9", "", false, false, false, false, { 0 } },
    { "h3abdb1", "", false, false, false, false, { 0 } },
    { "h3abdb2", "", false, false, false, false, { 0 } },
    { "h3abdb3", "", false, false, false, false, { 0 } },
    { "h3abdb4", "h3abdb4b", false, false, false, false, { 0 } },
    { "h3abdb5", "", false, false, false, false, { 0 } },
    { "h3abds1", "", false, false, false, false, { 0 } },
    { "h3abds2", "", false, false, false, false, { 0 } },
    { "h3abds3", "", false, false, false, false, { 0 } },
    { "h3abds4", "", false, false, false, false, { 0 } },
    { "h3abds5", "", false, false, false, false, { 0 } },
    { "h3abfl1", "", false, false, false, false, { 0 } },
    { "h3abfl2", "", false, false, false, false, { 0 } },
    { "h3abfl3", "", false, false, false, false, { 0 } },
    { "h3abfl4", "", false, false, false, false, { 0 } },
    { "h3abfl5", "", false, false, false, false, { 0 } },
    { "h3abfw1", "", false, false, false, false, { 0 } },
    { "h3abfw2", "", false, false, false, false, { 0 } },
    { "h3abfw3", "", false, false, false, false, { 0 } },
    { "h3abfw4", "", false, false, false, false, { 0 } },
    { "h3abfw5", "", false, false, false, false, { 0 } },
    { "h3abpf1", "", false, false, false, false, { 0 } },
    { "h3abpf2", "", false, false, false, false, { 0 } },
    { "h3abpf3", "", false, false, false, false, { 0 } },
    { "h3abpf4", "", false, false, false, false, { 0 } },
    { "H3x2_HSa", "", false, false, false, false, { 0 } },
    { "Evil2C", "", false, false, false, false, { 0 } },
    { "H3x2_HSc", "", false, false, false, false, { 0 } },
    { "H3x2_HSd", "", false, false, false, false, { 0 } },
    { "H3x2_HSe", "", false, false, false, false, { 0 } },
    { "H3x2_BBa", "", false, false, false, false, { 0 } },
    { "H3x2_BBb", "", false, false, false, false, { 0 } },
    { "H3x2_BBc", "", false, false, false, false, { 0 } },
    { "H3x2_BBd", "", false, false, false, false, { 0 } },
    { "H3x2_BBe", "", false, false, false, false, { 0 } },
    { "H3x2_BBf", "", false, false, false, false, { 0 } },
    { "H3x2_NBa", "", false, false, false, false, { 0 } },
    { "H3x2_NBb", "", false, false, false, false, { 0 } },
    { "H3x2_NBc", "", false, false, false, false, { 0 } },
    { "H3x2_NBd", "", false, false, false, false, { 0 } },
    { "H3x2_NBe", "", false, false, false, false, { 0 } },
    { "H3x2_ELa", "", false, false, false, false, { 0 } },
    { "H3x2_ELb", "", false, false, false, false, { 0 } },
    { "H3x2_ELc", "", false, false, false, false, { 0 } },
    { "H3x2_ELd", "", false, false, false, false, { 0 } },
    { "H3x2_ELe", "", false, false, false, false, { 0 } },
    { "H3x2_RNa", "", false, false, false, false, { 0 } },
    { "H3x2_RNb", "", false, false, false, false, { 0 } },
    { "H3x2_RNc", "", false, false, false, false, { 0 } },
    { "H3x2_RNd", "", false, false, false, false, { 0 } },
    { "H3x2_RNe1", "H3x2_RNe2", false, false, false, false, { 0 } },
    { "H3x2_UAa", "", false, false, false, false, { 0 } },
    { "H3x2_UAb", "", false, false, false, false, { 0 } },
    { "H3x2_UAc", "", false, false, false, false, { 0 } },
    { "H3x2_UAd", "", false, false, false, false, { 0 } },
    { "H3x2_UAe", "", false, false, false, false, { 0 } },
    { "H3x2_UAf", "", false, false, false, false, { 0 } },
    { "H3x2_UAg", "", false, false, false, false, { 0 } },
    { "H3x2_UAh", "", false, false, false, false, { 0 } },
    { "H3x2_UAi", "", false, false, false, false, { 0 } },
    { "H3x2_UAj", "", false, false, false, false, { 0 } },
    { "H3x2_UAk", "", false, false, false, false, { 0 } },
    { "H3x2_UAl", "", false, false, false, false, { 0 } },
    { "H3x2_UAm", "", true, false, false, false, { 0 } },
    { "H3x2_SPa", "", false, false, false, false, { 0 } },
    { "H3x2_SPb", "", false, false, false, false, { 0 } },
    { "H3x2_SPc", "", false, false, false, false, { 0 } },
    { "H3x2_SPd", "", false, false, false, false, { 0 } },
    { "H3x2_SPe", "", false, false, false, false, { 0 } }
};

bool SmackManager::updateScreen;     // OpenSmacker requests automatic screen updates
bool SmackManager::needsUpdate;        // decoded frame awaits a blit
SmackManager::SmackManagerStruct SmackManager::g_playingSmackState;
namespace SmackManager {
// Retail bug: this stays zero, so every main clip uses the first row's
// preload setting. OpenSmacker always preloads the second clip.
static u8 bSmackNum;
}
// Each archive has its own directory of movie names and offsets.
AnimHeaderStruct* g_installedSmackIndex;
i32 g_armageddonSmackEntryCount;
AnimHeaderStruct* g_armageddonSmackIndex;
AnimHeaderStruct* AnimHeader;
i32 g_installedSmackCount;
i32 numAnim;
static i32 RedShift;
static i32 RedBits;
static i32 GreenShift;
static i32 GreenBits;
static i32 BlueShift;
static i32 BlueBits;
i32 videoPauseStack = 0;
HANDLE g_expansionVideoFile = NULL;
HANDLE g_installedVideoFile = NULL;
HANDLE AnimFile = NULL;
static i32 insideNextFrame = 0;
static i32 bSmackSound = 0;
u8 SmackManager::PlayingSmacker = 0;              // SmackDoFrame is allowed

// Only service pending sound requests. The on argument has no effect.
void VideoSoundOnOff(i32 on)
{
    if (SmackManager::g_playingSmackState.m_smack
        || SmackManager::g_playingSmackState.m_smack2
        || BinkManager::playingBINK.bink
        || BinkManager::playingBINK.bink2)
        gpSoundManager->service_sounds();
}

void VideoRealignBuffers()
{
    SmackManager::g_playingSmackState.m_bufferFlags = (GreenBits == BITMAP_GREEN_BITS_565)
                            ? SMACKBUFFER565 : SMACKBUFFER555;
    if (SmackManager::g_playingSmackState.m_smack)
        SmackToBuffer(SmackManager::g_playingSmackState.m_smack, SmackManager::g_playingSmackState.m_x, SmackManager::g_playingSmackState.m_y,
            gpWindowManager->screenBitmap->GetPitch(),
            gpWindowManager->screenBitmap->GetHeight(),
            gpWindowManager->screenBitmap->GetMap(), SmackManager::g_playingSmackState.m_bufferFlags);
    if (SmackManager::g_playingSmackState.m_smack2)
        SmackToBuffer(SmackManager::g_playingSmackState.m_smack2, SmackManager::g_playingSmackState.m_x, SmackManager::g_playingSmackState.m_y,
            gpWindowManager->screenBitmap->GetPitch(),
            gpWindowManager->screenBitmap->GetHeight(),
            gpWindowManager->screenBitmap->GetMap(), SmackManager::g_playingSmackState.m_bufferFlags);
    BinkManager::SurfaceType = BinkDDSurfaceType(lpBackBuffer);
    BinkManager::playingBINK.screen = gpWindowManager->screenBitmap->GetMap(
        BinkManager::playingBINK.x, BinkManager::playingBINK.y);
    BinkManager::playingBINK.pitch = gpWindowManager->screenBitmap->GetPitch();
    BinkManager::playingBINK.height = gpWindowManager->screenBitmap->GetHeight();
}

i32 VideoPlay(i32 id, i32 x, i32 y, i32 w, i32 h)
{
    if (id < VIDEO_ID_3DO_LOGO
        || (SmackManager::SmackOptions[id].m_useBink && gConfig.PreferBink
            && (id != VIDEO_ID_CREDITS
                || g_installedGameContext == GAME_CONTEXT_SOD
                || g_installedGameContext == GAME_CONTEXT_COMPLETE)))
        return BinkManager::PlayBink(id, x, y, w, h);
    return SmackManager::PlaySmacker(id, x, y, w, h);
}

// autoDraw lets each decoder refresh the screen after decoding. Only
// Smacker supports disabling automatic frame advance.
void VideoOpen(i32 id, i32 x, i32 y, i32 w, i32 h, i32 loop, bool autoDraw,
               bool advance)
{
    if (id < VIDEO_ID_3DO_LOGO
        || (SmackManager::SmackOptions[id].m_useBink && gConfig.PreferBink
            && (id != VIDEO_ID_CREDITS
                || g_installedGameContext == GAME_CONTEXT_SOD
                || g_installedGameContext == GAME_CONTEXT_COMPLETE)))
        BinkManager::OpenBink(id, x, y, w, h, loop, autoDraw);
    else
        SmackManager::OpenSmacker(id, x, y, w, h, loop, autoDraw, advance);
}

void VideoClose()
{
    while (videoPauseStack != 0)
        VideoResume();
    gpSoundManager->service_sounds();
    SmackManager::CloseSmacker();
    BinkManager::CloseBink();
}

void VideoNextFrame()
{
    if (insideNextFrame)
        return;
    insideNextFrame = 1;
    if (SmackManager::g_playingSmackState.m_smack || SmackManager::g_playingSmackState.m_smack2) {
        if (!SmackManager::g_playingSmackState.m_paused)
            SmackManager::NextSmackerFrame();
    }
    if (BinkManager::playingBINK.bink || BinkManager::playingBINK.bink2) {
        if (!BinkManager::playingBINK.paused)
            BinkManager::NextBinkFrame();
    }
    Era::lowerMenuList();
    insideNextFrame = 0;
}

void VideoDrawCurrentFrame()
{
    // Open draws a modal dialog before the window manager links it above
    // the menu. A paused or absent video has no frame to repaint. Lifting
    // the menu here would paint its notifications over the new dialog.
    if (!VideoPlaying())
        return;
    Era::liftMenuList();
    if (SmackManager::g_playingSmackState.m_smack || SmackManager::g_playingSmackState.m_smack2) {
        if (!SmackManager::g_playingSmackState.m_paused)
            SmackManager::DrawCurrentSmackFrame();
    }
    if (BinkManager::playingBINK.bink || BinkManager::playingBINK.bink2) {
        if (!BinkManager::playingBINK.paused)
            BinkManager::DrawCurrentBinkFrame();
    }
    Era::lowerMenuList();
}

void VideoPause()
{
    if (++videoPauseStack > 1)
        return;
    if (SmackManager::g_playingSmackState.m_smack || SmackManager::g_playingSmackState.m_smack2)
        SmackManager::g_playingSmackState.m_paused = 1;
    if (BinkManager::playingBINK.bink) {
        BinkManager::playingBINK.paused = 1;
        BinkPause(BinkManager::playingBINK.bink, 1);
    }
    if (BinkManager::playingBINK.bink2) {
        BinkManager::playingBINK.paused = 1;
        BinkPause(BinkManager::playingBINK.bink2, 1);
    }
    VideoSoundOnOff(0);
}

void VideoResume()
{
    if (!videoPauseStack || --videoPauseStack)
        return;
    if (SmackManager::g_playingSmackState.m_smack || SmackManager::g_playingSmackState.m_smack2)
        SmackManager::g_playingSmackState.m_paused = 0;
    if (BinkManager::playingBINK.bink) {
        BinkManager::playingBINK.paused = 0;
        BinkPause(BinkManager::playingBINK.bink, 0);
    }
    if (BinkManager::playingBINK.bink2) {
        BinkManager::playingBINK.paused = 0;
        BinkPause(BinkManager::playingBINK.bink2, 0);
    }
    VideoSoundOnOff(1);
}

void VideoRestart()
{
    SmackManager::RestartSmack();
    BinkManager::RestartBink();
}

bool VideoNeedsUpdate()
{
    if (SmackManager::g_playingSmackState.m_smack || SmackManager::g_playingSmackState.m_smack2)
        return SmackManager::needsUpdate && !SmackManager::g_playingSmackState.m_paused;
    else if (BinkManager::playingBINK.bink || BinkManager::playingBINK.bink2)
        return BinkManager::needsUpdate && !BinkManager::playingBINK.paused;
    return false;
}

bool VideoPlaying()
{
    if ((SmackManager::g_playingSmackState.m_smack || SmackManager::g_playingSmackState.m_smack2) && !SmackManager::g_playingSmackState.m_paused)
        return true;
    if ((BinkManager::playingBINK.bink || BinkManager::playingBINK.bink2) && !BinkManager::playingBINK.paused)
        return true;
    return false;
}

// The NWC logo fills the 800x600 client area. All other movies combine
// the changed rectangles into a single screen update.
//
// Retail bug: both codecs move the origin before computing the old right
// and bottom edges. A move left or up can lose part of the update.
//
//             1  3  5    10
//     first         [----)
//     next    [-)
//     result  [----)       x = 1, width still 5
void VideoDrawRects()
{
    if ((SmackManager::g_playingSmackState.m_smack || SmackManager::g_playingSmackState.m_smack2) && !SmackManager::g_playingSmackState.m_paused) {
        Smack* smk;

        smk = NULL;
        if (SmackManager::g_playingSmackState.m_smack)
            smk = SmackManager::g_playingSmackState.m_smack;
        else if (SmackManager::g_playingSmackState.m_smack2)
            smk = SmackManager::g_playingSmackState.m_smack2;
        SmackToBufferRect(smk, SmackManager::g_playingSmackState.m_bufferFlags);
        i32 x = smk->LastRectx;
        i32 y = smk->LastRecty;
        i32 w = smk->LastRectw;
        i32 h = smk->LastRecth;
        i32 edge;
        while (SmackToBufferRect(smk, SmackManager::g_playingSmackState.m_bufferFlags)) {
            if (smk->LastRectx < x)
                x = smk->LastRectx;
            if (smk->LastRecty < y)
                y = smk->LastRecty;
            edge = smk->LastRectw + smk->LastRectx;
            if (edge > w + x)
                w = edge - x;
            edge = smk->LastRecth + smk->LastRecty;
            if (edge > h + y)
                h = edge - y;
        }
        gpWindowManager->UpdateScreen(x, y, w, h);
    } else if ((BinkManager::playingBINK.bink || BinkManager::playingBINK.bink2) && !BinkManager::playingBINK.paused) {
        HBINK bnk;

        bnk = BinkManager::playingBINK.bink2;
        if (BinkManager::playingBINK.bink)
            bnk = BinkManager::playingBINK.bink;
        if (BinkManager::playingBINK.id != VIDEO_ID_NWC_LOGO) {
            BinkGetRects(bnk, BinkManager::SurfaceType);
            BINKRECT* rect = &bnk->FrameRects[0];
            i32 x = rect->Left;
            i32 y = rect->Top;
            i32 w = rect->Width;
            i32 h = rect->Height;
            i32 edge;
            for (i32 i = 1; i < bnk->NumRects; i++) {
                rect = &bnk->FrameRects[i];
                if (rect->Left < x)
                    x = rect->Left;
                if (rect->Top < y)
                    y = rect->Top;
                edge = rect->Width + rect->Left;
                if (edge > w + x)
                    w = edge - x;
                edge = rect->Height + rect->Top;
                if (edge > h + y)
                    h = edge - y;
            }
            gpWindowManager->UpdateScreen(BinkManager::playingBINK.x + x, BinkManager::playingBINK.y + y, w, h);
        } else {
            RECT dst;
            RECT src;
            POINT pt;
            HRESULT hr;
            DDSURFACEDESC ddsd;

            pt.x = Era::fieldLeft();
            pt.y = Era::fieldTop();
            ClientToScreen(hwndApp, &pt);
            dst.left = 0;
            dst.top = 0;
            dst.right = SCREEN_WIDTH;
            dst.bottom = SCREEN_HEIGHT;
            OffsetRect(&dst, pt.x, pt.y);
            src.left = 0;
            src.top = 0;
            src.right = bnk->Width;
            src.bottom = bnk->Height;
            Bitmap16Bit* display = Era::battleDisplay();
            if (display) {
                gpWindowManager->screenBitmap->Draw(0, 0, src.right, src.bottom, display,
                                                    Era::fieldLeft(), Era::fieldTop(), false);
                OffsetRect(&src, Era::fieldLeft(), Era::fieldTop());
            }
            hr = lpBackBuffer->Unlock(NULL);
            if (hr != 0)
                return;
            hr = lpFrontBuffer->Blt(&dst, lpBackBuffer, &src, DDBLT_WAIT, NULL);
            memset(&ddsd, 0, sizeof(ddsd));
            ddsd.dwSize = sizeof(ddsd);
            hr = lpBackBuffer->Lock(NULL, &ddsd, DDLOCK_WAIT, NULL);
            // This path bypasses RobAppBlit. DirectDraw can supply another
            // address or pitch after the movie frame is presented.
            if (display && hr == DD_OK)
                display->reference(ddsd.dwWidth, ddsd.dwHeight, ddsd.lPitch,
                                   static_cast<u16*>(ddsd.lpSurface));
        }
    }
    SmackManager::needsUpdate = BinkManager::needsUpdate = false;
}

void VideoShutDown()
{
    SmackManager::CloseSmacker();
    BinkManager::CloseBink();
    if (AnimFile)
        CloseHandle(AnimFile);
    if (g_installedVideoFile)
        CloseHandle(g_installedVideoFile);
    if (g_expansionVideoFile)
        CloseHandle(g_expansionVideoFile);
    AnimFile = g_installedVideoFile = g_expansionVideoFile = NULL;
}

// The install scan tries this path on each candidate drive. The sound
// loader changes the extension from .vid to .snd.
std::string get_video_file_name()
{
    std::string path;
    path = g_archiveDriveLetter;
    path += '\xe3';
    path += '\xad';
    path += '\xa9';
    path += '\xac';
    path += '\xb2';
    path += '\xae';
    path += '\xab';
    path += '\xfc';
    path += '\xd6';
    path += '\xbe';
    path += '\xa2';
    path += '\xac';
    path += '\xaa';
    path += '\x82';
    path += '\xa7';
    path += '\xbc';
    path += '\xf8';
    path += '\xb6';
    path += '\xba';
    path += '\xba';
    path += '\xf2';
    path += '\xa4';
    path += '\xbd';
    path += '\xb0';
    path += '\xbd';
    path[1] ^= '\xd9';
    path[2] ^= '\xc5';
    path[3] ^= '\xcc';
    path[4] ^= '\xde';
    path[5] ^= '\xdd';
    path[6] ^= '\xcb';
    path[7] ^= '\xd8';
    path[8] ^= '\xcf';
    path[9] ^= '\x8a';
    path[10] ^= '\xda';
    path[11] ^= '\xc3';
    path[12] ^= '\xd8';
    path[13] ^= '\xcb';
    path[14] ^= '\xde';
    path[15] ^= '\xcf';
    path[16] ^= '\xd9';
    path[17] ^= '\x8a';
    path[18] ^= '\xd9';
    path[19] ^= '\xdf';
    path[20] ^= '\xc9';
    path[21] ^= '\xc1';
    path[22] ^= '\x8a';
    path[23] ^= '\xcb';
    path[24] ^= '\xd9';
    path[25] ^= '\xd9';
    return path;
}

// VID directories supply a start offset. SND rows also specify a length.
static bool fitsMediaArchive(const AnimHeaderStruct&, DWORD available)
{
    return available > 0;
}

static bool fitsMediaArchive(const SoundHeaderStruct& sound, DWORD available)
{
    return sound.size >= 0 && u32(sound.size) <= available;
}

// Installed SND and VID files both start with a four-byte count. Check
// the whole index fits in the file before allocating an array for it.
template<class Entry>
static bool readMediaIndex(HANDLE file, Entry*& index, i32& count)
{
    DWORD bytes, high;
    DWORD size = GetFileSize(file, &high);
    i32 entries;
    if (size == INVALID_FILE_SIZE || high || size < sizeof(entries)
        || !ReadFile(file, &entries, sizeof(entries), &bytes, NULL)
        || bytes != sizeof(entries) || entries <= 0
        || u32(entries) > (size - sizeof(entries)) / sizeof(Entry))
        return false;
    Entry* data = new Entry[entries];
    DWORD length = entries * sizeof(Entry);
    if (!ReadFile(file, data, length, &bytes, NULL) || bytes != length) {
        delete[] data;
        return false;
    }
    for (i32 i = 0; i < entries; ++i) {
        const Entry& entry = data[i];
        if (!memchr(entry.filename, 0, sizeof(entry.filename)) || entry.offset < 0
            || u32(entry.offset) < sizeof(entries) + length || u32(entry.offset) > size
            || !fitsMediaArchive(entry, size - entry.offset)) {
            delete[] data;
            return false;
        }
    }
    index = data;
    count = entries;
    return true;
}

static void mediaOpenError(i32 message, i32 title)
{
    if (GameText)
        MessageBoxA(hwndApp, (*GameText)[message], (*GameText)[title], MB_OK);
}

static bool LoadAnimHeaders(bool optical)
{
#if HOMM3_CHECK_GAME_DISC
    if (optical) {
        DWORD nread;
        AnimFile = CreateFileA(get_video_file_name().c_str(), GENERIC_READ,
            FILE_SHARE_READ, NULL, OPEN_EXISTING,
            FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
        if (AnimFile != INVALID_HANDLE_VALUE) {
            ReadFile(AnimFile, &numAnim, sizeof(numAnim), &nread, NULL);
            AnimHeader = new AnimHeaderStruct[numAnim + 2];
            ReadFile(AnimFile, AnimHeader, sizeof(AnimHeaderStruct) * numAnim, &nread, NULL);
        } else {
            AnimFile = NULL;
        }
    }
#endif

    if (g_installedGameContext == GAME_CONTEXT_AB
        || g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        g_expansionVideoFile = CreateFileA("data\\h3ab_ahd.vid", GENERIC_READ,
            FILE_SHARE_READ, NULL, OPEN_EXISTING,
            FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
        if (g_expansionVideoFile == INVALID_HANDLE_VALUE) {
            g_expansionVideoFile = NULL;
            mediaOpenError(GENERAL_TEXT_VIDEO_FILE_OPEN_ERROR, GENERAL_TEXT_VIDEO_FILE_ERROR);
            return false;
        }
        if (!readMediaIndex(g_expansionVideoFile, g_armageddonSmackIndex, g_armageddonSmackEntryCount))
            return false;
    }

    g_installedVideoFile = CreateFileA("data\\Video.vid", GENERIC_READ, FILE_SHARE_READ,
        NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
    if (g_installedVideoFile == INVALID_HANDLE_VALUE) {
        g_installedVideoFile = NULL;
        mediaOpenError(GENERAL_TEXT_VIDEO_FILE_OPEN_ERROR, GENERAL_TEXT_VIDEO_FILE_ERROR);
        return false;
    }
    return readMediaIndex(g_installedVideoFile, g_installedSmackIndex, g_installedSmackCount);
}

void DeleteAnimHeaders()
{
    numAnim = g_installedSmackCount = g_armageddonSmackEntryCount = 0;
    if (AnimHeader) {
        delete[] AnimHeader;
        AnimHeader = NULL;
    }
    if (g_installedSmackIndex) {
        delete[] g_installedSmackIndex;
        g_installedSmackIndex = NULL;
    }
    if (g_armageddonSmackIndex) {
        delete[] g_armageddonSmackIndex;
        g_armageddonSmackIndex = NULL;
    }
}

static bool LoadSoundHeaders(bool optical)
{
    SoundFile = CreateFileA("data\\heroes3.snd", GENERIC_READ, FILE_SHARE_READ,
        NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
    if (SoundFile == INVALID_HANDLE_VALUE) {
        mediaOpenError(GENERAL_TEXT_SOUND_ARCHIVE_OPEN_ERROR, GENERAL_TEXT_SOUND_FILE_ERROR);
        return false;
    }
    if (!readMediaIndex(SoundFile, SoundHeader, numSound))
        return false;

    if (g_installedGameContext == GAME_CONTEXT_AB
        || g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        SoundFileCD = CreateFileA("data\\h3ab_ahd.snd", GENERIC_READ,
            FILE_SHARE_READ, NULL, OPEN_EXISTING,
            FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
        if (SoundFileCD == INVALID_HANDLE_VALUE) {
            mediaOpenError(GENERAL_TEXT_SOUND_ARCHIVE_OPEN_ERROR, GENERAL_TEXT_SOUND_FILE_ERROR);
            return false;
        }
        if (!readMediaIndex(SoundFileCD, SoundHeaderCD, numSoundCD))
            return false;
    }

#if HOMM3_CHECK_GAME_DISC
    if (!optical)
        return true;
    DWORD nread;
    char path[52];
    strcpy(path, get_video_file_name().c_str());
    strtok(path, ".");
    strcat(path, ".snd");
    g_discSoundFile = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
    if (g_discSoundFile != INVALID_HANDLE_VALUE) {
        ReadFile(g_discSoundFile, &g_discSoundEntryCount, sizeof(g_discSoundEntryCount), &nread, NULL);
        g_discSoundHeaders = new SoundHeaderStruct[g_discSoundEntryCount + 2];
        ReadFile(g_discSoundFile, g_discSoundHeaders,
            sizeof(SoundHeaderStruct) * g_discSoundEntryCount, &nread, NULL);
    }
#endif
    return true;
}

// The launcher supplies a Complete installation. Its four LOD archives
// have already been opened by ResourceManager. Require both the base
// and expansion sound and video archives before accepting local media.
bool OpenGameMedia(i32& source)
{
    bool installed = Era::profileDirectory() && g_installedGameContext == GAME_CONTEXT_COMPLETE;
    i32 media = installed ? CD_ROM_NOT_REQUIRED : SetupCDDrive();
    if (!LoadAnimHeaders(!installed) || !LoadSoundHeaders(!installed)) {
        VideoShutDown();
        DeleteAnimHeaders();
        DeleteSoundHeaders();
        return false;
    }
    source = media;
    return true;
}

void DeleteSoundHeaders()
{
    numSound = numSoundCD = g_discSoundEntryCount = 0;
    if (SoundFile != INVALID_HANDLE_VALUE) {
        CloseHandle(SoundFile);
        SoundFile = INVALID_HANDLE_VALUE;
    }
    if (SoundHeader) {
        delete[] SoundHeader;
        SoundHeader = NULL;
    }
    if (SoundFileCD != INVALID_HANDLE_VALUE) {
        CloseHandle(SoundFileCD);
        SoundFileCD = INVALID_HANDLE_VALUE;
    }
    if (SoundHeaderCD) {
        delete[] SoundHeaderCD;
        SoundHeaderCD = NULL;
    }
    if (g_discSoundFile != INVALID_HANDLE_VALUE) {
        CloseHandle(g_discSoundFile);
        g_discSoundFile = INVALID_HANDLE_VALUE;
    }
    if (g_discSoundHeaders) {
        delete[] g_discSoundHeaders;
        g_discSoundHeaders = NULL;
    }
}

// Armageddon's Blade looks in its own archive first.
Smack* GetSmackFilePtr(const char* filename, i32 trackMask, i32 videoMode)
{
    i32 i;
    char name[40];

    strcpy(name, filename);
    strcat(name, ".smk");

    if (g_installedGameContext == GAME_CONTEXT_AB) {
        for (i = 0; i < g_armageddonSmackEntryCount; i++) {
            if (stricmp(g_armageddonSmackIndex[i].filename, name) == 0) {
                gpSoundManager->service_sounds();
                SetFilePointer(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, NULL,
                    FILE_BEGIN);
                return SmackOpen(static_cast<const char*>(g_expansionVideoFile),
                    trackMask | videoMode | SMACKFILEHANDLE | SMACKLOADEXTRA
                        | SMACKNEEDVOLUME, SMACKAUTOEXTRA);
            }
        }
    }

    for (i = 0; i < g_installedSmackCount; i++) {
        if (stricmp(g_installedSmackIndex[i].filename, name) == 0) {
            gpSoundManager->service_sounds();
            SetFilePointer(g_installedVideoFile, g_installedSmackIndex[i].offset, NULL, FILE_BEGIN);
            return SmackOpen(static_cast<const char*>(g_installedVideoFile),
                trackMask | videoMode | SMACKFILEHANDLE | SMACKLOADEXTRA
                    | SMACKNEEDVOLUME, SMACKAUTOEXTRA);
        }
    }

    if (AnimFile) {
        for (i = 0; i < numAnim; i++) {
            if (stricmp(AnimHeader[i].filename, name) == 0) {
                gpSoundManager->service_sounds();
                SetFilePointer(AnimFile, AnimHeader[i].offset, NULL,
                    FILE_BEGIN);
                return SmackOpen(static_cast<const char*>(AnimFile),
                    trackMask | videoMode | SMACKFILEHANDLE | SMACKLOADEXTRA
                        | SMACKNEEDVOLUME, SMACKAUTOEXTRA);
            }
        }
    }

    if (g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        for (i = 0; i < g_armageddonSmackEntryCount; i++) {
            if (stricmp(g_armageddonSmackIndex[i].filename, name) == 0) {
                gpSoundManager->service_sounds();
                SetFilePointer(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, NULL,
                    FILE_BEGIN);
                return SmackOpen(static_cast<const char*>(g_expansionVideoFile),
                    trackMask | videoMode | SMACKFILEHANDLE | SMACKLOADEXTRA
                        | SMACKNEEDVOLUME, SMACKAUTOEXTRA);
            }
        }
    }
    return NULL;
}

void SmackManager::SetPixelFormat(u32 red_mask,
                                  u32 green_mask,
                                  u32 blue_mask)
{
    RedShift = 0;
    while (!(red_mask & 1) && red_mask) {
        ++RedShift;
        red_mask >>= 1;
    }
    RedBits = 0;
    while (red_mask) {
        ++RedBits;
        red_mask >>= 1;
    }

    GreenShift = 0;
    while (!(green_mask & 1) && green_mask) {
        ++GreenShift;
        green_mask >>= 1;
    }
    GreenBits = 0;
    while (green_mask) {
        ++GreenBits;
        green_mask >>= 1;
    }

    BlueShift = 0;
    while (!(blue_mask & 1) && blue_mask) {
        ++BlueShift;
        blue_mask >>= 1;
    }
    BlueBits = 0;
    while (blue_mask) {
        ++BlueBits;
        blue_mask >>= 1;
    }
}

void SmackManager::OpenSmacker(i32 id, i32 x, i32 y, i32 w, i32 h, i32 loop,
                               bool autoDraw, bool advance)
{
    if (gbNoSound != 0 || gpSoundManager->ds == NULL
        || gConfig.soundOn == 0)
        bSmackSound = 0;
    else
        bSmackSound = 1;

    VideoClose();
    SmackUseMMX(1);

    u32 trackMask = bSmackSound ? SMACKTRACKS : 0;
    u32 videoMode =
        SmackManager::SmackOptions[SmackManager::bSmackNum].m_noFrameSkip
            ? SMACKPRELOADALL : 0;

    SmackManager::g_playingSmackState.m_bufferFlags = (GreenBits == BITMAP_GREEN_BITS_565)
                            ? SMACKBUFFER565 : SMACKBUFFER555;
    SmackManager::g_playingSmackState.m_paused = 0;
    SmackManager::g_playingSmackState.m_advance = advance;
    SmackManager::g_playingSmackState.m_id = id;
    SmackManager::g_playingSmackState.m_smack2 = NULL;

    if (SmackManager::SmackOptions[id].hasLoop()) {
        SmackManager::g_playingSmackState.m_smack2 = GetSmackFilePtr(SmackManager::SmackOptions[id].m_loopStem,
            trackMask, SMACKPRELOADALL);
        if (!SmackManager::g_playingSmackState.m_smack2) {
            VideoClose();
            return;
        }
        SmackVolumePan(SmackManager::g_playingSmackState.m_smack2, SMACKTRACKS,
            3640 * gConfig.soundOn, 0x8000);
        SmackToBuffer(SmackManager::g_playingSmackState.m_smack2, x, y,
            gpWindowManager->screenBitmap->GetPitch(),
            gpWindowManager->screenBitmap->GetHeight(),
            gpWindowManager->screenBitmap->GetMap(), SmackManager::g_playingSmackState.m_bufferFlags);
    }

    SmackManager::g_playingSmackState.m_smack = GetSmackFilePtr(SmackManager::SmackOptions[id].m_mainStem,
        trackMask, videoMode);
    if (!SmackManager::g_playingSmackState.m_smack) {
        VideoClose();
        return;
    }

    SmackManager::updateScreen = autoDraw;
    if (w <= 0)
        w = SmackManager::g_playingSmackState.m_smack->Width;
    if (h <= 0)
        h = SmackManager::g_playingSmackState.m_smack->Height;
    SmackManager::g_playingSmackState.m_x = x;
    SmackManager::g_playingSmackState.m_y = y;
    SmackManager::g_playingSmackState.m_w = w;
    SmackManager::g_playingSmackState.m_h = h;
    SmackManager::g_playingSmackState.m_loop = loop;
    SmackVolumePan(SmackManager::g_playingSmackState.m_smack, SMACKTRACKS,
        3640 * gConfig.soundOn, 0x8000);
    SmackToBuffer(SmackManager::g_playingSmackState.m_smack, x, y,
        gpWindowManager->screenBitmap->GetPitch(),
        gpWindowManager->screenBitmap->GetHeight(),
        gpWindowManager->screenBitmap->GetMap(), SmackManager::g_playingSmackState.m_bufferFlags);
    if (SmackManager::g_playingSmackState.m_smack2)
        SmackToBuffer(SmackManager::g_playingSmackState.m_smack2, x, y,
            gpWindowManager->screenBitmap->GetPitch(),
            gpWindowManager->screenBitmap->GetHeight(),
            gpWindowManager->screenBitmap->GetMap(), SmackManager::g_playingSmackState.m_bufferFlags);
    SmackManager::PlayingSmacker = 1;
}

namespace SmackManager {
// Decode into the buffer. VideoDrawRects handles screen updates.
void DrawCurrentSmackFrame()
{
    if (SmackManager::g_playingSmackState.m_smack && SmackManager::PlayingSmacker && !SmackManager::g_playingSmackState.m_paused)
        SmackDoFrame(SmackManager::g_playingSmackState.m_smack);
}

void RestartSmack()
{
    if (SmackManager::g_playingSmackState.m_smack) {
        SmackGoto(SmackManager::g_playingSmackState.m_smack, 1);
        SmackDoFrame(SmackManager::g_playingSmackState.m_smack);
    }
}

// At the end of the main clip, either close the movie or keep looping.
// A looping movie switches to the second clip if it has one.
void NextSmackerFrame()
{
    Smack* smk = NULL;
    if (SmackManager::g_playingSmackState.m_smack)
        smk = SmackManager::g_playingSmackState.m_smack;
    else if (SmackManager::g_playingSmackState.m_smack2)
        smk = SmackManager::g_playingSmackState.m_smack2;
    SmackManager::needsUpdate = smk && SmackManager::PlayingSmacker && !SmackWait(smk) && SmackManager::g_playingSmackState.m_advance;
    if (SmackManager::needsUpdate && !SmackManager::g_playingSmackState.m_paused) {
        Era::liftMenuList();
        SmackDoFrame(smk);
        if (smk->FrameNum < smk->Frames - 1) {
            SmackNextFrame(smk);
        } else if (SmackManager::g_playingSmackState.m_loop) {
            if (SmackManager::g_playingSmackState.m_smack && SmackManager::g_playingSmackState.m_smack2) {
                if (SmackManager::SmackOptions[SmackManager::g_playingSmackState.m_id].m_fadeOut)
                    gpWindowManager->FadeScreen(
                        FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);
                gpSoundManager->service_sounds();
                SmackClose(SmackManager::g_playingSmackState.m_smack);
                SmackManager::g_playingSmackState.m_smack = NULL;
                smk = SmackManager::g_playingSmackState.m_smack2;
                if (SmackManager::SmackOptions[SmackManager::g_playingSmackState.m_id].m_fadeInSecondClip) {
                    SmackDoFrame(smk);
                    gpWindowManager->FadeScreen(
                        FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);
                }
            } else {
                SmackNextFrame(smk);
            }
        } else {
            CloseSmacker();
            if (SmackManager::SmackOptions[SmackManager::g_playingSmackState.m_id].m_fadeOut)
                gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);
            else
                gpWindowManager->UpdateScreen();
            return;
        }
        if (SmackManager::updateScreen)
            VideoDrawRects();
    }
}

void CloseSmacker()
{
    if (SmackManager::g_playingSmackState.m_smack)
        SmackClose(SmackManager::g_playingSmackState.m_smack);
    if (SmackManager::g_playingSmackState.m_smack2)
        SmackClose(SmackManager::g_playingSmackState.m_smack2);
    SmackManager::g_playingSmackState.m_smack
        = SmackManager::g_playingSmackState.m_smack2 = NULL;
    SmackManager::g_playingSmackState.m_paused = 0;
    SmackManager::PlayingSmacker = 0;
    SmackManager::needsUpdate = false;
}

static u8 playSmackerCore(i32 id, i32 x, i32 y, i32 w, i32 h);

i32 PlaySmacker(i32 id, i32 x, i32 y, i32 w, i32 h)
{
    gpSoundManager->m_playSounds = 1;
    u8 result = playSmackerCore(id, x, y, w, h);
    PlayingSmacker = SmackManager::g_playingSmackState.m_paused = 0;
    return result;
}

void SetSmackFrame(i32 frame)
{
    if (SmackManager::g_playingSmackState.m_smack && SmackManager::PlayingSmacker)
        SmackGoto(SmackManager::g_playingSmackState.m_smack, frame);
}

// Center the clip and pump input until playback finishes. On the first
// run, ignore attempts to skip the movie. F4 never skips a movie.
static u8 playSmackerCore(i32 id, i32 x, i32 y, i32 w, i32 h)
{
    message msg;
    bool aborted;

    SmackManager::OpenSmacker(id, x, y, w, h, 0, false, true);
    if (!SmackManager::g_playingSmackState.m_smack)
        return 0;

    gpMouseManager->HidePointer();
    if (w < 0)
        w = SmackManager::g_playingSmackState.m_smack->Width;
    if (h < 0)
        h = SmackManager::g_playingSmackState.m_smack->Height;
    x = SmackManager::g_playingSmackState.m_x =
        x + (w - SmackManager::g_playingSmackState.m_smack->Width) / 2;
    y = SmackManager::g_playingSmackState.m_y =
        y + (h - SmackManager::g_playingSmackState.m_smack->Height) / 2;
    SmackToBuffer(SmackManager::g_playingSmackState.m_smack, SmackManager::g_playingSmackState.m_x, SmackManager::g_playingSmackState.m_y,
        gpWindowManager->screenBitmap->GetPitch(),
        gpWindowManager->screenBitmap->GetHeight(),
        gpWindowManager->screenBitmap->GetMap(), SmackManager::g_playingSmackState.m_bufferFlags);
    aborted = false;
    gpInputManager->Flush();
    while (!aborted && SmackManager::g_playingSmackState.m_smack) {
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
    SmackManager::CloseSmacker();
    if (aborted && SmackManager::SmackOptions[id].m_fadeOut)
        gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);
    else
        gpWindowManager->UpdateScreen(x, y, w, h);
    gpMouseManager->ShowPointer(false);
    return !aborted;
}
}  // namespace SmackManager
