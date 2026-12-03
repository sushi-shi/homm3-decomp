#ifndef HOMM3_CAMPAIGNMAP_H
#define HOMM3_CAMPAIGNMAP_H

#include "va.h"

#include "ownership.h"

// Retail Complete layout, proved by InitializeCampaignMapTraitsTable's
// 0x10 campaign stride and 0x6c region stride. Dreamcast attests the six
// semantic member names, but its RoE-era region stores only one image
// pointer per state. Retail stores one per player color (the static PCX
// pointer runs at 0x660eb8 make all 24 slots explicit).
struct TCampaignMapTraits {
    struct TRegionTraits {
        const char* m_name;
        int m_offsetX;
        int m_offsetY;
        const char* m_enabledImageName[8];
        const char* m_selectedImageName[8];
        const char* m_conqueredImageName[8];
    };

    const char* m_name;
    const char* m_imageName;
    int m_numRegions;
    const TRegionTraits* m_akRegionTraits;
};
SIZE(TCampaignMapTraits::TRegionTraits, 108);
SIZE(TCampaignMapTraits, 16);

// The type byte that opens a scenario's starting options in a campaign
// file. The campaign editor writes it (CampaignDoc.cpp) and reads it back
// (readStartingOptions); the game's ScenarioStruct::read switches on the
// same byte. The enumerators follow the editor's RTTI-proven option classes
// TScenarioOptionsBonus, TScenarioOptionsCrossoverScenario and
// TScenarioOptionsStartingHero; the enum's own spelling is not recorded.
// Declared here because this is the one campaign header both programs'
// readers include.
enum TScenarioOptionsType {
    eOptionsNone,
    eOptionsBonus,
    eOptionsCrossoverScenario,
    eOptionsStartingHero
};

// The type byte of one starting bonus in a campaign file. The campaign
// editor writes and reads it (CampaignDoc.cpp, one TScenarioBonus* class per
// type); the game's start-bonus list reader (0x485190) switches on the same
// byte in this order, the order its eight bonus vftables 0x63daa0..0x63d9c0
// carry. The enumerators follow the editor's RTTI-proven TScenarioBonus*
// classes; the enum's own spelling is not recorded. kNumBonusTypes is the
// editor's count.
enum TScenarioBonusType {
    eBonusSpell,
    eBonusCreature,
    eBonusBuilding,
    eBonusArtifact,
    eBonusSpellScroll,
    eBonusPrimarySkill,
    eBonusSecondarySkill,
    eBonusResource,
    kNumBonusTypes
};

extern const TCampaignMapTraits (&g_campaignMapTraits)[21];
extern TCampaignMapTraits::TRegionTraits* const g_campaignRegionTraits[21];

unsigned char initializeCampaignMapTraitsTable();

#endif  /* HOMM3_CAMPAIGNMAP_H */
