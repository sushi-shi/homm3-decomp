#ifndef HOMM3_PLATFORM_SOUND_H
#define HOMM3_PLATFORM_SOUND_H

#include "fixed_ints.h"

// The game's sounds and music. A device plays samples, WAV files in
// memory that the game keeps a handful of handles for, and music, an MP3
// file by its game path. Volumes run from 0 to 127 and a loop count of 0
// means forever. On Windows each function is the original Miles Sound
// System call, inline here; elsewhere a mixer on the game's clock plays
// them (src/Platform/Sound.cpp). Miles ignores a null handle, and so does
// the mixer.
#ifdef _WIN32
#include <windows.h>
#include <Mss.h>
#endif

struct _SAMPLE;
struct _STREAM;

namespace platform {

typedef struct _SAMPLE* Sample;
typedef struct _STREAM* Music;

#ifdef _WIN32

typedef HDIGDRIVER SoundDevice;

// What sampleStatus and musicStatus tell.
enum SoundStatus { soundDone = SMP_DONE, soundPlaying = SMP_PLAYING, soundPaused = SMP_STOPPED };

inline void startSoundSystem() { AIL_startup(); }
inline void stopSoundSystem() { AIL_shutdown(); }
inline void serviceSound() { AIL_serve(); }

inline Sample allocateSample(SoundDevice device) { return AIL_allocate_sample_handle(device); }
inline void resetSample(Sample sample) { AIL_init_sample(sample); }
inline void setSampleFile(Sample sample, const void* wave)
{
    AIL_set_sample_file(sample, const_cast<void*>(wave), 0);
}
inline void setSampleLoops(Sample sample, i32 count) { AIL_set_sample_loop_count(sample, count); }
inline void setSampleVolume(Sample sample, i32 volume) { AIL_set_sample_volume(sample, volume); }
inline i32 sampleVolume(Sample sample) { return AIL_sample_volume(sample); }
inline i32 sampleStatus(Sample sample) { return AIL_sample_status(sample); }
inline void startSample(Sample sample) { AIL_start_sample(sample); }
// A paused sample can go on; an ended one cannot.
inline void pauseSample(Sample sample) { AIL_stop_sample(sample); }
inline void resumeSample(Sample sample) { AIL_resume_sample(sample); }
inline void endSample(Sample sample) { AIL_end_sample(sample); }

// Null if the file cannot be played.
inline Music openMusic(SoundDevice device, const char* path)
{
    return AIL_open_stream(device, const_cast<char*>(path), 0);
}

inline void closeMusic(Music music) { AIL_close_stream(music); }
inline void serviceMusic(Music music) { AIL_service_stream(music, 1); }
inline void startMusic(Music music) { AIL_start_stream(music); }
inline void pauseMusic(Music music, bool paused) { AIL_pause_stream(music, paused); }
inline i32 musicStatus(Music music) { return AIL_stream_status(music); }
inline void setMusicVolume(Music music, i32 volume) { AIL_set_stream_volume(music, volume); }
inline i32 musicVolume(Music music) { return AIL_stream_volume(music); }
inline void setMusicLoops(Music music, i32 count) { AIL_set_stream_loop_count(music, count); }
// A position means something only to setMusicPosition.
inline i32 musicPosition(Music music) { return AIL_stream_position(music); }
inline void setMusicPosition(Music music, i32 position) { AIL_set_stream_position(music, position); }

#else

struct SoundOutput;
typedef SoundOutput* SoundDevice;

enum SoundStatus { soundDone = 2, soundPlaying = 4, soundPaused = 8 };

inline void startSoundSystem() {}
void stopSoundSystem();
void serviceSound();
// Null if the host cannot play sound. On Windows soundmgr.cpp chooses
// among the Miles drivers itself.
SoundDevice openSoundDevice();

Sample allocateSample(SoundDevice device);
void resetSample(Sample sample);
void setSampleFile(Sample sample, const void* wave);
void setSampleLoops(Sample sample, i32 count);
void setSampleVolume(Sample sample, i32 volume);
i32 sampleVolume(Sample sample);
i32 sampleStatus(Sample sample);
void startSample(Sample sample);
void pauseSample(Sample sample);
void resumeSample(Sample sample);
void endSample(Sample sample);

Music openMusic(SoundDevice device, const char* path);
void closeMusic(Music music);
void serviceMusic(Music music);
void startMusic(Music music);
void pauseMusic(Music music, bool paused);
i32 musicStatus(Music music);
void setMusicVolume(Music music, i32 volume);
i32 musicVolume(Music music);
void setMusicLoops(Music music, i32 count);
i32 musicPosition(Music music);
void setMusicPosition(Music music, i32 position);

#endif

}

#endif
