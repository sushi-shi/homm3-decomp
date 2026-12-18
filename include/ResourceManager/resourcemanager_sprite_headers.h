// resourcemanager_sprite_headers.h - on-disk DEF records consumed by GetSprite
#ifndef HOMM3_RESOURCEMANAGER_SPRITE_HEADERS_H
#define HOMM3_RESOURCEMANAGER_SPRITE_HEADERS_H

#include "cspriteframe.h"

// Dreamcast CodeView records 0x28ae and 0x55f6, with every
// x86 field and stride independently visible in GetSprite's retail copies.
struct SpriteDefHeader {
    EResourceType type;
    int width;
    int height;
    int numseqs;
    char pal[768];
};
SIZE(SpriteDefHeader, 0x310);

struct SpriteDataHeader {
    int seqnumber;
    int numframes;
    char (*fname)[13];
    int* frameOffsets;
};
SIZE(SpriteDataHeader, 0x10);

// CSprite::SpriteDataReload in Dreamcast reads these as local records
// 0x55f1 and 0x55f3. The same offsets and sizes occur in the Windows
// GetSprite loader. The cropped encoding feeds CSpriteFrame directly,
// so its field uses the constructor's enum type here.
struct TCompactSpriteFrameHeader {
    int DataSize;
    int EncodingMethod;
    int Width;
    int Height;
};
SIZE(TCompactSpriteFrameHeader, 0x10);

struct TCroppedSpriteFrameHeader {
    int DataSize;
    TEncodingMethod EncodingMethod;
    int Width;
    int Height;
    int CroppedWidth;
    int CroppedHeight;
    int CroppedX;
    int CroppedY;
};
SIZE(TCroppedSpriteFrameHeader, 0x20);

#endif  /* HOMM3_RESOURCEMANAGER_SPRITE_HEADERS_H */
