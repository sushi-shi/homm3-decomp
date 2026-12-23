#ifndef HOMM3_SAMPLE_H
#define HOMM3_SAMPLE_H

#include "fixed_ints.h"
#include "resource.h"

struct _SAMPLE;  // Miles sample handle

// Samples load at full volume before the sound manager applies user settings.
#define MILES_MAX_VOLUME 127

// Miles counts the first play. Zero keeps a sample or music stream looping.
#define MILES_LOOP_FOREVER 0
#define MILES_PLAY_ONCE 1

// The sample owns the audio bytes. The sound manager assigns the Miles
// handle when it starts playback.
struct MemorySampleStructure {
    _SAMPLE* memHSample;
    char* m_data;
    u32 m_size;
    // Sound-channel range, volume, and AIL loop count for playback.
    i32 memCindex;
    i32 memVolume;
    i32 memLooping;
};

class sample : public resource {
public:
    MemorySampleStructure memSample;

    sample(const char* newName, char* src, i32 len,
           i32 channel, i32 volume, i32 loop);
    virtual ~sample();
    virtual i32 get_memory_usage() const;
};

#endif
