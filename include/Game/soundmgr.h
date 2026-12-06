#ifndef HOMM3_SOUNDMGR_H
#define HOMM3_SOUNDMGR_H

#include "platform.h"
#include <bink.h>
#include <dsound.h>
#include <Mss.h>

#include "basemgr.h"
#include "crt_process.h"
#include "kbwin.h"

void PollSound();

class sample;

struct SAMPLE2 {
    sample* resSample;
    ds_memsample* playSample;
};

// The 12-byte packet launch_sample heap-allocates (`new`, push 0xc) and
// hands to its wait thread. Name unattested.
struct LaunchedSample {
    SAMPLE2 m_sample2;
    int m_maxTime;
};

void __cdecl waitEndSampleThread(void* arglist);

// The empty pair LoadPlaySample returns on either failure path.
extern SAMPLE2 NULL_SAMPLE2;

SAMPLE2 LoadPlaySample(const char* cSampleName);
void ClearMemSample(SAMPLE2 sample2);
void WaitEndSample(SAMPLE2 sample2, int iMilliWait);

namespace ResourceManager {
sample* GetSample(const char* name);
}
SAMPLE2 LoadPlaySample(const char* cSampleName);
void WaitEndSample(SAMPLE2 sample2, int iMilliWait);
void launch_sample(const char* sample_name, int max_time, int channel);

// The sample channel domain.
enum ESoundChannel {
    SOUND_CHANNEL_COUNT = 4
};

enum ESoundBitsPerSample {
    SOUND_BITS_PER_SAMPLE_8 = 8,
    SOUND_BITS_PER_SAMPLE_16 = 16
};

// The soundManager::ConvertVolume iVolumeType domain. SetMusicVolume
// passes 101, MemorySample and ModifySample pass 100. HoMM2's
// descendant keeps the same pair (100 effect, 101 music).
enum EVolumeType {
    VOLUME_TYPE_SOUND = 100,
    VOLUME_TYPE_MUSIC = 101
};

// The soundManager::ModifySample sFunction domain. AdjustSoundVolumes
// reapplies each playing sample's remembered volume with 100 and mutes
// with 1 when sound is off.
enum ESampleModifyFunction {
    SAMPLE_MODIFY_SET_VOLUME = 1,
    SAMPLE_MODIFY_START = 5,
    SAMPLE_MODIFY_RESTORE_VOLUME = 100
};

// soundManager (baseManager base = 0x38, basemgr.h SIZE-asserted).

class soundManager : public baseManager {
public:
    enum ESampleInfoOperation {
        SAMPLE_INFO_VOLUME = 1,
        SAMPLE_INFO_PLAYING = 4
    };

    int m_mssHandle;
    HDIGDRIVER ds;
    int m_samples;
    ds_memsample* m_sampleHandles[14];
    int m_sampleNum;
    signed char m_currentTerrainMusic;
    int m_playSounds;
    int bChangeSounds;
    unsigned char MP3Playing;
    CRITICAL_SECTION section_sound_call;
    CRITICAL_SECTION section_MP3_change;
    CRITICAL_SECTION section_MP3_name_change;

    soundManager();

    ~soundManager()
    {
        DeleteCriticalSection(&section_sound_call);
        DeleteCriticalSection(&section_MP3_change);
        DeleteCriticalSection(&section_MP3_name_change);
    }
    virtual int Open(int newPriority);
    virtual void Close();
    // baseManager's third pure slot. Declared so kb's InitMainClasses can
    // `new` this manager.
    virtual int Main(message& msg);
    void initializeSamples();
    ds_memsample* MemorySample(sample* sPtr);
    int getSampleInfo(ds_memsample* inSample, short operation);
    void SwitchAmbientMusic(int newMusicFileId);
    void StopAllSamples(int bStopMusicToo);
    void StopSample(ds_memsample* inSample);
    void WaitSample(ds_memsample* sample, int time);
    void ModifySample(ds_memsample* inSample, short sFunction, long value);
    void AdjustSoundVolumes();
    void AdjustMusicVolumes();
    int MusicPlaying();
    void StartMP3(const char* filename, int loopCount, bool bStopSamples);
    void StopMP3();
    void ResumeStream();
    void resumeSamples();
    void pauseSamples();
    // Complete's Miles implementation is defined in soundmgr.cpp.
    void service_sounds();

    void SetMusicVolume();
    int ConvertVolume(int iVolumeValue, int iVolumeType);
    void ThreadStopMP3();
};

// non-zero suppresses every sound path.
extern int gbNoSound;

extern short iLastVolume[14];

extern int gbDontTryDigital;

extern int g_soundSampleRate;
extern int g_soundBitsPerSample;
extern int g_soundOutputChannels;
extern PCMWAVEFORMAT g_soundWaveFormat;

// The Miles stream handle. Named from the import contract - it is the
// sole argument to AIL_stream_status and AIL_service_stream everywhere
// it appears.
extern HSTREAM MP3stream;

// A 14-entry side table parallel to soundManager::sampleHandles.
// PauseSamples writes `AIL_sample_status(h) == 4` into it before
// stopping each sample, ResumeSamples resumes the flagged slots.
extern int g_sampleWasPlaying[14];

// The per-channel slot ranges MemorySample allocates out of. Member and type
// names are unattested.
struct SoundChannelRange {
    int m_first;
    int m_last;
    int m_next;
};
extern SoundChannelRange SCS[4];

// StartMP3 fills the pending name; the worker promotes it to current, while
// ResumeStream requeues current.
extern char currentStream[260];
extern char waitingStream[260];

extern int currentLoop;
extern int waitingLoop;

// Fifty 0x108-byte playback-position records. The count is the dword.
struct MP3ResumePosition {
    char m_name[260];
    int m_position;
};
extern MP3ResumePosition g_mp3ResumePositions[50];
extern int g_mp3ResumePositionCount;

void __cdecl ProcessMP3Stop(void* nothing);

void __cdecl ProcessStopAndPlayMP3(void* arglist);

// The nine terrain music base names SwitchAmbientMusic hands to
// StartMP3, indexed [id - 2] for ids 2..10 ("Water", "Grass", "Snow",
// "Swamp", "Lava", "Sand", "Dirt", "Rough", "Underground").
extern char* ambientFile[9];

// Terrain -> music id, the nine bytes {8,7,3,4,5,9,10,6,2} read straight
// from the image. SetMusicVolume indexes it with advManager::lastTerrain
// and hands the result to the same [id - 2] terrain-name lookup
// SwitchAmbientMusic uses, which is what bounds the id domain to 2..10.
extern unsigned char giTerrainToMusicTrack[9];

extern soundManager* gpSoundManager;

#endif
