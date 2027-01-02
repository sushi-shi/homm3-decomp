// The editor's resource types and their names.
#ifndef HOMM3_EDITOR_GAMERESOURCE_H
#define HOMM3_EDITOR_GAMERESOURCE_H

#include "Platform/Utf8.h"

#include "fixed_ints.h"

enum TGameResourceType {
    eResourceWood = 0,
    eResourceMercury = 1,
    eResourceOre = 2,
    eResourceSulfur = 3,
    eResourceCrystal = 4,
    eResourceGems = 5,
    eResourceGold = 6,
    kNumGameResourceTypes = 7
};

// Map objects and rewards accept up to five digits per resource.
const i32 kMaxMapResourceQuantity = 99999;

// One row per resource type: its name.
struct TGameResourceTypeTraits {
    utf8::View m_name;
};

// The rows, one per resource type.
extern const TGameResourceTypeTraits* akGameResourceTypeTraits;

void InitializeGameResourceTypeTraitsTable();

#endif
