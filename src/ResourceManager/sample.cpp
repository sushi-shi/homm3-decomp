#include <string.h>

#include "sample.h"

// The device plays the copied file bytes. The sample can outlive the loader's
// temporary buffer.
sample::sample(const char* newName, char* src, i32 len,
               i32 channel, i32 volume, i32 loop)
    : resource(newName, RType_sfx)
{
    memSample.memCindex = channel;
    memSample.memVolume = volume;
    memSample.memLooping = loop;
    i32 sampleSize = len;
    memSample.m_data = new char[sampleSize];
    memSample.m_size = sampleSize;
    memcpy(memSample.m_data, src, sampleSize);
    memSample.memHSample = NULL;
}

sample::~sample()
{
    delete[] memSample.m_data;
    memSample.m_data = NULL;
    memSample.m_size = 0;
    memSample.memVolume = 0;
}

i32 sample::get_memory_usage() const
{
    return sizeof(sample) + memSample.m_size;
}
