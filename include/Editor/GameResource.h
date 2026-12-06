// GameResource.h - the editor's resource types.
#ifndef HOMM3_EDITOR_GAMERESOURCE_H
#define HOMM3_EDITOR_GAMERESOURCE_H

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

// One row per resource type: its name.
struct TGameResourceTypeTraits {
    const char* m_name;
};

// Points at the rows (one per resource type).
extern const TGameResourceTypeTraits* akGameResourceTypeTraits;

void InitializeGameResourceTypeTraitsTable();

#endif
