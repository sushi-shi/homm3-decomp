#ifndef HOMM3_CSEQUENCE_H
#define HOMM3_CSEQUENCE_H

#include "va.h"

#include "cspriteframe.h"

class CSprite;

// Only CSprite manages the sequence and its frame array.
class CSequence {
private:
    int numFrames;
    int allocatedFrames;
    CSpriteFrame** f;

    friend class CSprite;
    int AddFrame(const char* name);
    int AddFrame(const char* name, int w, int h, unsigned char* data,
                 int csize, TEncodingMethod encoding);
    int AddFrame(const char* name, int w, int h, unsigned char* data,
                 int csize, TEncodingMethod encoding,
                 int CroppedWidth, int CroppedHeight, int CroppedX, int CroppedY);
    int AddFrame(CSpriteFrame* frame);
    CSequence();
    CSequence(int num);
    ~CSequence();
};
SIZE(CSequence, 0x0c);

#endif  /* HOMM3_CSEQUENCE_H */
