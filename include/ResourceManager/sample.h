#ifndef HOMM3_SAMPLE_H
#define HOMM3_SAMPLE_H

#include "resource.h"

class ds_memsample;

struct MemorySampleStructure {
    // Miles handle assigned by soundManager::MemorySample.
    ds_memsample* memHSample;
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

    sample(const char* newName, const void* src, int len,
           long channel, long volume, long loop);
    // Complete resource's virtual destructor requires this override.
    virtual ~sample();
    virtual unsigned int getSize() const;
};

#endif
