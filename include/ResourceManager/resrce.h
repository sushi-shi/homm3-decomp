#ifndef HOMM3_RESRCE_H
#define HOMM3_RESRCE_H

#include "va.h"

// Several formats share a type code. Both bitmap names mean an
// indexed eight-bit image.
enum EResourceType {
    RType_invalid = -1,
    RType_misc = 0,
    RType_null = 0,
    RType_data = 1,
    RType_text = 2,
    RType_bitmap = 16,
    RType_bitmap8 = 16,
    RType_bitmap24 = 17,
    RType_bitmap16 = 18,
    RType_bitmap565 = 19,
    RType_bitmap555 = 20,
    RType_bitmap1555 = 21,
    RType_sfx = 32,
    RType_midi = 48,
    RType_sprite = 64,
    RType_spritedef = 65,
    RType_creature = 66,
    RType_advobj = 67,
    RType_hero = 68,
    RType_tileset = 69,
    RType_pointer = 70,
    RType_interface = 71,
    RType_spriteframe = 72,
    RType_combat_hero = 73,
    RType_advmask = 79,
    RType_font = 80,
    RType_palette = 96
};

// Resource names fit an 8.3 filename and its terminator. Dispose drops
// a reference and handles removal from the cache.
//
// Evidence: Windows adds virtual Dispose and get_memory_usage after the
// destructor. Bitmap816's zBufferDraw moves from slot 1 to slot 3.
class resource {
public:
    typedef char TResourceName[13];

    resource(const char* newName, EResourceType newType);
    virtual ~resource();  // slot 0

    DC_ADDRESS(0x0d9f94, 0x4)
    DC_LOC(33, 1)  // DC stub
    EResourceType get_resType() const { return resType; }

    DC_ADDRESS(0x074060, 0x6)
    DC_LOC(34, 1)
    const char* get_Name() const { return Name; }

    DC_ADDRESS(0x122af0, 0x8)
    DC_LOC(36, 1)
    int AddRef() { return ++ReferenceCount; }

    DC_ADDRESS(0x122af8, 0x10)
    DC_LOC(37, 1)
    int Release()
    {
        if (ReferenceCount > 0)
            --ReferenceCount;
        return ReferenceCount;
    }
    // @dc-declaration-only: 0x185c
    inline int GetReferenceCount() const;

private:
    TResourceName Name;
    EResourceType resType;
    int ReferenceCount;

public:
    virtual void Dispose();  // slot 1, base body 0x55d0f0
    virtual int get_memory_usage() const = 0;
};
SIZE(resource, 28);

#endif  /* HOMM3_RESRCE_H */
