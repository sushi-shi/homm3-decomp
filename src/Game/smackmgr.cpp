// 21 functions in link order.

// DC publics identify SmackManager as a namespace. Windows uses two
// Smacker handles (the first clip and its looping second clip); Bink's
// parallel state belongs to the binkmanager.cpp namespace.
// The vendored RAD headers own the Smacker and Bink import interfaces.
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
#include "soundmgr.h"
#include "textresource.h"
#include "wingraph.h"
#include "winmgr.h"

// Retail scalar state; startup initial values come from the pinned image.
DATA(0x006839b8) char g_archiveDriveLetter = 'd';
// Initial contents recovered from the pinned Complete image.
// Rows 43/44 both name NeutralC and row 98 names Evil2C between H3x2_HSa
// and H3x2_HSc, as the image has them.
DATA(0x006839c0) SVideoDescriptor g_videoDescriptors[141] = {
    { "Win3", "", 1, 0, 0, 0, { 0 } },
    { "LoseCstl", "LoseCslp", 1, 0, 0, 0, { 0 } },
    { "rtstart", "rtloop", 1, 0, 0, 0, { 0 } },
    { "Surrender", "", 1, 0, 0, 0, { 0 } },
    { "Defendall", "defendloop", 1, 0, 0, 0, { 0 } },
    { "lbstart", "lbloop", 1, 0, 0, 0, { 0 } },
    { "Tavern", "", 1, 0, 0, 0, { 0 } },
    { "cgood1", "", 1, 0, 0, 1, { 0 } },
    { "cgood2", "", 1, 0, 0, 1, { 0 } },
    { "cgood3", "", 1, 0, 0, 1, { 0 } },
    { "cneutral", "", 1, 0, 0, 1, { 0 } },
    { "cevil1", "", 1, 0, 0, 1, { 0 } },
    { "cevil2", "", 1, 0, 0, 1, { 0 } },
    { "csecret", "", 1, 0, 0, 1, { 0 } },
    { "C1ab7", "", 1, 0, 0, 1, { 0 } },
    { "C1db2", "", 1, 0, 0, 1, { 0 } },
    { "C1ds1", "", 1, 0, 0, 1, { 0 } },
    { "C1fl3", "", 1, 0, 0, 1, { 0 } },
    { "C1fw1", "", 1, 0, 0, 1, { 0 } },
    { "C1pf2", "", 1, 0, 0, 1, { 0 } },
    { "hack", "", 1, 0, 0, 1, { 0 } },
    { "birth", "", 1, 0, 0, 1, { 0 } },
    { "new", "", 1, 0, 0, 1, { 0 } },
    { "elixir", "", 1, 0, 0, 1, { 0 } },
    { "rise", "", 1, 0, 0, 1, { 0 } },
    { "unholy", "", 1, 0, 0, 1, { 0 } },
    { "spectre", "", 1, 0, 0, 1, { 0 } },
    { "Testing", "", 1, 0, 0, 0, { 0 } },
    { "3DOLogo", "", 0, 0, 1, 0, { 0 } },
    { "NWCLogo", "", 1, 0, 1, 0, { 0 } },
    { "H3Intro", "", 1, 0, 1, 0, { 0 } },
    { "H3x1intr", "", 1, 0, 1, 0, { 0 } },
    { "Endgame", "", 1, 0, 0, 0, { 0 } },
    { "Credits", "", 0, 0, 0, 0, { 0 } },
    { "LoseGame", "", 0, 0, 0, 0, { 0 } },
    { "hsAnim", "hsloop", 0, 0, 0, 0, { 0 } },
    { "PgTrnLft", "", 0, 0, 0, 0, { 0 } },
    { "PgTrnRgh", "", 0, 0, 0, 0, { 0 } },
    { "Good1A", "", 0, 0, 0, 0, { 0 } },
    { "Good1B", "", 0, 0, 0, 0, { 0 } },
    { "Good1C", "", 0, 0, 0, 0, { 0 } },
    { "NeutralA", "", 0, 0, 0, 0, { 0 } },
    { "NeutralB", "", 0, 0, 0, 0, { 0 } },
    { "NeutralC", "", 0, 0, 0, 0, { 0 } },
    { "NeutralC", "", 0, 0, 0, 0, { 0 } },
    { "Evil1A", "", 0, 0, 0, 0, { 0 } },
    { "Evil1B", "", 0, 0, 0, 0, { 0 } },
    { "Evil1C", "", 0, 0, 0, 0, { 0 } },
    { "Good2A", "", 0, 0, 0, 0, { 0 } },
    { "Good2B", "", 0, 0, 0, 0, { 0 } },
    { "Good2C", "", 0, 0, 0, 0, { 0 } },
    { "Good2D", "", 0, 0, 0, 0, { 0 } },
    { "Good3A", "", 0, 0, 0, 0, { 0 } },
    { "Good3B", "", 0, 0, 0, 0, { 0 } },
    { "Good3C", "", 0, 0, 0, 0, { 0 } },
    { "Evil2A", "", 0, 0, 0, 0, { 0 } },
    { "Evil2B", "", 0, 0, 0, 0, { 0 } },
    { "Evil2C", "", 0, 0, 0, 0, { 0 } },
    { "Evil2D", "", 0, 0, 0, 0, { 0 } },
    { "SecretA", "", 0, 0, 0, 0, { 0 } },
    { "SecretB", "", 0, 0, 0, 0, { 0 } },
    { "SecretC", "", 0, 0, 0, 0, { 0 } },
    { "Evil2ap1", "Evil2ap2", 0, 1, 1, 0, { 0 } },
    { "ProgressBar", "", 0, 0, 0, 1, { 0 } },
    { "h3abab1", "", 0, 0, 0, 0, { 0 } },
    { "h3abab2", "", 0, 0, 0, 0, { 0 } },
    { "h3abab3", "", 0, 0, 0, 0, { 0 } },
    { "h3abab4", "", 0, 0, 0, 0, { 0 } },
    { "h3abab5", "", 0, 0, 0, 0, { 0 } },
    { "h3abab6", "", 0, 0, 0, 0, { 0 } },
    { "h3abab7", "", 0, 0, 0, 0, { 0 } },
    { "h3abab8", "", 0, 0, 0, 0, { 0 } },
    { "h3abab9", "", 0, 0, 0, 0, { 0 } },
    { "h3abdb1", "", 0, 0, 0, 0, { 0 } },
    { "h3abdb2", "", 0, 0, 0, 0, { 0 } },
    { "h3abdb3", "", 0, 0, 0, 0, { 0 } },
    { "h3abdb4", "h3abdb4b", 0, 0, 0, 0, { 0 } },
    { "h3abdb5", "", 0, 0, 0, 0, { 0 } },
    { "h3abds1", "", 0, 0, 0, 0, { 0 } },
    { "h3abds2", "", 0, 0, 0, 0, { 0 } },
    { "h3abds3", "", 0, 0, 0, 0, { 0 } },
    { "h3abds4", "", 0, 0, 0, 0, { 0 } },
    { "h3abds5", "", 0, 0, 0, 0, { 0 } },
    { "h3abfl1", "", 0, 0, 0, 0, { 0 } },
    { "h3abfl2", "", 0, 0, 0, 0, { 0 } },
    { "h3abfl3", "", 0, 0, 0, 0, { 0 } },
    { "h3abfl4", "", 0, 0, 0, 0, { 0 } },
    { "h3abfl5", "", 0, 0, 0, 0, { 0 } },
    { "h3abfw1", "", 0, 0, 0, 0, { 0 } },
    { "h3abfw2", "", 0, 0, 0, 0, { 0 } },
    { "h3abfw3", "", 0, 0, 0, 0, { 0 } },
    { "h3abfw4", "", 0, 0, 0, 0, { 0 } },
    { "h3abfw5", "", 0, 0, 0, 0, { 0 } },
    { "h3abpf1", "", 0, 0, 0, 0, { 0 } },
    { "h3abpf2", "", 0, 0, 0, 0, { 0 } },
    { "h3abpf3", "", 0, 0, 0, 0, { 0 } },
    { "h3abpf4", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_HSa", "", 0, 0, 0, 0, { 0 } },
    { "Evil2C", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_HSc", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_HSd", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_HSe", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_BBa", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_BBb", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_BBc", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_BBd", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_BBe", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_BBf", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_NBa", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_NBb", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_NBc", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_NBd", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_NBe", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_ELa", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_ELb", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_ELc", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_ELd", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_ELe", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_RNa", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_RNb", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_RNc", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_RNd", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_RNe1", "H3x2_RNe2", 0, 0, 0, 0, { 0 } },
    { "H3x2_UAa", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_UAb", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_UAc", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_UAd", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_UAe", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_UAf", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_UAg", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_UAh", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_UAi", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_UAj", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_UAk", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_UAl", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_UAm", "", 1, 0, 0, 0, { 0 } },
    { "H3x2_SPa", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_SPb", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_SPc", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_SPd", "", 0, 0, 0, 0, { 0 } },
    { "H3x2_SPe", "", 0, 0, 0, 0, { 0 } }
};
// The drive letter the misc.obj install scan settled on. It is WRITTEN at
// 0x50c278 inside that scan (still unclaimed) and READ only there and by
// GetDriveArchivePath below. This definition currently lives with the
// recovered archive consumers; its original owner remains unresolved.
// 0x6839b8's .data neighbours are singleselectionwindow's and
// spellbookwindow's blocks, not smackmgr's. Retail initialises it to 'd'.


// The Smack/Bink handle views and import declarations come from the SDK
// headers included by smackmgr.h / binkmanager.h.

// smackmgr.obj .bss cluster 0x69fdf5..0x69fe5c. Raw DC file-static
// records prove Red/Green/BlueBits/Shift, bSmackSound, insideNextFrame and
// bSmackNum. The retail bindings follow their mask-counting, audio-gating,
// reentry and descriptor-index roles; all observed retail references stay
// inside SmackMgr. bSmackNum is unsigned char in DC and retail consumes only
// its low byte, though the specific Windows address remains role-correlated.
// Raw DC namespace globals updateScreen, needsUpdate and PlayingSmacker
// are bool. Their Windows addresses below are inferred from the matching
// auto-draw, pending-frame and active-playback roles, parallel to Bink;
// the CE stubs contain no data accesses that could prove these VA bindings.
DATA(0x0069fdf4) bool SmackManager::updateScreen;     // ShowVideo arg 7: pump its own VideoDrawRects
DATA(0x0069fdf5) bool SmackManager::needsUpdate;        // decoded frame awaits a blit
// Mac and Windows agree on this eleven-field playback record; see
// SmackManagerStruct in smackmgr.h. Name fits retail's .bss order; no
// native spelling.
DATA(0x0069fdf8) SmackManager::SmackManagerStruct SmackManager::g_playingSmackState;
// bSmackNum, gbPlayedThrough and bMainDone are statics of namespace
// SmackManager: retail's .bss walks them inside the namespace's own table,
// between BlueShift and GreenBits (bSmackNum ahead of updateScreen,
// bMainDone behind the playback record), as Dreamcast's .bss does.
namespace SmackManager {
// DC bSmackNum: the descriptor row openSmackerVideo reads for m_noFrameSkip
// (SMACKPRELOADALL); it is distinct from the video id latched above.
DATA(0x0069fdec) static unsigned char bSmackNum;
// DC file statics with no retail reference. Their cells follow Dreamcast's
// .bss order (bSmackNum, gbPlayedThrough, updateScreen, needsUpdate,
// bMainDone), which VC6 derives from the names; cl stores neither unless
// a compiled body refers to it, so this source emits no storage for them.
DATA(0x0069fdf0) static int gbPlayedThrough;
DATA(0x0069fdf6) static unsigned char bMainDone;
}
// The three video directories (installed Video.vid, the expansion's
// h3ab_ahd.vid, the selected drive's heroes3.vid) and their entry counts.
// The disc's are Dreamcast's AnimHeader and numAnim: Dreamcast's
// DeleteAnimHeaders frees AnimHeader before VideoHeader, as this one frees
// the disc directory before the installed one, and both names hash into the
// retail .bss intervals of those cells (docs/vc6/data-layout.md).
// Dreamcast's VideoHeader and numVideo hash after GreenShift, where retail
// keeps no cell, so Complete named the installed directory otherwise; the
// installed and expansion names are ours and fit retail's .bss order.
DATA(0x0069fde0) VideoHeaderStruct* g_installedSmackIndex;
DATA(0x0069fde4) int g_armageddonSmackEntryCount;
DATA(0x0069fe28) VideoHeaderStruct* g_armageddonSmackIndex;
DATA(0x0069fe2c) VideoHeaderStruct* AnimHeader;
DATA(0x0069fe34) int g_installedSmackCount;
DATA(0x0069fe3c) int numAnim;
DATA(0x0069fddc) static int RedShift;
DATA(0x0069fdd8) static int RedBits;
DATA(0x0069fe40) static int GreenShift;
DATA(0x0069fe30) static int GreenBits;
DATA(0x0069fde8) static int BlueShift;
DATA(0x0069fe38) static int BlueBits;
// videoPauseStack .. PlayingSmacker are defined with a zero, in this order:
// retail lays them out behind smackmgr's walk-ordered .bss
// (docs/vc6/data-layout.md), and Dreamcast's smackmgr.cpp keeps
// videoPauseStack, its two video handles, insideNextFrame, bSmackSound and
// PlayingSmacker in .data in the same order.
DATA(0x0069fe44) int videoPauseStack = 0;
DATA(0x0069fe48) HANDLE g_expansionVideoFile = NULL;   // VideoShutDown's CloseHandle trio
DATA(0x0069fe4c) HANDLE g_installedVideoFile = NULL;
// LoadAnimHeaders opens the selected drive's heroes3.vid, the expansion's
// h3ab_ahd.vid and the installed Video.vid. Its three count reads and
// directory allocations bind each of these handles to the matching rows.
// The disc's handle is Dreamcast's AnimFile, which Dreamcast's .data keeps
// after VideoFile as this one follows the installed handle.
DATA(0x0069fe50) HANDLE AnimFile = NULL;
DATA(0x0069fe54) static int insideNextFrame = 0;  // DC insideNextFrame: reentry latch
// DC bSmackSound. ShowVideo publishes whether Miles and user sound are live,
// then uses it to select the 0xfe000 Smacker track mask.
DATA(0x0069fe58) static int bSmackSound = 0;
DATA(0x0069fe5c) bool SmackManager::PlayingSmacker = false;   // SmackDoFrame is allowed

// Separate Smacker and Bink service tails, with canonical service_sounds
// calls. The WinCE counterpart is a four-byte stub.
VA(0x005971b0, 0x3B)
DC_ADDRESS(0x14ac30, 0x4)
MAC_ADDRESS(0x25e3f8, 0x6c)
OD_ADDRESS(0x68f0a0, 0xa4)
DC_LOC(75, 28)  // DC stub
void VideoSoundOnOff(int on)
{
    // Dead in retail (never read; SoD 3.1 /Od 0x68f0a0, unconfirmed in
    // Complete): each arm picks the playing track, video first, into a local
    // nothing reads (names ours), the handle a per-track volume call would
    // take.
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
    SmackManager::g_playingSmackState.m_bufferFlags = (GreenBits == VIDEO_PIXEL_FORMAT_RGB565)
                            ? SMACKBUFFER565 : SMACKBUFFER555;
    if (SmackManager::g_playingSmackState.m_smack)
        SmackToBuffer(SmackManager::g_playingSmackState.m_smack, SmackManager::g_playingSmackState.m_x, SmackManager::g_playingSmackState.m_y,
            gpWindowManager->screenBitmap->GetPitch(),
            gpWindowManager->screenBitmap->GetHeight(),
            gpWindowManager->screenBitmap->GetMap(0, 0), SmackManager::g_playingSmackState.m_bufferFlags);
    if (SmackManager::g_playingSmackState.m_smack2)
        SmackToBuffer(SmackManager::g_playingSmackState.m_smack2, SmackManager::g_playingSmackState.m_x, SmackManager::g_playingSmackState.m_y,
            gpWindowManager->screenBitmap->GetPitch(),
            gpWindowManager->screenBitmap->GetHeight(),
            gpWindowManager->screenBitmap->GetMap(0, 0), SmackManager::g_playingSmackState.m_bufferFlags);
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
    if (id < VIDEO_ID_FIRST_TABLED
        || (g_videoDescriptors[id].m_useBink && gConfig.PreferBink
            && (id != VIDEO_ID_CREDITS
                || g_installedGameContext == GAME_CONTEXT_SOD
                || g_installedGameContext == GAME_CONTEXT_COMPLETE)))
        return BinkManager::PlayBink(id, x, y, w, h);
    return SmackManager::playSmacker(id, x, y, w, h);
}

// The WinCE stub records no parameter names. These last three names follow
// the unchanged arguments' loop, screen-update and frame-advance stores in
// openSmackerVideo; Bink consumes the same loop and screen-update policy.
VA(0x00597570, 0x75)
DC_ADDRESS(0x14ac3c, 0x4)
MAC_ADDRESS(0x25e5e4, 0x7c)
OD_ADDRESS(0x68f3b0, 0x9a)
DC_LOC(143, 3)  // DC stub
void VideoOpen(int id, int x, int y, int w, int h, int loop, bool autoDraw,
               bool advance)
{
    if (id < VIDEO_ID_FIRST_TABLED
        || (g_videoDescriptors[id].m_useBink && gConfig.PreferBink
            && (id != VIDEO_ID_CREDITS
                || g_installedGameContext == GAME_CONTEXT_SOD
                || g_installedGameContext == GAME_CONTEXT_COMPLETE)))
        BinkManager::OpenBink(id, x, y, w, h, loop, autoDraw);
    else
        openSmackerVideo(id, x, y, w, h, loop, autoDraw, advance);
}

// The canonical helper chain:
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
            SmackManager::drawSmackerFrame();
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
    SmackManager::restartSmacker();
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

// The Dreamcast definition is a four-byte stub. Mac 0x25ea64 takes a redraw
// flag and presents individual rectangles from its indexed conversion buffer.
// Windows updates the origin before comparing the extents. The Bink overlay
// blits the decoded surface to the 800x600 client area between Unlock and Lock.
VA(0x005979d0, 0x294)
DC_ADDRESS(0x14ac60, 0x4)
MAC_ADDRESS(0x25ea64, 0x26c)  // anchor-global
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
        while (SmackToBufferRect(smk, SmackManager::g_playingSmackState.m_bufferFlags)) {
            if (smk->LastRectx < x)
                x = smk->LastRectx;
            if (smk->LastRecty < y)
                y = smk->LastRecty;
            const long right = smk->LastRectx + smk->LastRectw;
            if (right > x + w)
                w = right - x;
            const long bottom = smk->LastRecty + smk->LastRecth;
            if (bottom > y + h)
                h = bottom - y;
        }
        gpWindowManager->UpdateScreen(x, y, w, h);
    } else if ((BinkManager::playingBINK.bink || BinkManager::playingBINK.bink2) && !BinkManager::playingBINK.paused) {
        HBINK bnk;

        bnk = BinkManager::playingBINK.bink2;
        if (BinkManager::playingBINK.bink)
            bnk = BinkManager::playingBINK.bink;
        if (BinkManager::playingBINK.id != VIDEO_ID_OVERLAY_BLIT) {
            int i;

            BinkGetRects(bnk, BinkManager::SurfaceType);
            long x = bnk->FrameRects[0].Left;
            long y = bnk->FrameRects[0].Top;
            long w = bnk->FrameRects[0].Width;
            long h = bnk->FrameRects[0].Height;
            for (i = 1; i < bnk->NumRects; i++) {
                const long rectLeft = bnk->FrameRects[i].Left;
                if (rectLeft < x)
                    x = rectLeft;
                const long rectTop = bnk->FrameRects[i].Top;
                if (rectTop < y)
                    y = rectTop;
                const long right = rectLeft + bnk->FrameRects[i].Width;
                if (right > x + w)
                    w = right - x;
                const long bottom = rectTop + bnk->FrameRects[i].Height;
                if (bottom > y + h)
                    h = bottom - y;
            }
            gpWindowManager->UpdateScreen(BinkManager::playingBINK.x + x, BinkManager::playingBINK.y + y, w, h);
        } else {
            POINT pt;
            RECT dst;
            RECT src;
            DDSURFACEDESC ddsd;

            pt.x = 0;
            pt.y = 0;
            ClientToScreen(hwndApp, &pt);
            dst.left = 0;
            dst.top = 0;
            dst.right = 800;
            dst.bottom = 600;
            OffsetRect(&dst, pt.x, pt.y);
            src.left = 0;
            src.top = 0;
            src.right = bnk->Width;
            src.bottom = bnk->Height;
            if (lpBackBuffer->Unlock(NULL) != 0)
                return;
            lpFrontBuffer->Blt(&dst, lpBackBuffer, &src, DDBLT_WAIT, NULL);
            memset(&ddsd, 0, sizeof(ddsd));
            ddsd.dwSize = sizeof(ddsd);
            lpBackBuffer->Lock(NULL, &ddsd, DDLOCK_WAIT, NULL);
        }
    }
    BinkManager::needsUpdate = false;
    SmackManager::needsUpdate = false;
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

// The base archive's path on the drive the misc.obj install scan selected.
// That scan walks GetLogicalDrives, writes each candidate letter to
// g_archiveDriveLetter, and open()s what this function returns; smackmgr's
// own two loaders then open their third archive from it, the sound loader
// after swapping the extension for .snd.
VA(0x00597d00, 0x50E)
OD_ADDRESS(0x68fdf0, 0x3fb)
std::string getDriveArchivePath()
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

    AnimFile = CreateFileA(getDriveArchivePath().c_str(), GENERIC_READ,
        FILE_SHARE_READ, NULL, OPEN_EXISTING,
        FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
    if (AnimFile != INVALID_HANDLE_VALUE) {
        ReadFile(AnimFile, &numAnim, sizeof(numAnim), &nread, NULL);
        AnimHeader = new VideoHeaderStruct[numAnim + 2];
        ReadFile(AnimFile, AnimHeader, sizeof(VideoHeaderStruct) * numAnim, &nread, NULL);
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
        g_armageddonSmackIndex = new VideoHeaderStruct[g_armageddonSmackEntryCount + 2];
        ReadFile(g_expansionVideoFile, g_armageddonSmackIndex, sizeof(VideoHeaderStruct) * g_armageddonSmackEntryCount, &nread, NULL);
    }

    g_installedVideoFile = CreateFileA("data\\Video.vid", GENERIC_READ, FILE_SHARE_READ,
        NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
    if (g_installedVideoFile == INVALID_HANDLE_VALUE) {
        MessageBoxA(hwndApp, (*GameText)[GENERAL_TEXT_VIDEO_FILE_OPEN_ERROR],
            (*GameText)[GENERAL_TEXT_VIDEO_FILE_ERROR], MB_OK);
        return false;
    }
    ReadFile(g_installedVideoFile, &g_installedSmackCount, sizeof(g_installedSmackCount), &nread, NULL);
    g_installedSmackIndex = new VideoHeaderStruct[g_installedSmackCount + 2];
    ReadFile(g_installedVideoFile, g_installedSmackIndex, sizeof(VideoHeaderStruct) * g_installedSmackCount, &nread, NULL);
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

    strcpy(path, getDriveArchivePath().c_str());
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

VA(0x00598790, 0x2AB)
MAC_ADDRESS(0x25f474, 0x270)
Smack* openSmackerTrack(const char* stem, unsigned long flags,
                        unsigned long extraFlags)
{
    // Dead in retail (never read; SoD 3.1 /Od 0x690b60, unconfirmed in
    // Complete): each SetFilePointer result stored in a local nothing reads
    // (name ours).
    int i;
    unsigned long position;
    char name[40];

    strcpy(name, stem);
    strcat(name, ".smk");

    if (g_installedGameContext == GAME_CONTEXT_AB) {
        for (i = 0; i < g_armageddonSmackEntryCount; i++) {
            if (strcmpi(g_armageddonSmackIndex[i].filename, name) == 0) {
                gpSoundManager->service_sounds();
                position = SetFilePointer(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, NULL,
                    FILE_BEGIN);
                return SmackOpen(static_cast<const char*>(g_expansionVideoFile),
                    flags | extraFlags | SMACKFILEHANDLE | SMACKLOADEXTRA
                        | SMACKNEEDVOLUME, SMACKAUTOEXTRA);
            }
        }
    }

    for (i = 0; i < g_installedSmackCount; i++) {
        if (strcmpi(g_installedSmackIndex[i].filename, name) == 0) {
            gpSoundManager->service_sounds();
            position = SetFilePointer(g_installedVideoFile, g_installedSmackIndex[i].offset, NULL, FILE_BEGIN);
            return SmackOpen(static_cast<const char*>(g_installedVideoFile),
                flags | extraFlags | SMACKFILEHANDLE | SMACKLOADEXTRA
                    | SMACKNEEDVOLUME, SMACKAUTOEXTRA);
        }
    }

    if (AnimFile) {
        for (i = 0; i < numAnim; i++) {
            if (strcmpi(AnimHeader[i].filename, name) == 0) {
                gpSoundManager->service_sounds();
                position = SetFilePointer(AnimFile, AnimHeader[i].offset, NULL,
                    FILE_BEGIN);
                return SmackOpen(static_cast<const char*>(AnimFile),
                    flags | extraFlags | SMACKFILEHANDLE | SMACKLOADEXTRA
                        | SMACKNEEDVOLUME, SMACKAUTOEXTRA);
            }
        }
    }

    if (g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        for (i = 0; i < g_armageddonSmackEntryCount; i++) {
            if (strcmpi(g_armageddonSmackIndex[i].filename, name) == 0) {
                gpSoundManager->service_sounds();
                position = SetFilePointer(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, NULL,
                    FILE_BEGIN);
                return SmackOpen(static_cast<const char*>(g_expansionVideoFile),
                    flags | extraFlags | SMACKFILEHANDLE | SMACKLOADEXTRA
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

// VideoOpen's DC-proven Boolean flags pass unchanged into this Windows
// opener.
VA(0x00598af0, 0x385)
MAC_ADDRESS(0x25f6e4, 0x264)
OD_ADDRESS(0x691020, 0x2dc)
void openSmackerVideo(int id, int x, int y, int w, int h, int loop, bool autoDraw,
               bool advance)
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
        g_videoDescriptors[SmackManager::bSmackNum].m_noFrameSkip
            ? SMACKPRELOADALL : 0;

    SmackManager::g_playingSmackState.m_bufferFlags = (GreenBits == VIDEO_PIXEL_FORMAT_RGB565)
                            ? SMACKBUFFER565 : SMACKBUFFER555;
    SmackManager::g_playingSmackState.m_paused = 0;
    SmackManager::g_playingSmackState.m_advance = advance;
    SmackManager::g_playingSmackState.m_id = id;
    SmackManager::g_playingSmackState.m_smack2 = NULL;

    // Original quirk: compares the stem's address with ""'s, which holds
    // only because the compiler pools the table's empty literals.
    if (g_videoDescriptors[id].m_loopStem != "") {
        SmackManager::g_playingSmackState.m_smack2 = openSmackerTrack(g_videoDescriptors[id].m_loopStem,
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
            gpWindowManager->screenBitmap->GetMap(0, 0), SmackManager::g_playingSmackState.m_bufferFlags);
    }

    SmackManager::g_playingSmackState.m_smack = openSmackerTrack(g_videoDescriptors[id].m_smkStem,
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
        gpWindowManager->screenBitmap->GetMap(0, 0), SmackManager::g_playingSmackState.m_bufferFlags);
    if (SmackManager::g_playingSmackState.m_smack2)
        SmackToBuffer(SmackManager::g_playingSmackState.m_smack2, x, y,
            gpWindowManager->screenBitmap->GetPitch(),
            gpWindowManager->screenBitmap->GetHeight(),
            gpWindowManager->screenBitmap->GetMap(0, 0), SmackManager::g_playingSmackState.m_bufferFlags);
    SmackManager::PlayingSmacker = true;
}

// SmackManager is a namespace in DC's raw publics (YA functions, 3 globals).
// Retail VideoDrawCurrentFrame (0x597740) and VideoClose (0x5975f0)
// expand the draw/close helpers; those bytes prove their Windows guard
// and store order. The CE CloseSmacker body itself is only rts/nop.
namespace SmackManager {
// Mac retains this call from VideoDrawCurrentFrame and updates the screen
// from this body; on Windows it only calls SmackDoFrame and VideoDrawRects
// owns the screen updates. Defined here, ahead of restartSmacker, as Mac
// (0x25f948) has it: retail emits it directly ahead of NextSmackerFrame.
VA(0x00598e80, 0x25)
MAC_ADDRESS(0x25f948, 0xc8)
OD_ADDRESS(0x6913c0, 0x3a)
void drawSmackerFrame()
{
    if (SmackManager::g_playingSmackState.m_smack && SmackManager::PlayingSmacker && !SmackManager::g_playingSmackState.m_paused)
        SmackDoFrame(SmackManager::g_playingSmackState.m_smack);
}

// Mac retains this helper immediately before NextSmackerFrame and
// VideoRestart calls it; inlined on Windows.
MAC_ADDRESS(0x25fa10, 0x44)
void restartSmacker()
{
    if (SmackManager::g_playingSmackState.m_smack) {
        SmackGoto(SmackManager::g_playingSmackState.m_smack, 1);
        SmackDoFrame(SmackManager::g_playingSmackState.m_smack);
    }
}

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
                if (g_videoDescriptors[SmackManager::g_playingSmackState.m_id].m_fadeOut)
                    gpWindowManager->FadeScreen(1, 4, false);
                gpSoundManager->service_sounds();
                SmackClose(SmackManager::g_playingSmackState.m_smack);
                SmackManager::g_playingSmackState.m_smack = NULL;
                smk = SmackManager::g_playingSmackState.m_smack2;
                if (g_videoDescriptors[SmackManager::g_playingSmackState.m_id].m_fadeInSecondTrack) {
                    SmackDoFrame(smk);
                    gpWindowManager->FadeScreen(0, 4, false);
                }
            } else {
                SmackNextFrame(smk);
            }
        } else {
            CloseSmacker();
            if (g_videoDescriptors[SmackManager::g_playingSmackState.m_id].m_fadeOut)
                gpWindowManager->FadeScreen(1, 4, false);
            else
                gpWindowManager->UpdateScreen(0, 0, 800, 600);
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
    SmackManager::PlayingSmacker = false;
    SmackManager::needsUpdate = false;
}

// Mac separates playback setup/state cleanup from its modal loop.
static unsigned char playSmackerCore(int id, int x, int y, int w, int h);

MAC_ADDRESS(0x25fcec, 0x54)
int playSmacker(int id, int x, int y, int w, int h)
{
    gpSoundManager->m_playSounds = 1;
    unsigned char result = playSmackerCore(id, x, y, w, h);
    SmackManager::g_playingSmackState.m_paused = 0;
    PlayingSmacker = false;
    return result;
}

VA(0x005990a0, 0x1C)
MAC_ADDRESS(0x25fd40, 0x44)
OD_ADDRESS(0x6917b0, 0x35)
void gotoSmackerFrame(unsigned long frame)
{
    if (SmackManager::g_playingSmackState.m_smack && SmackManager::PlayingSmacker)
        SmackGoto(SmackManager::g_playingSmackState.m_smack, frame);
}

// Mac 0:0x25fd84 retains this body; Windows expands it through playSmacker.
// The project-derived view extent and video origin names describe the
// centering calculation and final redraw; no native local names survive.
MAC_ADDRESS(0x25fd84, 0x24c)
static unsigned char playSmackerCore(int id, int x, int y, int w, int h)
{
    POINT videoPosition;
    int viewWidth, viewHeight;
    unsigned char result;
    bool aborted;
    viewHeight = h;
    viewWidth = w;
    openSmackerVideo(id, x, y, viewWidth, viewHeight, 0, false, true);
    if (!SmackManager::g_playingSmackState.m_smack) {
        result = 0;
    } else {
        gpMouseManager->HidePointer();
        if (viewWidth < 0)
            viewWidth = SmackManager::g_playingSmackState.m_smack->Width;
        if (viewHeight < 0)
            viewHeight = SmackManager::g_playingSmackState.m_smack->Height;
        SmackManager::g_playingSmackState.m_x = x + (viewWidth - SmackManager::g_playingSmackState.m_smack->Width) / 2;
        SmackManager::g_playingSmackState.m_y = y + (viewHeight - SmackManager::g_playingSmackState.m_smack->Height) / 2;
        videoPosition.x = SmackManager::g_playingSmackState.m_x;
        videoPosition.y = SmackManager::g_playingSmackState.m_y;
        SmackToBuffer(SmackManager::g_playingSmackState.m_smack, SmackManager::g_playingSmackState.m_x, SmackManager::g_playingSmackState.m_y,
            gpWindowManager->screenBitmap->GetPitch(),
            gpWindowManager->screenBitmap->GetHeight(),
            gpWindowManager->screenBitmap->GetMap(0, 0), SmackManager::g_playingSmackState.m_bufferFlags);
        aborted = false;
        gpInputManager->Flush();
        while (1) {
            if (SmackManager::g_playingSmackState.m_smack == NULL)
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
        SmackManager::CloseSmacker();
        if (aborted && g_videoDescriptors[id].m_fadeOut)
            gpWindowManager->FadeScreen(1, 4, false);
        else
            gpWindowManager->UpdateScreen(videoPosition.x, videoPosition.y, viewWidth, viewHeight);
        gpMouseManager->ShowPointer(false);
        result = !aborted;
    }
    return result;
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
