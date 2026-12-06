// TGenericResource holds a copy of a DATA archive item.
//
// The game links this object between gametypewindow and global. As for the
// other ResourceManager sources, that guard comes from the game's build
// (the forced-header profile), not from the file. The editors archive it
// in Libraries, where GetResource's reference loads it.

#include <string.h>

#include "genericresource.h"

TGenericResource::TGenericResource(const char* name, int s, const void* d)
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

int TGenericResource::get_Size() const
{
    return Size;
}

const void* TGenericResource::get_Data() const
{
    return Data;
}

// The override Complete's pure resource::getSize requires, written as its
// siblings' fixed extent plus owned bytes.
unsigned int TGenericResource::getSize() const
{
    return sizeof(*this) + Size;
}
