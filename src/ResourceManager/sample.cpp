#include "va.h"

#include <string.h>

#include "sample.h"

// Miles plays the copied file bytes. The sample can outlive the loader's
// temporary buffer.
sample::sample(const char* newName, char* src, int len,
               long channel, long volume, long loop)
    : resource(newName, RType_sfx)
{
    memSample.memCindex = channel;
    memSample.memVolume = volume;
    memSample.memLooping = loop;
    int sampleSize = len;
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

int sample::get_memory_usage() const
{
    return sizeof(sample) + memSample.m_size;
}
