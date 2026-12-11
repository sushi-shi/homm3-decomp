#include "prefs.h"
#include "va.h"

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

DATA(0x00684aa8) int g_soundSampleRate = 44100;
DATA(0x00684aac) int g_soundBitsPerSample = SOUND_BITS_PER_SAMPLE_16;
DATA(0x00684ab0) int g_soundOutputChannels = 2;
// Mac 21873c..2187dc builds groups {0}, {1..4}, {5..12}; this Windows
// table has an extra singleton group. The four/eight-channel groups are
// therefore categories 1/2 on Mac and 2/3 here (e.g. spell launch_sample).
// Open updates the final group's m_last at 0x684ae0 after allocating handles.
DATA(0x00684ab8) SoundChannelRange SCS[4] = {
    { 0, 1, 0 }, { 1, 2, 1 }, { 2, 6, 2 }, { 6, 14, 6 }
};
// Retail initial data; dimensions follow the typed table consumers.
// DC ambientFile contains the same nine terrain music names in order.
DATA(0x00684ae8) char* ambientFile[9] = { "Water", "Grass", "Snow", "Swamp", "Lava", "Sand", "Dirt", "Rough", "Underground" };
// Shared Miles state. All handles and playback flags begin cleared.
// Dreamcast ModifySample stores a dword per slot at iLastVolume (0x14b3fc).
// Complete stores a short at 0x599fef and restores it in AdjustSoundVolumes.
DATA(0x0069fea0) short iLastVolume[14];
DATA(0x0069fe78) HSTREAM MP3stream;
// ResumeStream and ProcessStopAndPlayMP3.
DATA(0x0069fe90) int currentLoop;
// StartMP3 publishes the requested loop count.
DATA(0x0069fe9c) int waitingLoop;
// The 50 saved MP3 positions ResumeStream looks a stream up in, and the
// PCM format OpenSound hands the Miles digital driver. Names fit retail's
// .bss order; no native spelling.
DATA(0x0069fec0) MP3ResumePosition g_savedMp3ResumePositions[50];
DATA(0x0069fe80) PCMWAVEFORMAT g_driverFormat;

// g_sampleWorkerCount .. g_mp3ResumePositionCount are defined with zeros,
// in this order: retail lays them out behind soundmgr's walk-ordered .bss
// (docs/vc6/data-layout.md); Dreamcast's soundmgr.cpp keeps currentStream
// and waitingStream in its .data.
// Number of live asynchronous sample waiters. WaitEndSampleThread increments
// and decrements this counter; Close gives them up to one second to drain.
// The role and storage are retail-byte-proven; no surviving name covers it.
DATA(0x006a3254) int g_sampleWorkerCount = 0;
DATA(0x006a3258) int g_sampleWasPlaying[14] = {0};
// ResumeStream copies it into waitingStream.
DATA(0x006a3290) char currentStream[260] = {0};
// StartMP3 publishes the requested filename.
DATA(0x006a3394) char waitingStream[260] = {0};
DATA(0x006a3498) int g_mp3ResumePositionCount = 0;

VA(0x005994b0, 0x210)
DC_ADDRESS(0x14b07c, 0xf4)
MAC_ADDRESS(0x21832c, 0x108)
DC_LOC(69, 48)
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

            sprintf(tempName, DATA_COMPGEN(0x0066fedc, combatMusicFormat,
                                        "combat%02d"),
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

VA(0x005996c0, 0x97)
DC_ADDRESS(0x14b170, 0x7c)
MAC_ADDRESS(0x218434, 0xdc)
DC_LOC(121, 39)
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

VA(0x00599760, 0x67)
DC_ADDRESS(0x14b1ec, 0x52)
MAC_ADDRESS(0x218510, 0x68)
DC_LOC(165, 25)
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

// Mac open retains this boundary; its native channel/group setup differs
// from the Windows Miles handle allocation below.
MAC_ADDRESS(0x2186d8, 0x11c)
void soundManager::AllocateSampleHandles()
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

// E:\gamedcs\soundmgr.cpp:322
// The DC body is much smaller because it uses ds_engine; Complete performs
// the PC waveOut preference fallback, Smacker/Bink binding and twelve-handle
// allocation here.

// The retry returns to the common sample-rate test instead of exiting
// directly: one rate-guarded while loop with the uninitialized driver-result
// join. The failure arm downgrades quality only when the preference is set;
// its zero result falls into the common wave fallback.
VA(0x005997d0, 0x2BF)
DC_ADDRESS(0x14b240, 0x30)
MAC_ADDRESS(0x218578, 0x160)  // vtable slot + Device: string
DC_LOC(322, 56)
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
                g_driverFormat.wf.wFormatTag = 1;
                g_driverFormat.wf.nChannels =
                    static_cast<unsigned short>(g_soundOutputChannels);
                g_driverFormat.wf.nSamplesPerSec = g_soundSampleRate;
                g_driverFormat.wf.nAvgBytesPerSec =
                    (g_soundBitsPerSample / 8) * g_soundOutputChannels
                    * g_soundSampleRate;
                g_driverFormat.wf.nBlockAlign = static_cast<unsigned short>(
                    (g_soundBitsPerSample / 8) * g_soundOutputChannels);
                g_driverFormat.wBitsPerSample =
                    static_cast<unsigned short>(g_soundBitsPerSample);

                AIL_HWND();
                int openResult = AIL_waveOutOpen(
                    &driver, NULL, -1, &g_driverFormat.wf);
                if (!openResult) {
                    char description[128];
                    strcpy(description, DATA_COMPGEN(
                        0x00684b28, soundDevicePrefix, "Device: "));
                    AIL_digital_configuration(
                        driver, NULL, NULL, description + strlen(description));
                    if (AIL_get_preference(DIG_USE_WAVEOUT)) {
                        result = driver;
                        goto driverReady;
                    }
                    if (!strstr(description, DATA_COMPGEN(
                            0x00684b1c, emulatedDeviceMarker,
                            "Emulated"))) {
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

        AllocateSampleHandles();
        m_samples = 1;
    }

    id = 16;
    priority = -1;
    status = STATUS_ACTIVE;
    strcpy(cMgrName, DATA_COMPGEN(
        0x00684b0c, soundManagerName, "soundManager"));
    return 0;
}

VA(0x00599a90, 0xF1)
DC_ADDRESS(0x14b270, 0x34)
MAC_ADDRESS(0x2187f4, 0xf4)
DC_LOC(410, 52)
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
                DEBUG_TRACE(("Waiting %d msec for threads to close...",
                             (waits + 1) * 50));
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
VA(0x00599b90, 0xAB)
void soundManager::ResumeSamples()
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

VA(0x00599c40, 0x14B)
void soundManager::PauseSamples()
{
    if (gbNoSound)
        return;
    if (!ds)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    EnterCriticalSection(&section_sound_call);
    for (int i = 0; i < m_sampleNum; i++) {
        g_sampleWasPlaying[i] = DigitalReport(m_sampleHandles[i], SAMPLE_INFO_PLAYING);
        AIL_stop_sample(m_sampleHandles[i]);
    }
    LeaveCriticalSection(&section_sound_call);
    StopMP3();
}

// Shares the zero-return body.
DC_ADDRESS(0x14b2a4, 0x4)
MAC_ADDRESS(0x2188e8, 0x8)
DC_LOC(464, 2)  // DC stub
int soundManager::Main(message& msg)
{
    return 0;
}

VA(0x00599d90, 0xEA)
DC_ADDRESS(0x14b2a8, 0x18)
MAC_ADDRESS(0x2188f0, 0x78)
DC_LOC(526, 28)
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

VA(0x00599e80, 0x3D)
DC_ADDRESS(0x14b2c0, 0x18)
MAC_ADDRESS(0x218968, 0x50)
DC_LOC(556, 14)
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

VA(0x00599ec0, 0x7F)
DC_ADDRESS(0x14b2d8, 0xa4)
MAC_ADDRESS(0x2189b8, 0x90)
DC_LOC(572, 20)
void soundManager::WaitSample(ds_memsample* sample, int time)
{
    if (time < 0)
        time = 4000;
    unsigned long deadline = GameTime::Get() + time;
    while (gpSoundManager->DigitalReport(sample, SAMPLE_INFO_PLAYING)) {
        if (GameTime::IsPast(deadline))
            return;
        Process1WindowsMessage();
        PollSound();
    }
}

VA(0x00599f40, 0xE1)
DC_ADDRESS(0x14b37c, 0xb0)
MAC_ADDRESS(0x218a48, 0x100)
DC_LOC(597, 55)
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

// PC-only query used by the remote chat sample path.  Operation 1 returns
// the Miles volume and operation 4 reduces the status to the playing bit;
// every other operation retains the initialized zero result.
// The three early guards stay separate, with the zero-result
// initialization after them.
VA(0x0059a030, 0x87)
MAC_ADDRESS(0x218b48, 0xac)
int soundManager::DigitalReport(ds_memsample* inSample, short operation)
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

VA(0x0059a0c0, 0xEB)
DC_ADDRESS(0x14b42c, 0xa8)
MAC_ADDRESS(0x218bf4, 0xcc)
DC_LOC(691, 39)
void soundManager::AdjustSoundVolumes()
{
    ds_memsample* handle;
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

VA(0x0059a1b0, 0x22)
DC_ADDRESS(0x14b4d4, 0x2a)
MAC_ADDRESS(0x218cc0, 0x4c)
DC_LOC(733, 9)
void soundManager::AdjustMusicVolumes()
{
    if (gbNoSound)
        return;
    if (m_playSounds == 0 && !gbGoSolo)
        return;
    SetMusicVolume();
}

VA(0x0059a1e0, 0x25)
DC_ADDRESS(0x14b500, 0x26)
MAC_ADDRESS(0x218d0c, 0x48)
DC_LOC(751, 6)
void soundManager::SwitchAmbientMusic(int newMusicFileId)
{
    if (newMusicFileId >= 2 && newMusicFileId <= 10)
        StartMP3(ambientFile[newMusicFileId - 2], 0, false);
}

VA(0x0059a210, 0x1DB)
DC_ADDRESS(0x14b528, 0x11c)
MAC_ADDRESS(0x218d54, 0x194)
DC_LOC(759, 99)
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

VA(0x0059a3f0, 0x15)
DC_ADDRESS(0x14b644, 0x16)
MAC_ADDRESS(0x218ee8, 0x20)
DC_LOC(869, 3)
int soundManager::MusicPlaying()
{
    if (gbNoSound)
        return 0;
    return MP3Playing;
}

VA(0x0059a410, 0x5C)
DC_ADDRESS(0x14b65c, 0x3a)
MAC_ADDRESS(0x218f08, 0x50)
DC_LOC(877, 15)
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

VA(0x0059a470, 0x43)
DC_ADDRESS(0x14b698, 0x54)
MAC_ADDRESS(0x218f58, 0xa8)
DC_LOC(894, 14)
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

VA(0x0059a4c0, 0xCE)
DC_ADDRESS(0x14b6ec, 0x94)
MAC_ADDRESS(0x219000, 0xa0)
DC_LOC(911, 22)
void WaitEndSample(SAMPLE2 sample2, int iMilliWait)
{
    if (iMilliWait < 0)
        iMilliWait = 4000;
    unsigned long lWaitTil = GameTime::Get() + iMilliWait;
    while (sample2.playSample && gpSoundManager->DigitalReport(
               sample2.playSample, soundManager::SAMPLE_INFO_PLAYING)) {
        if (GameTime::IsPast(lWaitTil))
            break;
        Process1WindowsMessage();
        PollSound();
    }
    ClearMemSample(sample2);
}

VA(0x0059a590, 0x112)
DC_ADDRESS(0x14b780, 0x5e)
MAC_ADDRESS(0x219150, 0x118)
DC_LOC(976, 63)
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

// E:\gamedcs\soundmgr.cpp:911
// Retail initializes the timer before the sample guard. Keeping shutdown
// first in the while condition reproduces the inlined query's split cleanup
// entry and register reuse: all 275 bytes match. The earlier separate entry
// guard/body-end break scored 91.95%; moving timer initialization inside the
// eligibility guard in a counted for-loop scored 87.32%.
VA(0x0059a6b0, 0x113)  // address-taken + packet layout, retail-only
void __cdecl waitEndSampleThread(void* arglist)
{
    ++g_sampleWorkerCount;
    LaunchedSample* launched = static_cast<LaunchedSample*>(arglist);
    int elapsed = 0;
    if (launched->m_sample2.playSample) {
        while (!bInShutDown && gpSoundManager->DigitalReport(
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

// Windows Miles service operation. The WinCE counterpart service_sounds is
// a four-byte no-op attributed to SoundMgr.h:140 (dc 0xe6ef4); its records
// do not establish this nonempty definition's inline spelling or owner.
// Inlined in MemorySample and launch_sample; external consumers call the
// out-of-line body. Its Windows ownership is a platform inference; the CE
// header attribution remains recorded in dc_only.tsv.
VA(0x0059a7d0, 0x51)
MAC_ADDRESS(0x219268, 0x20)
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

VA(0x0059a830, 0x10)
DC_ADDRESS(0x14b7e0, 0x12)
DC_LOC(1068, 4)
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
        if (strcmp(g_savedMp3ResumePositions[slot].m_name, currentStream) == 0) {
            AIL_set_stream_position(
                MP3stream, g_savedMp3ResumePositions[slot].m_position);
            break;
        }
    }
    LeaveCriticalSection(&gpSoundManager->section_sound_call);
    LeaveCriticalSection(&gpSoundManager->section_MP3_change);
}

// Dead in retail (never called; SoD 3.1 /Od 0x6937e0, confirmed in Complete):
// nothing calls it, so the linker drops its body.
// The play-only worker, between ProcessMP3Stop and ProcessStopAndPlayMP3.
// No retail body: nothing starts it, so `/OPT:REF` drops it. Retail's mss32
// names are pulled `AIL_set_stream_position`, `AIL_start_stream`,
// `AIL_open_stream`, `AIL_set_stream_loop_count`, and the exact
// ProcessStopAndPlayMP3 by itself lists start, loop count, open
// (docs/vc6/external-order.md): a body compiled ahead of it opened a stream
// and then started it without setting a loop count. Dreamcast's line table
// leaves ninety source lines unrecorded between ProcessMP3Stop (1068..1071)
// and ProcessStopAndPlayMP3 (1162), for which its build emits nothing. The
// unoptimized SoD 3.1 game keeps the body itself, unreferenced, between
// restoreStreamPosition and ProcessStopAndPlayMP3 (/Od 0x6937e0), and it
// agrees: while a stream is open it reopens the current one silent,
// restores its position, starts it and ramps the volume up in ten steps,
// with no loop count. The name follows the other two workers'.
OD_ADDRESS(0x6937e0, 0x1b2)
void __cdecl ProcessMP3Play(void* nothing)
{
    EnterCriticalSection(&gpSoundManager->section_MP3_change);
    if (MP3stream && !bInShutDown && currentStream[0]) {
        EnterCriticalSection(&gpSoundManager->section_sound_call);
        char filename[100];
        sprintf(filename, "mp3\\%s.mp3", currentStream);
        MP3stream = AIL_open_stream(gpSoundManager->ds, filename, 0);
        if (MP3stream) {
            AIL_set_stream_volume(MP3stream, 0);
            gpSoundManager->MP3Playing = 1;
            AIL_service_stream(MP3stream, 1);
            restoreStreamPosition();
            AIL_start_stream(MP3stream);
            float volume = static_cast<float>(
                gpSoundManager->ConvertVolume(127, VOLUME_TYPE_MUSIC));
            if (volume != 0.0f) {
                float currentVolume = 0.0f;
                for (int step = 1; step < 10; ++step) {
                    if (bInShutDown)
                        break;
                    AIL_set_stream_volume(
                        MP3stream,
                        static_cast<int>(currentVolume += volume / 10.0f));
                    AIL_serve();
                    LeaveCriticalSection(&gpSoundManager->section_sound_call);
                    Sleep(100);
                    EnterCriticalSection(&gpSoundManager->section_sound_call);
                }
            }
        }
        LeaveCriticalSection(&gpSoundManager->section_sound_call);
    }
    LeaveCriticalSection(&gpSoundManager->section_MP3_change);
    _endthread();
}

VA(0x0059a840, 0x3BB)
DC_ADDRESS(0x14b7f4, 0xf4)
DC_LOC(1162, 123)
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
    sprintf(filename, DATA_COMPGEN(
        0x00684b34, mp3PathFormat, "mp3\\%s.mp3"), waitingStream);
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

// Mac ResumeStream and StartMP3 call ConvertVolume; Windows queues playback
// here and its playback thread converts the volume in
// ProcessStopAndPlayMP3.
VA(0x0059ac00, 0xA9)
DC_ADDRESS(0x14b8e8, 0x3c)
MAC_ADDRESS(0x219288, 0xf0)
DC_LOC(1288, 25)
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

VA(0x0059acb0, 0x355)
DC_ADDRESS(0x14b924, 0x50)
MAC_ADDRESS(0x21938c, 0x344)
DC_LOC(1343, 68)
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

VA(0x0059b010, 0x6A)
DC_ADDRESS(0x14b974, 0x10)
MAC_ADDRESS(0x2196d0, 0x30)
DC_LOC(1413, 17)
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
        if (strcmp(g_savedMp3ResumePositions[slot].m_name, currentStream) == 0) {
            g_savedMp3ResumePositions[slot].m_position =
                AIL_stream_position(MP3stream);
            break;
        }
    }
    // Retail bug: no bound check; a 51st distinct stream overruns the
    // 50-entry table.
    if (slot == g_mp3ResumePositionCount) {
        strcpy(g_savedMp3ResumePositions[slot].m_name, currentStream);
        g_savedMp3ResumePositions[slot].m_position =
            AIL_stream_position(MP3stream);
        ++g_mp3ResumePositionCount;
    }

    LeaveCriticalSection(&gpSoundManager->section_sound_call);
    LeaveCriticalSection(&gpSoundManager->section_MP3_name_change);
}

VA(0x0059b080, 0x215)
DC_ADDRESS(0x14b984, 0x74)
DC_LOC(1434, 48)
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
