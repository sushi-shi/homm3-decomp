#ifndef HOMM3_SMACKMGR_H
#define HOMM3_SMACKMGR_H

#include "va.h"
#include "videogamestate.h"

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
    Smack* m_smack2;              // +0x04 audio-only track handle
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
extern SmackManagerStruct g_playingSmack;
// DC namespace globals; Windows VA mappings are documented at definitions.
extern bool g_updateScreen;
extern bool g_needsUpdate;
extern bool g_playingSmacker;
void drawSmackerFrame();  // 0x598e80
void nextSmackerFrame();  // 0x598eb0
void restartSmacker();
int playSmacker(int id, int x, int y, int w, int h);
void gotoSmackerFrame(unsigned long frame);  // 0x5990a0
void closeSmacker();                                     // 0x599050
void setPixelFormat(unsigned long redMask, unsigned long greenMask,
                    unsigned long blueMask);             // 0x598a40
}

// Dreamcast SoundHeaderStruct proves filename[40], signed int offset/size
// at +40/+44 and size 48. LoadSoundHeaders (0x5984a0) allocates
// (3*count + 6) * 16 bytes and reads 48*count bytes. GetSoundFile
// (0x55c130) independently uses the filename, offset and size fields.
// Shared with ResourceManager; the archive loader owns these records.
struct SoundHeaderStruct {
    char m_filename[40];
    int m_offset;
    int m_size;
};
SIZE(SoundHeaderStruct, 0x30);

// LoadAnimHeaders (0x598210) allocates (11*count + 22) * 4 bytes
// and reads 44*count. OpenSmackerTrack (0x598790) walks 0x2c-byte
// records, compares the name at +0 and seeks to the offset at +0x28.
struct VideoHeaderStruct {
    char m_name[40];
    unsigned long m_offset;
};

// Per-id video descriptor table in a foreign TU's .data (0x6839c0,
// stride 20; ids below VIDEO_ID_FIRST_TABLED never consult it). The
// record starts EIGHT bytes below the flag byte the earlier wrappers
// modelled it from: ShowVideo reads the two archive stems it opens the
// video and audio Smacker tracks with out of +0 and +4, so the byte
// that selects the bink arm is at +8, not at +0. Names provisional;
// owning TU unknown - declared with its known consumer until the
// owner's TU lands.
// Pointer qualification is inferred from the DC-proven char* interface of
// BinkManager::GetBinkFilePtr; retail passes both fields directly. This does
// not establish the descriptor's original name or owning translation unit.
struct SVideoDescriptor {
    char* m_smkStem;              // +0   video track archive stem
    char* m_smkAudioStem;         // +4   audio-only track ("" = none)
    unsigned char m_useBink;      // +8
    // Role-derived: both frame pumps decode the second track and call
    // fadeScreen(0, 4, 0) when this byte is set at the track transition.
    unsigned char m_fadeInSecondTrack;      // +9
    unsigned char m_fadeOnAbort;  // +0x0a
    // Role-derived: the Bink opener maps this byte to BINKNOSKIP
    // (0x00400000), proven by vendor/bink-0.5a/orig/bink.h.
    // The parallel Smacker opener maps the same policy to SMACKPRELOADALL.
    unsigned char m_noFrameSkip;      // +0x0b
    char m_padC[8];              // 20-byte stride
};
extern SVideoDescriptor g_videoDescriptors[];   // .data 0x6839c0

// Foreign globals without an owning header yet (all provisional):
extern int& g_videoGameState;    // .bss 0x69923c - the installed-game context (EGameContext)
extern int g_firstTimeThrough;        // .bss 0x699524 - nonzero blocks the user abort
       // .bss 0x699290 - nonzero suppresses the video sound tracks

// Video ids as the wrappers dispatch them. Names are bootstrap ROLE
// inventions (no DC/NH3API roster survives for the numeric ids): ids
// below FIRST_TABLED always take the bink arm; the STATE_GATED id is
// forced onto bink while *gpVideoGameState holds either forced-bink
// state; the OVERLAY_BLIT id draws through the primary-surface Blt
// instead of the merged dirty rect.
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

// GreenBits' one attested value: the RGB565 screen mode that selects
// SMACKBUFFER565. The global's name and bit-count meaning are DC-proven.
enum EVideoPixelFormat {
    VIDEO_PIXEL_FORMAT_RGB565 = 0x6
};

void videoSoundOnOff(int on);  // 0x5971b0; Complete carries an unused flag
void videoRealignBuffers();    // 0x5971f0
int videoPlay(int id, int x, int y, int w, int h);   // 0x5972d0
void videoOpen(int id, int x, int y, int w, int h, int loop, bool autoDraw,
               bool advance);  // 0x597570
// Shared with remote.cpp's transfer animation; smackmgr.cpp owns the body.
void openSmackerVideo(int id, int x, int y, int w, int h, int loop,
                      bool autoDraw, bool advance);  // 0x598af0
void videoClose();             // 0x5975f0
void videoNextFrame();         // 0x5976e0
void videoDrawCurrentFrame();  // 0x597740
void videoPause();             // 0x5977a0
void videoResume();            // 0x597850
void videoRestart();           // 0x597900
// DC VideoNeedsUpdate/VideoPlaying publics encode bool returns (`_N`).
bool videoNeedsUpdate();  // 0x597930
bool videoPlaying();      // 0x597990
void videoDrawRects();         // 0x5979d0
void videoShutDown();          // 0x597c70
unsigned char loadSoundHeaders();  // 0x5984a0; kb.cpp startup consumer
void deleteSoundHeaders();
unsigned char loadAnimHeaders();   // 0x598210; kb.cpp startup consumer
void deleteAnimHeaders();      // 0x598440

// The video-archive directory record. LoadAnimHeaders (0x598210) sizes its
// allocation `new VideoHeaderStruct[count + 2]` as (11*count + 22) * 4 and
// reads 44*count bytes into it, so the record is 44 bytes; kb.obj's
// EarlySetup walks the third directory with exactly that stride and
// _strcmpi's the member name at offset 0 against two .smk literals, which
// is what fixes the name field's position and the whole extent. The
// trailing dword is whatever LoadAnimHeaders' own reader puts there (the
// record itself is defined once, above, next to SoundHeaderStruct).
SIZE(VideoHeaderStruct, 0x2c);

// smackmgr.cpp owns the DATA claims on the three directory pointers; this
// is the third of them plus the shared entry count EarlySetup and the
// loader both read.
DATA(0x0069fe2c) extern VideoHeaderStruct* g_videoHeader3;
extern int g_videoCount3;

// ...and the other two thirds of the same trio, plus the three archive
// handles they index. binkmanager.obj's GetBinkFilePtr (0x44d5a0) is the
// second reader of all nine: it is OpenSmackerTrack's twin and walks the
// identical directory priority order with '.bik' in place of '.smk'.
// Definitions and DATA claims stay in src/smackmgr.cpp.
extern VideoHeaderStruct* g_videoHeader1;
extern VideoHeaderStruct* g_videoHeader2;
extern int g_videoCount1;
extern int g_videoCount2;
extern int g_videoCount3;
// Spelt `void*` and not `HANDLE`: this header pulls in no windows.h of its
// own and several of its sixteen consumers include it first. HANDLE is a
// typedef of void* either side of winnt.h's STRICT switch, so the definitions
// in src/smackmgr.cpp and src/resourcemanager.cpp keep their HANDLE
// spelling and the types agree.
extern void* g_videoFile1;
extern void* g_videoFile2;
extern void* g_videoFile3;

// Archive state populated by the sound loader; ResourceManager binds each
// header/count/handle trio in its startup descriptor table.
extern SoundHeaderStruct* g_soundHeader;
extern SoundHeaderStruct* g_soundHeaderCd;
extern SoundHeaderStruct* g_soundHeaderCampaign;
extern int g_soundCount;
extern int g_soundCountCd;
extern int g_soundCountCampaign;
extern void* g_soundFile;
extern void* g_soundFileCd;
extern void* g_soundFileCampaign;

#endif  /* HOMM3_SMACKMGR_H */
