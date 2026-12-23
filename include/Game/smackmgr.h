#ifndef HOMM3_SMACKMGR_H
#define HOMM3_SMACKMGR_H

#include "videogamestate.h"

#include <string>

#include "Platform/Video.h"

namespace SmackManager {
// Playback state for the main Smacker clip and its optional loop.
struct SmackManagerStruct {
    platform::SmackerMovie m_smack;               // video track handle
    platform::SmackerMovie m_smack2;              // second (looping) clip handle
    int m_x;                      // blit origin on the screen bitmap
    int m_y;
    int m_w;                      // requested extent
    int m_h;
    int m_id;
    int m_loop;
    int m_paused;
    int m_advance;                // widened from VideoOpen's bool
    unsigned long m_bufferFlags;  // SMACKBUFFER555/565
};
extern SmackManagerStruct g_playingSmackState;
extern bool updateScreen;
extern bool needsUpdate;
extern unsigned char PlayingSmacker;
void OpenSmacker(int id, int x, int y, int w, int h, int loop, bool autoDraw,
                 bool advance);
void DrawCurrentSmackFrame();
void NextSmackerFrame();
void RestartSmack();
int PlaySmacker(int id, int x, int y, int w, int h);
void SetSmackFrame(int frame);
void CloseSmacker();
void SetPixelFormat(unsigned long red_mask, unsigned long green_mask,
                    unsigned long blue_mask);
}

// One archive directory entry. The offset is measured from the beginning
// of the archive to the first byte of this clip.
struct AnimHeaderStruct {
    char filename[40];
    int offset;
};

// Both codecs look up file stems and playback options by video ID.
struct SVideoDescriptor {
    const char* m_mainStem;
    // An empty string means no loop. Otherwise both clips open together
    // and the second one repeats after the first finishes.
    const char* m_loopStem;
    bool m_useBink;
    // Both decoders can fade in the second clip on the transition.
    bool m_fadeInSecondClip;
    // Fade out on abort, at the clip switch and at the natural end.
    bool m_fadeOut;
    // Bink checks this row for binkNoSkip. Smacker reads row zero.
    bool m_noFrameSkip;
    // All 141 rows end in eight zero bytes. Neither decoder reads them.
    char m_unknown[8];

    bool hasLoop() const
    {
#if HOMM3_FIX_BUGS || !defined(_WIN32)
        // Off Windows, equal strings need not share an address, so the
        // port asks for what the pooled address meant.
        return m_loopStem[0] != '\0';
#else
        // Retail bug: both decoders recognize the pooled empty string by
        // address. A separate empty string makes them open a second file.
        const char* const noLoopStem = "";
        return m_loopStem != noLoopStem;
#endif
    }
};
namespace SmackManager {
extern const SVideoDescriptor SmackOptions[];
}

// The drive letter of the selected install disc (misc.cpp's install scan
// writes it) and the path of the base video archive on that drive.
extern char g_archiveDriveLetter;
std::string get_video_file_name();

// IDs below 3DOLogo always use Bink. NWCLogo uses a full-screen blit.
enum EVideoId {
    VIDEO_ID_WIN_BATTLE = 0x00,
    VIDEO_ID_LOSE_CASTLE = 0x01,
    VIDEO_ID_RETREAT = 0x02,
    VIDEO_ID_SURRENDER = 0x03,
    VIDEO_ID_DEFEND_CASTLE = 0x04,
    VIDEO_ID_LOSE_BATTLE = 0x05,
    VIDEO_ID_TAVERN = 0x06,

    // First launch times the Testing clip to decide whether to use Bink.
    VIDEO_ID_BINK_TEST = 0x1b,
    VIDEO_ID_3DO_LOGO = 0x1c,
    VIDEO_ID_NWC_LOGO = 0x1d,
    VIDEO_ID_H3_INTRO = 0x1e,
    VIDEO_ID_ENDGAME = 0x20,
    VIDEO_ID_CREDITS = 0x21,
    // LostGame opens LoseGame. ShowCongrats opens hsAnim and loops
    // hsloop while the player reads the high-score result.
    VIDEO_ID_LOSE_GAME = 0x22,
    VIDEO_ID_HIGH_SCORE = 0x23,
    // The spell book's PgTrnLft and PgTrnRgh, followed here by the
    // progress animation used during a game transfer.
    VIDEO_ID_PAGE_TURN_LEFT = 0x24,
    VIDEO_ID_PAGE_TURN_RIGHT = 0x25,
    VIDEO_ID_PROGRESS_BAR = 0x3f
};

void VideoSoundOnOff(int on);
void VideoRealignBuffers();
// A negative width or height uses that dimension of the video.
int VideoPlay(int id, int x, int y, int w = -1, int h = -1);
void VideoOpen(int id, int x, int y, int w, int h, int loop, bool autoDraw,
               bool advance);
void VideoClose();
void VideoNextFrame();
void VideoDrawCurrentFrame();
void VideoPause();
void VideoResume();
void VideoRestart();
bool VideoNeedsUpdate();
bool VideoPlaying();
void VideoDrawRects();
void VideoShutDown();
bool LoadSoundHeaders();
void DeleteSoundHeaders();
bool LoadAnimHeaders();
void DeleteAnimHeaders();

// EarlySetup checks the disc directory for the intro movies. GetBinkFilePtr
// and GetSmackFilePtr also search the installed and expansion directories.
extern AnimHeaderStruct* AnimHeader;
extern int numAnim;
extern AnimHeaderStruct* g_armageddonSmackIndex;
extern AnimHeaderStruct* g_installedSmackIndex;
extern int g_armageddonSmackEntryCount;
extern int g_installedSmackCount;
// These Windows file handles are opaque to other modules.
extern void* g_expansionVideoFile;
extern void* g_installedVideoFile;
extern void* AnimFile;

#endif
