// A generic resource owns a copy of an archive item.

#include <string.h>

#include "genericresource.h"

TGenericResource::TGenericResource(const char* name, i32 s, const void* d)
    : resource(name, RType_data), Size(s)
{
    Data = new char[s];
    if (Data)
        memcpy(Data, d, s);
}

TGenericResource::~TGenericResource()
{
    if (Data)
        delete[] Data;
}

i32 TGenericResource::get_memory_usage() const
{
    return sizeof(*this) + Size;
}
