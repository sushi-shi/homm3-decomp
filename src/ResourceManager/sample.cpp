#include "va.h"

#include <string.h>

#include "sample.h"

// Miles plays the copied file bytes. The sample can outlive the loader's
// temporary buffer.
//
// Evidence: Mac decodes RIFF/WAVE or AIFF/AIFC in its own sound object.
// The writable char* source fits the Chinese SoD jump.
VA(0x00566da0, 0x8E)
DC_ADDRESS(0x129b3c, 0xe)
MAC_ADDRESS(0x15da8c, 0x84)
DC_LOC(55, 18)
sample::sample(const char* newName, char* src, int len,
               long channel, long volume, long loop)
    : resource(newName, RType_sfx)
{
    memSample.memCindex = channel;
    memSample.memVolume = volume;
    memSample.memLooping = loop;
    int sampleSize = len;
    memSample.memData = new char[sampleSize];
    memSample.memSize = sampleSize;
    memcpy(memSample.memData, src, sampleSize);
    memSample.memHSample = NULL;
}

VA_COMPGEN(0x00566e30, 0x21, SCALAR_DELETING_DTOR, sample)

VA(0x00566e60, 0x29)
DC_ADDRESS(0x129b4c, 0x6)
MAC_ADDRESS(0x15db68, 0x8c)
OD_ADDRESS(0x655890, 0x57)
DC_LOC(84, 6)
sample::~sample()
{
    delete[] memSample.memData;
    memSample.memData = NULL;
    memSample.memSize = 0;
    memSample.memVolume = 0;
}

VA(0x00566e90, 0x07)
MAC_ADDRESS(0x15dbf4, 0xc)
OD_ADDRESS(0x655900, 0x1c)
int sample::get_memory_usage() const
{
    return sizeof(sample) + memSample.memSize;
}
