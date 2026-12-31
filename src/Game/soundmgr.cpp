#include "prefs.h"

#include <stdio.h>
#include <string.h>
#include "platform.h"

#include "soundmgr.h"
#include "era.h"

#include "advmgr.h"
#include "cmbtmgr.h"
#include "hdoptions.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "resourcemanager.h"
#include "sample.h"
#include "expansion.h"
#include "smackmgr.h"
#include "terrain.h"
#include "Platform/Clock.h"
#include "Platform/Folder.h"

const i32 SAMPLE_WAIT_MS = 4000;
const i32 LAUNCHED_SAMPLE_WAIT_MS = 10000;

// launch_sample hands the sample and timeout to a worker that waits
// for playback to finish, releases the resource and deletes this packet.
struct LaunchedSample {
    SAMPLE2 m_sample2;
    i32 m_maxTime;
};

// A stopped track keeps its playback position under its file name.
struct MP3ResumePosition {
    char m_name[260];
    i32 m_position;
};

// MemorySample scans each channel's slots for a free handle. When all
// are busy, m_next chooses the handle to interrupt.
struct SampleChannelStruct {
    i32 m_first;
    i32 m_end;   // one past the last slot
    i32 m_next;  // the round-robin steal cursor
};

// There is room for fourteen handles, but the game requests only twelve.
//
//    channel     0   1     2           3
//    slots      [0] [1] [2..5] [6........11]
//
// AllocateSampleHandles sets the end of the effects channel to the
// number of handles the driver supplied.
SampleChannelStruct SCS[SOUND_CHANNEL_COUNT] = {
    { 0, 1, 0 }, { 1, 2, 1 }, { 2, 6, 2 }, { 6, SAMPLE_HANDLE_CAPACITY, 6 }
};
const char* const ambientFile[AMBIENT_MUSIC_UNDERGROUND - AMBIENT_MUSIC_WATER + 1] = {
    "Water", "Grass", "Snow", "Swamp", "Lava", "Sand", "Dirt", "Rough", "Underground"
};
// Remember the original volume of each sample before applying the
// player's sound setting.
i16 iLastVolume[SAMPLE_HANDLE_CAPACITY];
platform::Music MP3stream;
i32 currentLoop;
i32 waitingLoop;
MP3ResumePosition g_savedMp3ResumePositions[50];

const i32 g_musicFadeSteps = 10;
bool g_menuMusic;

// Close gives the sample workers up to one second to finish. The game's
// thread counts a worker before it starts, the worker itself when it ends.
i32 g_sampleWorkerCount = 0;
i32 g_sampleWasPlaying[SAMPLE_HANDLE_CAPACITY] = {0};
char currentStream[260] = {0};
char waitingStream[260] = {0};
static i32 s_musicRequest;      // counts the tracks asked for, so that a late stop spares a new one
static bool s_battle;           // from combatManager::Open to the end of Close
static char s_battleMusic[100];
static char s_resultMusic[100];
static char s_mapMusic[260];
static i32 s_mapLoop;
i32 g_mp3ResumePositionCount = 0;
static SAMPLE2 s_opening;
static char s_openingMusic[100];
static u32 s_openingEnd;

// 0x59A4B0 and 0x59AF00 leave a track alone that waits for the sound of an opening battle.
static void stopOpening()
{
    if (!s_openingMusic[0])
        return;
    s_openingMusic[0] = 0;
    ClearMemSample(s_opening);
}

void soundManager::SetMusicVolume()
{
    if (gbNoSound)
        return;
    if (s_openingMusic[0] && gConfig.musicOn) {
        PollMusicAfter();
        return;
    }

    i32 vol = ConvertVolume(MILES_MAX_VOLUME, VOLUME_TYPE_MUSIC);

    platform::enterCriticalSection(&gpSoundManager->section_MP3_change);
    platform::enterCriticalSection(&gpSoundManager->section_sound_call);
    if (vol != 0) {
        if (MP3stream) {
            if (MP3Playing)
                platform::setMusicVolume(MP3stream, vol);
            else
                ResumeStream();
        } else if (g_menuMusic) {
            // "game bug fixes extended.dll" (0x5998E2).
            StartMP3("MainMenu", MILES_LOOP_FOREVER, false);
        } else if (gpCombatManager->status) {
            char tempName[100];

            sprintf(tempName, "combat%02d",
                    CombatTrackRandom(1, BATTLE_MUSIC_COUNT));
            gpSoundManager->StartMP3(tempName);
        } else {
            SwitchAmbientMusic(giTerrainToMusicTrack[gpAdvManager->lastTerrain]);
        }
    } else {
        StopMP3();
    }
    platform::leaveCriticalSection(&section_sound_call);
    platform::leaveCriticalSection(&section_MP3_change);
}

// Inside the active range, setting N plays at N + 1 tenths of the input
// volume: the first setting at two tenths, the top two settings both at
// full volume. In the HD edition setting N plays at N tenths, so the top
// setting is exactly full volume. Clamp the scaled result to the sound
// device's range.
i32 soundManager::ConvertVolume(i32 iVolumeValue, i32 iVolumeType)
{
    const i32 stepOffset = gHDOptions.active ? 0 : 1;
    i32 result = 0;
    if (iVolumeType == VOLUME_TYPE_MUSIC) {
        if (gConfig.musicOn >= 1 && gConfig.musicOn <= VOLUME_STEPS) {
            result = iVolumeValue * (gConfig.musicOn + stepOffset) / VOLUME_STEPS;
            if (result < 1) {
                result = 1;
            }
        }
    } else {
        if (gConfig.soundOn >= 1 && gConfig.soundOn <= VOLUME_STEPS) {
            result = iVolumeValue * (gConfig.soundOn + stepOffset) / VOLUME_STEPS;
            if (result < 1) {
                result = 1;
            }
        }
    }
    if (result < 0) {
        result = 0;
    }
    if (result > MILES_MAX_VOLUME) {
        result = MILES_MAX_VOLUME;
    }
    return result;
}

soundManager::soundManager()
    : MP3Playing(0)
{
    status = STATUS_INACTIVE;
    memset(iLastVolume, 0, sizeof(iLastVolume));
    m_samplesEnabled = 0;
    memset(m_sampleHandles, 0, sizeof(m_sampleHandles));
    m_sampleNum = 0;
    m_playSounds = 0;
    ds = NULL;
    bChangeSounds = 0;
    platform::initializeCriticalSection(&section_sound_call);
    platform::initializeCriticalSection(&section_MP3_change);
    platform::initializeCriticalSection(&section_MP3_name_change);
    m_musicCue = NULL_SAMPLE2;
    m_musicCueDeadline = 0;
    m_queuedMusic[0] = '\0';
}

i32 soundManager::Open(i32 newPriority)
{
    m_currentTerrainMusic = AMBIENT_MUSIC_NONE;
    m_samplesEnabled = 0;
    memset(m_sampleHandles, 0, sizeof(m_sampleHandles));
    m_sampleNum = 0;

    if (!gbNoSound) {
        if (!ds)
            ds = platform::openSoundDevice();

        // Without a sound device the original turns the effects off, and
        // the setting is lost for the next start. The HD edition's sound
        // library opens without one, so the volume stays.
        if (!ds && !gHDOptions.active)
            gConfig.soundOn = VOLUME_OFF;
        m_playSounds = 1;

        AllocateSampleHandles();
        m_samplesEnabled = 1;
    }

    id = 16;
    priority = -1;
    status = STATUS_ACTIVE;
    strcpy(cMgrName, "soundManager");
    return 0;
}

void soundManager::AllocateSampleHandles()
{
    if (gbNoSound)
        return;
    if (!ds)
        return;

    i32 count;
    for (count = 0; count < 12; ++count) {
        m_sampleHandles[count] = platform::allocateSample(ds);
        if (!m_sampleHandles[count])
            break;
    }
    m_sampleNum = count;
    SCS[SOUND_CHANNEL_EFFECTS].m_end = count;
}

void soundManager::Close()
{
    i32 i;

    if (status != STATUS_ACTIVE)
        return;

    gpSoundManager->m_playSounds = 1;
    gbGoSolo = false;
    VideoShutDown();

    if (!gbNoSound) {
        const i32 timeoutMs = 1000;
        const i32 pollMs = 50;
        for (i = 0; i < timeoutMs / pollMs && g_sampleWorkerCount > 0; ++i) {
            DEBUG_TRACE(("Waiting %d msec for threads to close...",
                         (i + 1) * pollMs));
            platform::sleep(pollMs);
        }

        platform::enterCriticalSection(&section_MP3_change);
        platform::enterCriticalSection(&section_sound_call);
        if (MP3stream) {
            platform::pauseMusic(MP3stream, true);
            platform::closeMusic(MP3stream);
            MP3stream = NULL;
        }
        for (i = 0; i < m_sampleNum; ++i)
            platform::endSample(m_sampleHandles[i]);
        m_samplesEnabled = 0;
        platform::serviceSound();
        platform::sleep(1);
        platform::stopSoundSystem();
        platform::leaveCriticalSection(&section_sound_call);
        platform::leaveCriticalSection(&section_MP3_change);
    }

    status = STATUS_INACTIVE;
    gbNoSound = 1;
}

i32 soundManager::Main(message& msg)
{
    return 0;
}

// Switching away from the game saves which samples were playing. When
// the game regains focus, restart only those still stopped.
void soundManager::ResumeSamples()
{
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    platform::enterCriticalSection(&section_sound_call);
    for (i32 i = 0; i < m_sampleNum; i++)
        if (g_sampleWasPlaying[i] && platform::sampleStatus(m_sampleHandles[i]) == platform::soundPaused)
            platform::resumeSample(m_sampleHandles[i]);
    platform::leaveCriticalSection(&section_sound_call);
    memset(g_sampleWasPlaying, 0, sizeof(g_sampleWasPlaying));
}

void soundManager::PauseSamples()
{
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    platform::enterCriticalSection(&section_sound_call);
    for (i32 i = 0; i < m_sampleNum; i++) {
        g_sampleWasPlaying[i] = DigitalReport(m_sampleHandles[i], SAMPLE_INFO_PLAYING);
        platform::pauseSample(m_sampleHandles[i]);
    }
    platform::leaveCriticalSection(&section_sound_call);
    StopMP3();
}

void soundManager::StopAllSamples(i32 bStopMusicToo)
{
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    memset(g_sampleWasPlaying, 0, sizeof(g_sampleWasPlaying));
    platform::enterCriticalSection(&section_sound_call);
    for (i32 i = 0; i < m_sampleNum; i++)
        platform::endSample(m_sampleHandles[i]);
    platform::leaveCriticalSection(&section_sound_call);
    if (bStopMusicToo)
        StopMP3();
}

void soundManager::StopSample(platform::Sample inSample)
{
    if (gbNoSound || !ds || !inSample)
        return;
    platform::enterCriticalSection(&section_sound_call);
    platform::endSample(inSample);
    platform::leaveCriticalSection(&section_sound_call);
}

void soundManager::WaitSample(platform::Sample sample, i32 time)
{
    if (SoundsPlayWithoutWaiting())
        return;
    if (time < 0)
        time = SAMPLE_WAIT_MS;
    u32 deadline = GameTime::Get() + time;
    while (gpSoundManager->DigitalReport(sample, SAMPLE_INFO_PLAYING)
           && !GameTime::IsPast(deadline)) {
        Process1WindowsMessage();
        PollSound();
    }
}

// Retail bug: the switch runs once per allocated slot, always on the same
// sample. The handle comparison controls only which volume is remembered.
void soundManager::ModifySample(platform::Sample inSample, i16 sFunction, i32 value)
{
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    if (!m_samplesEnabled)
        return;
    i32 found = -1;
    platform::enterCriticalSection(&section_sound_call);
    for (i32 i = 0; i < m_sampleNum; i++) {
        if (inSample == m_sampleHandles[i])
            found = i;
        switch (sFunction) {
        case SAMPLE_MODIFY_SET_VOLUME:
        case SAMPLE_MODIFY_RESTORE_VOLUME:
            platform::setSampleVolume(inSample, ConvertVolume(value, VOLUME_TYPE_SOUND));
            if (found >= 0)
                iLastVolume[found] = static_cast<i16>(value);
            break;
        case SAMPLE_MODIFY_START:
            platform::startSample(inSample);
            break;
        }
    }
    platform::leaveCriticalSection(&section_sound_call);
}

// Return the current volume or whether the sample is playing. Unknown
// requests and invalid handles return zero.
i32 soundManager::DigitalReport(platform::Sample inSample, i16 operation)
{
    if (gbNoSound)
        return 0;
    if (!ds)
        return 0;
    if (!inSample)
        return 0;

    i32 result = 0;
    platform::enterCriticalSection(&section_sound_call);
    switch (operation) {
    case SAMPLE_INFO_VOLUME:
        result = platform::sampleVolume(inSample);
        break;
    case SAMPLE_INFO_PLAYING:
        result = platform::sampleStatus(inSample) == platform::soundPlaying;
        break;
    }
    platform::leaveCriticalSection(&section_sound_call);
    return result;
}

void soundManager::AdjustSoundVolumes()
{
    platform::Sample handle;
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    for (i32 i = 1; i < m_sampleNum; i++) {
        handle = m_sampleHandles[i];
        if (gConfig.soundOn) {
            if (DigitalReport(handle, SAMPLE_INFO_PLAYING))
                ModifySample(handle, SAMPLE_MODIFY_RESTORE_VOLUME, iLastVolume[i]);
        } else {
            ModifySample(handle, SAMPLE_MODIFY_SET_VOLUME, 0);
        }
    }
}

void soundManager::AdjustMusicVolumes()
{
    if (gbNoSound)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    SetMusicVolume();
}

// AMBIENT_MUSIC_NONE is not a terrain track, so passing it changes nothing.
// The music plays on while a game is sent or received.
void soundManager::SwitchAmbientMusic(i32 newMusicFileId)
{
    if (newMusicFileId >= AMBIENT_MUSIC_WATER
            && newMusicFileId <= AMBIENT_MUSIC_UNDERGROUND)
        StartMP3(ambientFile[newMusicFileId - AMBIENT_MUSIC_WATER],
                 MILES_LOOP_FOREVER, false);
}

platform::Sample soundManager::MemorySample(sample* sPtr)
{
    MemorySampleStructure* memSample;
    platform::Sample handle;
    SampleChannelStruct* range;
    i32 slot;

    if (gbNoSound)
        return NULL;
    if (!ds)
        return NULL;
    if (!m_playSounds && !gbGoSolo)
        return NULL;
    if (!gConfig.soundOn)
        return NULL;
    if (!sPtr)
        return NULL;
    memSample = &sPtr->memSample;
    if (!m_samplesEnabled || !memSample->memVolume)
        return NULL;

    // The no-steal check below tests for the index one past the channel
    // table. No sound uses that index.
    range = &SCS[memSample->memCindex];
    platform::enterCriticalSection(&section_sound_call);
    for (slot = range->m_first; slot < range->m_end; slot++) {
        if (platform::sampleStatus(m_sampleHandles[slot]) == platform::soundDone)
            break;
    }
    if (slot == range->m_end) {
        if (memSample->memCindex == SOUND_CHANNEL_COUNT) {
            platform::leaveCriticalSection(&section_sound_call);
            return NULL;
        }
        // Retail bug: wrapping resets both slot and m_next. For example,
        // a full 2..5 group steals slots 2, 3, 4, 2, 2, 3, 4, ...
        slot = range->m_next++;
        if (range->m_next >= range->m_end)
            slot = range->m_next = range->m_first;
        StopSample(m_sampleHandles[slot]);
    }

    handle = m_sampleHandles[slot];
    if (handle == s_opening.playSample)
        s_opening.playSample = NULL;
    iLastVolume[slot] = static_cast<i16>(memSample->memVolume);
    platform::resetSample(handle);
    platform::setSampleFile(handle, memSample->m_data);
    platform::setSampleLoops(handle, memSample->memLooping);
    if (gConfig.soundOn)
        platform::setSampleVolume(handle, ConvertVolume(memSample->memVolume, VOLUME_TYPE_SOUND));
    else
        platform::setSampleVolume(handle, 0);
    platform::startSample(handle);
    memSample->memHSample = handle;
    platform::leaveCriticalSection(&section_sound_call);

    gpSoundManager->service_sounds();
    return handle;
}

i32 soundManager::MusicPlaying()
{
    if (gbNoSound)
        return 0;
    return MP3Playing;
}

// The music thread can close or replace the stream at any time, and a
// track that failed to open leaves no stream. Ask only under the sound
// lock and only with a stream.
i32 soundManager::MusicStreamStatus()
{
    i32 status = MUSIC_STREAM_NONE;
    platform::enterCriticalSection(&section_sound_call);
    if (MP3stream)
        status = platform::musicStatus(MP3stream);
    platform::leaveCriticalSection(&section_sound_call);
    return status;
}

void ClearMemSample(SAMPLE2 sample2)
{
    if (sample2.resSample && !bInShutDown) {
        gpSoundManager->StopSample(sample2.playSample);
        ResourceManager::Dispose(sample2.resSample);
    }
    // Never read.
    // The sample pair was passed by value.
    sample2.resSample = NULL;
}

bool SoundsPlayWithoutWaiting()
{
    return gHDOptions.active && kHDAsyncSounds;
}

SAMPLE2 LoadPlaySample(const char* cSampleName)
{
    if (SoundsPlayWithoutWaiting()) {
        launch_sample(cSampleName);
        return NULL_SAMPLE2;
    }
    return LoadPlaySampleOn(cSampleName, SOUND_CHANNEL_LOAD_PLAY);
}

SAMPLE2 LoadPlaySampleOn(const char* cSampleName, i32 channel)
{
    SAMPLE2 memSample;
    if (!cSampleName)
        return NULL_SAMPLE2;
    memSample.resSample = ResourceManager::GetSample(cSampleName);
    if (!memSample.resSample)
        return NULL_SAMPLE2;
    memSample.resSample->memSample.memCindex = channel;
    memSample.playSample = gpSoundManager->MemorySample(memSample.resSample);
    return memSample;
}

bool SampleIsPlaying(SAMPLE2 sample2)
{
    return gpSoundManager->DigitalReport(
        sample2.playSample, soundManager::SAMPLE_INFO_PLAYING) != 0;
}

void WaitEndSample(SAMPLE2 sample2, i32 iMilliWait)
{
    if (iMilliWait < 0)
        iMilliWait = SAMPLE_WAIT_MS;
    u32 lWaitTil = GameTime::Get() + iMilliWait;
    if (sample2.playSample) {
        while (gpSoundManager->DigitalReport(
                   sample2.playSample, soundManager::SAMPLE_INFO_PLAYING)
               && !GameTime::IsPast(lWaitTil)) {
            Process1WindowsMessage();
            PollSound();
        }
    }
    ClearMemSample(sample2);
}

void StartMusicAfter(SAMPLE2 sample2, const char* music, i32 iMilliWait)
{
    strcpy(s_battleMusic, music);
    s_opening = sample2;
    s_openingEnd = GameTime::Get() + iMilliWait;
    strcpy(s_openingMusic, music);
    PollMusicAfter();
}

void PollMusicAfter()
{
    if (!s_openingMusic[0] || (s_opening.playSample
            && gpSoundManager->DigitalReport(s_opening.playSample, soundManager::SAMPLE_INFO_PLAYING)
            && !GameTime::IsPast(s_openingEnd)))
        return;
    ClearMemSample(s_opening);
    s_opening = NULL_SAMPLE2;
    // Without music the track waits until somebody turns the volume up.
    if (!gConfig.musicOn)
        return;
    char music[100];
    strcpy(music, s_openingMusic);
    s_openingMusic[0] = 0;
    gpSoundManager->StartMP3(music, MILES_LOOP_FOREVER, false);
}

bool InBattleMusic()
{
    return s_battle;
}

static void silenceMap()
{
    if (gbNoSound || !gpAdvManager)
        return;
    const i32 sounds = gpSoundManager->m_playSounds;
    gpSoundManager->m_playSounds = true;
    gpAdvManager->SetEnvironmentOrigin(type_point(-1, 0, 0), true);
    gpSoundManager->m_playSounds = sounds;
}

// 0x462600 in front of combatManager::Open.
void BeginBattleMusic()
{
    const bool again = s_battle;
    s_battle = true;
    stopOpening();
    if (!again) {
        platform::enterCriticalSection(&gpSoundManager->section_MP3_name_change);
        strcpy(s_mapMusic, currentMusic());
        s_mapLoop = waitingStream[0] ? waitingLoop : currentLoop;
        platform::leaveCriticalSection(&gpSoundManager->section_MP3_name_change);
        s_battleMusic[0] = 0;
    }
    silenceMap();
    EndResultMusic();
}

// 0x477235 and 0x4772E4 in combatManager::DoVictory.
void StartResultMusic(const char* music)
{
    gpSoundManager->StartMP3(music, MILES_PLAY_ONCE);
    strcpy(s_resultMusic, music);
}

static void cutMusic()
{
    platform::enterCriticalSection(&gpSoundManager->section_MP3_change);
    platform::enterCriticalSection(&gpSoundManager->section_MP3_name_change);
    gpSoundManager->ThreadStopMP3();
    currentStream[0] = 0;
    waitingStream[0] = 0;
    ++s_musicRequest;
    platform::leaveCriticalSection(&gpSoundManager->section_MP3_name_change);
    platform::leaveCriticalSection(&gpSoundManager->section_MP3_change);
}

// 0x47724F and 0x4772FE, when the window with the result has been answered.
void EndResultMusic()
{
    if (!gbNoSound && s_resultMusic[0] && !strcmp(currentMusic(), s_resultMusic))
        cutMusic();
    s_resultMusic[0] = 0;
}

// The battle's place in the table of managers (0x63D3EC): in front of its Close and behind it.
void CloseBattleMusic()
{
    stopOpening();
    EndResultMusic();
}

void EndBattleMusic()
{
    s_battle = false;
    if (gbNoSound)
        return;
    const bool own = s_battleMusic[0] && !strcmp(currentMusic(), s_battleMusic);
    if (s_mapMusic[0] && (own || !currentMusic()[0]))
        gpSoundManager->StartMP3(s_mapMusic, s_mapLoop, false);
    else if (own)
        cutMusic();
    s_mapMusic[0] = 0;
    s_battleMusic[0] = 0;
}

// Worker entry point for launch_sample.
static void PLATFORM_CALL waitEndSampleThread(void* arglist);

void launch_sample(const char* sample_name, i32 max_time, i32 channel)
{
    if (gbNoSound)
        return;
    if (!gpSoundManager->ds)
        return;
    if (gpSoundManager->m_playSounds == 0 && !gbGoSolo)
        return;
    if (!gConfig.soundOn)
        return;
    if (!sample_name)
        return;
    if (max_time < 0)
        max_time = LAUNCHED_SAMPLE_WAIT_MS;
    LaunchedSample* launched = new LaunchedSample;
    launched->m_sample2.resSample = ResourceManager::GetSample(sample_name);
    launched->m_maxTime = max_time;
    if (!launched->m_sample2.resSample) {
        delete launched;
        return;
    }
    launched->m_sample2.resSample->memSample.memCindex = channel;
    launched->m_sample2.playSample =
        gpSoundManager->MemorySample(launched->m_sample2.resSample);
    gpSoundManager->service_sounds();
    if (!bInShutDown) {
        ++g_sampleWorkerCount;
        platform::startThread(waitEndSampleThread, launched);
    }
}

// Check for shutdown before querying the device, then wait in tenths of
// a second. Even a failed playback request needs its resource released.
static void PLATFORM_CALL waitEndSampleThread(void* arglist)
{
    LaunchedSample* launched = static_cast<LaunchedSample*>(arglist);
    i32 elapsed = 0;
    if (launched->m_sample2.playSample) {
        while (!bInShutDown && gpSoundManager->DigitalReport(
                   launched->m_sample2.playSample, soundManager::SAMPLE_INFO_PLAYING)
               && elapsed < launched->m_maxTime) {
            platform::sleep(100);
            elapsed += 100;
        }
    }
    ClearMemSample(launched->m_sample2);
    delete launched;
    --g_sampleWorkerCount;
    platform::endThread();
}

// Service the sound device and, during normal playback, the music stream.
void soundManager::service_sounds()
{
    platform::enterCriticalSection(&section_sound_call);
    platform::serviceSound();
    if (MP3stream) {
        if (gpSoundManager->MP3Playing) {
            if (!bInShutDown)
                platform::serviceMusic(MP3stream);
        }
    }
    platform::sleep(1);
    platform::leaveCriticalSection(&section_sound_call);
}

// The request is the number of the track that was asked for last.
void PLATFORM_CALL ProcessMP3Stop(void* request)
{
    if (!Era::plugins()) {
        gpSoundManager->ThreadStopMP3();
    } else {
        platform::enterCriticalSection(&gpSoundManager->section_MP3_change);
        if (reinterpret_cast<intptr_t>(request) == s_musicRequest)
            gpSoundManager->ThreadStopMP3();
        platform::leaveCriticalSection(&gpSoundManager->section_MP3_change);
    }
    platform::endThread();
}

// Get the saved position for this track and seek the open stream to it.
void GetMP3Position()
{
    platform::enterCriticalSection(&gpSoundManager->section_MP3_change);
    platform::enterCriticalSection(&gpSoundManager->section_sound_call);
    for (i32 slot = 0; slot < g_mp3ResumePositionCount; ++slot) {
        if (strcmp(g_savedMp3ResumePositions[slot].m_name, currentStream) == 0) {
            platform::setMusicPosition(
                MP3stream, g_savedMp3ResumePositions[slot].m_position);
            break;
        }
    }
    platform::leaveCriticalSection(&gpSoundManager->section_sound_call);
    platform::leaveCriticalSection(&gpSoundManager->section_MP3_change);
}

// Never called. Reopen the current stream and fade up to nine tenths of
// its volume. ResumeStream queues ProcessStopAndPlayMP3 instead.
void PLATFORM_CALL ThreadResumeStream(void* nothing)
{
    platform::enterCriticalSection(&gpSoundManager->section_MP3_change);
    if (MP3stream && !bInShutDown && currentStream[0]) {
        platform::enterCriticalSection(&gpSoundManager->section_sound_call);
        char filename[100];
        sprintf(filename, "mp3\\%s.mp3", currentStream);
        MP3stream = platform::openMusic(gpSoundManager->ds, filename);
        if (MP3stream) {
            platform::setMusicVolume(MP3stream, 0);
            gpSoundManager->MP3Playing = 1;
            platform::serviceMusic(MP3stream);
            GetMP3Position();
            platform::startMusic(MP3stream);
            float volume = static_cast<float>(
                gpSoundManager->ConvertVolume(MILES_MAX_VOLUME, VOLUME_TYPE_MUSIC));
            if (volume != 0.0f) {
                float currentVolume = 0.0f;
                for (i32 step = 1; step < g_musicFadeSteps; ++step) {
                    if (bInShutDown)
                        break;
                    currentVolume += volume / static_cast<float>(g_musicFadeSteps);
                    platform::setMusicVolume(MP3stream, static_cast<i32>(currentVolume));
                    platform::serviceSound();
                    platform::leaveCriticalSection(&gpSoundManager->section_sound_call);
                    platform::sleep(100);
                    platform::enterCriticalSection(&gpSoundManager->section_sound_call);
                }
            }
        }
        platform::leaveCriticalSection(&gpSoundManager->section_sound_call);
    }
    platform::leaveCriticalSection(&gpSoundManager->section_MP3_change);
    platform::endThread();
}

const char* currentMusic()
{
    return waitingStream[0] ? waitingStream : currentStream;
}

bool findModMusic(const char* file, std::string& path)
{
    const std::string relative = std::string("Mods\\ERA Scripts\\") + file;
    path = relative;
    if (platform::fileExists(path.c_str()))
        return true;
    if (!ResourceManager::ExpansionDirectory())
        return false;
    path = std::string(ResourceManager::ExpansionDirectory()) + "\\" + relative;
    return platform::fileExists(path.c_str());
}

// A request can change while the previous track fades. Recheck the
// pending name before taking it. A loop count of zero means play forever.
//
//   StartMP3  ---+                 +--> restore position, fade in (zero)
//                +--> waiting ---> current
//   ResumeStream-+                 +--> play at full volume (fixed count)
void PLATFORM_CALL ProcessStopAndPlayMP3(void* nothing)
{
    char temp[100];
    platform::enterCriticalSection(&gpSoundManager->section_MP3_change);
    i32 volume = gpSoundManager->ConvertVolume(MILES_MAX_VOLUME, VOLUME_TYPE_MUSIC);
    platform::enterCriticalSection(&gpSoundManager->section_MP3_name_change);
    if (!waitingStream[0]) {
        platform::leaveCriticalSection(&gpSoundManager->section_MP3_name_change);
        platform::leaveCriticalSection(&gpSoundManager->section_MP3_change);
        platform::endThread();
        return;
    }
    platform::leaveCriticalSection(&gpSoundManager->section_MP3_name_change);

    gpSoundManager->ThreadStopMP3();
    platform::enterCriticalSection(&gpSoundManager->section_sound_call);
    if (!bInShutDown && MP3stream)
        platform::closeMusic(MP3stream);
    MP3stream = NULL;
    platform::leaveCriticalSection(&gpSoundManager->section_sound_call);

    platform::enterCriticalSection(&gpSoundManager->section_MP3_name_change);
    if (!waitingStream[0]) {
        platform::leaveCriticalSection(&gpSoundManager->section_MP3_name_change);
        platform::leaveCriticalSection(&gpSoundManager->section_MP3_change);
        platform::endThread();
        return;
    }

    strcpy(currentStream, waitingStream);
    currentLoop = waitingLoop;
    sprintf(temp, "mp3\\%s.mp3", waitingStream);
    waitingStream[0] = 0;
    platform::leaveCriticalSection(&gpSoundManager->section_MP3_name_change);

    if (volume && !bInShutDown) {
        gpSoundManager->MP3Playing = 1;
        std::string path;
        const bool ofMod = !platform::fileExists(temp) && findModMusic(temp, path);
        platform::enterCriticalSection(&gpSoundManager->section_sound_call);
        MP3stream = platform::openMusic(gpSoundManager->ds, ofMod ? path.c_str() : temp);
        if (MP3stream && !bInShutDown && gbForegroundApp) {
            platform::setMusicVolume(
                MP3stream, currentLoop ? volume : 0);
            platform::setMusicLoops(MP3stream, currentLoop);
            platform::serviceMusic(MP3stream);

            if (!currentLoop) {
                GetMP3Position();
            }

            if (!bInShutDown)
                platform::startMusic(MP3stream);

            if (!currentLoop) {
                float currentVolume = 0.0f;
                for (i32 step = 1; step < g_musicFadeSteps; ++step) {
                    if (bInShutDown || s_battle)
                        break;
                    currentVolume += static_cast<float>(volume)
                                   / static_cast<float>(g_musicFadeSteps);
                    platform::setMusicVolume(
                        MP3stream, static_cast<i32>(currentVolume));
                    platform::leaveCriticalSection(&gpSoundManager->section_sound_call);
                    platform::sleep(100);
                    platform::enterCriticalSection(&gpSoundManager->section_sound_call);
                }
                if (!bInShutDown)
                    platform::setMusicVolume(MP3stream, volume);
            }
        }
        platform::leaveCriticalSection(&gpSoundManager->section_sound_call);
    }
    platform::leaveCriticalSection(&gpSoundManager->section_MP3_change);
    platform::endThread();
}

// Queue the same track with its original loop count.
void soundManager::ResumeStream()
{
    if (s_openingMusic[0])
        return;
    platform::enterCriticalSection(&section_MP3_name_change);
    if (currentStream[0] != 0 && !bInShutDown) {
        strcpy(waitingStream, currentStream);
        waitingLoop = currentLoop;
        ++s_musicRequest;
        platform::leaveCriticalSection(&section_MP3_name_change);
        platform::enterCriticalSection(&section_sound_call);
        platform::serviceSound();
        platform::leaveCriticalSection(&section_sound_call);
        if (!bInShutDown)
            platform::startThread(ProcessStopAndPlayMP3, NULL);
    } else {
        platform::leaveCriticalSection(&section_MP3_name_change);
    }
}

void SaveMP3Position()
{
    platform::enterCriticalSection(&gpSoundManager->section_MP3_name_change);
    platform::enterCriticalSection(&gpSoundManager->section_sound_call);

    i32 slot;
    for (slot = 0; slot < g_mp3ResumePositionCount; ++slot) {
        if (strcmp(g_savedMp3ResumePositions[slot].m_name, currentStream) == 0) {
            g_savedMp3ResumePositions[slot].m_position =
                platform::musicPosition(MP3stream);
            break;
        }
    }
    // Retail bug: the 51st distinct track overruns the saved positions.
    if (slot == g_mp3ResumePositionCount) {
        strcpy(g_savedMp3ResumePositions[slot].m_name, currentStream);
        g_savedMp3ResumePositions[slot].m_position =
            platform::musicPosition(MP3stream);
        ++g_mp3ResumePositionCount;
    }

    platform::leaveCriticalSection(&gpSoundManager->section_sound_call);
    platform::leaveCriticalSection(&gpSoundManager->section_MP3_name_change);
}

void soundManager::StartMP3(const char* filename, i32 loopCount, bool bStopSamples)
{
    stopOpening();
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    if (!gConfig.musicOn)
        return;

    platform::enterCriticalSection(&section_MP3_name_change);
    if (strcmp(filename, waitingStream) != 0) {
        // Retail bug: a track that is fading out still counts as playing.
        // If the game asks for it again in that second, it is not started
        // again. The next track in line plays instead, or there is no music
        // at all.
        if (strcmp(filename, currentStream) == 0) {
            platform::leaveCriticalSection(&section_MP3_name_change);
            if (MusicStreamStatus() != platform::soundPlaying) {
                if (bStopSamples)
                    StopAllSamples(STOP_MUSIC_TOO);
                ResumeStream();
            }
        } else {
            strcpy(waitingStream, filename);
            waitingLoop = loopCount;
            ++s_musicRequest;
            platform::leaveCriticalSection(&section_MP3_name_change);
            if (bStopSamples)
                StopAllSamples(KEEP_MUSIC);
            platform::enterCriticalSection(&section_sound_call);
            platform::serviceSound();
            platform::sleep(1);
            platform::leaveCriticalSection(&section_sound_call);
            if (!bInShutDown)
                platform::startThread(ProcessStopAndPlayMP3, NULL);
        }
    } else {
        platform::leaveCriticalSection(&section_MP3_name_change);
    }
}

void soundManager::QueueMP3AfterSample(SAMPLE2 cue, const char* filename, i32 maxWaitMs)
{
    CancelQueuedMP3();
    m_musicCue = cue;
    m_musicCueDeadline = GameTime::Get() + maxWaitMs;
    strncpy(m_queuedMusic, filename, sizeof(m_queuedMusic) - 1);
    m_queuedMusic[sizeof(m_queuedMusic) - 1] = '\0';
}

void soundManager::StartQueuedMP3(bool play)
{
    if (!m_queuedMusic[0])
        return;
    if (SampleIsPlaying(m_musicCue) && !GameTime::IsPast(m_musicCueDeadline))
        return;
    char filename[sizeof(m_queuedMusic)];
    strcpy(filename, m_queuedMusic);
    CancelQueuedMP3();
    if (play)
        StartMP3(filename);
}

void soundManager::CancelQueuedMP3()
{
    ClearMemSample(m_musicCue);
    m_musicCue = NULL_SAMPLE2;
    m_queuedMusic[0] = '\0';
}

void soundManager::StopMP3()
{
    // Retail bug: a track that fades in or out keeps this lock for about a
    // second. The whole game waits for it, for example when the player
    // turns the music off, or in a quick combat, which stops the music
    // twice.
    platform::enterCriticalSection(&section_MP3_change);
    platform::enterCriticalSection(&section_sound_call);
    if (MP3stream && platform::musicStatus(MP3stream) == platform::soundPlaying) {
        platform::serviceSound();
        platform::sleep(5);
        if (s_battle)
            ThreadStopMP3();
        else if (!bInShutDown)
            platform::startThread(ProcessMP3Stop, reinterpret_cast<void*>(static_cast<intptr_t>(s_musicRequest)));
    }
    platform::leaveCriticalSection(&section_sound_call);
    platform::leaveCriticalSection(&section_MP3_change);
}

void soundManager::ThreadStopMP3()
{
    platform::enterCriticalSection(&section_MP3_change);
    platform::enterCriticalSection(&section_sound_call);
    if (MP3stream && MP3Playing && !bInShutDown) {
        SaveMP3Position();

        float originalVolume =
            static_cast<float>(platform::musicVolume(MP3stream));
        if (originalVolume != 0.0f) {
            float currentVolume = originalVolume;
            for (i32 step = 1; step < g_musicFadeSteps; ++step) {
                if (bInShutDown || s_battle)
                    break;
                currentVolume -= originalVolume / static_cast<float>(g_musicFadeSteps);
                platform::setMusicVolume(
                    MP3stream, static_cast<i32>(currentVolume));
                platform::leaveCriticalSection(&section_sound_call);
                platform::sleep(100);
                platform::enterCriticalSection(&section_sound_call);
            }
        }
        if (!bInShutDown)
            platform::pauseMusic(MP3stream, true);
    }
    MP3Playing = 0;
    platform::leaveCriticalSection(&section_sound_call);
    platform::leaveCriticalSection(&section_MP3_change);
}
