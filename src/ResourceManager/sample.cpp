#include <string.h>

#include "sample.h"

sample::sample(const char* newName, const void* src, int len,
               long channel, long volume, long loop)
    : resource(newName, RType_sfx)
{
    memSample.memCindex = channel;
    memSample.memVolume = volume;
    memSample.memLooping = loop;
    memSample.m_data = new char[len];
    memSample.m_size = len;
    memcpy(memSample.m_data, src, len);
    memSample.memHSample = NULL;
}

sample::~sample()
{
    delete[] memSample.m_data;
    memSample.m_data = NULL;
    memSample.m_size = 0;
    memSample.memVolume = 0;
}

unsigned int sample::getSize() const
{
    return sizeof(sample) + memSample.m_size;
}
