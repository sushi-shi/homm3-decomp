// Temporary: the Miles Sound System 5 calls of soundmgr.cpp. The driver,
// sample and stream records are opaque except for the DirectSound buffer
// the game reads from the driver. src/Platform/Win32Shim/miles.cpp mixes
// them through the host's audio backend.
#ifndef HOMM3_PLATFORM_WIN32SHIM_MSS_H
#define HOMM3_PLATFORM_WIN32SHIM_MSS_H

#include <windows.h>

typedef unsigned int U32;
typedef int S32;
typedef unsigned short U16;
typedef short S16;
typedef unsigned char U8;
typedef signed char S8;

#define SMP_FREE 0x0001
#define SMP_DONE 0x0002
#define SMP_PLAYING 0x0004
#define SMP_STOPPED 0x0008

#define DIG_USE_WAVEOUT 15
#define DIG_USE_MSS_MIXER 33
#define DIG_DS_FRAGMENT_SIZE 34
#define N_PREFS 40

#define WAVE_FORMAT_PCM 1
typedef struct waveformat_tag {
    WORD wFormatTag;
    WORD nChannels;
    DWORD nSamplesPerSec;
    DWORD nAvgBytesPerSec;
    WORD nBlockAlign;
} WAVEFORMAT, *LPWAVEFORMAT;

typedef struct pcmwaveformat_tag {
    WAVEFORMAT wf;
    WORD wBitsPerSample;
} PCMWAVEFORMAT;

typedef struct _DIG_DRIVER {
    void* lppdsb;
} DIG_DRIVER, *HDIGDRIVER;
typedef struct _SAMPLE* HSAMPLE;
typedef struct _STREAM* HSTREAM;

#ifdef __cplusplus
extern "C" {
#endif
extern S32 AIL_preference[N_PREFS];
#define AIL_get_preference(number) (AIL_preference[number])
S32 AIL_set_preference(U32 number, S32 value);
S32 AIL_startup(void);
void AIL_shutdown(void);
HWND AIL_HWND(void);
void AIL_serve(void);
S32 AIL_waveOutOpen(HDIGDRIVER* driver, void* waveOut, S32 deviceId, LPWAVEFORMAT format);
void AIL_waveOutClose(HDIGDRIVER driver);
void AIL_digital_configuration(HDIGDRIVER driver, S32* rate, S32* format, char* string);

HSAMPLE AIL_allocate_sample_handle(HDIGDRIVER driver);
void AIL_init_sample(HSAMPLE sample);
S32 AIL_set_sample_file(HSAMPLE sample, const void* fileImage, S32 block);
void AIL_set_sample_loop_count(HSAMPLE sample, S32 count);
void AIL_set_sample_volume(HSAMPLE sample, S32 volume);
S32 AIL_sample_volume(HSAMPLE sample);
void AIL_start_sample(HSAMPLE sample);
void AIL_stop_sample(HSAMPLE sample);
void AIL_resume_sample(HSAMPLE sample);
void AIL_end_sample(HSAMPLE sample);
U32 AIL_sample_status(HSAMPLE sample);

HSTREAM AIL_open_stream(HDIGDRIVER driver, char* filename, S32 streamMemory);
void AIL_close_stream(HSTREAM stream);
S32 AIL_service_stream(HSTREAM stream, S32 fillup);
void AIL_start_stream(HSTREAM stream);
void AIL_pause_stream(HSTREAM stream, S32 onoff);
S32 AIL_stream_status(HSTREAM stream);
void AIL_set_stream_volume(HSTREAM stream, S32 volume);
S32 AIL_stream_volume(HSTREAM stream);
void AIL_set_stream_loop_count(HSTREAM stream, S32 count);
S32 AIL_stream_position(HSTREAM stream);
void AIL_set_stream_position(HSTREAM stream, S32 offset);
#ifdef __cplusplus
}
#endif

#endif
