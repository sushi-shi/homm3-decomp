#include "va.h"

#include "csequence.h"

DC_ADDRESS(0x071f14, 0xc)
DC_LOC(32, 2)
CSequence::CSequence()
    : numFrames(0), allocatedFrames(0), f(0)
{
}

VA(0x0047b840, 0x44)
DC_ADDRESS(0x071f20, 0x40)
MAC_ADDRESS(0x08a014, 0x118)
OD_ADDRESS(0x4d6fc0, 0x71)
DC_LOC(39, 7)
CSequence::CSequence(int num)
{
    numFrames = 0;
    allocatedFrames = num;
    f = new CSpriteFrame*[num];
    for (int i = 0; i < num; ++i) {
        f[i] = 0;
    }
}

// The sprite releases the frames. A sequence owns the pointer array.
VA(0x0047b890, 0x0F)
DC_ADDRESS(0x071f60, 0x18)
MAC_ADDRESS(0x08a12c, 0x5c)
OD_ADDRESS(0x4d7050, 0x31)
DC_LOC(50, 15)
CSequence::~CSequence()
{
    if (f)
        delete[] f;
}

DC_ADDRESS(0x071f78, 0x4e)
DC_LOC(68, 5)
int CSequence::AddFrame(const char* name)
{
    if (numFrames < allocatedFrames) {
        f[numFrames++] = new CSpriteFrame(name, false);
        return numFrames;
    }
    return 0;
}

DC_ADDRESS(0x071fc8, 0x72)
DC_LOC(79, 5)
int CSequence::AddFrame(const char* name, int w, int h, unsigned char* data,
                        int csize, TEncodingMethod encoding)
{
    if (numFrames < allocatedFrames) {
        f[numFrames++] = new CSpriteFrame(name, w, h, data, csize, encoding);
        return numFrames;
    }
    return 0;
}

DC_ADDRESS(0x07203c, 0x8a)
DC_LOC(91, 5)
int CSequence::AddFrame(const char* name, int w, int h, unsigned char* data,
                        int csize, TEncodingMethod encoding,
                        int CroppedWidth, int CroppedHeight, int CroppedX, int CroppedY)
{
    if (numFrames < allocatedFrames) {
        f[numFrames++] = new CSpriteFrame(name, w, h, data, csize, encoding,
                                             CroppedWidth, CroppedHeight,
                                             CroppedX, CroppedY);
        return numFrames;
    }
    return 0;
}

VA(0x0047b8a0, 0x26)
DC_ADDRESS(0x0720c8, 0x38)
MAC_ADDRESS(0x08a188, 0x34)
OD_ADDRESS(0x4d7370, 0x49)
DC_LOC(102, 5)
int CSequence::AddFrame(CSpriteFrame* frame)
{
    if (numFrames < allocatedFrames) {
        f[numFrames++] = frame;
        return numFrames;
    }
    return 0;
}
