#ifndef HOMM3_SMACKMGR_H
#define HOMM3_SMACKMGR_H

#include "videogamestate.h"

#include <string>

#include <SMACK.H>

namespace SmackManager {
// The Smacker playback state parallel to BinkManagerStruct.
struct SmackManagerStruct {
    Smack* m_smack;               // video track handle
    Smack* m_smack2;              // audio-only track handle
    int m_x;                      // blit origin on the screen bitmap
    int m_y;
    int m_w;                      // requested extent
    int m_h;
    int m_id;
    int m_loop;
    int m_paused;
    int m_advance;                // widened from ShowVideo's bool
    unsigned long m_bufferFlags;  // SMACKBUFFER555/565
};
extern SmackManagerStruct g_playingSmack;
extern bool updateScreen;
extern bool needsUpdate;
extern bool PlayingSmacker;
void drawSmackerFrame();
void NextSmackerFrame();
void restartSmacker();
int playSmacker(int id, int x, int y, int w, int h);
void gotoSmackerFrame(unsigned long frame);
void CloseSmacker();
void SetPixelFormat(unsigned long red_mask, unsigned long green_mask,
                    unsigned long blue_mask);
}

// LoadAnimHeaders allocates (11*count + 22) * 4 bytes and reads 44*count.
struct VideoHeaderStruct {
    char filename[40];
    int offset;
};

// Per-id video descriptor table. ShowVideo reads the two archive stems it
// opens the video and audio Smacker tracks with out of +0 and +4; the byte
// that selects the bink arm is at +8.
struct SVideoDescriptor {
    char* m_smkStem;              // video track archive stem
    char* m_smkAudioStem;         // audio-only track ("" = none)
    bool m_useBink;
    bool m_fadeInSecondTrack;
    bool m_fadeOnAbort;
    // The parallel Smacker opener maps the same policy to SMACKPRELOADALL.
    bool m_noFrameSkip;
    char m_padC[8];              // 20-byte stride
};
extern SVideoDescriptor g_videoDescriptors[];

// The drive letter of the selected install disc (misc.cpp's install scan
// writes it) and the path of the base video archive on that drive.
extern char g_archiveDriveLetter;
std::string getDriveArchivePath();

// Video ids as the wrappers dispatch them. Names are bootstrap ROLE
// inventions: ids below FIRST_TABLED always take the bink arm; the
// STATE_GATED id is forced onto bink while g_installedGameContext holds
// either forced-bink state; the OVERLAY_BLIT id draws through the
// primary-surface Blt instead of the merged dirty rect.
enum EVideoId {
    VIDEO_ID_FIRST_TABLED = 0x1c,
    VIDEO_ID_OVERLAY_BLIT = 0x1d,
    VIDEO_ID_STATE_GATED = 0x21,
    // Rows of g_videoDescriptors by their file stems: the spell book's
    // two page turns ("PgTrnLft", "PgTrnRgh") and the game-transfer
    // animation ("ProgressBar").
    VIDEO_ID_PAGE_TURN_LEFT = 0x24,
    VIDEO_ID_PAGE_TURN_RIGHT = 0x25,
    VIDEO_ID_PROGRESS_BAR = 0x3f
};

enum EVideoPixelFormat {
    VIDEO_PIXEL_FORMAT_RGB565 = 0x6
};

void VideoSoundOnOff(int on);  // Complete carries an unused flag
void VideoRealignBuffers();
int VideoPlay(int id, int x, int y, int w, int h);
void VideoOpen(int id, int x, int y, int w, int h, int loop, bool autoDraw,
               bool advance);
// Shared with remote.cpp's transfer animation; smackmgr.cpp owns the body.
void openSmackerVideo(int id, int x, int y, int w, int h, int loop,
                      bool autoDraw, bool advance);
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

// The video-archive directory record. LoadAnimHeaders sizes its allocation
// `new VideoHeaderStruct[count + 2]` as (11*count + 22) * 4 and reads
// 44*count bytes into it, so the record is 44 bytes. The trailing dword is
// whatever LoadAnimHeaders' own reader puts there (the record itself is
// defined once, above).

// EarlySetup checks the disc directory for the intro movies. GetBinkFilePtr
// and OpenSmackerTrack also search the installed and expansion directories.
extern VideoHeaderStruct* g_discVideoHeaders;
extern int g_discVideoEntryCount;
extern VideoHeaderStruct* g_expansionVideoHeaders;
extern VideoHeaderStruct* g_installedVideoHeaders;
extern int g_expansionVideoEntryCount;
extern int g_installedVideoEntryCount;
// Spelt `void*` and not `HANDLE`: this header pulls in no windows.h of its own and
// several of its sixteen consumers include it first. HANDLE is a typedef of void* either
// side of winnt.h's STRICT switch.
extern void* g_expansionVideoFile;
extern void* g_installedVideoFile;
extern void* g_discVideoFile;

#endif
