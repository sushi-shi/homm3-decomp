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
// The Smacker playback state parallel to BinkManagerStruct. DC's WinCE port
// stubs Smacker and records no such type; the names are provisional. The
// Mac port addresses one 44-byte object through a single TOC base (video
// +0, video2 +4, x/y +8/+0xc, requested extent +0x10/+0x14, id +0x18,
// loop +0x1c, paused +0x20, advance +0x24, buffer flags +0x28), and
// Windows keeps the same eleven fields contiguous at 0x69fdf8..0x69fe23.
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
    int m_advance;                // +0x24 widened from ShowVideo's bool
    unsigned long m_bufferFlags;  // +0x28 SMACKBUFFER555/565
};
SIZE(SmackManagerStruct, 0x2c);
extern SmackManagerStruct g_playingSmackState;
// DC namespace globals; Windows VA mappings are documented at definitions.
extern bool updateScreen;
extern bool needsUpdate;
extern bool PlayingSmacker;
void drawSmackerFrame();  // 0x598e80
void NextSmackerFrame();  // 0x598eb0
void restartSmacker();
int playSmacker(int id, int x, int y, int w, int h);
void gotoSmackerFrame(unsigned long frame);  // 0x5990a0
void CloseSmacker();                                     // 0x599050
void SetPixelFormat(unsigned long red_mask, unsigned long green_mask,
                    unsigned long blue_mask);             // 0x598a40
}

// LoadAnimHeaders (0x598210) allocates (11*count + 22) * 4 bytes
// and reads 44*count. OpenSmackerTrack (0x598790) walks 0x2c-byte
// records, compares the name at +0 and seeks to the offset at +0x28.
// Dreamcast's AnimHeaderStruct, members included. Under that tag VC6 emits
// LoadAnimHeaders, DeleteAnimHeaders and openSmackerTrack differently
// (identifier-spelling codegen, docs/vc6), so the record keeps this name.
struct VideoHeaderStruct {
    char filename[40];
    int offset;
};

// Per-id video descriptor table (.data 0x6839c0, defined in smackmgr.cpp;
// stride 20; ids below VIDEO_ID_FIRST_TABLED never consult it).
// ShowVideo reads the two archive stems it opens the video and audio
// Smacker tracks with out of +0 and +4; the byte that selects the bink
// arm is at +8. Names provisional.
// Pointer qualification is inferred from the DC-proven char* interface of
// BinkManager::GetBinkFilePtr; retail passes both fields directly. This does
// not establish the descriptor's original name or owning translation unit.
struct SVideoDescriptor {
    char* m_smkStem;              // +0   video track archive stem
    // The second clip ("" = none): opened beside the first, it takes over
    // and loops once the first ends (rtstart/rtloop, lbstart/lbloop...).
    char* m_loopStem;             // +4
    bool m_useBink;               // +8
    // Role-derived: both frame pumps decode the second track and call
    // FadeScreen(0, 4, 0) when this byte is set at the track transition.
    bool m_fadeInSecondTrack;               // +9
    // Fade out on the user's abort, at the clip-1 to loop-clip switch and
    // at the natural end (in place of UpdateScreen).
    bool m_fadeOut;  // +0x0a
    // Role-derived: the Bink opener maps this byte to BINKNOSKIP
    // (0x00400000), proven by vendor/bink-0.5a/orig/bink.h.
    // The parallel Smacker opener maps the same policy to SMACKPRELOADALL.
    bool m_noFrameSkip;               // +0x0b
    char m_padC[8];              // 20-byte stride
};
extern SVideoDescriptor g_videoDescriptors[];   // .data 0x6839c0

// The drive letter of the selected install disc (misc.cpp's install scan
// writes it) and the path of the base video archive on that drive.
extern char g_archiveDriveLetter;
std::string getDriveArchivePath();

// Video ids as the wrappers dispatch them. Names are bootstrap ROLE
// inventions (no DC/NH3API roster survives for the numeric ids): ids
// below FIRST_TABLED always take the bink arm; the CREDITS id (row 0x21,
// "Credits") is kept on Smacker unless g_installedGameContext is SoD or
// Complete, but its row's m_useBink is 0, so that gate never changes the
// outcome; the OVERLAY_BLIT id draws through the primary-surface Blt
// instead of the merged dirty rect.
enum EVideoId {
    VIDEO_ID_FIRST_TABLED = 0x1c,
    VIDEO_ID_OVERLAY_BLIT = 0x1d,
    VIDEO_ID_CREDITS = 0x21,
    // Rows of g_videoDescriptors by their file stems: the spell book's
    // two page turns ("PgTrnLft", "PgTrnRgh") and the game-transfer
    // animation ("ProgressBar").
    VIDEO_ID_PAGE_TURN_LEFT = 0x24,
    VIDEO_ID_PAGE_TURN_RIGHT = 0x25,
    VIDEO_ID_PROGRESS_BAR = 0x3f
};

// GreenBits' one attested value: the RGB565 screen mode that selects
// SMACKBUFFER565. The global's name and bit-count meaning are DC-proven.
enum EVideoPixelFormat {
    VIDEO_PIXEL_FORMAT_RGB565 = 0x6
};

void VideoSoundOnOff(int on);  // 0x5971b0; Complete carries an unused flag
void VideoRealignBuffers();    // 0x5971f0
int VideoPlay(int id, int x, int y, int w, int h);   // 0x5972d0
void VideoOpen(int id, int x, int y, int w, int h, int loop, bool autoDraw,
               bool advance);  // 0x597570
// Shared with remote.cpp's transfer animation; smackmgr.cpp owns the body.
void openSmackerVideo(int id, int x, int y, int w, int h, int loop,
                      bool autoDraw, bool advance);  // 0x598af0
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

// The video-archive directory record. LoadAnimHeaders (0x598210) sizes its
// allocation `new VideoHeaderStruct[count + 2]` as (11*count + 22) * 4 and
// reads 44*count bytes into it, so the record is 44 bytes; kb.obj's
// EarlySetup walks the third directory with exactly that stride and
// _strcmpi's the member name at offset 0 against two .smk literals, which
// is what fixes the name field's position and the whole extent. The
// trailing dword is whatever LoadAnimHeaders' own reader puts there (the
// record itself is defined once, above).
SIZE(VideoHeaderStruct, 0x2c);

// EarlySetup checks the disc directory for the intro movies. GetBinkFilePtr
// and OpenSmackerTrack also search the installed and expansion directories.
DATA(0x0069fe2c) extern VideoHeaderStruct* g_cdRomSmackHeaders;
extern int g_cdRomSmackHeaderCount;
extern VideoHeaderStruct* g_armageddonSmackIndex;
extern VideoHeaderStruct* g_installedSmackIndex;
extern int g_armageddonSmackEntryCount;
extern int g_installedSmackCount;
// Spelt `void*` and not `HANDLE`: this header pulls in no windows.h of its
// own and several of its sixteen consumers include it first. HANDLE is a
// typedef of void* either side of winnt.h's STRICT switch, so the definitions
// in src/Game/smackmgr.cpp and src/ResourceManager/resourcemanager.cpp keep their HANDLE
// spelling and the types agree.
extern void* g_expansionVideoFile;
extern void* g_installedVideoFile;
extern void* g_discVideoFile;

#endif  /* HOMM3_SMACKMGR_H */
