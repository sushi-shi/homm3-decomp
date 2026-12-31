#ifndef HOMM3_SOUNDMGR_H
#define HOMM3_SOUNDMGR_H

#include <string>

#include "fixed_ints.h"
#include "basemgr.h"
#include "kbwin.h"
#include "sample.h"
#include "terrain_type.h"
#include "Platform/Thread.h"
#include "Platform/Sound.h"

void PollSound();

// The resource supplies the sample bytes, the platform a playback handle.
struct SAMPLE2 {
    sample* resSample;
    platform::Sample playSample;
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
// The volume setting below the first step: silence.
#define VOLUME_OFF 0
#define BUTTON_CLICK_VOLUME 64
// The pickup sounds run from pickup01.82M through pickup07.82M.
#define PICKUP_SAMPLE_COUNT 7
#define CALENDAR_SAMPLE_TIMEOUT_MS 30000

SAMPLE2 LoadPlaySample(const char* cSampleName);
void ClearMemSample(SAMPLE2 sample2);

// With a negative timeout, WaitEndSample and WaitSample wait up to
// four seconds. The launch_sample worker waits up to ten.
void WaitEndSample(SAMPLE2 sample2, i32 iMilliWait = -1);
// Starts the music when the sample has ended, without a wait. Any other music
// that starts before takes its place.
void StartMusicAfter(SAMPLE2 sample2, const char* music, i32 iMilliWait);
void PollMusicAfter();
// "game bug fixes extended.dll": a battle changes its music without a fade, the track of
// the result ends with its window, and the track of the map goes on after the battle.
void BeginBattleMusic();
void StartResultMusic(const char* music);
void EndResultMusic();
void CloseBattleMusic();
void EndBattleMusic();
bool InBattleMusic();
// The main menu is open: its music follows when the volume leaves zero.
extern bool g_menuMusic;
void launch_sample(const char* sample_name, i32 max_time = -1,
                   i32 channel = SOUND_CHANNEL_EFFECTS);

// The HD edition never holds the game up while a sound plays. A sample
// the game would wait for plays on its own and is released when it ends:
// LoadPlaySample hands it to launch_sample and returns NULL_SAMPLE2, so
// the caller's WaitEndSample and ClearMemSample have nothing to do, and
// soundManager::WaitSample returns at once.
bool SoundsPlayWithoutWaiting();
// Load a sample and start it on a channel. The caller keeps it: it waits
// for the sample or releases it with ClearMemSample.
SAMPLE2 LoadPlaySampleOn(const char* cSampleName, i32 channel);
bool SampleIsPlaying(SAMPLE2 sample2);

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

class soundManager final : public baseManager {
public:
    enum ESampleInfoOperation {
        SAMPLE_INFO_VOLUME = 1,
        SAMPLE_INFO_PLAYING = 4
    };

    i32 m_mssHandle;
    platform::SoundDevice ds;
    i32 m_samplesEnabled;
    platform::Sample m_sampleHandles[SAMPLE_HANDLE_CAPACITY];
    i32 m_sampleNum;
    i8 m_currentTerrainMusic;
    i32 m_playSounds;
    i32 bChangeSounds;
    u8 MP3Playing;
    platform::CriticalSection section_sound_call;
    platform::CriticalSection section_MP3_change;
    platform::CriticalSection section_MP3_name_change;

    soundManager();

    ~soundManager()
    {
        platform::deleteCriticalSection(&section_sound_call);
        platform::deleteCriticalSection(&section_MP3_change);
        platform::deleteCriticalSection(&section_MP3_name_change);
    }
    virtual i32 Open(i32 newPriority);
    virtual void Close();
    virtual i32 Main(message& msg);
    void AllocateSampleHandles();
    platform::Sample MemorySample(sample* sPtr);
    i32 DigitalReport(platform::Sample inSample, i16 operation);
    void SwitchAmbientMusic(i32 newMusicFileId);
    void StopAllSamples(i32 bStopMusicToo);
    void StopSample(platform::Sample inSample);
    void WaitSample(platform::Sample sample, i32 time = -1);
    void ModifySample(platform::Sample inSample, i16 sFunction, i32 value);
    void AdjustSoundVolumes();
    void AdjustMusicVolumes();
    i32 MusicPlaying();
    i32 MusicStreamStatus();
    void StartMP3(const char* filename, i32 loopCount = MILES_LOOP_FOREVER,
                  bool bStopSamples = true);
    void StopMP3();
    void ResumeStream();
    void ResumeSamples();
    void PauseSamples();
    void service_sounds();

    void SetMusicVolume();
    i32 ConvertVolume(i32 iVolumeValue, i32 iVolumeType);
    void ThreadStopMP3();

    // A track queued behind a sample that the queue keeps: it starts once
    // the sample has ended, or when maxWaitMs have passed. The HD
    // edition's battles queue their music behind the opening fanfare.
    void QueueMP3AfterSample(SAMPLE2 cue, const char* filename, i32 maxWaitMs);
    // Once the sample has ended, release it and start the track (only if
    // play is true); while it plays, do nothing.
    void StartQueuedMP3(bool play);
    // Empty the queue at once, releasing its sample.
    void CancelQueuedMP3();

private:
    SAMPLE2 m_musicCue;
    u32 m_musicCueDeadline;
    char m_queuedMusic[260];
};

// A nonzero value disables sound.
extern i32 gbNoSound;

extern platform::Music MP3stream;

// The battles' music runs from combat01.mp3 through combat04.mp3.
#define BATTLE_MUSIC_COUNT 4

// MusicStreamStatus when no music stream is open.
#define MUSIC_STREAM_NONE (-1)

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
extern u8 giTerrainToMusicTrack[kNumTerrainTypes];

extern soundManager* gpSoundManager;

// The name of the track that plays or was asked for last.
const char* currentMusic();
// Where a mod keeps a track that is not the game's own, such as "mp3\\name.mp3".
bool findModMusic(const char* file, std::string& path);

#endif
