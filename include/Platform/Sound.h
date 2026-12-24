#ifndef HOMM3_PLATFORM_SOUND_H
#define HOMM3_PLATFORM_SOUND_H

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The game's sounds and music. A device plays samples, WAV files in
// memory that the game keeps a handful of handles for, and music, an MP3
// file by its game path. Volumes run from 0 to 127 and a loop count of 0
// means forever. On Windows this is the Miles Sound System; elsewhere a
// mixer on the game's clock plays them. Miles ignores a null handle, and
// so does the mixer.
struct _SAMPLE;
struct _STREAM;

namespace platform {

typedef struct _SAMPLE* Sample;
typedef struct _STREAM* Music;

struct SoundOutput;
typedef SoundOutput* SoundDevice;

// What sampleStatus and musicStatus tell, in Miles' numbers.
enum SoundStatus { soundDone = 2, soundPlaying = 4, soundPaused = 8 };

void PLATFORM_CALL startSoundSystem();
void PLATFORM_CALL stopSoundSystem();
void PLATFORM_CALL serviceSound();

// The device for the samples, the music and the sound of the movies. Null
// if the computer cannot play sound.
SoundDevice PLATFORM_CALL openSoundDevice();

Sample PLATFORM_CALL allocateSample(SoundDevice device);
void PLATFORM_CALL resetSample(Sample sample);
void PLATFORM_CALL setSampleFile(Sample sample, const void* wave);
void PLATFORM_CALL setSampleLoops(Sample sample, i32 count);
void PLATFORM_CALL setSampleVolume(Sample sample, i32 volume);
i32 PLATFORM_CALL sampleVolume(Sample sample);
i32 PLATFORM_CALL sampleStatus(Sample sample);
void PLATFORM_CALL startSample(Sample sample);
// A paused sample can go on; an ended one cannot.
void PLATFORM_CALL pauseSample(Sample sample);
void PLATFORM_CALL resumeSample(Sample sample);
void PLATFORM_CALL endSample(Sample sample);

// Null if the file cannot be played.
Music PLATFORM_CALL openMusic(SoundDevice device, const char* path);
void PLATFORM_CALL closeMusic(Music music);
void PLATFORM_CALL serviceMusic(Music music);
void PLATFORM_CALL startMusic(Music music);
void PLATFORM_CALL pauseMusic(Music music, bool paused);
i32 PLATFORM_CALL musicStatus(Music music);
void PLATFORM_CALL setMusicVolume(Music music, i32 volume);
i32 PLATFORM_CALL musicVolume(Music music);
void PLATFORM_CALL setMusicLoops(Music music, i32 count);
// A position means something only to setMusicPosition.
i32 PLATFORM_CALL musicPosition(Music music);
void PLATFORM_CALL setMusicPosition(Music music, i32 position);

}

#endif
