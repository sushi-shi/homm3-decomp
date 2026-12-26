#ifndef HOMM3_RESOURCEMANAGER_SPRITE_HEADERS_H
#define HOMM3_RESOURCEMANAGER_SPRITE_HEADERS_H

#include "fixed_ints.h"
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
struct SpriteDefHeader {
    EResourceType type;
    i32 width;
    i32 height;
    i32 numseqs;
    char pal[TPalette24::Size];
};

typedef resource::TResourceName SpriteFrameName;

struct SpriteDataHeader {
    i32 seqnumber;
    i32 numframes;
    // Two addresses in the program that wrote the file. Nothing reads them.
    u32 unused[2];
};

// A sequence in memory, with the arrays that follow its header in the file.
struct SpriteSequence {
    i32 seqnumber;
    i32 numframes;
    SpriteFrameName* fname;
    i32* frameOffsets;
};

#endif
