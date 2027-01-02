#ifndef HOMM3_CSEQUENCE_H
#define HOMM3_CSEQUENCE_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
#include "cspriteframe.h"

class CSprite;

// Only CSprite manages the sequence and its frame array.
class CSequence {
private:
    i32 numFrames;
    i32 allocatedFrames;
    CSpriteFrame** f;

    friend class CSprite;
    i32 AddFrame(utf8::View name);
    i32 AddFrame(utf8::View name, i32 w, i32 h, u8* data,
                 i32 csize, TEncodingMethod encoding);
    i32 AddFrame(utf8::View name, i32 w, i32 h, u8* data,
                 i32 csize, TEncodingMethod encoding,
                 i32 CroppedWidth, i32 CroppedHeight, i32 CroppedX, i32 CroppedY);
    i32 AddFrame(CSpriteFrame* frame);
    CSequence();
    CSequence(i32 num);
    ~CSequence();
};

#endif
