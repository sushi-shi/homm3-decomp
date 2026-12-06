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
#include "sample.h"
#include "smackmgr.h"
#include "terrain.h"

int g_soundSampleRate = 44100;
int g_soundBitsPerSample = SOUND_BITS_PER_SAMPLE_16;
int g_soundOutputChannels = 2;
SoundChannelRange SCS[4] = {
    { 0, 1, 0 }, { 1, 2, 1 }, { 2, 6, 2 }, { 6, 14, 6 }
};
char* ambientFile[9] = { "Water", "Grass", "Snow", "Swamp", "Lava", "Sand", "Dirt", "Rough", "Underground" };
// Shared Miles state. All handles and playback flags begin cleared.
short iLastVolume[14];
int g_sampleWasPlaying[14];
HSTREAM MP3stream;
// ResumeStream copies it into waitingStream.
char currentStream[260];
// StartMP3 publishes the requested filename.
char waitingStream[260];
// ResumeStream and ProcessStopAndPlayMP3.
int currentLoop;
// StartMP3 publishes the requested loop count.
int waitingLoop;

// Number of live asynchronous sample waiters. WaitEndSampleThread increments
// and decrements this counter; Close gives them up to one second to drain.
int g_sampleWorkerCount;
MP3ResumePosition g_mp3ResumePositions[50];
int g_mp3ResumePositionCount;
PCMWAVEFORMAT g_soundWaveFormat;

void soundManager::SetMusicVolume()
{
    if (gbNoSound)
        return;

    int vol = ConvertVolume(127, VOLUME_TYPE_MUSIC);

    EnterCriticalSection(&gpSoundManager->section_MP3_change);
    EnterCriticalSection(&gpSoundManager->section_sound_call);
    if (vol != 0) {
        if (MP3stream) {
            if (MP3Playing)
                AIL_set_stream_volume(MP3stream, vol);
            else
                ResumeStream();
        } else if (gpCombatManager->status) {
            char tempName[100];

            sprintf(tempName, "combat%02d",
                    SRandom(1, 4));
            gpSoundManager->StartMP3(tempName, 0, true);
        } else {
            int musicFileId = giTerrainToMusicTrack[gpAdvManager->lastTerrain];
            SwitchAmbientMusic(musicFileId);
        }
    } else {
        StopMP3();
    }
    LeaveCriticalSection(&section_sound_call);
    LeaveCriticalSection(&section_MP3_change);
}

int soundManager::ConvertVolume(int iVolumeValue, int iVolumeType)
{
    int result = 0;
    if (iVolumeType == VOLUME_TYPE_MUSIC) {
        const int& setting = gConfig.musicOn;
        if (setting >= 1 && setting <= 10) {
            result = (setting + 1) * iVolumeValue / 10;
            if (result < 1)
                result = 1;
        }
    } else {
        const int& setting = gConfig.soundOn;
        if (setting >= 1 && setting <= 10) {
            result = (setting + 1) * iVolumeValue / 10;
            if (result < 1)
                result = 1;
        }
    }
    if (result < 0)
        result = 0;
    if (result > 127)
        result = 127;
    return result;
}

soundManager::soundManager()
    : MP3Playing(0)
{
    status = 0;
    memset(iLastVolume, 0, sizeof(iLastVolume));
    memset(&m_samples, 0, sizeof(m_samples) + sizeof(m_sampleHandles) + sizeof(m_sampleNum));
    m_playSounds = 0;
    ds = NULL;
    bChangeSounds = 0;
    InitializeCriticalSection(&section_sound_call);
    InitializeCriticalSection(&section_MP3_change);
    InitializeCriticalSection(&section_MP3_name_change);
}

void soundManager::initializeSamples()
{
    if (!gbNoSound && ds) {
        int count;
        for (count = 0; count < 12; ++count) {
            m_sampleHandles[count] = AIL_allocate_sample_handle(ds);
            if (!m_sampleHandles[count])
                break;
        }
        m_sampleNum = count;
        SCS[SOUND_CHANNEL_COUNT - 1].m_last = count;
    }
}

// The retry returns to the common sample-rate test instead of exiting
// directly: one rate-guarded while loop with the uninitialized driver-result
// join. The failure arm downgrades quality only when the preference is set;
// its zero result falls into the common wave fallback.
int soundManager::Open(int newPriority)
{
    m_currentTerrainMusic = 0xff;
    memset(&m_samples, 0,
           sizeof(m_samples) + sizeof(m_sampleHandles) + sizeof(m_sampleNum));

    if (!gbNoSound) {
        AIL_startup();
        if (!gbDontTryDigital && !ds) {
            AIL_set_preference(DIG_USE_WAVEOUT, 0);
            AIL_set_preference(DIG_USE_MSS_MIXER, 1);
            AIL_set_preference(DIG_DS_FRAGMENT_SIZE, 100);

            HDIGDRIVER driver;
            HDIGDRIVER result;
            while (g_soundSampleRate >= 11025) {
                g_soundWaveFormat.wf.wFormatTag = 1;
                g_soundWaveFormat.wf.nChannels =
                    static_cast<unsigned short>(g_soundOutputChannels);
                g_soundWaveFormat.wf.nSamplesPerSec = g_soundSampleRate;
                g_soundWaveFormat.wf.nAvgBytesPerSec =
                    (g_soundBitsPerSample / 8) * g_soundOutputChannels
                    * g_soundSampleRate;
                g_soundWaveFormat.wf.nBlockAlign = static_cast<unsigned short>(
                    (g_soundBitsPerSample / 8) * g_soundOutputChannels);
                g_soundWaveFormat.wBitsPerSample =
                    static_cast<unsigned short>(g_soundBitsPerSample);

                AIL_HWND();
                int openResult = AIL_waveOutOpen(
                    &driver, NULL, -1, &g_soundWaveFormat.wf);
                if (!openResult) {
                    char description[128];
                    strcpy(description, "Device: ");
                    AIL_digital_configuration(
                        driver, NULL, NULL, description + strlen(description));
                    if (AIL_get_preference(DIG_USE_WAVEOUT)) {
                        result = driver;
                        goto driverReady;
                    }
                    if (!strstr(description, "Emulated")) {
                        result = driver;
                        goto driverReady;
                    }
                    AIL_waveOutClose(driver);
                    AIL_set_preference(DIG_USE_WAVEOUT, 1);
                } else {
                    if (!AIL_get_preference(DIG_USE_WAVEOUT))
                        goto waveFallback;
                    g_soundSampleRate /= 2;
                    if (g_soundSampleRate >= 11025)
                        continue;
                    // Retail bug: the downgrade tests for 8-bit output and
                    // stores 8 again, so 16-bit output is never retried at 8
                    // bits and a failing 8-bit device retries forever.
                    if (g_soundBitsPerSample == SOUND_BITS_PER_SAMPLE_8) {
                        g_soundBitsPerSample = SOUND_BITS_PER_SAMPLE_8;
                        g_soundSampleRate = 22050;
                        continue;
                    }
                    continue;
                }
            waveFallback:
                AIL_set_preference(DIG_USE_WAVEOUT, 1);
            }
            result = NULL;
        driverReady:
            ds = result;
        }

        if (!ds) {
            gConfig.soundOn = 0;
        } else {
            if (gpSoundManager->ds->lppdsb) {
                LPDIRECTSOUNDBUFFER buffer = static_cast<LPDIRECTSOUNDBUFFER>(
                    gpSoundManager->ds->lppdsb);
                buffer->SetVolume(0);
            }
            SmackSoundUseMSS(gpSoundManager->ds);
            BinkSoundUseMiles(gpSoundManager->ds);
        }
        m_playSounds = 1;

        initializeSamples();
        m_samples = 1;
    }

    id = 16;
    priority = -1;
    status = STATUS_ACTIVE;
    strcpy(cMgrName, "soundManager");
    return 0;
}

void soundManager::Close()
{
    if (status == STATUS_ACTIVE) {
        gpSoundManager->m_playSounds = 1;
        gbGoSolo = false;
        VideoShutDown();

        if (!gbNoSound) {
            for (int waits = 0; waits < 20; ++waits) {
                if (g_sampleWorkerCount <= 0)
                    break;
                Sleep(50);
            }

            EnterCriticalSection(&section_MP3_change);
            EnterCriticalSection(&section_sound_call);
            if (MP3stream) {
                AIL_pause_stream(MP3stream, 1);
                AIL_close_stream(MP3stream);
                MP3stream = NULL;
            }
            for (int i = 0; i < m_sampleNum; ++i)
                AIL_end_sample(m_sampleHandles[i]);
            m_samples = 0;
            AIL_serve();
            Sleep(1);
            AIL_shutdown();
            LeaveCriticalSection(&section_sound_call);
            LeaveCriticalSection(&section_MP3_change);
        }

        status = 0;
        gbNoSound = 1;
    }
}

// Complete's desktop activation pair: AppWndProc's WM_ACTIVATEAPP calls
// PauseSamples on deactivation and ResumeSamples on reactivation.
void soundManager::resumeSamples()
{
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    EnterCriticalSection(&section_sound_call);
    for (int i = 0; i < m_sampleNum; i++)
        if (g_sampleWasPlaying[i] && AIL_sample_status(m_sampleHandles[i]) == SMP_STOPPED)
            AIL_resume_sample(m_sampleHandles[i]);
    LeaveCriticalSection(&section_sound_call);
    memset(g_sampleWasPlaying, 0, sizeof(g_sampleWasPlaying));
}

void soundManager::pauseSamples()
{
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    EnterCriticalSection(&section_sound_call);
    for (int i = 0; i < m_sampleNum; i++) {
        g_sampleWasPlaying[i] = getSampleInfo(m_sampleHandles[i], SAMPLE_INFO_PLAYING);
        AIL_stop_sample(m_sampleHandles[i]);
    }
    LeaveCriticalSection(&section_sound_call);
    StopMP3();
}

// Shares the zero-return body.
int soundManager::Main(message& msg)
{
    return 0;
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
    EnterCriticalSection(&section_sound_call);
    for (int i = 0; i < m_sampleNum; i++)
        AIL_end_sample(m_sampleHandles[i]);
    LeaveCriticalSection(&section_sound_call);
    if (bStopMusicToo)
        StopMP3();
}

void soundManager::StopSample(ds_memsample* inSample)
{
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (!inSample)
        return;
    EnterCriticalSection(&section_sound_call);
    AIL_end_sample(inSample);
    LeaveCriticalSection(&section_sound_call);
}

void soundManager::WaitSample(ds_memsample* sample, int time)
{
    if (time < 0)
        time = 4000;
    unsigned long deadline = GameTime::Get() + time;
    while (gpSoundManager->getSampleInfo(sample, SAMPLE_INFO_PLAYING)) {
        if (GameTime::IsPast(deadline))
            return;
        Process1WindowsMessage();
        PollSound();
    }
}

void soundManager::ModifySample(ds_memsample* inSample, short sFunction, long value)
{
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    if (!m_samples)
        return;
    int found = -1;
    EnterCriticalSection(&section_sound_call);
    for (int i = 0; i < m_sampleNum; i++) {
        if (inSample == m_sampleHandles[i])
            found = i;
        switch (sFunction) {
        case SAMPLE_MODIFY_SET_VOLUME:
        case SAMPLE_MODIFY_RESTORE_VOLUME:
            AIL_set_sample_volume(inSample, ConvertVolume(value, VOLUME_TYPE_SOUND));
            if (found >= 0)
                iLastVolume[found] = static_cast<short>(value);
            break;
        case SAMPLE_MODIFY_START:
            AIL_start_sample(inSample);
            break;
        }
    }
    LeaveCriticalSection(&section_sound_call);
}

// PC-only query used by the remote chat sample path. Operation 1 returns
// the Miles volume and operation 4 reduces the status to the playing bit.
// The three early guards stay separate, with the zero-result
// initialization after them.
int soundManager::getSampleInfo(ds_memsample* inSample, short operation)
{
    if (gbNoSound)
        return 0;
    if (!ds)
        return 0;
    if (!inSample)
        return 0;

    int result = 0;
    EnterCriticalSection(&section_sound_call);
    switch (operation) {
    case SAMPLE_INFO_VOLUME:
        result = AIL_sample_volume(inSample);
        break;
    case SAMPLE_INFO_PLAYING:
        result = AIL_sample_status(inSample) == SMP_PLAYING;
        break;
    }
    LeaveCriticalSection(&section_sound_call);
    return result;
}

void soundManager::AdjustSoundVolumes()
{
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    for (int i = 1; i < m_sampleNum; i++) {
        ds_memsample* handle = m_sampleHandles[i];
        if (gConfig.soundOn) {
            if (getSampleInfo(handle, SAMPLE_INFO_PLAYING))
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
    if (newMusicFileId >= 2 && newMusicFileId <= 10)
        StartMP3(ambientFile[newMusicFileId - 2], 0, false);
}

ds_memsample* soundManager::MemorySample(sample* sPtr)
{
    if (!gbNoSound && ds && (m_playSounds || gbGoSolo) && gConfig.soundOn && sPtr
        && m_samples && sPtr->memSample.memVolume) {
        SoundChannelRange* range = &SCS[sPtr->memSample.memCindex];
        EnterCriticalSection(&section_sound_call);
        int slot = range->m_first;
        while (slot < range->m_last) {
            if (AIL_sample_status(m_sampleHandles[slot]) == SMP_DONE)
                break;
            slot++;
        }
        if (slot == range->m_last) {
            if (sPtr->memSample.memCindex == SOUND_CHANNEL_COUNT) {
                LeaveCriticalSection(&section_sound_call);
                return NULL;
            }
            slot = range->m_next++;
            if (range->m_next >= range->m_last) {
                slot = range->m_next = range->m_first;
            }
            StopSample(m_sampleHandles[slot]);
        }

        ds_memsample* handle = m_sampleHandles[slot];
        iLastVolume[slot] = static_cast<short>(sPtr->memSample.memVolume);
        AIL_init_sample(handle);
        AIL_set_sample_file(handle, sPtr->memSample.m_data, 0);
        AIL_set_sample_loop_count(handle, sPtr->memSample.memLooping);
        if (gConfig.soundOn)
            AIL_set_sample_volume(handle, ConvertVolume(sPtr->memSample.memVolume, VOLUME_TYPE_SOUND));
        else
            AIL_set_sample_volume(handle, 0);
        AIL_start_sample(handle);
        sPtr->memSample.memHSample = handle;
        LeaveCriticalSection(&section_sound_call);

        gpSoundManager->service_sounds();
        return handle;
    }
    return NULL;
}

int soundManager::MusicPlaying()
{
    if (gbNoSound)
        return 0;
    return MP3Playing;
}

void ClearMemSample(SAMPLE2 sample2)
{
    if (!sample2.resSample)
        return;
    if (bInShutDown)
        return;
    // soundManager::StopSample on the global, written out: guard trio,
    // section, AIL_end_sample, section.
    gpSoundManager->StopSample(sample2.playSample);
    sample2.resSample->dispose();
}

SAMPLE2 LoadPlaySample(const char* cSampleName)
{
    if (!cSampleName)
        return NULL_SAMPLE2;
    sample* loaded = ResourceManager::GetSample(cSampleName);
    if (!loaded)
        return NULL_SAMPLE2;
    loaded->memSample.memCindex = 2;
    SAMPLE2 memSample;
    memSample.resSample = loaded;
    memSample.playSample = gpSoundManager->MemorySample(loaded);
    return memSample;
}

void WaitEndSample(SAMPLE2 sample2, int iMilliWait)
{
    if (iMilliWait < 0)
        iMilliWait = 4000;
    unsigned long lWaitTil = GameTime::Get() + iMilliWait;
    while (sample2.playSample && gpSoundManager->getSampleInfo(
               sample2.playSample, soundManager::SAMPLE_INFO_PLAYING)) {
        if (GameTime::IsPast(lWaitTil))
            break;
        Process1WindowsMessage();
        PollSound();
    }
    ClearMemSample(sample2);
}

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
        max_time = 10000;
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
        _beginthread(waitEndSampleThread, 0, launched);
}

void __cdecl waitEndSampleThread(void* arglist)
{
    ++g_sampleWorkerCount;
    LaunchedSample* launched = static_cast<LaunchedSample*>(arglist);
    int elapsed = 0;
    if (launched->m_sample2.playSample) {
        while (!bInShutDown && gpSoundManager->getSampleInfo(
                   launched->m_sample2.playSample, soundManager::SAMPLE_INFO_PLAYING)
               && elapsed < launched->m_maxTime) {
            Sleep(100);
            elapsed += 100;
        }
    }
    ClearMemSample(launched->m_sample2);
    delete launched;
    --g_sampleWorkerCount;
    _endthread();
}

// Windows Miles service operation. Its Windows ownership is a platform
// inference; the CE header attribution remains recorded in dc_only.tsv.
void soundManager::service_sounds()
{
    EnterCriticalSection(&section_sound_call);
    AIL_serve();
    HSTREAM stream = MP3stream;
    if (stream) {
        if (gpSoundManager->MP3Playing) {
            if (!bInShutDown)
                AIL_service_stream(stream, 1);
        }
    }
    Sleep(1);
    LeaveCriticalSection(&section_sound_call);
}

void __cdecl ProcessMP3Stop(void* nothing)
{
    gpSoundManager->ThreadStopMP3();
    _endthread();
}

void restoreStreamPosition()
{
    EnterCriticalSection(&gpSoundManager->section_MP3_change);
    EnterCriticalSection(&gpSoundManager->section_sound_call);
    for (int slot = 0; slot < g_mp3ResumePositionCount; ++slot) {
        if (strcmp(g_mp3ResumePositions[slot].m_name, currentStream) == 0) {
            AIL_set_stream_position(
                MP3stream, g_mp3ResumePositions[slot].m_position);
            break;
        }
    }
    LeaveCriticalSection(&gpSoundManager->section_sound_call);
    LeaveCriticalSection(&gpSoundManager->section_MP3_change);
}

void __cdecl ProcessStopAndPlayMP3(void* arglist)
{
    EnterCriticalSection(&gpSoundManager->section_MP3_change);
    int volume = gpSoundManager->ConvertVolume(127, VOLUME_TYPE_MUSIC);
    EnterCriticalSection(&gpSoundManager->section_MP3_name_change);
    if (!waitingStream[0]) {
        LeaveCriticalSection(&gpSoundManager->section_MP3_name_change);
        LeaveCriticalSection(&gpSoundManager->section_MP3_change);
        _endthread();
        return;
    }
    LeaveCriticalSection(&gpSoundManager->section_MP3_name_change);

    gpSoundManager->ThreadStopMP3();
    EnterCriticalSection(&gpSoundManager->section_sound_call);
    if (!bInShutDown && MP3stream)
        AIL_close_stream(MP3stream);
    MP3stream = NULL;
    LeaveCriticalSection(&gpSoundManager->section_sound_call);

    EnterCriticalSection(&gpSoundManager->section_MP3_name_change);
    if (!waitingStream[0]) {
        LeaveCriticalSection(&gpSoundManager->section_MP3_name_change);
        LeaveCriticalSection(&gpSoundManager->section_MP3_change);
        _endthread();
        return;
    }

    strcpy(currentStream, waitingStream);
    currentLoop = waitingLoop;
    char filename[100];
    sprintf(filename, "mp3\\%s.mp3", waitingStream);
    waitingStream[0] = 0;
    LeaveCriticalSection(&gpSoundManager->section_MP3_name_change);

    if (volume && !bInShutDown) {
        gpSoundManager->MP3Playing = 1;
        EnterCriticalSection(&gpSoundManager->section_sound_call);
        MP3stream = AIL_open_stream(gpSoundManager->ds, filename, 0);
        if (MP3stream && !bInShutDown && gbForegroundApp) {
            AIL_set_stream_volume(
                MP3stream, currentLoop ? volume : 0);
            AIL_set_stream_loop_count(MP3stream, currentLoop);
            AIL_service_stream(MP3stream, 1);

            if (!currentLoop) {
                restoreStreamPosition();
            }

            if (!bInShutDown)
                AIL_start_stream(MP3stream);

            if (!currentLoop) {
                float currentVolume = 0.0f;
                for (int step = 1; step < 10; ++step) {
                    if (bInShutDown)
                        break;
                    currentVolume += static_cast<float>(volume) / 10.0f;
                    AIL_set_stream_volume(
                        MP3stream, static_cast<int>(currentVolume));
                    LeaveCriticalSection(&gpSoundManager->section_sound_call);
                    Sleep(100);
                    EnterCriticalSection(&gpSoundManager->section_sound_call);
                }
                if (!bInShutDown)
                    AIL_set_stream_volume(MP3stream, volume);
            }
        }
        LeaveCriticalSection(&gpSoundManager->section_sound_call);
    }
    LeaveCriticalSection(&gpSoundManager->section_MP3_change);
    _endthread();
}

void soundManager::ResumeStream()
{
    EnterCriticalSection(&section_MP3_name_change);
    if (currentStream[0] == 0 || bInShutDown) {
        LeaveCriticalSection(&section_MP3_name_change);
        return;
    }
    strcpy(waitingStream, currentStream);
    waitingLoop = currentLoop;
    LeaveCriticalSection(&section_MP3_name_change);
    EnterCriticalSection(&section_sound_call);
    AIL_serve();
    LeaveCriticalSection(&section_sound_call);
    if (bInShutDown)
        return;
    _beginthread(ProcessStopAndPlayMP3, 0, NULL);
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

    EnterCriticalSection(&section_MP3_name_change);
    if (strcmp(filename, waitingStream) != 0) {
        if (strcmp(filename, currentStream) == 0) {
            LeaveCriticalSection(&section_MP3_name_change);
            EnterCriticalSection(&section_sound_call);
            int streamStatus = AIL_stream_status(MP3stream);
            LeaveCriticalSection(&section_sound_call);
            if (streamStatus == SMP_PLAYING)
                return;
            if (bStopSamples)
                StopAllSamples(1);
            ResumeStream();
        } else {
            strcpy(waitingStream, filename);
            waitingLoop = loopCount;
            LeaveCriticalSection(&section_MP3_name_change);
            if (bStopSamples)
                StopAllSamples(0);
            EnterCriticalSection(&section_sound_call);
            AIL_serve();
            Sleep(1);
            LeaveCriticalSection(&section_sound_call);
            if (bInShutDown)
                return;
            _beginthread(ProcessStopAndPlayMP3, 0, NULL);
        }
        return;
    }
    LeaveCriticalSection(&section_MP3_name_change);
}

void soundManager::StopMP3()
{
    EnterCriticalSection(&section_MP3_change);
    EnterCriticalSection(&section_sound_call);
    if (MP3stream && AIL_stream_status(MP3stream) == SMP_PLAYING) {
        AIL_serve();
        Sleep(5);
        if (!bInShutDown)
            _beginthread(ProcessMP3Stop, 0, NULL);
    }
    LeaveCriticalSection(&section_sound_call);
    LeaveCriticalSection(&section_MP3_change);
}

void saveStreamPosition()
{
    EnterCriticalSection(&gpSoundManager->section_MP3_name_change);
    EnterCriticalSection(&gpSoundManager->section_sound_call);

    int slot;
    for (slot = 0; slot < g_mp3ResumePositionCount; ++slot) {
        if (strcmp(g_mp3ResumePositions[slot].m_name, currentStream) == 0) {
            g_mp3ResumePositions[slot].m_position =
                AIL_stream_position(MP3stream);
            break;
        }
    }
    // Retail bug: no bound check; a 51st distinct stream overruns the
    // 50-entry table.
    if (slot == g_mp3ResumePositionCount) {
        strcpy(g_mp3ResumePositions[slot].m_name, currentStream);
        g_mp3ResumePositions[slot].m_position =
            AIL_stream_position(MP3stream);
        ++g_mp3ResumePositionCount;
    }

    LeaveCriticalSection(&gpSoundManager->section_sound_call);
    LeaveCriticalSection(&gpSoundManager->section_MP3_name_change);
}

void soundManager::ThreadStopMP3()
{
    EnterCriticalSection(&section_MP3_change);
    EnterCriticalSection(&section_sound_call);
    if (MP3stream && MP3Playing && !bInShutDown) {
        saveStreamPosition();

        float originalVolume =
            static_cast<float>(AIL_stream_volume(MP3stream));
        if (originalVolume != 0.0f) {
            float currentVolume = originalVolume;
            for (int step = 1; step < 10; ++step) {
                if (bInShutDown)
                    break;
                currentVolume -= originalVolume / 10.0f;
                AIL_set_stream_volume(
                    MP3stream, static_cast<int>(currentVolume));
                LeaveCriticalSection(&section_sound_call);
                Sleep(100);
                EnterCriticalSection(&section_sound_call);
            }
        }
        if (!bInShutDown)
            AIL_pause_stream(MP3stream, 1);
    }
    MP3Playing = 0;
    LeaveCriticalSection(&section_sound_call);
    LeaveCriticalSection(&section_MP3_change);
}
