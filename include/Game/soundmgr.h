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

void PollSound();

class sample;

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
#define MILES_MAX_VOLUME 127
#define BUTTON_CLICK_VOLUME 64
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
    void StartMP3(const char* filename, int loopCount, bool bStopSamples);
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

// One music ID per terrain. Rock has ID 0, so SwitchAmbientMusic
// leaves the current track alone. For music IDs starting at 2,
// subtract 2 to index the file name table.
//
// Evidence: Android giTerrainToMusicTrack has ten bytes at 0x28ca3c.
// The same ten bytes occur in Windows, Dreamcast and Mac.
DATA(0x00678330) extern unsigned char giTerrainToMusicTrack[10];

// Dreamcast 0x1e63b8, Complete 0x6993c4.
DATA(0x006993c4) extern soundManager* gpSoundManager;


#endif  /* HOMM3_SOUNDMGR_H */
