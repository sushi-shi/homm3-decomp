// The editor's resource types and their names.
//
// Evidence: Loki h3maped object 14.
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

// Map objects and rewards accept up to five digits per resource.
const int kMaxMapResourceQuantity = 99999;

// One row per resource type: its name.
//
// Evidence: Loki's TGameResourceTypeTraits.
struct TGameResourceTypeTraits {
    const char* m_name;
};

// The rows, one per resource type.
//
// Evidence: h3maped 0x584188.
extern const TGameResourceTypeTraits* akGameResourceTypeTraits;

void InitializeGameResourceTypeTraitsTable();

#endif  /* HOMM3_EDITOR_GAMERESOURCE_H */
