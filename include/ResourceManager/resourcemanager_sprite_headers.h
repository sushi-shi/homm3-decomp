// resourcemanager_sprite_headers.h - on-disk DEF records consumed by GetSprite
#ifndef HOMM3_RESOURCEMANAGER_SPRITE_HEADERS_H
#define HOMM3_RESOURCEMANAGER_SPRITE_HEADERS_H

#include "cspriteframe.h"

struct SpriteDefHeader {
    EResourceType type;
    int width;
    int height;
    int numseqs;
    unsigned char pal[768];
};

struct TSpriteDataHeader {
    int m_sequenceNumber;
    int m_numFrames;
    char (*m_frameNames)[13];
    int* m_frameOffsets;
};

// The compact form's second dword is copied but never consumed.
struct TCompactSpriteFrameHeader {
    int m_dataSize;
    int m_encoding;
    int m_width;
    int m_height;
};

struct TCroppedSpriteFrameHeader {
    int m_dataSize;
    TEncodingMethod m_encoding;
    int m_width;
    int m_height;
    int m_croppedWidth;
    int m_croppedHeight;
    int m_croppedX;
    int m_croppedY;
};

#endif
