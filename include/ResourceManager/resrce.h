#ifndef HOMM3_RESRCE_H
#define HOMM3_RESRCE_H

enum EResourceType {
    RType_invalid = -1,
    RType_null = 0,
    // Complete's common missing-resource reporter maps switch value 1 to
    // the literal "data"; NH3API's cross-build enum independently names it.
    RType_data = 1,
    RType_bitmap = 16,
    RType_text = 2,
    // Bitmap24Bit's constructors pass 0x11 to resource::resource.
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
    RType_reserved_74 = 74,
    RType_reserved_75 = 75,
    RType_reserved_76 = 76,
    RType_reserved_77 = 77,
    RType_reserved_78 = 78,
    RType_advmask = 79,
    RType_font = 80,
    RType_palette = 96
};

class resource {
public:
    resource(const char* newName, EResourceType newType);
    virtual ~resource();

    EResourceType get_resType() const { return resType; }

    const char* get_Name() const { return Name; }

    int AddRef() { return ++ReferenceCount; }

    int Release()
    {
        if (ReferenceCount > 0)
            --ReferenceCount;
        return ReferenceCount;
    }
    int GetReferenceCount() const { return ReferenceCount; }

private:
    char Name[13];
    EResourceType resType;
    int ReferenceCount;

public:
    virtual void dispose();
    virtual unsigned int getSize() const = 0;  // pure at the base
};

#endif
