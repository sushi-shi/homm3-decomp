// Each movie has a main clip and may have a second clip that loops.
// The two codecs keep separate playback state.

#include "va.h"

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
#include "mousemgr.h"
#include "prefs.h"
#include "resourcemanager_archive.h"
#include "screen.h"
#include "soundmgr.h"
#include "textresource.h"
#include "wingraph.h"
#include "winmgr.h"

// The install scan tries each candidate drive here.
DATA(0x006839b8) char g_archiveDriveLetter = 'd';
// SoD 3.1 (replaced in Complete): Credits can use Bink with the player's
// permission. Complete always uses Smacker for this clip.
// Rows 43 and 44 both name NeutralC. Row 98 names Evil2C between
// H3x2_HSa and H3x2_HSc.
//
// Evidence: the HD Edition names the per-video table VideoOpen and VideoPlay
// index SmackManager::SmackOptions. Its 53 RoE rows of 36 bytes open with the
// same stems and flag ("win3", ""; "losecstl", "losecslp").
DATA(0x006839c0) SVideoDescriptor SmackManager::SmackOptions[141] = {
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

// Evidence: DC names the six channel widths and shifts, bSmackSound,
// insideNextFrame and bSmackNum. The Windows bindings follow their use
// in the pixel masks, track selection, reentry guard and table lookup.
// DC also names the three playback flags. Windows reads PlayingSmacker
// as a byte.
DATA(0x0069fdf4) bool SmackManager::updateScreen;     // OpenSmacker requests automatic screen updates
DATA(0x0069fdf5) bool SmackManager::needsUpdate;        // decoded frame awaits a blit
// Evidence: Mac and Windows share an eleven-field playback record.
// Its name is inferred from the Windows data order.
DATA(0x0069fdf8) SmackManager::SmackManagerStruct SmackManager::g_playingSmackState;
// Evidence: DC and Windows place these statics in SmackManager.
namespace SmackManager {
// Retail bug: this stays zero, so every main clip uses the first row's
// preload setting. OpenSmacker always preloads the second clip.
DATA(0x0069fdec) static unsigned char bSmackNum;
// Evidence: DC names these two statics. Neither has a Windows reader.
DATA(0x0069fdf0) static int gbPlayedThrough;
DATA(0x0069fdf6) static unsigned char bMainDone;
}
// Each archive has its own directory of movie names and offsets.
//
// Evidence: DC's DeleteAnimHeaders frees AnimHeader before VideoHeader.
// The first two Windows frees cover disc then installed directories.
// Only AnimHeader and numAnim fit the Windows data order.
DATA(0x0069fde0) AnimHeaderStruct* g_installedSmackIndex;
DATA(0x0069fde4) int g_armageddonSmackEntryCount;
DATA(0x0069fe28) AnimHeaderStruct* g_armageddonSmackIndex;
DATA(0x0069fe2c) AnimHeaderStruct* AnimHeader;
DATA(0x0069fe34) int g_installedSmackCount;
DATA(0x0069fe3c) int numAnim;
DATA(0x0069fddc) static int RedShift;
DATA(0x0069fdd8) static int RedBits;
DATA(0x0069fe40) static int GreenShift;
DATA(0x0069fe30) static int GreenBits;
DATA(0x0069fde8) static int BlueShift;
DATA(0x0069fe38) static int BlueBits;
// Evidence: DC initializes these globals explicitly in this order.
// Windows adds a third archive handle.
DATA(0x0069fe44) int videoPauseStack = 0;
DATA(0x0069fe48) HANDLE g_expansionVideoFile = NULL;
DATA(0x0069fe4c) HANDLE g_installedVideoFile = NULL;
// Evidence: LoadAnimHeaders associates AnimFile with the selected disc.
DATA(0x0069fe50) HANDLE AnimFile = NULL;
DATA(0x0069fe54) static int insideNextFrame = 0;  // DC insideNextFrame: reentry latch
// DC bSmackSound. OpenSmacker publishes whether Miles and user sound are live,
// then uses it to select the 0xfe000 Smacker track mask.
DATA(0x0069fe58) static int bSmackSound = 0;
// Dreamcast's PlayingSmacker is bool; the SoD 3.1 /Od PlaySmacker
// (0x691740) copies the cleared paused word into it as a byte, without the
// bool normalization, so the Windows flag is an unsigned char.
DATA(0x0069fe5c) unsigned char SmackManager::PlayingSmacker = 0;   // SmackDoFrame is allowed

// Only service pending sound requests. The on argument has no effect.
VA(0x005971b0, 0x3B)
DC_ADDRESS(0x14ac30, 0x4)
MAC_ADDRESS(0x25e3f8, 0x6c)
OD_ADDRESS(0x68f0a0, 0xa4)
DC_LOC(75, 28)  // DC stub
void VideoSoundOnOff(int on)
{
    // Dead in retail (never read; SoD 3.1 /Od 0x68f0a0, unconfirmed in
    // Complete): each branch saves the first active clip in a local.
    if (SmackManager::g_playingSmackState.m_smack || SmackManager::g_playingSmackState.m_smack2) {
        Smack* smack = NULL;
        if (SmackManager::g_playingSmackState.m_smack)
            smack = SmackManager::g_playingSmackState.m_smack;
        else if (SmackManager::g_playingSmackState.m_smack2)
            smack = SmackManager::g_playingSmackState.m_smack2;
        gpSoundManager->service_sounds();
    } else if (BinkManager::playingBINK.bink || BinkManager::playingBINK.bink2) {
        HBINK bink = NULL;
        if (BinkManager::playingBINK.bink)
            bink = BinkManager::playingBINK.bink;
        else if (BinkManager::playingBINK.bink2)
            bink = BinkManager::playingBINK.bink2;
        gpSoundManager->service_sounds();
    }
}

VA(0x005971f0, 0xD9)
DC_ADDRESS(0x14ac34, 0x4)
MAC_ADDRESS(0x25e464, 0x104)
OD_ADDRESS(0x68f170, 0x136)
DC_LOC(105, 23)  // DC stub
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

VA(0x005972d0, 0x29D)
DC_ADDRESS(0x14ac38, 0x4)
MAC_ADDRESS(0x25e568, 0x7c)
OD_ADDRESS(0x68f300, 0x86)
DC_LOC(130, 3)  // DC stub
int VideoPlay(int id, int x, int y, int w, int h)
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
VA(0x00597570, 0x75)
DC_ADDRESS(0x14ac3c, 0x4)
MAC_ADDRESS(0x25e5e4, 0x7c)
OD_ADDRESS(0x68f3b0, 0x9a)
DC_LOC(143, 3)  // DC stub
void VideoOpen(int id, int x, int y, int w, int h, int loop, bool autoDraw,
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

VA(0x005975f0, 0xE1)
DC_ADDRESS(0x14ac40, 0x4)
MAC_ADDRESS(0x25e660, 0x50)
OD_ADDRESS(0x68f470, 0x35)
DC_LOC(156, 3)  // DC stub
void VideoClose()
{
    while (videoPauseStack != 0)
        VideoResume();
    gpSoundManager->service_sounds();
    SmackManager::CloseSmacker();
    BinkManager::CloseBink();
}

VA(0x005976e0, 0x5E)
DC_ADDRESS(0x14ac44, 0x4)
MAC_ADDRESS(0x25e6b0, 0x98)
OD_ADDRESS(0x68f4c0, 0x6f)
DC_LOC(176, 3)  // DC stub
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
    insideNextFrame = 0;
}

VA(0x00597740, 0x53)
DC_ADDRESS(0x14ac48, 0x4)
MAC_ADDRESS(0x25e748, 0x80)
OD_ADDRESS(0x68f550, 0x50)
DC_LOC(196, 3)  // DC stub
void VideoDrawCurrentFrame()
{
    if (SmackManager::g_playingSmackState.m_smack || SmackManager::g_playingSmackState.m_smack2) {
        if (!SmackManager::g_playingSmackState.m_paused)
            SmackManager::DrawCurrentSmackFrame();
    }
    if (BinkManager::playingBINK.bink || BinkManager::playingBINK.bink2) {
        if (!BinkManager::playingBINK.paused)
            BinkManager::DrawCurrentBinkFrame();
    }
}

VA(0x005977a0, 0xA6)
DC_ADDRESS(0x14ac4c, 0x4)
MAC_ADDRESS(0x25e7c8, 0xbc)
OD_ADDRESS(0x68f5c0, 0x92)
DC_LOC(209, 3)  // DC stub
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

VA(0x00597850, 0xAB)
DC_ADDRESS(0x14ac50, 0x4)
MAC_ADDRESS(0x25e884, 0xc4)
OD_ADDRESS(0x68f680, 0x9b)
DC_LOC(238, 3)  // DC stub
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

VA(0x00597900, 0x23)
DC_ADDRESS(0x14ac54, 0x4)
MAC_ADDRESS(0x25e948, 0x24)
OD_ADDRESS(0x68f750, 0x1a)
DC_LOC(265, 3)  // DC stub
void VideoRestart()
{
    SmackManager::RestartSmack();
    BinkManager::RestartBink();
}

VA(0x00597930, 0x5A)
DC_ADDRESS(0x14ac58, 0x4)
MAC_ADDRESS(0x25e96c, 0x90)
OD_ADDRESS(0x68f770, 0x89)
DC_LOC(274, 3)  // DC stub
bool VideoNeedsUpdate()
{
    if (SmackManager::g_playingSmackState.m_smack || SmackManager::g_playingSmackState.m_smack2)
        return SmackManager::needsUpdate && !SmackManager::g_playingSmackState.m_paused;
    else if (BinkManager::playingBINK.bink || BinkManager::playingBINK.bink2)
        return BinkManager::needsUpdate && !BinkManager::playingBINK.paused;
    return false;
}

VA(0x00597990, 0x3F)
DC_ADDRESS(0x14ac5c, 0x4)
MAC_ADDRESS(0x25e9fc, 0x68)
OD_ADDRESS(0x68f820, 0x50)
DC_LOC(288, 3)  // DC stub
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
//
// Evidence: Mac 0x25ea64 presents each rectangle separately.
VA(0x005979d0, 0x294)
DC_ADDRESS(0x14ac60, 0x4)
MAC_ADDRESS(0x25ea64, 0x26c)  // anchor-global
OD_ADDRESS(0x68f890, 0x3c4)
DC_LOC(328, 3)  // DC stub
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
        long x = smk->LastRectx;
        long y = smk->LastRecty;
        long w = smk->LastRectw;
        long h = smk->LastRecth;
        long edge;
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
            long x = rect->Left;
            long y = rect->Top;
            long w = rect->Width;
            long h = rect->Height;
            long edge;
            for (int i = 1; i < bnk->NumRects; i++) {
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

            pt.x = 0;
            pt.y = 0;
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
            hr = lpBackBuffer->Unlock(NULL);
            if (hr != 0)
                return;
            hr = lpFrontBuffer->Blt(&dst, lpBackBuffer, &src, DDBLT_WAIT, NULL);
            memset(&ddsd, 0, sizeof(ddsd));
            ddsd.dwSize = sizeof(ddsd);
            hr = lpBackBuffer->Lock(NULL, &ddsd, DDLOCK_WAIT, NULL);
        }
    }
    SmackManager::needsUpdate = BinkManager::needsUpdate = false;
}

VA(0x00597c70, 0x84)
DC_ADDRESS(0x14ac64, 0x4)
MAC_ADDRESS(0x25ed20, 0x4c)
OD_ADDRESS(0x68fd50, 0x7b)
DC_LOC(485, 3)  // DC stub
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
//
// Evidence: get_video_file_name fits the SoD 3.1 jump table.
VA(0x00597d00, 0x50E)
OD_ADDRESS(0x68fdf0, 0x3fb)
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

VA(0x00598210, 0x223)
DC_ADDRESS(0x14ac68, 0x4)
MAC_ADDRESS(0x25ed6c, 0x2c4)
OD_ADDRESS(0x6902f0, 0x289)
DC_LOC(535, 31)  // DC stub
bool LoadAnimHeaders()
{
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

    if (g_installedGameContext == GAME_CONTEXT_AB
        || g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        g_expansionVideoFile = CreateFileA("data\\h3ab_ahd.vid", GENERIC_READ,
            FILE_SHARE_READ, NULL, OPEN_EXISTING,
            FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
        if (g_expansionVideoFile == INVALID_HANDLE_VALUE) {
            MessageBoxA(hwndApp, (*GameText)[GENERAL_TEXT_VIDEO_FILE_OPEN_ERROR],
                (*GameText)[GENERAL_TEXT_VIDEO_FILE_ERROR], MB_OK);
            return false;
        }
        ReadFile(g_expansionVideoFile, &g_armageddonSmackEntryCount, sizeof(g_armageddonSmackEntryCount), &nread, NULL);
        g_armageddonSmackIndex = new AnimHeaderStruct[g_armageddonSmackEntryCount + 2];
        ReadFile(g_expansionVideoFile, g_armageddonSmackIndex, sizeof(AnimHeaderStruct) * g_armageddonSmackEntryCount, &nread, NULL);
    }

    g_installedVideoFile = CreateFileA("data\\Video.vid", GENERIC_READ, FILE_SHARE_READ,
        NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
    if (g_installedVideoFile == INVALID_HANDLE_VALUE) {
        MessageBoxA(hwndApp, (*GameText)[GENERAL_TEXT_VIDEO_FILE_OPEN_ERROR],
            (*GameText)[GENERAL_TEXT_VIDEO_FILE_ERROR], MB_OK);
        return false;
    }
    ReadFile(g_installedVideoFile, &g_installedSmackCount, sizeof(g_installedSmackCount), &nread, NULL);
    g_installedSmackIndex = new AnimHeaderStruct[g_installedSmackCount + 2];
    ReadFile(g_installedVideoFile, g_installedSmackIndex, sizeof(AnimHeaderStruct) * g_installedSmackCount, &nread, NULL);
    return true;
}

VA(0x00598440, 0x55)
DC_ADDRESS(0x14ac6c, 0x32)
MAC_ADDRESS(0x25f030, 0x88)
OD_ADDRESS(0x690620, 0x87)
DC_LOC(569, 13)
void DeleteAnimHeaders()
{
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

VA(0x005984a0, 0x240)
DC_ADDRESS(0x14aca0, 0x26)
MAC_ADDRESS(0x25f0b8, 0x31c)
OD_ADDRESS(0x6906d0, 0x2b5)
DC_LOC(585, 43)
bool LoadSoundHeaders()
{
    DWORD nread;
    char path[52];

    SoundFile = CreateFileA("data\\heroes3.snd", GENERIC_READ, FILE_SHARE_READ,
        NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
    if (SoundFile == INVALID_HANDLE_VALUE) {
        MessageBoxA(hwndApp, (*GameText)[GENERAL_TEXT_SOUND_ARCHIVE_OPEN_ERROR],
            (*GameText)[GENERAL_TEXT_SOUND_FILE_ERROR], MB_OK);
        return false;
    }
    ReadFile(SoundFile, &numSound, sizeof(numSound), &nread, NULL);
    SoundHeader = new SoundHeaderStruct[numSound + 2];
    ReadFile(SoundFile, SoundHeader, sizeof(SoundHeaderStruct) * numSound, &nread, NULL);

    if (g_installedGameContext == GAME_CONTEXT_AB
        || g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        SoundFileCD = CreateFileA("data\\h3ab_ahd.snd", GENERIC_READ,
            FILE_SHARE_READ, NULL, OPEN_EXISTING,
            FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
        if (SoundFileCD == INVALID_HANDLE_VALUE) {
            MessageBoxA(hwndApp, (*GameText)[GENERAL_TEXT_SOUND_ARCHIVE_OPEN_ERROR],
                (*GameText)[GENERAL_TEXT_SOUND_FILE_ERROR], MB_OK);
            return false;
        }
        ReadFile(SoundFileCD, &numSoundCD, sizeof(numSoundCD), &nread, NULL);
        SoundHeaderCD = new SoundHeaderStruct[numSoundCD + 2];
        ReadFile(SoundFileCD, SoundHeaderCD, sizeof(SoundHeaderStruct) * numSoundCD, &nread, NULL);
    }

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
    return true;
}

VA(0x005986e0, 0xA2)
DC_ADDRESS(0x14acc8, 0x5a)
MAC_ADDRESS(0x25f3d4, 0xa0)
OD_ADDRESS(0x690a40, 0xe5)
DC_LOC(631, 24)
void DeleteSoundHeaders()
{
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

// Armageddon's Blade looks in its own archive first. Complete checks
// that archive last, after the installed movies and the disc.
VA(0x00598790, 0x2AB)
MAC_ADDRESS(0x25f474, 0x270)
OD_ADDRESS(0x690b60, 0x2a7)
Smack* GetSmackFilePtr(char* filename, int trackMask, int videoMode)
{
    // Dead in retail (never read; SoD 3.1 /Od 0x690b60, unconfirmed in
    // Complete): each seek saves the returned position.
    int i;
    unsigned long position;
    char name[40];

    strcpy(name, filename);
    strcat(name, ".smk");

    if (g_installedGameContext == GAME_CONTEXT_AB) {
        for (i = 0; i < g_armageddonSmackEntryCount; i++) {
            if (stricmp(g_armageddonSmackIndex[i].filename, name) == 0) {
                gpSoundManager->service_sounds();
                position = SetFilePointer(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, NULL,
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
            position = SetFilePointer(g_installedVideoFile, g_installedSmackIndex[i].offset, NULL, FILE_BEGIN);
            return SmackOpen(static_cast<const char*>(g_installedVideoFile),
                trackMask | videoMode | SMACKFILEHANDLE | SMACKLOADEXTRA
                    | SMACKNEEDVOLUME, SMACKAUTOEXTRA);
        }
    }

    if (AnimFile) {
        for (i = 0; i < numAnim; i++) {
            if (stricmp(AnimHeader[i].filename, name) == 0) {
                gpSoundManager->service_sounds();
                position = SetFilePointer(AnimFile, AnimHeader[i].offset, NULL,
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
                position = SetFilePointer(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, NULL,
                    FILE_BEGIN);
                return SmackOpen(static_cast<const char*>(g_expansionVideoFile),
                    trackMask | videoMode | SMACKFILEHANDLE | SMACKLOADEXTRA
                        | SMACKNEEDVOLUME, SMACKAUTOEXTRA);
            }
        }
    }
    return NULL;
}

VA(0x00598a40, 0xA2)
DC_ADDRESS(0x14ad24, 0xd8)
OD_ADDRESS(0x690eb0, 0x120)
DC_LOC(811, 45)
void SmackManager::SetPixelFormat(unsigned long red_mask,
                                  unsigned long green_mask,
                                  unsigned long blue_mask)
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

// Evidence: VideoOpen passes both of its DC Boolean flags unchanged.
VA(0x00598af0, 0x385)
MAC_ADDRESS(0x25f6e4, 0x264)
OD_ADDRESS(0x691020, 0x2dc)
void SmackManager::OpenSmacker(int id, int x, int y, int w, int h, int loop,
                               bool autoDraw, bool advance)
{
    if (gbNoSound != 0 || gpSoundManager->ds == NULL
        || gConfig.soundOn == 0)
        bSmackSound = 0;
    else
        bSmackSound = 1;

    VideoClose();
    SmackUseMMX(1);

    unsigned long trackMask = bSmackSound ? SMACKTRACKS : 0;
    unsigned long videoMode =
        SmackManager::SmackOptions[SmackManager::bSmackNum].m_noFrameSkip
            ? SMACKPRELOADALL : 0;

    SmackManager::g_playingSmackState.m_bufferFlags = (GreenBits == BITMAP_GREEN_BITS_565)
                            ? SMACKBUFFER565 : SMACKBUFFER555;
    SmackManager::g_playingSmackState.m_paused = 0;
    SmackManager::g_playingSmackState.m_advance = advance;
    SmackManager::g_playingSmackState.m_id = id;
    SmackManager::g_playingSmackState.m_smack2 = NULL;

    // Retail bug: testing the address works only while the compiler shares
    // one empty string among all the video descriptors and this test.
    if (SmackManager::SmackOptions[id].m_loopStem != "") {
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

// Evidence: DC names SmackManager as a namespace. Windows expands the
// draw and close helpers into VideoDrawCurrentFrame and VideoClose.
namespace SmackManager {
// Decode into the buffer. VideoDrawRects handles screen updates.
//
// Evidence: on Mac 0x25f948 also updates the screen.
VA(0x00598e80, 0x25)
MAC_ADDRESS(0x25f948, 0xc8)
OD_ADDRESS(0x6913c0, 0x3a)
void DrawCurrentSmackFrame()
{
    if (SmackManager::g_playingSmackState.m_smack && SmackManager::PlayingSmacker && !SmackManager::g_playingSmackState.m_paused)
        SmackDoFrame(SmackManager::g_playingSmackState.m_smack);
}

// Mac retains this helper immediately before NextSmackerFrame and
// VideoRestart calls it; inlined on Windows.
MAC_ADDRESS(0x25fa10, 0x44)
void RestartSmack()
{
    if (SmackManager::g_playingSmackState.m_smack) {
        SmackGoto(SmackManager::g_playingSmackState.m_smack, 1);
        SmackDoFrame(SmackManager::g_playingSmackState.m_smack);
    }
}

// At the end of the main clip, either close the movie or keep looping.
// A looping movie switches to the second clip if it has one.
VA(0x00598eb0, 0x193)
DC_ADDRESS(0x14adfc, 0x4)
MAC_ADDRESS(0x25fa54, 0x224)
OD_ADDRESS(0x691460, 0x1d5)
DC_LOC(1001, 65)  // DC stub
void NextSmackerFrame()
{
    Smack* smk = NULL;
    if (SmackManager::g_playingSmackState.m_smack)
        smk = SmackManager::g_playingSmackState.m_smack;
    else if (SmackManager::g_playingSmackState.m_smack2)
        smk = SmackManager::g_playingSmackState.m_smack2;
    SmackManager::needsUpdate = smk && SmackManager::PlayingSmacker && !SmackWait(smk) && SmackManager::g_playingSmackState.m_advance;
    if (SmackManager::needsUpdate && !SmackManager::g_playingSmackState.m_paused) {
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

VA(0x00599050, 0x43)
DC_ADDRESS(0x14ae00, 0x4c)
MAC_ADDRESS(0x25fc78, 0x74)
OD_ADDRESS(0x6916b0, 0x69)
DC_LOC(1074, 21)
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

// Mac separates playback setup/state cleanup from its modal loop.
static unsigned char playSmackerCore(int id, int x, int y, int w, int h);

MAC_ADDRESS(0x25fcec, 0x54)
int PlaySmacker(int id, int x, int y, int w, int h)
{
    gpSoundManager->m_playSounds = 1;
    unsigned char result = playSmackerCore(id, x, y, w, h);
    PlayingSmacker = SmackManager::g_playingSmackState.m_paused = 0;
    return result;
}

VA(0x005990a0, 0x1C)
MAC_ADDRESS(0x25fd40, 0x44)
OD_ADDRESS(0x6917b0, 0x35)
void SetSmackFrame(int frame)
{
    if (SmackManager::g_playingSmackState.m_smack && SmackManager::PlayingSmacker)
        SmackGoto(SmackManager::g_playingSmackState.m_smack, frame);
}

// Center the clip and pump input until playback finishes. On the first
// run, ignore attempts to skip the movie. F4 never skips a movie.
//
// Evidence: Mac 0x25fd84 and SoD 3.1 /Od 0x691800 retain the modal loop
// separately. Windows expands it through PlaySmacker.
MAC_ADDRESS(0x25fd84, 0x24c)
static unsigned char playSmackerCore(int id, int x, int y, int w, int h)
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

// COMDAT pairing: basic_string<char>::append(size_t, char), the fill form.
VA_COMPGEN(0x004b5f40, 0xCF, BASIC_STRING_APPEND_COUNT, char)

// COMDAT pairing: basic_string<char>::assign(size_t, char).
VA_COMPGEN(0x0051a780, 0xBC, BASIC_STRING_ASSIGN_COUNT, char)

// COMDAT pairing: basic_string<char>::operator[](size_t).
VA_COMPGEN(0x0051a840, 0x98, BASIC_STRING_SUBSCRIPT, char)

// COMDAT pairing: basic_string<char>::basic_string(const basic_string&),
// this object's one string constructor.
VA_COMPGEN(0x00460700, 0x125, CLASS_CTOR, basic_string)
