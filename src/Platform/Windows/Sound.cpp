// RAD's headers define macros with the names of our integer types, so they
// come first.
#include "PlatformTypes.h"
#include <dsound.h>
#include <Mss.h>
#include <SMACK.H>
#include <bink.h>

#include "Platform/Sound.h"

#include <string.h>

#include "Handles.h"

namespace platform {

HOMM3_SAME_NUMBER(soundDone, SMP_DONE);
HOMM3_SAME_NUMBER(soundPlaying, SMP_PLAYING);
HOMM3_SAME_NUMBER(soundPaused, SMP_STOPPED);

namespace {

HDIGDRIVER native(SoundDevice device)
{
    return reinterpret_cast<HDIGDRIVER>(device);
}

// DirectSound comes first. If it does not open or only emulates, waveOut
// takes its place, and further failures halve the sample rate.
HDIGDRIVER openDriver()
{
    const i32 bytesPerSample = 2;
    const i32 channels = 2;

    AIL_set_preference(DIG_USE_WAVEOUT, 0);
    AIL_set_preference(DIG_USE_MSS_MIXER, 1);
    AIL_set_preference(DIG_DS_FRAGMENT_SIZE, 100);

    i32 sampleRate = 44100;
    while (sampleRate >= 11025) {
        PCMWAVEFORMAT format;
        format.wf.wFormatTag = WAVE_FORMAT_PCM;
        format.wf.nChannels = static_cast<WORD>(channels);
        format.wf.nSamplesPerSec = sampleRate;
        format.wf.nAvgBytesPerSec = sampleRate * bytesPerSample * channels;
        format.wf.nBlockAlign = static_cast<WORD>(bytesPerSample * channels);
        format.wBitsPerSample = static_cast<WORD>(bytesPerSample * 8);

        // Obtain the Miles window before opening the driver.
        AIL_HWND();
        HDIGDRIVER driver;
        const bool opened = AIL_waveOutOpen(&driver, NULL, -1, &format.wf) == 0;
        if (opened) {
            char description[128];
            AIL_digital_configuration(driver, NULL, NULL, description);
            if (AIL_get_preference(DIG_USE_WAVEOUT) || !strstr(description, "Emulated"))
                return driver;
            AIL_waveOutClose(driver);
        }
        if (!AIL_get_preference(DIG_USE_WAVEOUT))
            AIL_set_preference(DIG_USE_WAVEOUT, 1);
        else
            sampleRate /= 2;
    }
    return NULL;
}

}

void PLATFORM_CALL startSoundSystem()
{
    AIL_startup();
}

void PLATFORM_CALL stopSoundSystem()
{
    AIL_shutdown();
}

void PLATFORM_CALL serviceSound()
{
    AIL_serve();
}

SoundDevice PLATFORM_CALL openSoundDevice()
{
    const HDIGDRIVER driver = openDriver();
    if (!driver)
        return NULL;
    IDirectSoundBuffer* const buffer = static_cast<IDirectSoundBuffer*>(driver->lppdsb);
    if (buffer)
        buffer->SetVolume(0);
    // The movies play on the same device.
    SmackSoundUseMSS(driver);
    BinkSoundUseMiles(driver);
    return reinterpret_cast<SoundDevice>(driver);
}

Sample PLATFORM_CALL allocateSample(SoundDevice device)
{
    return AIL_allocate_sample_handle(native(device));
}

void PLATFORM_CALL resetSample(Sample sample)
{
    AIL_init_sample(sample);
}

void PLATFORM_CALL setSampleFile(Sample sample, const void* wave)
{
    AIL_set_sample_file(sample, const_cast<void*>(wave), 0);
}

void PLATFORM_CALL setSampleLoops(Sample sample, i32 count)
{
    AIL_set_sample_loop_count(sample, count);
}

void PLATFORM_CALL setSampleVolume(Sample sample, i32 volume)
{
    AIL_set_sample_volume(sample, volume);
}

i32 PLATFORM_CALL sampleVolume(Sample sample)
{
    return AIL_sample_volume(sample);
}

i32 PLATFORM_CALL sampleStatus(Sample sample)
{
    return AIL_sample_status(sample);
}

void PLATFORM_CALL startSample(Sample sample)
{
    AIL_start_sample(sample);
}

void PLATFORM_CALL pauseSample(Sample sample)
{
    AIL_stop_sample(sample);
}

void PLATFORM_CALL resumeSample(Sample sample)
{
    AIL_resume_sample(sample);
}

void PLATFORM_CALL endSample(Sample sample)
{
    AIL_end_sample(sample);
}

Music PLATFORM_CALL openMusic(SoundDevice device, const char* path)
{
    return AIL_open_stream(native(device), const_cast<char*>(path), 0);
}

void PLATFORM_CALL closeMusic(Music music)
{
    AIL_close_stream(music);
}

void PLATFORM_CALL serviceMusic(Music music)
{
    AIL_service_stream(music, 1);
}

void PLATFORM_CALL startMusic(Music music)
{
    AIL_start_stream(music);
}

void PLATFORM_CALL pauseMusic(Music music, bool paused)
{
    AIL_pause_stream(music, paused);
}

i32 PLATFORM_CALL musicStatus(Music music)
{
    return AIL_stream_status(music);
}

void PLATFORM_CALL setMusicVolume(Music music, i32 volume)
{
    AIL_set_stream_volume(music, volume);
}

i32 PLATFORM_CALL musicVolume(Music music)
{
    return AIL_stream_volume(music);
}

void PLATFORM_CALL setMusicLoops(Music music, i32 count)
{
    AIL_set_stream_loop_count(music, count);
}

i32 PLATFORM_CALL musicPosition(Music music)
{
    return AIL_stream_position(music);
}

void PLATFORM_CALL setMusicPosition(Music music, i32 position)
{
    AIL_set_stream_position(music, position);
}

}
