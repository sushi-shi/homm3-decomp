// genericresource.h - TGenericResource, a resource holding a copy of a DATA
// archive item. Dreamcast's class record (type 0x2895, 36 bytes) has the
// resource base, the constructor (name, size, data), a virtual destructor,
// the get_Size and get_Data accessors, a private operator=, and Data (+0x1c)
// and Size (+0x20). Loki h3maped's vtable (__vt_16TGenericResource) holds
// only the destructor, as its resource base declares no other virtual.
#ifndef HOMM3_GENERICRESOURCE_H
#define HOMM3_GENERICRESOURCE_H

#include "resrce.h"

class TGenericResource : public resource {
public:
    TGenericResource(const char* name, int s, const void* d);
    virtual ~TGenericResource();

    // Loki h3maped 0x081b4308 and 0x081b4324 supply these accessors.
    // SoD 3.1 retains only the virtual get_memory_usage after the destructor.
    // @dc-declaration-only: 0x4dae
    int get_Size() const { return Size; }

    // Complete's resource declares get_memory_usage pure (slot 2); a concrete
    // resource needs it on Windows. Dreamcast and Loki predate the virtual.
    virtual int get_memory_usage() const;
    // @dc-declaration-only: 0x4daf
    const void* get_Data() const { return Data; }

private:
    TGenericResource& operator=(const TGenericResource&);

    void* Data;
    int Size;
};
SIZE(TGenericResource, 0x24);

#endif  /* HOMM3_GENERICRESOURCE_H */
