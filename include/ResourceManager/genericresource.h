// Owned copy of an archive item with no format-specific decoder.
#ifndef HOMM3_GENERICRESOURCE_H
#define HOMM3_GENERICRESOURCE_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
#include "resrce.h"

class TGenericResource : public resource {
public:
    TGenericResource(utf8::View name, i32 s, const void* d);
    virtual ~TGenericResource();

    i32 get_Size() const { return Size; }

    virtual i32 get_memory_usage() const;
    const void* get_Data() const { return Data; }

private:
    TGenericResource& operator=(const TGenericResource&);

    char* Data;
    i32 Size;
};

#endif
