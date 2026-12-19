// A generic resource owns a copy of an archive item.
//
// Evidence: ResourceManager::GetResource constructs it on Dreamcast
// (0x121a2c) and in Loki's map editor (0x818e828). The game discards
// that caller. Only the startup guard at 0x4d5b80 remains.

#include "va.h"

#include <string.h>

#include "genericresource.h"

DC_ADDRESS(0x0c9788, 0x68)
DC_LOC(26, 5)
TGenericResource::TGenericResource(const char* name, int s, const void* d)
    : resource(name, RType_data), Size(s)
{
    Data = new char[s];
    if (Data)
        memcpy(Data, d, s);
}

DC_ADDRESS(0x0c97f0, 0x4c)
DC_LOC(34, 4)
TGenericResource::~TGenericResource()
{
    if (Data)
        delete[] Data;
}

int TGenericResource::get_memory_usage() const
{
    return sizeof(*this) + Size;
}
