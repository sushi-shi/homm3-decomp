#ifndef HOMM3_SAMPLE_H
#define HOMM3_SAMPLE_H

#include "resource.h"

struct _SAMPLE;  // Miles sample handle

// The sample owns the audio bytes. The sound manager assigns the Miles
// handle when it starts playback.
struct MemorySampleStructure {
    _SAMPLE* memHSample;
    void* memData;
    unsigned int memSize;
    // Sound-channel range, volume, and AIL loop count for playback.
    long memCindex;
    long memVolume;
    long memLooping;
};
SIZE(MemorySampleStructure, 0x18);

class sample : public resource {
public:
    MemorySampleStructure memSample;

    sample(const char* newName, char* src, int len,
           long channel, long volume, long loop);
    virtual ~sample();
    virtual int get_memory_usage() const;
};
SIZE(sample, 0x34);

#endif  /* HOMM3_SAMPLE_H */
