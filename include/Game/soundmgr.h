#ifndef HOMM3_SOUNDMGR_H
#define HOMM3_SOUNDMGR_H

#include "va.h"

#include "platform.h"
#if !defined(HOMM3_TARGET_MAC)
#include <bink.h>
#endif
#include <dsound.h>
#include <Mss.h>

#include "basemgr.h"
#include "kbwin.h"
#include "sample.h"
#include "terrain_type.h"

void PollSound();

// The resource supplies the sample bytes. Miles supplies a playback handle.
struct SAMPLE2 {
    sample* resSample;
    HSAMPLE playSample;
};

// Returned when loading or playing a sample fails.
extern SAMPLE2 NULL_SAMPLE2;

// Each channel has its own range of sample handles.
enum ESoundChannel {
    SOUND_CHANNEL_COUNT = 4
};

#define SOUND_CHANNEL_LOAD_PLAY 2
#define SOUND_CHANNEL_EFFECTS 3
#define SAMPLE_HANDLE_CAPACITY 14
#define VOLUME_STEPS 10
#define BUTTON_CLICK_VOLUME 64
// The pickup sounds run from pickup01.82M through pickup07.82M.
#define PICKUP_SAMPLE_COUNT 7
#define CALENDAR_SAMPLE_TIMEOUT_MS 30000

SAMPLE2 LoadPlaySample(const char* cSampleName);
void ClearMemSample(SAMPLE2 sample2);

// With a negative timeout, WaitEndSample and WaitSample wait up to
// four seconds. The launch_sample worker waits up to ten.
//
// Evidence: The default arguments are inferred from callers.
void WaitEndSample(SAMPLE2 sample2, int iMilliWait = -1);
void launch_sample(const char* sample_name, int max_time = -1,
                   int channel = SOUND_CHANNEL_EFFECTS);

// Open can retry with a different sample width if the driver fails.
enum ESoundBitsPerSample {
    SOUND_BITS_PER_SAMPLE_8 = 8,
    SOUND_BITS_PER_SAMPLE_16 = 16
};

// ConvertVolume scales music and effects with separate settings.
enum EVolumeType {
    VOLUME_TYPE_SOUND = 100,
    VOLUME_TYPE_MUSIC = 101
};

// ModifySample remembers the volume for AdjustSoundVolumes to restore.
enum ESampleModifyFunction {
    SAMPLE_MODIFY_SET_VOLUME = 1,
    SAMPLE_MODIFY_START = 5,
    SAMPLE_MODIFY_RESTORE_VOLUME = 100
};

// StopAllSamples can leave the background music playing.
#define KEEP_MUSIC 0
#define STOP_MUSIC_TOO 1

class soundManager : public baseManager {
public:
    enum ESampleInfoOperation {
        SAMPLE_INFO_VOLUME = 1,
        SAMPLE_INFO_PLAYING = 4
    };

    int m_mssHandle;
    HDIGDRIVER ds;
    int m_samplesEnabled;
    HSAMPLE m_sampleHandles[SAMPLE_HANDLE_CAPACITY];
    int m_sampleNum;
    // Evidence: ReceiveSaveGame at 0x4cbdb7 sign-extends the saved byte.
    signed char m_currentTerrainMusic;
    int m_playSounds;
    int bChangeSounds;
    unsigned char MP3Playing;
    CRITICAL_SECTION section_sound_call;
    CRITICAL_SECTION section_MP3_change;
    CRITICAL_SECTION section_MP3_name_change;

    soundManager();

    DC_ADDRESS(0x0e6ebc, 0x38)
    DC_LOC(124, 8)
    ~soundManager()
    {
        DeleteCriticalSection(&section_sound_call);
        DeleteCriticalSection(&section_MP3_change);
        DeleteCriticalSection(&section_MP3_name_change);
    }
    virtual int Open(int newPriority);
    virtual void Close();
    virtual int Main(message& msg);
    void AllocateSampleHandles();
    HSAMPLE MemorySample(sample* sPtr);
    long DigitalReport(HSAMPLE inSample, short operation);
    void SwitchAmbientMusic(int newMusicFileId);
    void StopAllSamples(int bStopMusicToo);
    void StopSample(HSAMPLE inSample);
    void WaitSample(HSAMPLE sample, int time = -1);
    void ModifySample(HSAMPLE inSample, short sFunction, long value);
    void AdjustSoundVolumes();
    void AdjustMusicVolumes();
    int MusicPlaying();
    void StartMP3(const char* filename, int loopCount = MILES_LOOP_FOREVER,
                  bool bStopSamples = true);
    void StopMP3();
    void ResumeStream();          // 0x59ac00
    void ResumeSamples();         // 0x599b90
    void PauseSamples();          // 0x599c40
    // WinCE defines the no-op service_sounds in SoundMgr.h:140. Complete's Miles
    // implementation is defined in soundmgr.cpp; see its platform evidence comment.
    void service_sounds();

    void SetMusicVolume();                              // 0x5994b0
    int ConvertVolume(int iVolumeValue, int iVolumeType);  // 0x5996c0
    void ThreadStopMP3();                               // 0x59b080
};

// Dreamcast 0x1e6284, Complete 0x699290. A nonzero value disables sound.
extern int gbNoSound;

// Dreamcast 0x1c52ec. Open skips digital driver initialization when set.
extern int gbDontTryDigital;

// Dreamcast 0x1ea83c names the current music stream. Complete 0x69fe78
// holds the Miles handle passed to AIL_stream_status and AIL_service_stream.
extern HSTREAM MP3stream;

// Only Water through Underground index ambientFile. Rock has ID 0
// and leaves the current track playing.
enum EAmbientMusic {
    AMBIENT_MUSIC_NONE = -1,
    AMBIENT_MUSIC_UNCHANGED = 0,
    AMBIENT_MUSIC_WATER = 2,
    AMBIENT_MUSIC_GRASS = 3,
    AMBIENT_MUSIC_SNOW = 4,
    AMBIENT_MUSIC_SWAMP = 5,
    AMBIENT_MUSIC_LAVA = 6,
    AMBIENT_MUSIC_SAND = 7,
    AMBIENT_MUSIC_DIRT = 8,
    AMBIENT_MUSIC_ROUGH = 9,
    AMBIENT_MUSIC_UNDERGROUND = 10
};

// One music ID per terrain.
//
// Evidence: Android giTerrainToMusicTrack has ten bytes at 0x28ca3c.
// The same ten bytes occur in Windows, Dreamcast and Mac.
DATA(0x00678330) extern unsigned char giTerrainToMusicTrack[kNumTerrainTypes];

// Dreamcast 0x1e63b8, Complete 0x6993c4.
DATA(0x006993c4) extern soundManager* gpSoundManager;


#endif  /* HOMM3_SOUNDMGR_H */
