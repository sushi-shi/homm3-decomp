#ifndef HOMM3_SAMPLE_H
#define HOMM3_SAMPLE_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
#include "resource.h"

struct _SAMPLE;  // a playback handle (Platform/Sound.h)

// Samples load at full volume before the sound manager applies user settings.
#define MILES_MAX_VOLUME 127

// The first play counts. Zero keeps a sample or music stream looping.
#define MILES_LOOP_FOREVER 0
#define MILES_PLAY_ONCE 1

// The sample owns the audio bytes. The sound manager assigns the handle
// when it starts playback.
struct MemorySampleStructure {
    _SAMPLE* memHSample;
    char* m_data;
    u32 m_size;
    // Sound-channel range, volume, and loop count for playback.
    i32 memCindex;
    i32 memVolume;
    i32 memLooping;
};

class sample : public resource {
public:
    MemorySampleStructure memSample;

    sample(utf8::View newName, char* src, i32 len,
           i32 channel, i32 volume, i32 loop);
    virtual ~sample();
    virtual i32 get_memory_usage() const;
};

#endif
