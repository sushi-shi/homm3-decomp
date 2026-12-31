// Each movie has a main clip and may have a second clip that loops.
// The two codecs keep separate playback state.

#include "platform.h"
#include <limits.h>
#include <string>
#include <string.h>

#include "smackmgr.h"

#include "binkmanager.h"
#include "bitmap16.h"
#include "hdoptions.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "message.h"
#include "misc.h"
#include "era_menu_list.h"
#include "mousemgr.h"
#include "prefs.h"
#include "resourcemanager_archive.h"
#include "screen.h"
#include "screengeometry.h"
#include "soundmgr.h"
#include "text_compare.h"
#include "textresource.h"
#include "wingraph.h"
#include "winmgr.h"
#include "Platform/Notice.h"
#include "Platform/OpenFile.h"
#include "Platform/Video.h"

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
AnimHeaderStruct* AnimHeader;
AnimHeaderStruct* g_installedSmackIndex;
i32 numAnim;
i32 g_armageddonSmackEntryCount;
AnimHeaderStruct* g_armageddonSmackIndex;
i32 g_installedSmackCount;
i32 videoPauseStack = 0;
platform::FileHandle AnimFile = NULL;
platform::FileHandle g_expansionVideoFile = NULL;
platform::FileHandle g_installedVideoFile = NULL;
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
// Smacker supports disabling automatic frame advance. Every caller
// places its video on the 800 x 600 canvas.
void VideoOpen(i32 id, i32 x, i32 y, i32 w, i32 h, i32 loop, bool autoDraw,
               bool advance)
{
    x += gScreen.originX;
    y += gScreen.originY;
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
        platform::pauseMovie(BinkManager::playingBINK.bink, true);
    }
    if (BinkManager::playingBINK.bink2) {
        BinkManager::playingBINK.paused = 1;
        platform::pauseMovie(BinkManager::playingBINK.bink2, true);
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
        platform::pauseMovie(BinkManager::playingBINK.bink, false);
    }
    if (BinkManager::playingBINK.bink2) {
        BinkManager::playingBINK.paused = 0;
        platform::pauseMovie(BinkManager::playingBINK.bink2, false);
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
        platform::SmackerMovie smk;

        smk = NULL;
        if (SmackManager::g_playingSmackState.m_smack)
            smk = SmackManager::g_playingSmackState.m_smack;
        else if (SmackManager::g_playingSmackState.m_smack2)
            smk = SmackManager::g_playingSmackState.m_smack2;
        platform::MovieRect rect;
        platform::nextChangedRect(smk, &rect);
        i32 x = rect.left;
        i32 y = rect.top;
        i32 w = rect.width;
        i32 h = rect.height;
        i32 edge;
        while (platform::nextChangedRect(smk, &rect)) {
            if (rect.left < x)
                x = rect.left;
            if (rect.top < y)
                y = rect.top;
            edge = rect.width + rect.left;
            if (edge > w + x)
                w = edge - x;
            edge = rect.height + rect.top;
            if (edge > h + y)
                h = edge - y;
        }
        gpWindowManager->UpdateScreen(x, y, w, h);
    } else if ((BinkManager::playingBINK.bink || BinkManager::playingBINK.bink2) && !BinkManager::playingBINK.paused) {
        platform::BinkMovie bnk;

        bnk = BinkManager::playingBINK.bink2;
        if (BinkManager::playingBINK.bink)
            bnk = BinkManager::playingBINK.bink;
        if (BinkManager::playingBINK.id != VIDEO_ID_NWC_LOGO) {
            i32 count = platform::changedRects(bnk);
            platform::MovieRect rect = platform::changedRect(bnk, 0);
            i32 x = rect.left;
            i32 y = rect.top;
            i32 w = rect.width;
            i32 h = rect.height;
            i32 edge;
            for (i32 i = 1; i < count; i++) {
                rect = platform::changedRect(bnk, i);
                if (rect.left < x)
                    x = rect.left;
                if (rect.top < y)
                    y = rect.top;
                edge = rect.width + rect.left;
                if (edge > w + x)
                    w = edge - x;
                edge = rect.height + rect.top;
                if (edge > h + y)
                    h = edge - y;
            }
            gpWindowManager->UpdateScreen(BinkManager::playingBINK.x + x, BinkManager::playingBINK.y + y, w, h);
        } else {
            RECT dst;
            RECT src;

            dst.left = 0;
            dst.top = 0;
            dst.right = LAYOUT_WIDTH;
            dst.bottom = LAYOUT_HEIGHT;
            src.left = 0;
            src.top = 0;
            src.right = platform::movieWidth(bnk);
            src.bottom = platform::movieHeight(bnk);
            platform::blitSurface(lpFrontBuffer, dst, lpBackBuffer, src);
        }
    }
    SmackManager::needsUpdate = BinkManager::needsUpdate = false;
}

void VideoShutDown()
{
    SmackManager::CloseSmacker();
    BinkManager::CloseBink();
    if (AnimFile)
        platform::closeFile(AnimFile);
    if (g_installedVideoFile)
        platform::closeFile(g_installedVideoFile);
    if (g_expansionVideoFile)
        platform::closeFile(g_expansionVideoFile);
    AnimFile = g_installedVideoFile = g_expansionVideoFile = NULL;
}

// An archive of the game disc, heroes3.vid or heroes3.snd. The HD edition
// looks for it in its folder _HD3_Data\CD Data, where a player can keep a
// copy. Neither archive is needed: the game asks them for what its own DATA
// folder lacks.
static platform::FileHandle OpenDiscArchive(const char* name)
{
    if (!gHDOptions.active)
        return platform::noFile;
    const std::string path = std::string("CD Data\\") + name;
    return platform::openForReading(gHDOptions.DataPath(path.c_str()).c_str());
}

// VID directories supply a start offset. SND rows also specify a length.
static bool fitsMediaArchive(const AnimHeaderStruct&, u32 available)
{
    return available > 0;
}

static bool fitsMediaArchive(const SoundHeaderStruct& sound, u32 available)
{
    return sound.size >= 0 && u32(sound.size) <= available;
}

// The SND and VID files both start with a four-byte count. Check that the
// whole index fits in the file before allocating an array for it.
template<class Entry>
static bool readMediaIndex(platform::FileHandle file, Entry*& index, i32& count)
{
    const u32 size = platform::seekFile(file, 0, platform::seekEnd);
    platform::seekFile(file, 0, platform::seekBegin);
    u32 bytes;
    i32 entries;
    if (size > INT_MAX || size < sizeof(entries)
        || !platform::readFile(file, &entries, sizeof(entries), &bytes)
        || bytes != sizeof(entries) || entries <= 0
        || u32(entries) > (size - sizeof(entries)) / sizeof(Entry))
        return false;
    Entry* data = new Entry[entries];
    const u32 length = entries * sizeof(Entry);
    if (!platform::readFile(file, data, length, &bytes) || bytes != length) {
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
        platform::showNotice(NULL, (*GameText)[message], (*GameText)[title], platform::noticePlain);
}

static bool LoadAnimHeaders()
{
    // The disc's archive may be missing or damaged.
    AnimFile = OpenDiscArchive("heroes3.vid");
    if (AnimFile != platform::noFile && !readMediaIndex(AnimFile, AnimHeader, numAnim)) {
        platform::closeFile(AnimFile);
        AnimFile = platform::noFile;
    }
    if (AnimFile == platform::noFile)
        AnimFile = NULL;

    if (g_installedGameContext == GAME_CONTEXT_AB
        || g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        g_expansionVideoFile = platform::openForReading("data\\h3ab_ahd.vid");
        if (g_expansionVideoFile == platform::noFile) {
            g_expansionVideoFile = NULL;
            mediaOpenError(GENERAL_TEXT_VIDEO_FILE_OPEN_ERROR, GENERAL_TEXT_VIDEO_FILE_ERROR);
            return false;
        }
        if (!readMediaIndex(g_expansionVideoFile, g_armageddonSmackIndex, g_armageddonSmackEntryCount))
            return false;
    }

    g_installedVideoFile = platform::openForReading("data\\Video.vid");
    if (g_installedVideoFile == platform::noFile) {
        g_installedVideoFile = NULL;
        mediaOpenError(GENERAL_TEXT_VIDEO_FILE_OPEN_ERROR, GENERAL_TEXT_VIDEO_FILE_ERROR);
        return false;
    }
    return readMediaIndex(g_installedVideoFile, g_installedSmackIndex, g_installedSmackCount);
}

void DeleteAnimHeaders()
{
    g_installedSmackCount = g_armageddonSmackEntryCount = numAnim = 0;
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

static bool LoadSoundHeaders()
{
    SoundFile = platform::openForReading("data\\heroes3.snd");
    if (SoundFile == platform::noFile) {
        mediaOpenError(GENERAL_TEXT_SOUND_ARCHIVE_OPEN_ERROR, GENERAL_TEXT_SOUND_FILE_ERROR);
        return false;
    }
    if (!readMediaIndex(SoundFile, SoundHeader, numSound))
        return false;

    if (g_installedGameContext == GAME_CONTEXT_AB
        || g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        SoundFileCD = platform::openForReading("data\\h3ab_ahd.snd");
        if (SoundFileCD == platform::noFile) {
            mediaOpenError(GENERAL_TEXT_SOUND_ARCHIVE_OPEN_ERROR, GENERAL_TEXT_SOUND_FILE_ERROR);
            return false;
        }
        if (!readMediaIndex(SoundFileCD, SoundHeaderCD, numSoundCD))
            return false;
    }

    g_discSoundFile = OpenDiscArchive("heroes3.snd");
    if (g_discSoundFile != platform::noFile
        && !readMediaIndex(g_discSoundFile, g_discSoundHeaders, g_discSoundEntryCount)) {
        platform::closeFile(g_discSoundFile);
        g_discSoundFile = platform::noFile;
    }
    return true;
}

bool OpenGameMedia()
{
    if (LoadAnimHeaders() && LoadSoundHeaders())
        return true;
    VideoShutDown();
    DeleteAnimHeaders();
    DeleteSoundHeaders();
    return false;
}

void DeleteSoundHeaders()
{
    numSound = numSoundCD = g_discSoundEntryCount = 0;
    if (SoundFile != platform::noFile) {
        platform::closeFile(SoundFile);
        SoundFile = platform::noFile;
    }
    if (SoundHeader) {
        delete[] SoundHeader;
        SoundHeader = NULL;
    }
    if (SoundFileCD != platform::noFile) {
        platform::closeFile(SoundFileCD);
        SoundFileCD = platform::noFile;
    }
    if (SoundHeaderCD) {
        delete[] SoundHeaderCD;
        SoundHeaderCD = NULL;
    }
    if (g_discSoundFile != platform::noFile) {
        platform::closeFile(g_discSoundFile);
        g_discSoundFile = platform::noFile;
    }
    if (g_discSoundHeaders) {
        delete[] g_discSoundHeaders;
        g_discSoundHeaders = NULL;
    }
}

// Armageddon's Blade looks in its own archive first.
platform::SmackerMovie GetSmackFilePtr(const char* filename, u32 options)
{
    i32 i;
    char name[40];

    strcpy(name, filename);
    strcat(name, ".smk");

    if (g_installedGameContext == GAME_CONTEXT_AB) {
        for (i = 0; i < g_armageddonSmackEntryCount; i++) {
            if (compareIgnoringCase(g_armageddonSmackIndex[i].filename, name) == 0) {
                gpSoundManager->service_sounds();
                platform::seekFile(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, platform::seekBegin);
                return platform::openSmacker(g_expansionVideoFile, options);
            }
        }
    }

    for (i = 0; i < g_installedSmackCount; i++) {
        if (compareIgnoringCase(g_installedSmackIndex[i].filename, name) == 0) {
            gpSoundManager->service_sounds();
            platform::seekFile(g_installedVideoFile, g_installedSmackIndex[i].offset, platform::seekBegin);
            return platform::openSmacker(g_installedVideoFile, options);
        }
    }

    if (AnimFile) {
        for (i = 0; i < numAnim; i++) {
            if (compareIgnoringCase(AnimHeader[i].filename, name) == 0) {
                gpSoundManager->service_sounds();
                platform::seekFile(AnimFile, AnimHeader[i].offset, platform::seekBegin);
                return platform::openSmacker(AnimFile, options);
            }
        }
    }

    if (g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        for (i = 0; i < g_armageddonSmackEntryCount; i++) {
            if (compareIgnoringCase(g_armageddonSmackIndex[i].filename, name) == 0) {
                gpSoundManager->service_sounds();
                platform::seekFile(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, platform::seekBegin);
                return platform::openSmacker(g_expansionVideoFile, options);
            }
        }
    }
    return NULL;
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

    u32 trackMask = bSmackSound ? platform::smackerSound : 0;
    u32 videoMode =
        SmackManager::SmackOptions[SmackManager::bSmackNum].m_noFrameSkip
            ? platform::smackerPreload : 0;

    SmackManager::g_playingSmackState.m_paused = 0;
    SmackManager::g_playingSmackState.m_advance = advance;
    SmackManager::g_playingSmackState.m_id = id;
    SmackManager::g_playingSmackState.m_smack2 = NULL;

    if (SmackManager::SmackOptions[id].hasLoop()) {
        SmackManager::g_playingSmackState.m_smack2 = GetSmackFilePtr(SmackManager::SmackOptions[id].m_loopStem,
            trackMask | platform::smackerPreload);
        if (!SmackManager::g_playingSmackState.m_smack2) {
            VideoClose();
            return;
        }
        platform::setMovieVolume(SmackManager::g_playingSmackState.m_smack2, 3640 * gConfig.soundOn);
        platform::setMovieBuffer(SmackManager::g_playingSmackState.m_smack2, x, y,
            gpWindowManager->screenBitmap->GetPitch(),
            gpWindowManager->screenBitmap->GetHeight(),
            gpWindowManager->screenBitmap->GetMap());
    }

    SmackManager::g_playingSmackState.m_smack = GetSmackFilePtr(SmackManager::SmackOptions[id].m_mainStem,
        trackMask | videoMode);
    if (!SmackManager::g_playingSmackState.m_smack) {
        VideoClose();
        return;
    }

    SmackManager::updateScreen = autoDraw;
    if (w <= 0)
        w = platform::movieWidth(SmackManager::g_playingSmackState.m_smack);
    if (h <= 0)
        h = platform::movieHeight(SmackManager::g_playingSmackState.m_smack);
    SmackManager::g_playingSmackState.m_x = x;
    SmackManager::g_playingSmackState.m_y = y;
    SmackManager::g_playingSmackState.m_w = w;
    SmackManager::g_playingSmackState.m_h = h;
    SmackManager::g_playingSmackState.m_loop = loop;
    platform::setMovieVolume(SmackManager::g_playingSmackState.m_smack, 3640 * gConfig.soundOn);
    platform::setMovieBuffer(SmackManager::g_playingSmackState.m_smack, x, y,
        gpWindowManager->screenBitmap->GetPitch(),
        gpWindowManager->screenBitmap->GetHeight(),
        gpWindowManager->screenBitmap->GetMap());
    if (SmackManager::g_playingSmackState.m_smack2)
        platform::setMovieBuffer(SmackManager::g_playingSmackState.m_smack2, x, y,
            gpWindowManager->screenBitmap->GetPitch(),
            gpWindowManager->screenBitmap->GetHeight(),
            gpWindowManager->screenBitmap->GetMap());
    SmackManager::PlayingSmacker = 1;
}

namespace SmackManager {
// Decode into the buffer. VideoDrawRects handles screen updates.
void DrawCurrentSmackFrame()
{
    if (SmackManager::g_playingSmackState.m_smack && SmackManager::PlayingSmacker && !SmackManager::g_playingSmackState.m_paused)
        platform::decodeFrame(SmackManager::g_playingSmackState.m_smack);
}

void RestartSmack()
{
    if (SmackManager::g_playingSmackState.m_smack) {
        platform::goToFrame(SmackManager::g_playingSmackState.m_smack, 1);
        platform::decodeFrame(SmackManager::g_playingSmackState.m_smack);
    }
}

// At the end of the main clip, either close the movie or keep looping.
// A looping movie switches to the second clip if it has one.
void NextSmackerFrame()
{
    platform::SmackerMovie smk = NULL;
    if (SmackManager::g_playingSmackState.m_smack)
        smk = SmackManager::g_playingSmackState.m_smack;
    else if (SmackManager::g_playingSmackState.m_smack2)
        smk = SmackManager::g_playingSmackState.m_smack2;
    SmackManager::needsUpdate = smk && SmackManager::PlayingSmacker && !platform::frameIsEarly(smk) && SmackManager::g_playingSmackState.m_advance;
    if (SmackManager::needsUpdate && !SmackManager::g_playingSmackState.m_paused) {
        Era::liftMenuList();
        platform::decodeFrame(smk);
        if (platform::movieFrame(smk) < platform::movieFrames(smk) - 1) {
            platform::nextFrame(smk);
        } else if (SmackManager::g_playingSmackState.m_loop) {
            if (SmackManager::g_playingSmackState.m_smack && SmackManager::g_playingSmackState.m_smack2) {
                if (SmackManager::SmackOptions[SmackManager::g_playingSmackState.m_id].m_fadeOut)
                    gpWindowManager->FadeScreen(
                        FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);
                gpSoundManager->service_sounds();
                platform::closeMovie(SmackManager::g_playingSmackState.m_smack);
                SmackManager::g_playingSmackState.m_smack = NULL;
                smk = SmackManager::g_playingSmackState.m_smack2;
                if (SmackManager::SmackOptions[SmackManager::g_playingSmackState.m_id].m_fadeInSecondClip) {
                    platform::decodeFrame(smk);
                    gpWindowManager->FadeScreen(
                        FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);
                }
            } else {
                platform::nextFrame(smk);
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
        platform::closeMovie(SmackManager::g_playingSmackState.m_smack);
    if (SmackManager::g_playingSmackState.m_smack2)
        platform::closeMovie(SmackManager::g_playingSmackState.m_smack2);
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
        platform::goToFrame(SmackManager::g_playingSmackState.m_smack, frame);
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
        w = platform::movieWidth(SmackManager::g_playingSmackState.m_smack);
    if (h < 0)
        h = platform::movieHeight(SmackManager::g_playingSmackState.m_smack);
    x = SmackManager::g_playingSmackState.m_x =
        x + (w - platform::movieWidth(SmackManager::g_playingSmackState.m_smack)) / 2;
    y = SmackManager::g_playingSmackState.m_y =
        y + (h - platform::movieHeight(SmackManager::g_playingSmackState.m_smack)) / 2;
    platform::setMovieBuffer(SmackManager::g_playingSmackState.m_smack, SmackManager::g_playingSmackState.m_x, SmackManager::g_playingSmackState.m_y,
        gpWindowManager->screenBitmap->GetPitch(),
        gpWindowManager->screenBitmap->GetHeight(),
        gpWindowManager->screenBitmap->GetMap());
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
