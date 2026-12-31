#ifndef HOMM3_RESRCE_H
#define HOMM3_RESRCE_H

#include "fixed_ints.h"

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

// Exchange two values. A language switch exchanges the contents of two
// copies of a resource, so that every holder of the cached one sees the
// other language.
template <class T>
inline void swap_resource_value(T& first, T& second)
{
    T value = first;
    first = second;
    second = value;
}

// Resource names fit the 15 letters of an archive entry and the terminator;
// the mods use names longer than 8.3. Dispose drops a reference and handles
// removal from the cache.
class resource {
public:
    typedef char TResourceName[16];

    resource(const char* newName, EResourceType newType);
    virtual ~resource();

    EResourceType get_resType() const { return resType; }

    const char* get_Name() const { return Name; }

    // The game's thread and the threads that play sounds count references
    // to the same samples. Both functions hold the cache's lock.
    i32 AddRef();
    // Stops at zero.
    i32 Release();
    inline i32 GetReferenceCount() const;

private:
    TResourceName Name;
    EResourceType resType;
    i32 ReferenceCount;

public:
    virtual void Dispose();
    virtual i32 get_memory_usage() const = 0;
};

#endif
