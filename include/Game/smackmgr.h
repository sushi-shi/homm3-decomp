#ifndef HOMM3_SMACKMGR_H
#define HOMM3_SMACKMGR_H

#include "va.h"
#include "videogamestate.h"

#include <string>

#if defined(HOMM3_TARGET_MAC)
// Only opaque vendor handles are needed by the shared game declarations.
struct SmackTag;
typedef SmackTag Smack;
#else
#include <SMACK.H>
#endif

// DC CodeView independently proves the complete SDK record extent; retail
// consumes Width, Height, Frames, FrameNum and the LastRect quartet.
SIZE(Smack, 944);

namespace SmackManager {
// Playback state for the main Smacker clip and its optional loop.
//
// Evidence: Mac accesses the eleven contiguous fields as one 44-byte
// object. Windows uses the same layout at 0x69fdf8. DC stubs Smacker.
struct SmackManagerStruct {
    Smack* m_smack;               // +0x00 video track handle
    Smack* m_smack2;              // +0x04 second (looping) clip handle
    int m_x;                      // +0x08 blit origin on the screen bitmap
    int m_y;                      // +0x0c
    int m_w;                      // +0x10 requested extent
    int m_h;                      // +0x14
    int m_id;                     // +0x18
    int m_loop;                   // +0x1c
    int m_paused;                 // +0x20
    int m_advance;                // +0x24 widened from VideoOpen's bool
    unsigned long m_bufferFlags;  // +0x28 SMACKBUFFER555/565
};
SIZE(SmackManagerStruct, 0x2c);
extern SmackManagerStruct g_playingSmackState;
extern bool updateScreen;
extern bool needsUpdate;
extern unsigned char PlayingSmacker;
void OpenSmacker(int id, int x, int y, int w, int h, int loop, bool autoDraw,
                 bool advance);  // 0x598af0
void DrawCurrentSmackFrame();  // 0x598e80
void NextSmackerFrame();  // 0x598eb0
void RestartSmack();
int PlaySmacker(int id, int x, int y, int w, int h);
void SetSmackFrame(int frame);  // 0x5990a0
void CloseSmacker();                                     // 0x599050
void SetPixelFormat(unsigned long red_mask, unsigned long green_mask,
                    unsigned long blue_mask);             // 0x598a40
}

// One archive directory entry. The offset is measured from the beginning
// of the archive to the first byte of this clip.
struct AnimHeaderStruct {
    char filename[40];
    int offset;
};

// Both codecs look up file stems and playback options by video ID.
//
// Evidence: SmackOptions at 0x6839c0 has 20-byte rows. Field names are
// inferred from OpenSmacker, OpenBink, VideoOpen and VideoPlay.
struct SVideoDescriptor {
    char* m_mainStem;             // +0
    // An empty string means no loop. Otherwise both clips open together
    // and the second one repeats after the first finishes.
    char* m_loopStem;             // +4
    bool m_useBink;               // +8
    // Both decoders can fade in the second clip on the transition.
    bool m_fadeInSecondClip;      // +9
    // Fade out on abort, at the clip switch and at the natural end.
    bool m_fadeOut;               // +0x0a
    // Bink checks this row for BINKNOSKIP. Smacker reads row zero.
    bool m_noFrameSkip;           // +0x0b
    // All 141 rows end in eight zero bytes. Neither decoder reads them.
    char m_unknown[8];            // +0x0c
};
namespace SmackManager {
extern SVideoDescriptor SmackOptions[];   // .data 0x6839c0
}

// The drive letter of the selected install disc (misc.cpp's install scan
// writes it) and the path of the base video archive on that drive.
extern char g_archiveDriveLetter;
std::string get_video_file_name();

// IDs below 3DOLogo always use Bink. NWCLogo uses a full-screen blit.
// SoD 3.1 (replaced in Complete): Credits can use Bink when the player
// enables it in SoD or Complete mode. Complete clears the Credits flag.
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

void VideoSoundOnOff(int on);  // 0x5971b0; Complete carries an unused flag
void VideoRealignBuffers();    // 0x5971f0
// A negative width or height uses that dimension of the video.
int VideoPlay(int id, int x, int y, int w = -1, int h = -1);   // 0x5972d0
void VideoOpen(int id, int x, int y, int w, int h, int loop, bool autoDraw,
               bool advance);  // 0x597570
void VideoClose();             // 0x5975f0
void VideoNextFrame();         // 0x5976e0
void VideoDrawCurrentFrame();  // 0x597740
void VideoPause();             // 0x5977a0
void VideoResume();            // 0x597850
void VideoRestart();           // 0x597900
// DC VideoNeedsUpdate/VideoPlaying publics encode bool returns (`_N`).
bool VideoNeedsUpdate();  // 0x597930
bool VideoPlaying();      // 0x597990
void VideoDrawRects();         // 0x5979d0
void VideoShutDown();          // 0x597c70
bool LoadSoundHeaders();  // 0x5984a0; kb.cpp startup consumer
void DeleteSoundHeaders();
bool LoadAnimHeaders();   // 0x598210; kb.cpp startup consumer
void DeleteAnimHeaders();      // 0x598440

SIZE(AnimHeaderStruct, 0x2c);

// EarlySetup checks the disc directory for the intro movies. GetBinkFilePtr
// and GetSmackFilePtr also search the installed and expansion directories.
DATA(0x0069fe2c) extern AnimHeaderStruct* AnimHeader;
extern int numAnim;
extern AnimHeaderStruct* g_armageddonSmackIndex;
extern AnimHeaderStruct* g_installedSmackIndex;
extern int g_armageddonSmackEntryCount;
extern int g_installedSmackCount;
// These Windows file handles are opaque to other modules.
extern void* g_expansionVideoFile;
extern void* g_installedVideoFile;
extern void* AnimFile;

#endif  /* HOMM3_SMACKMGR_H */
