#ifndef HOMM3_CSEQUENCE_H
#define HOMM3_CSEQUENCE_H

#include "cspriteframe.h"

class CSprite;
class CSpriteFrame;

// button::Draw independently reads numFrames through CSprite::s[0].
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

#endif
