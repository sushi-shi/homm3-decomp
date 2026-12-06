#ifndef HOMM3_CAMPAIGNMAP_H
#define HOMM3_CAMPAIGNMAP_H

#include "playercount.h"

#include "ownership.h"

struct TCampaignMapTraits {
    struct TRegionTraits {
        const char* m_name;
        int m_offsetX;
        int m_offsetY;
        const char* m_enabledImageName[kNumPlayers];
        const char* m_selectedImageName[kNumPlayers];
        const char* m_conqueredImageName[kNumPlayers];
    };

    const char* m_name;
    const char* m_imageName;
    int m_numRegions;
    const TRegionTraits* m_akRegionTraits;
};

// The type byte that opens a scenario's starting options in a campaign
// file. The campaign editor writes it (CampaignDoc.cpp) and reads it back
// (readStartingOptions); the game's ScenarioStruct::read switches on the
// same byte. Declared here because this is the one campaign header both
// programs' readers include.
enum TScenarioOptionsType {
    eOptionsNone,
    eOptionsBonus,
    eOptionsCrossoverScenario,
    eOptionsStartingHero
};

// The type byte of one starting bonus in a campaign file. The campaign
// editor writes and reads it (CampaignDoc.cpp, one TScenarioBonus* class per
// type). kNumBonusTypes is the editor's count.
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

// The heroes a starting bonus can name besides a hero id (THeroID): the
// player's most powerful hero, or the hero the map generates at the
// player's main town. The game's picker getCampaignBonusHero tests -3 /
// -2 / -1 in that order: the strongest of the player's heroes, the
// player's first hero (the generated one at the start), eHeroNone. The
// editor offers kGeneratedHero only when the map generates that hero
// (TScenario::_TImpl::setMap).
enum { kMostPowerfulHero = -3, kGeneratedHero = -2 };

// The resources a resource bonus can name besides an EGameResource row:
// wood and ore, or the four rare resources.
enum { kWoodAndOre = -3, kRareResources = -2 };

extern const TCampaignMapTraits (&akCampaignMapTraits)[21];

bool InitializeCampaignMapTraitsTable();

#endif
