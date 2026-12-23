#include "csequence.h"

CSequence::CSequence()
    : numFrames(0), allocatedFrames(0), f(0)
{
}

CSequence::CSequence(i32 num)
{
    numFrames = 0;
    allocatedFrames = num;
    f = new CSpriteFrame*[num];
    for (i32 i = 0; i < num; ++i) {
        f[i] = 0;
    }
}

// The sprite releases the frames. A sequence owns the pointer array.
CSequence::~CSequence()
{
    if (f)
        delete[] f;
}

i32 CSequence::AddFrame(const char* name)
{
    if (numFrames < allocatedFrames) {
        f[numFrames++] = new CSpriteFrame(name, false);
        return numFrames;
    }
    return 0;
}

i32 CSequence::AddFrame(const char* name, i32 w, i32 h, u8* data,
                        i32 csize, TEncodingMethod encoding)
{
    if (numFrames < allocatedFrames) {
        f[numFrames++] = new CSpriteFrame(name, w, h, data, csize, encoding);
        return numFrames;
    }
    return 0;
}

i32 CSequence::AddFrame(const char* name, i32 w, i32 h, u8* data,
                        i32 csize, TEncodingMethod encoding,
                        i32 CroppedWidth, i32 CroppedHeight, i32 CroppedX, i32 CroppedY)
{
    if (numFrames < allocatedFrames) {
        f[numFrames++] = new CSpriteFrame(name, w, h, data, csize, encoding,
                                             CroppedWidth, CroppedHeight,
                                             CroppedX, CroppedY);
        return numFrames;
    }
    return 0;
}

i32 CSequence::AddFrame(CSpriteFrame* frame)
{
    if (numFrames < allocatedFrames) {
        f[numFrames++] = frame;
        return numFrames;
    }
    return 0;
}
