// Owned copy of an archive item with no format-specific decoder.
#ifndef HOMM3_GENERICRESOURCE_H
#define HOMM3_GENERICRESOURCE_H

#include "resrce.h"

class TGenericResource : public resource {
public:
    TGenericResource(const char* name, int s, const void* d);
    virtual ~TGenericResource();

    // Evidence: Loki h3maped 0x081b4308 and 0x081b4324 retain the accessors.
    // @dc-declaration-only: 0x4dae
    int get_Size() const { return Size; }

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
