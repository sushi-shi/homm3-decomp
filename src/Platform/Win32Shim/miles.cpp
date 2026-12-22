// Temporary: Miles before the platform's audio backend. Opening the sound
// driver fails, as on a Windows machine without sound, and the game runs
// silent.
#define NOMINMAX
#include <windows.h>
#include <Mss.h>

S32 AIL_preference[N_PREFS];

S32 AIL_set_preference(U32 number, S32 value)
{
    S32 previous = AIL_preference[number];
    AIL_preference[number] = value;
    return previous;
}

S32 AIL_startup(void) { return 1; }
void AIL_shutdown(void) {}
HWND AIL_HWND(void) { return nullptr; }
void AIL_serve(void) {}
S32 AIL_waveOutOpen(HDIGDRIVER* driver, void*, S32, LPWAVEFORMAT)
{
    *driver = nullptr;
    return -1;
}
void AIL_waveOutClose(HDIGDRIVER) {}
void AIL_digital_configuration(HDIGDRIVER, S32*, S32*, char* string)
{
    if (string)
        *string = 0;
}
HSAMPLE AIL_allocate_sample_handle(HDIGDRIVER) { return nullptr; }
void AIL_init_sample(HSAMPLE) {}
S32 AIL_set_sample_file(HSAMPLE, const void*, S32) { return 0; }
void AIL_set_sample_loop_count(HSAMPLE, S32) {}
void AIL_set_sample_volume(HSAMPLE, S32) {}
S32 AIL_sample_volume(HSAMPLE) { return 0; }
void AIL_start_sample(HSAMPLE) {}
void AIL_stop_sample(HSAMPLE) {}
void AIL_resume_sample(HSAMPLE) {}
void AIL_end_sample(HSAMPLE) {}
U32 AIL_sample_status(HSAMPLE) { return SMP_DONE; }
HSTREAM AIL_open_stream(HDIGDRIVER, char*, S32) { return nullptr; }
void AIL_close_stream(HSTREAM) {}
S32 AIL_service_stream(HSTREAM, S32) { return 0; }
void AIL_start_stream(HSTREAM) {}
void AIL_pause_stream(HSTREAM, S32) {}
S32 AIL_stream_status(HSTREAM) { return SMP_DONE; }
void AIL_set_stream_volume(HSTREAM, S32) {}
S32 AIL_stream_volume(HSTREAM) { return 0; }
void AIL_set_stream_loop_count(HSTREAM, S32) {}
S32 AIL_stream_position(HSTREAM) { return 0; }
void AIL_set_stream_position(HSTREAM, S32) {}
