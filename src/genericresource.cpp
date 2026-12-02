// genericresource.cpp - E:\gamedcs\genericresource.cpp
//
// Retail links this object between gametypewindow and global. Its one
// surviving contribution is the <string> guard at 0x4d5b80, behind
// gametypewindow's guard 0x4d5b60 and ahead of global's terrain masks
// 0x4d5ba0. Dreamcast's genericresource.obj defines TGenericResource, a
// resource that owns a copy of a DATA buffer: the constructor
// (genericresource.cpp line 26) and the destructor (34). Its only
// Dreamcast caller is ResourceManager::GetResource; Complete has neither
// that caller nor the class's vtable, so /OPT:REF removed both functions.
// With no retail body to compare against, the class is not reconstructed
// here (config/source/dc_only.tsv); the unit holds what retail proves: a
// source in this link slot that reached <string>.
#include <string>

#include "genericresource.h"
