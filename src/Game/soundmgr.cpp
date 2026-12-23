#include "prefs.h"

#include <stdio.h>
#include <string.h>
#include "platform.h"

#include "soundmgr.h"

#include "advmgr.h"
#include "cmbtmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "resourcemanager.h"
#include "sample.h"
#include "smackmgr.h"
#include "terrain.h"
#include "Platform/Clock.h"

const int SAMPLE_WAIT_MS = 4000;
const int LAUNCHED_SAMPLE_WAIT_MS = 10000;

// launch_sample hands the sample and timeout to a worker that waits
// for playback to finish, releases the resource and deletes this packet.
struct LaunchedSample {
    SAMPLE2 m_sample2;
    int m_maxTime;
};

// A stopped track keeps its playback position under its file name.
struct MP3ResumePosition {
    char m_name[260];
    int m_position;
};

// MemorySample scans each channel's slots for a free handle. When all
// are busy, m_next chooses the handle to interrupt.
struct SampleChannelStruct {
    int m_first;
    int m_end;   // one past the last slot
    int m_next;  // the round-robin steal cursor
};

int g_soundSampleRate = 44100;
int g_soundBitsPerSample = SOUND_BITS_PER_SAMPLE_16;
int g_soundOutputChannels = 2;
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
short iLastVolume[SAMPLE_HANDLE_CAPACITY];
platform::Music MP3stream;
int currentLoop;
int waitingLoop;
MP3ResumePosition g_savedMp3ResumePositions[50];
#ifdef _WIN32
PCMWAVEFORMAT g_driverFormat;
#endif

const int g_musicFadeSteps = 10;

// Close gives the sample workers up to one second to finish.
int g_sampleWorkerCount = 0;
int g_sampleWasPlaying[SAMPLE_HANDLE_CAPACITY] = {0};
char currentStream[260] = {0};
char waitingStream[260] = {0};
int g_mp3ResumePositionCount = 0;

void soundManager::SetMusicVolume()
{
    if (gbNoSound)
        return;

    int vol = ConvertVolume(MILES_MAX_VOLUME, VOLUME_TYPE_MUSIC);

    platform::enterCriticalSection(&gpSoundManager->section_MP3_change);
    platform::enterCriticalSection(&gpSoundManager->section_sound_call);
    if (vol != 0) {
        if (MP3stream) {
            if (MP3Playing)
                platform::setMusicVolume(MP3stream, vol);
            else
                ResumeStream();
        } else if (gpCombatManager->status) {
            char tempName[100];

            sprintf(tempName, "combat%02d",
                    SRandom(1, 4));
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

// Inside the active range, the first setting plays at two tenths of the
// input volume. Clamp the scaled result to the Miles range.
int soundManager::ConvertVolume(int iVolumeValue, int iVolumeType)
{
    int result = 0;
    if (iVolumeType == VOLUME_TYPE_MUSIC) {
        if (gConfig.musicOn >= 1 && gConfig.musicOn <= VOLUME_STEPS) {
            result = iVolumeValue * (gConfig.musicOn + 1) / VOLUME_STEPS;
            if (result < 1) {
                result = 1;
            }
        }
    } else {
        if (gConfig.soundOn >= 1 && gConfig.soundOn <= VOLUME_STEPS) {
            result = iVolumeValue * (gConfig.soundOn + 1) / VOLUME_STEPS;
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
    memset(&m_samplesEnabled, 0, sizeof(m_samplesEnabled) + sizeof(m_sampleHandles) + sizeof(m_sampleNum));
    m_playSounds = 0;
    ds = NULL;
    bChangeSounds = 0;
    platform::initializeCriticalSection(&section_sound_call);
    platform::initializeCriticalSection(&section_MP3_change);
    platform::initializeCriticalSection(&section_MP3_name_change);
}

#ifdef _WIN32
// Prefer DirectSound. If the driver fails or reports emulation, switch
// to waveOut. Further failures halve the requested sample rate.
static platform::SoundDevice openSound()
{
    platform::SoundDevice driver;
    int openResult;
    char description[128];

    AIL_set_preference(DIG_USE_WAVEOUT, 0);
    AIL_set_preference(DIG_USE_MSS_MIXER, 1);
    AIL_set_preference(DIG_DS_FRAGMENT_SIZE, 100);

    while (g_soundSampleRate >= 11025) {
        g_driverFormat.wf.wFormatTag = 1;
        g_driverFormat.wf.nChannels =
            static_cast<unsigned short>(g_soundOutputChannels);
        g_driverFormat.wf.nSamplesPerSec = g_soundSampleRate;
        g_driverFormat.wf.nAvgBytesPerSec =
            g_soundSampleRate * (g_soundBitsPerSample / 8) * g_soundOutputChannels;
        g_driverFormat.wf.nBlockAlign = static_cast<unsigned short>(
            (g_soundBitsPerSample / 8) * g_soundOutputChannels);
        g_driverFormat.wBitsPerSample =
            static_cast<unsigned short>(g_soundBitsPerSample);

        // Obtain the Miles window before opening the driver.
        AIL_HWND();
        openResult = AIL_waveOutOpen(&driver, NULL, -1, &g_driverFormat.wf);
        if (!openResult) {
            strcpy(description, "Device: ");
            AIL_digital_configuration(
                driver, NULL, NULL, description + strlen(description));
            if (!AIL_get_preference(DIG_USE_WAVEOUT)
                && strstr(description, "Emulated")) {
                AIL_waveOutClose(driver);
            // The fallback sets this preference a second time.
                AIL_set_preference(DIG_USE_WAVEOUT, 1);
                goto waveFallback;
            }
            return driver;
        }
        if (!AIL_get_preference(DIG_USE_WAVEOUT)) {
        waveFallback:
            AIL_set_preference(DIG_USE_WAVEOUT, 1);
        } else {
            g_soundSampleRate /= 2;
            // Retail bug: tests for 8-bit output and stores 8 again.
            // A failing 8-bit device retries forever.
            if (g_soundSampleRate < 11025
                && g_soundBitsPerSample == SOUND_BITS_PER_SAMPLE_8) {
                g_soundSampleRate = 22050;
                g_soundBitsPerSample = SOUND_BITS_PER_SAMPLE_8;
            }
        }
    }
    // Never read.
    // The failed driver is cleared before the literal null return.
    driver = NULL;
    return NULL;
}
#else
static platform::SoundDevice openSound()
{
    return platform::openSoundDevice();
}
#endif

// Bind both movie decoders to the same Miles device as the game sounds.
int soundManager::Open(int newPriority)
{
    m_currentTerrainMusic = AMBIENT_MUSIC_NONE;
    memset(&m_samplesEnabled, 0,
           sizeof(m_samplesEnabled) + sizeof(m_sampleHandles) + sizeof(m_sampleNum));

    if (!gbNoSound) {
        platform::startSoundSystem();
        if (!gbDontTryDigital && !ds)
            ds = openSound();

        if (!ds) {
            gConfig.soundOn = 0;
        } else {
#ifdef _WIN32
            LPDIRECTSOUNDBUFFER buffer = static_cast<LPDIRECTSOUNDBUFFER>(
                gpSoundManager->ds->lppdsb);
            if (buffer)
                buffer->SetVolume(0);
            SmackSoundUseMSS(gpSoundManager->ds);
            BinkSoundUseMiles(gpSoundManager->ds);
#endif
        }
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

    int count;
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
    int i;

    if (status != STATUS_ACTIVE)
        return;

    gpSoundManager->m_playSounds = 1;
    gbGoSolo = false;
    VideoShutDown();

    if (!gbNoSound) {
        const int timeoutMs = 1000;
        const int pollMs = 50;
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

int soundManager::Main(message& msg)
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
    for (int i = 0; i < m_sampleNum; i++)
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
    for (int i = 0; i < m_sampleNum; i++) {
        g_sampleWasPlaying[i] = DigitalReport(m_sampleHandles[i], SAMPLE_INFO_PLAYING);
        platform::pauseSample(m_sampleHandles[i]);
    }
    platform::leaveCriticalSection(&section_sound_call);
    StopMP3();
}

void soundManager::StopAllSamples(int bStopMusicToo)
{
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    memset(g_sampleWasPlaying, 0, sizeof(g_sampleWasPlaying));
    platform::enterCriticalSection(&section_sound_call);
    for (int i = 0; i < m_sampleNum; i++)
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

void soundManager::WaitSample(platform::Sample sample, int time)
{
    if (time < 0)
        time = SAMPLE_WAIT_MS;
    unsigned long deadline = GameTime::Get() + time;
    while (gpSoundManager->DigitalReport(sample, SAMPLE_INFO_PLAYING)
           && !GameTime::IsPast(deadline)) {
        Process1WindowsMessage();
        PollSound();
    }
}

// Retail bug: the switch runs once per allocated slot, always on the same
// sample. The handle comparison controls only which volume is remembered.
void soundManager::ModifySample(platform::Sample inSample, short sFunction, long value)
{
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    if (!m_samplesEnabled)
        return;
    int found = -1;
    platform::enterCriticalSection(&section_sound_call);
    for (int i = 0; i < m_sampleNum; i++) {
        if (inSample == m_sampleHandles[i])
            found = i;
        switch (sFunction) {
        case SAMPLE_MODIFY_SET_VOLUME:
        case SAMPLE_MODIFY_RESTORE_VOLUME:
            platform::setSampleVolume(inSample, ConvertVolume(value, VOLUME_TYPE_SOUND));
            if (found >= 0)
                iLastVolume[found] = static_cast<short>(value);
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
long soundManager::DigitalReport(platform::Sample inSample, short operation)
{
    if (gbNoSound)
        return 0;
    if (!ds)
        return 0;
    if (!inSample)
        return 0;

    long result = 0;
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
    for (int i = 1; i < m_sampleNum; i++) {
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

void soundManager::SwitchAmbientMusic(int newMusicFileId)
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
    int slot;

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

    // Retail bug: the no-steal check below uses the index one past the
    // channel table, after that index has already selected a range.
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
    iLastVolume[slot] = static_cast<short>(memSample->memVolume);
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

int soundManager::MusicPlaying()
{
    if (gbNoSound)
        return 0;
    return MP3Playing;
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

SAMPLE2 LoadPlaySample(const char* cSampleName)
{
    SAMPLE2 memSample;
    if (!cSampleName)
        return NULL_SAMPLE2;
    memSample.resSample = ResourceManager::GetSample(cSampleName);
    if (!memSample.resSample)
        return NULL_SAMPLE2;
    memSample.resSample->memSample.memCindex = SOUND_CHANNEL_LOAD_PLAY;
    memSample.playSample = gpSoundManager->MemorySample(memSample.resSample);
    return memSample;
}

void WaitEndSample(SAMPLE2 sample2, int iMilliWait)
{
    if (iMilliWait < 0)
        iMilliWait = SAMPLE_WAIT_MS;
    unsigned long lWaitTil = GameTime::Get() + iMilliWait;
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

// Worker entry point for launch_sample.
static void __cdecl waitEndSampleThread(void* arglist);

void launch_sample(const char* sample_name, int max_time, int channel)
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
    if (!bInShutDown)
        platform::startThread(waitEndSampleThread, launched);
}

// Check for shutdown before querying the device, then wait in tenths of
// a second. Even a failed playback request needs its resource released.
static void __cdecl waitEndSampleThread(void* arglist)
{
    ++g_sampleWorkerCount;
    LaunchedSample* launched = static_cast<LaunchedSample*>(arglist);
    int elapsed = 0;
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

// Service the Miles driver and, during normal playback, the music stream.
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

void __cdecl ProcessMP3Stop(void* nothing)
{
    gpSoundManager->ThreadStopMP3();
    platform::endThread();
}

// Get the saved position for this track and seek the open stream to it.
void GetMP3Position()
{
    platform::enterCriticalSection(&gpSoundManager->section_MP3_change);
    platform::enterCriticalSection(&gpSoundManager->section_sound_call);
    for (int slot = 0; slot < g_mp3ResumePositionCount; ++slot) {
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
void __cdecl ThreadResumeStream(void* nothing)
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
                for (int step = 1; step < g_musicFadeSteps; ++step) {
                    if (bInShutDown)
                        break;
                    currentVolume += volume / static_cast<float>(g_musicFadeSteps);
                    platform::setMusicVolume(MP3stream, static_cast<int>(currentVolume));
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

// A request can change while the previous track fades. Recheck the
// pending name before taking it. A loop count of zero means play forever.
//
//   StartMP3  ---+                 +--> restore position, fade in (zero)
//                +--> waiting ---> current
//   ResumeStream-+                 +--> play at full volume (fixed count)
void __cdecl ProcessStopAndPlayMP3(void* nothing)
{
    char temp[100];
    platform::enterCriticalSection(&gpSoundManager->section_MP3_change);
    int volume = gpSoundManager->ConvertVolume(MILES_MAX_VOLUME, VOLUME_TYPE_MUSIC);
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
        platform::enterCriticalSection(&gpSoundManager->section_sound_call);
        MP3stream = platform::openMusic(gpSoundManager->ds, temp);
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
                for (int step = 1; step < g_musicFadeSteps; ++step) {
                    if (bInShutDown)
                        break;
                    currentVolume += static_cast<float>(volume)
                                   / static_cast<float>(g_musicFadeSteps);
                    platform::setMusicVolume(
                        MP3stream, static_cast<int>(currentVolume));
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
    platform::enterCriticalSection(&section_MP3_name_change);
    if (currentStream[0] != 0 && !bInShutDown) {
        strcpy(waitingStream, currentStream);
        waitingLoop = currentLoop;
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

    int slot;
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

void soundManager::StartMP3(const char* filename, int loopCount, bool bStopSamples)
{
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
        if (strcmp(filename, currentStream) == 0) {
            platform::leaveCriticalSection(&section_MP3_name_change);
            platform::enterCriticalSection(&section_sound_call);
            int streamStatus = platform::musicStatus(MP3stream);
            platform::leaveCriticalSection(&section_sound_call);
            if (streamStatus != platform::soundPlaying) {
                if (bStopSamples)
                    StopAllSamples(STOP_MUSIC_TOO);
                ResumeStream();
            }
        } else {
            strcpy(waitingStream, filename);
            waitingLoop = loopCount;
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

void soundManager::StopMP3()
{
    platform::enterCriticalSection(&section_MP3_change);
    platform::enterCriticalSection(&section_sound_call);
    if (MP3stream && platform::musicStatus(MP3stream) == platform::soundPlaying) {
        platform::serviceSound();
        platform::sleep(5);
        if (!bInShutDown)
            platform::startThread(ProcessMP3Stop, NULL);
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
            for (int step = 1; step < g_musicFadeSteps; ++step) {
                if (bInShutDown)
                    break;
                currentVolume -= originalVolume / static_cast<float>(g_musicFadeSteps);
                platform::setMusicVolume(
                    MP3stream, static_cast<int>(currentVolume));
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
