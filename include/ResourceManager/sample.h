#ifndef HOMM3_SAMPLE_H
#define HOMM3_SAMPLE_H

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
    void* m_data;
    unsigned int m_size;
    // Sound-channel range, volume, and AIL loop count for playback.
    long memCindex;
    long memVolume;
    long memLooping;
};

class sample : public resource {
public:
    MemorySampleStructure memSample;

    sample(const char* newName, char* src, int len,
           long channel, long volume, long loop);
    virtual ~sample();
    virtual int get_memory_usage() const;
};

#endif
