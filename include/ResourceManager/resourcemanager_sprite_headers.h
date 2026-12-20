#ifndef HOMM3_RESOURCEMANAGER_SPRITE_HEADERS_H
#define HOMM3_RESOURCEMANAGER_SPRITE_HEADERS_H

#include "palette.h"
#include "resrce.h"

// A DEF begins with the sprite dimensions and its 256 RGB triples.
// Each sequence has a header, followed by its frame names and offsets.
//
//     SpriteDefHeader
//     + SpriteDataHeader     --+
//     | name[13] x numframes   | repeated numseqs times
//     | offset   x numframes --+
//     + frame data
//
// GetSprite replaces both pointer fields with arrays read from the file.
struct SpriteDefHeader {
    EResourceType type;
    int width;
    int height;
    int numseqs;
    char pal[TPalette24::Size];
};
SIZE(SpriteDefHeader, 0x310);

typedef resource::TResourceName SpriteFrameName;

struct SpriteDataHeader {
    int seqnumber;
    int numframes;
    SpriteFrameName* fname;
    int* frameOffsets;
};
SIZE(SpriteDataHeader, 0x10);

#endif  /* HOMM3_RESOURCEMANAGER_SPRITE_HEADERS_H */
