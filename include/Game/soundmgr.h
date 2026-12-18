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
#include "crt_process.h"
#include "kbwin.h"

void PollSound();

class sample;

// DC-attested verbatim (LF_FIELDLIST 0x1c9c, Size = 8): the pair a
// loaded-and-playing sample travels as. `playSample` is `void*` in the
// Dreamcast record; retail hands it straight to AIL_sample_status /
// AIL_end_sample, so it is typed as the handle here.
struct SAMPLE2 {
    sample* resSample;
    HSAMPLE playSample;
};

// Retail .bss 0x699258:
// the empty pair LoadPlaySample returns on either failure path.
extern SAMPLE2 NULL_SAMPLE2;

SAMPLE2 LoadPlaySample(const char* cSampleName);
void ClearMemSample(SAMPLE2 sample2);
void WaitEndSample(SAMPLE2 sample2, int iMilliWait);
void launch_sample(const char* sample_name, int max_time, int channel);

// The sample channel domain. PROVEN extent: the range table at
// 0x684ab8 holds exactly four rows, and MemorySample's "no free slot"
// path compares sample::memSample.memCindex against 4 - one past the last
// channel.
enum ESoundChannel {
    SOUND_CHANNEL_COUNT = 4
};

// The PCM sample-width domain fills the wave format and selects
// Open's fallback after a failed driver probe. Values are retail-byte proven;
// names are role placeholders.
enum ESoundBitsPerSample {
    SOUND_BITS_PER_SAMPLE_8 = 8,
    SOUND_BITS_PER_SAMPLE_16 = 16
};

// The soundManager::ConvertVolume iVolumeType domain. Byte-proven:
// 101 scales by gConfig.musicOn and every other value by the sound
// volume gConfig.soundOn. SetMusicVolume passes 101, MemorySample and
// ModifySample pass 100. HoMM2's descendant keeps the same pair
// (100 effect, 101 music). Names are the project's.
enum EVolumeType {
    VOLUME_TYPE_SOUND = 100,
    VOLUME_TYPE_MUSIC = 101
};

// The soundManager::ModifySample sFunction domain. Byte-proven arms:
// 1 and 100 share a body (set the sample volume and remember it in
// iLastVolume), 5 starts the sample. AdjustSoundVolumes reapplies
// each playing sample's remembered volume with 100 and mutes with 1 when
// sound is off. Names are the project's.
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
    int m_samplesEnabled;
    HSAMPLE m_sampleHandles[14];
    int m_sampleNum;
    // NH3API currentTerrainMusic; retail ReceiveSaveGame 0x4cbdb7 reads
    // +80 with MOVSX byte and later restores it through SwitchAmbientMusic.
    // Keep the retail signed-byte width: NH3API's int32 declaration differs.
    signed char m_currentTerrainMusic;
    int m_playSounds;
    int bChangeSounds;
    unsigned char MP3Playing;
    CRITICAL_SECTION section_sound_call;
    CRITICAL_SECTION section_MP3_change;
    CRITICAL_SECTION section_MP3_name_change;

    soundManager();

    // DC SoundMgr.h:124. Inlined in ShutDown's delete: the vftable store and
    // the three DeleteCriticalSection calls on +0x90 / +0xa8 / +0xc0 in that
    // order. Non-virtual: the vftable has only baseManager's three slots.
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
    // baseManager's third pure slot. Declared so kb's InitMainClasses can
    // `new` this manager; the vftable at 0x63fe54 already carries the slot.
    virtual int Main(message& msg);
    // HD Android names Open's sample-handle allocator, the per-sample query
    // and the activation pair (soundManager::AllocateSampleHandles(),
    // DigitalReport(int, short), PauseSamples(), ResumeSamples()); its
    // DigitalReport callers are WaitEndSample, CampaignWait and
    // CChatManager::PlayChatSound, ours' counterparts.
    void AllocateSampleHandles();
    HSAMPLE MemorySample(sample* sPtr);
    long DigitalReport(HSAMPLE inSample, short operation);
    void SwitchAmbientMusic(int newMusicFileId);
    void StopAllSamples(int bStopMusicToo);
    void StopSample(HSAMPLE inSample);
    void WaitSample(HSAMPLE sample, int time);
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

// Retail .data 0x678330: terrain -> music id, the nine bytes
// {8,7,3,4,5,9,10,6,2} read straight from the image. SetMusicVolume
// indexes it with advManager::lastTerrain and hands the result to the same
// [id - 2] terrain-name lookup SwitchAmbientMusic uses, which is what
// bounds the id domain to 2..10. Dreamcast names the table at 0x1c51c8.
DATA(0x00678330) extern unsigned char giTerrainToMusicTrack[9];

// Dreamcast 0x1e63b8, Complete 0x6993c4.
DATA(0x006993c4) extern soundManager* gpSoundManager;


#endif  /* HOMM3_SOUNDMGR_H */
