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
#include "resourcemanager.h"
#include "sample.h"
#include "smackmgr.h"
#include "terrain.h"

// The 12-byte packet launch_sample heap-allocates (`new`, push 0xc) and
// hands to its wait thread: a SAMPLE2 followed by the wait time, laid
// out at +0/+4/+8 exactly as retail stores them. Name unattested.
struct LaunchedSample {
    SAMPLE2 m_sample2;
    int m_maxTime;
};

// The PC resume cache stores the stream name and playback position.
// ThreadStopMP3 at 0x59b080 walks 0x108-byte records. The trailing
// dword receives the result of AIL_stream_position.
struct MP3ResumePosition {
    char m_name[260];
    int m_position;
};

// Dreamcast names the SCS row SampleChannelStruct at 0x1cfb00.
// The same four triples occupy 0x684ab8..0x684ae7 in Complete.
// MemorySample takes the next free slot or advances the steal cursor.
struct SampleChannelStruct {
    int m_first;
    int m_end;   // one past the last slot
    int m_next;  // the round-robin steal cursor
};

// SoD 3.1 (replaced in Complete): the first format is 22050 Hz mono;
// Complete starts at 44100 Hz stereo.
DATA(0x00684aa8) int g_soundSampleRate = 22050;
DATA(0x00684aac) int g_soundBitsPerSample = SOUND_BITS_PER_SAMPLE_16;
DATA(0x00684ab0) int g_soundOutputChannels = 1;
// Mac 21873c..2187dc builds groups {0}, {1..4}, {5..12}; this Windows
// table has an extra singleton group. The four/eight-channel groups are
// therefore categories 1/2 on Mac and 2/3 here (e.g. spell launch_sample).
// Open updates the final group's m_end at 0x684ae0 after allocating handles.
DATA(0x00684ab8) SampleChannelStruct SCS[SOUND_CHANNEL_COUNT] = {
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
// PCM format openSound hands the Miles digital driver. Names fit retail's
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
OD_ADDRESS(0x691ee0, 0x116)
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
            SwitchAmbientMusic(giTerrainToMusicTrack[gpAdvManager->lastTerrain]);
        }
    } else {
        StopMP3();
    }
    LeaveCriticalSection(&section_sound_call);
    LeaveCriticalSection(&section_MP3_change);
}

// Evidence: SoD 3.1 /Od 0x692040 reads gConfig's music and sound settings
// in place. Dreamcast's line table and scopes show every single-statement
// if body braced (soundmgr.cpp:128-133, 140-145, 146-149, 151-154: the
// brace lines unrecorded, two scopes per body). The braces bring the body
// to 178 IL tuples, past the auto-inline save limit of 175, so the game
// calls it out of line from SetMusicVolume, ModifySample, MemorySample and
// ProcessStopAndPlayMP3.
VA(0x005996c0, 0x97)
DC_ADDRESS(0x14b170, 0x7c)
MAC_ADDRESS(0x218434, 0xdc)
DC_LOC(121, 39)
int soundManager::ConvertVolume(int iVolumeValue, int iVolumeType)
{
    int result = 0;
    if (iVolumeType == VOLUME_TYPE_MUSIC) {
        if (gConfig.musicOn >= 1 && gConfig.musicOn <= 10) {
            result = iVolumeValue * (gConfig.musicOn + 1) / 10;
            if (result < 1) {
                result = 1;
            }
        }
    } else {
        if (gConfig.soundOn >= 1 && gConfig.soundOn <= 10) {
            result = iVolumeValue * (gConfig.soundOn + 1) / 10;
            if (result < 1) {
                result = 1;
            }
        }
    }
    if (result < 0) {
        result = 0;
    }
    if (result > 127) {
        result = 127;
    }
    return result;
}

VA(0x00599760, 0x67)
DC_ADDRESS(0x14b1ec, 0x52)
MAC_ADDRESS(0x218510, 0x68)
OD_ADDRESS(0x692120, 0xb2)
DC_LOC(165, 25)
soundManager::soundManager()
    : MP3Playing(0)
{
    status = 0;
    memset(iLastVolume, 0, sizeof(iLastVolume));
    memset(&m_samplesEnabled, 0, sizeof(m_samplesEnabled) + sizeof(m_sampleHandles) + sizeof(m_sampleNum));
    m_playSounds = 0;
    ds = NULL;
    bChangeSounds = 0;
    InitializeCriticalSection(&section_sound_call);
    InitializeCriticalSection(&section_MP3_change);
    InitializeCriticalSection(&section_MP3_name_change);
}

// SoD 3.1 calls this file-local helper at 0x692360 from Open. Complete
// expands it, including both attempts to switch to waveOut.
static HDIGDRIVER openSound()
{
    HDIGDRIVER driver;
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

        // Dead in retail (never read; SoD 3.1 /Od 0x69240c, unconfirmed in Complete):
        // Miles still obtains its window before the driver is opened.
        HWND window = AIL_HWND();
        openResult = AIL_waveOutOpen(&driver, NULL, -1, &g_driverFormat.wf);
        if (!openResult) {
            strcpy(description, DATA_COMPGEN(
                0x00684b28, soundDevicePrefix, "Device: "));
            AIL_digital_configuration(
                driver, NULL, NULL, description + strlen(description));
            if (!AIL_get_preference(DIG_USE_WAVEOUT)
                && strstr(description, DATA_COMPGEN(
                    0x00684b1c, emulatedDeviceMarker, "Emulated"))) {
                AIL_waveOutClose(driver);
                // Both PC builds set this here and again on the fallback path.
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
    // Dead in retail (never read; SoD 3.1 /Od 0x6924fb, unconfirmed in Complete):
    // The failed driver is cleared before the literal null return.
    driver = NULL;
    return NULL;
}

// The DC body is much smaller because it uses ds_engine; Complete performs
// the PC waveOut preference fallback, Smacker/Bink binding and twelve-handle
// allocation here.
VA(0x005997d0, 0x2BF)
DC_ADDRESS(0x14b240, 0x30)
MAC_ADDRESS(0x218578, 0x160)  // vtable slot + Device: string
OD_ADDRESS(0x692200, 0x115)
DC_LOC(322, 56)
int soundManager::Open(int newPriority)
{
    m_currentTerrainMusic = 0xff;
    memset(&m_samplesEnabled, 0,
           sizeof(m_samplesEnabled) + sizeof(m_sampleHandles) + sizeof(m_sampleNum));

    if (!gbNoSound) {
        AIL_startup();
        if (!gbDontTryDigital && !ds)
            ds = openSound();

        if (!ds) {
            gConfig.soundOn = 0;
        } else {
            LPDIRECTSOUNDBUFFER buffer = static_cast<LPDIRECTSOUNDBUFFER>(
                gpSoundManager->ds->lppdsb);
            if (buffer)
                buffer->SetVolume(0);
            SmackSoundUseMSS(gpSoundManager->ds);
            BinkSoundUseMiles(gpSoundManager->ds);
        }
        m_playSounds = 1;

        AllocateSampleHandles();
        m_samplesEnabled = 1;
    }

    id = 16;
    priority = -1;
    status = STATUS_ACTIVE;
    strcpy(cMgrName, DATA_COMPGEN(
        0x00684b0c, soundManagerName, "soundManager"));
    return 0;
}

// Mac open retains this boundary; its native channel/group setup differs
// from the Windows Miles handle allocation below.
MAC_ADDRESS(0x2186d8, 0x11c)
void soundManager::AllocateSampleHandles()
{
    if (gbNoSound)
        return;
    if (!ds)
        return;

    int count;
    for (count = 0; count < 12; ++count) {
        m_sampleHandles[count] = AIL_allocate_sample_handle(ds);
        if (!m_sampleHandles[count])
            break;
    }
    m_sampleNum = count;
    SCS[SOUND_CHANNEL_COUNT - 1].m_end = count;
}

VA(0x00599a90, 0xF1)
DC_ADDRESS(0x14b270, 0x34)
MAC_ADDRESS(0x2187f4, 0xf4)
OD_ADDRESS(0x692620, 0x15b)
DC_LOC(410, 52)
void soundManager::Close()
{
    int i;

    if (status != STATUS_ACTIVE)
        return;

    gpSoundManager->m_playSounds = 1;
    gbGoSolo = false;
    VideoShutDown();

    if (!gbNoSound) {
        for (i = 0; i < 20 && g_sampleWorkerCount > 0; ++i) {
            DEBUG_TRACE(("Waiting %d msec for threads to close...",
                         (i + 1) * 50));
            Sleep(50);
        }

        EnterCriticalSection(&section_MP3_change);
        EnterCriticalSection(&section_sound_call);
        if (MP3stream) {
            AIL_pause_stream(MP3stream, 1);
            AIL_close_stream(MP3stream);
            MP3stream = NULL;
        }
        for (i = 0; i < m_sampleNum; ++i)
            AIL_end_sample(m_sampleHandles[i]);
        m_samplesEnabled = 0;
        AIL_serve();
        Sleep(1);
        AIL_shutdown();
        LeaveCriticalSection(&section_sound_call);
        LeaveCriticalSection(&section_MP3_change);
    }

    status = 0;
    gbNoSound = 1;
}

// Shares the zero-return body.
DC_ADDRESS(0x14b2a4, 0x4)
MAC_ADDRESS(0x2188e8, 0x8)
DC_LOC(464, 2)  // DC stub
int soundManager::Main(message& msg)
{
    return 0;
}

// Complete's desktop activation pair: AppWndProc's WM_ACTIVATEAPP calls
// PauseSamples on deactivation and ResumeSamples on reactivation.
VA(0x00599b90, 0xAB)
OD_ADDRESS(0x692800, 0xcf)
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
OD_ADDRESS(0x692910, 0xbf)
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

VA(0x00599d90, 0xEA)
DC_ADDRESS(0x14b2a8, 0x18)
MAC_ADDRESS(0x2188f0, 0x78)
OD_ADDRESS(0x692a00, 0xb9)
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
OD_ADDRESS(0x692af0, 0x58)
DC_LOC(556, 14)
void soundManager::StopSample(HSAMPLE inSample)
{
    if (gbNoSound || !ds || !inSample)
        return;
    EnterCriticalSection(&section_sound_call);
    AIL_end_sample(inSample);
    LeaveCriticalSection(&section_sound_call);
}

VA(0x00599ec0, 0x7F)
DC_ADDRESS(0x14b2d8, 0xa4)
MAC_ADDRESS(0x2189b8, 0x90)
OD_ADDRESS(0x692b60, 0x63)
DC_LOC(572, 20)
void soundManager::WaitSample(HSAMPLE sample, int time)
{
    if (time < 0)
        time = 4000;
    unsigned long deadline = GameTime::Get() + time;
    while (gpSoundManager->DigitalReport(sample, SAMPLE_INFO_PLAYING)
           && !GameTime::IsPast(deadline)) {
        Process1WindowsMessage();
        PollSound();
    }
}

VA(0x00599f40, 0xE1)
DC_ADDRESS(0x14b37c, 0xb0)
MAC_ADDRESS(0x218a48, 0x100)
OD_ADDRESS(0x692be0, 0x10b)
DC_LOC(597, 55)
void soundManager::ModifySample(HSAMPLE inSample, short sFunction, long value)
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
OD_ADDRESS(0x692d30, 0x9b)
long soundManager::DigitalReport(HSAMPLE inSample, short operation)
{
    if (gbNoSound)
        return 0;
    if (!ds)
        return 0;
    if (!inSample)
        return 0;

    long result = 0;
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
OD_ADDRESS(0x692e00, 0xbc)
DC_LOC(691, 39)
void soundManager::AdjustSoundVolumes()
{
    HSAMPLE handle;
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
OD_ADDRESS(0x692ef0, 0x40)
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
OD_ADDRESS(0x692f40, 0x38)
DC_LOC(751, 6)
void soundManager::SwitchAmbientMusic(int newMusicFileId)
{
    if (newMusicFileId >= 2 && newMusicFileId <= 10)
        StartMP3(ambientFile[newMusicFileId - 2], 0, false);
}

VA(0x0059a210, 0x1DB)
DC_ADDRESS(0x14b528, 0x11c)
MAC_ADDRESS(0x218d54, 0x194)
OD_ADDRESS(0x692f90, 0x214)
DC_LOC(759, 99)
HSAMPLE soundManager::MemorySample(sample* sPtr)
{
    MemorySampleStructure* memSample;
    HSAMPLE handle;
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

    range = &SCS[memSample->memCindex];
    EnterCriticalSection(&section_sound_call);
    for (slot = range->m_first; slot < range->m_end; slot++) {
        if (AIL_sample_status(m_sampleHandles[slot]) == SMP_DONE)
            break;
    }
    if (slot == range->m_end) {
        if (memSample->memCindex == SOUND_CHANNEL_COUNT) {
            LeaveCriticalSection(&section_sound_call);
            return NULL;
        }
        slot = range->m_next++;
        if (range->m_next >= range->m_end)
            slot = range->m_next = range->m_first;
        StopSample(m_sampleHandles[slot]);
    }

    handle = m_sampleHandles[slot];
    iLastVolume[slot] = static_cast<short>(memSample->memVolume);
    AIL_init_sample(handle);
    AIL_set_sample_file(handle, memSample->m_data, 0);
    AIL_set_sample_loop_count(handle, memSample->memLooping);
    if (gConfig.soundOn)
        AIL_set_sample_volume(handle, ConvertVolume(memSample->memVolume, VOLUME_TYPE_SOUND));
    else
        AIL_set_sample_volume(handle, 0);
    AIL_start_sample(handle);
    memSample->memHSample = handle;
    LeaveCriticalSection(&section_sound_call);

    gpSoundManager->service_sounds();
    return handle;
}

VA(0x0059a3f0, 0x15)
DC_ADDRESS(0x14b644, 0x16)
MAC_ADDRESS(0x218ee8, 0x20)
OD_ADDRESS(0x693230, 0x2d)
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
OD_ADDRESS(0x693270, 0x43)
DC_LOC(877, 15)
void ClearMemSample(SAMPLE2 sample2)
{
    if (sample2.resSample && !bInShutDown) {
        gpSoundManager->StopSample(sample2.playSample);
        ResourceManager::Dispose(sample2.resSample);
    }
    // Dead in retail (never read; SoD 3.1 /Od 0x6932a5, unconfirmed in Complete):
    // The sample pair was passed by value.
    sample2.resSample = NULL;
}

VA(0x0059a470, 0x43)
DC_ADDRESS(0x14b698, 0x54)
MAC_ADDRESS(0x218f58, 0xa8)
OD_ADDRESS(0x6932d0, 0x67)
DC_LOC(894, 14)
SAMPLE2 LoadPlaySample(const char* cSampleName)
{
    SAMPLE2 memSample;
    if (!cSampleName)
        return NULL_SAMPLE2;
    memSample.resSample = ResourceManager::GetSample(cSampleName);
    if (!memSample.resSample)
        return NULL_SAMPLE2;
    memSample.resSample->memSample.memCindex = 2;
    memSample.playSample = gpSoundManager->MemorySample(memSample.resSample);
    return memSample;
}

VA(0x0059a4c0, 0xCE)
DC_ADDRESS(0x14b6ec, 0x94)
MAC_ADDRESS(0x219000, 0xa0)
OD_ADDRESS(0x693350, 0x74)
DC_LOC(911, 22)
void WaitEndSample(SAMPLE2 sample2, int iMilliWait)
{
    if (iMilliWait < 0)
        iMilliWait = 4000;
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

// The thread entry launch_sample hands to _beginthread (retail 0x59a6b0,
// reached by the address-take at 0x59a68e); the name is provisional.
static void __cdecl waitEndSampleThread(void* arglist);

VA(0x0059a590, 0x112)
DC_ADDRESS(0x14b780, 0x5e)
MAC_ADDRESS(0x219150, 0x118)
OD_ADDRESS(0x6933f0, 0x109)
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
// It is file-local: SoD 3.1 links this /Od body (0x693540) without an
// incremental-link jump.
VA(0x0059a6b0, 0x113)  // address-taken + packet layout, retail-only
OD_ADDRESS(0x693540, 0xac)
static void __cdecl waitEndSampleThread(void* arglist)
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
OD_ADDRESS(0x693620, 0x75)
void soundManager::service_sounds()
{
    EnterCriticalSection(&section_sound_call);
    AIL_serve();
    if (MP3stream) {
        if (gpSoundManager->MP3Playing) {
            if (!bInShutDown)
                AIL_service_stream(MP3stream, 1);
        }
    }
    Sleep(1);
    LeaveCriticalSection(&section_sound_call);
}

VA(0x0059a830, 0x10)
DC_ADDRESS(0x14b7e0, 0x12)
OD_ADDRESS(0x6936c0, 0x20)
DC_LOC(1068, 4)
void __cdecl ProcessMP3Stop(void* nothing)
{
    gpSoundManager->ThreadStopMP3();
    _endthread();
}

// Get the saved position for this track and seek the open stream to it.
//
// Evidence: the Chinese SoD jumps for GetMP3Position at 0x6936f0
// and SaveMP3Position at 0x693f00 both fit this pair of names. The
// searches use the same stream name and saved position table. The
// spellings are inferred, as no original symbol strings survive here.
void GetMP3Position()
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
// GetMP3Position and ProcessStopAndPlayMP3 (/Od 0x6937e0), and it
// agrees: while a stream is open it reopens the current one silent,
// restores its position, starts it and ramps the volume up in ten steps,
// with no loop count. The name follows the other two workers'. The
// Chinese SoD jump requires bucket 3879. ProcessMP3Play(void*) gives
// 6978, so the exact worker name or signature is still unknown.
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
            GetMP3Position();
            AIL_start_stream(MP3stream);
            float volume = static_cast<float>(
                gpSoundManager->ConvertVolume(127, VOLUME_TYPE_MUSIC));
            if (volume != 0.0f) {
                float currentVolume = 0.0f;
                for (int step = 1; step < 10; ++step) {
                    if (bInShutDown)
                        break;
                    currentVolume += volume / 10.0f;
                    AIL_set_stream_volume(MP3stream, static_cast<int>(currentVolume));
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
OD_ADDRESS(0x693a00, 0x33a)
DC_LOC(1162, 123)
void __cdecl ProcessStopAndPlayMP3(void* nothing)
{
    char temp[100];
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
    sprintf(temp, DATA_COMPGEN(
        0x00684b34, mp3PathFormat, "mp3\\%s.mp3"), waitingStream);
    waitingStream[0] = 0;
    LeaveCriticalSection(&gpSoundManager->section_MP3_name_change);

    if (volume && !bInShutDown) {
        gpSoundManager->MP3Playing = 1;
        EnterCriticalSection(&gpSoundManager->section_sound_call);
        MP3stream = AIL_open_stream(gpSoundManager->ds, temp, 0);
        if (MP3stream && !bInShutDown && gbForegroundApp) {
            AIL_set_stream_volume(
                MP3stream, currentLoop ? volume : 0);
            AIL_set_stream_loop_count(MP3stream, currentLoop);
            AIL_service_stream(MP3stream, 1);

            if (!currentLoop) {
                GetMP3Position();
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
OD_ADDRESS(0x693e10, 0xb9)
DC_LOC(1288, 25)
void soundManager::ResumeStream()
{
    EnterCriticalSection(&section_MP3_name_change);
    if (currentStream[0] != 0 && !bInShutDown) {
        strcpy(waitingStream, currentStream);
        waitingLoop = currentLoop;
        LeaveCriticalSection(&section_MP3_name_change);
        EnterCriticalSection(&section_sound_call);
        AIL_serve();
        LeaveCriticalSection(&section_sound_call);
        if (!bInShutDown)
            _beginthread(ProcessStopAndPlayMP3, 0, NULL);
    } else {
        LeaveCriticalSection(&section_MP3_name_change);
    }
}

void SaveMP3Position()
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

VA(0x0059acb0, 0x355)
DC_ADDRESS(0x14b924, 0x50)
MAC_ADDRESS(0x21938c, 0x344)
OD_ADDRESS(0x694050, 0x19c)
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
            if (streamStatus != SMP_PLAYING) {
                if (bStopSamples)
                    StopAllSamples(1);
                ResumeStream();
            }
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
            if (!bInShutDown)
                _beginthread(ProcessStopAndPlayMP3, 0, NULL);
        }
    } else {
        LeaveCriticalSection(&section_MP3_name_change);
    }
}

VA(0x0059b010, 0x6A)
DC_ADDRESS(0x14b974, 0x10)
MAC_ADDRESS(0x2196d0, 0x30)
OD_ADDRESS(0x694260, 0x97)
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

VA(0x0059b080, 0x215)
DC_ADDRESS(0x14b984, 0x74)
OD_ADDRESS(0x694320, 0x147)
DC_LOC(1434, 48)
void soundManager::ThreadStopMP3()
{
    EnterCriticalSection(&section_MP3_change);
    EnterCriticalSection(&section_sound_call);
    if (MP3stream && MP3Playing && !bInShutDown) {
        SaveMP3Position();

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
