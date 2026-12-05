// genericresource.cpp - E:\gamedcs\genericresource.cpp
//
// TGenericResource holds a copy of a DATA archive item. Its only caller in
// Dreamcast (0x121a2c) and Loki h3maped (0x0818e828) is
// ResourceManager::GetResource, which nothing calls, so /OPT:REF removes
// both bodies and the vtable in every Complete image.
//
// The game links this object between gametypewindow and global: its one
// surviving contribution is the <string> guard at 0x4d5b80, behind
// gametypewindow's guard 0x4d5b60 and ahead of global's terrain masks
// 0x4d5ba0. As for the other ResourceManager sources, that guard comes
// from the game's build (the forced-header profile), not from the file.
// The editors archive it in Libraries, where GetResource's reference
// loads it.

#include "va.h"

#include <string.h>

#include "genericresource.h"

// E:\gamedcs\genericresource.cpp:26-30. Dreamcast stores Size with the
// base construction (line 26) and allocates on line 27; Loki copies only
// when the allocation succeeded.
DC_ADDRESS(0x0c9788, 0x68)
TGenericResource::TGenericResource(const char* name, int s, const void* d)
    : resource(name, RType_data), Size(s)
{
    Data = new char[s];
    if (Data)
        memcpy(Data, d, s);
}

// E:\gamedcs\genericresource.cpp:34-37.
DC_ADDRESS(0x0c97f0, 0x4c)
TGenericResource::~TGenericResource()
{
    if (Data)
        delete[] Data;
}

// Loki h3maped 0x081b4308 and 0x081b4324, behind the destructor.
int TGenericResource::get_Size() const
{
    return Size;
}

const void* TGenericResource::get_Data() const
{
    return Data;
}

// No native body: the override Complete's pure resource::getSize requires,
// written as its siblings' fixed extent plus owned bytes.
unsigned int TGenericResource::getSize() const
{
    return sizeof(*this) + Size;
}
