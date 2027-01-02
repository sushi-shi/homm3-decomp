#ifndef HOMM3_CAMPAIGNMAP_H
#define HOMM3_CAMPAIGNMAP_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
#include "playercount.h"

// The editor indexes its three targets with 0, 1 and 2. The format
// number at the start of a campaign tells the reader what to expect.
//
// The game accepts format 4 even though the editor skips it.
enum ECampaignFileVersion {
    CAMPAIGN_FORMAT_SCENARIO_OPTIONS = 2,
    CAMPAIGN_FORMAT_ROE = 3,
    CAMPAIGN_FORMAT_EXPANDED_CREATURES = 4,
    CAMPAIGN_FORMAT_AB = 5,
    CAMPAIGN_FORMAT_SOD = 6
};

// A new campaign starts with GoodTheme. Format 4 has no music byte,
// so the game plays SecretTheme when it reads one of those files.
#define CAMPAIGN_MUSIC_DEFAULT_CUE 0x22
#define CAMPAIGN_MUSIC_LEGACY_CUE 0x25

// The table reserves index zero. A campaign file selects a region map
// by index. The editor offers the maps available in the chosen version.
enum {
    kNumArmageddonsBladeCampaigns = 14,
    kNumShadowOfDeathCampaigns = 21
};

// Each region has 24 images, one per player color in each of the
// three states (enabled, selected and conquered).
struct TCampaignMapTraits {
    struct TRegionTraits {
        utf8::View m_name;
        i32 m_offsetX;
        i32 m_offsetY;
        utf8::View m_enabledImageName[kNumPlayers];
        utf8::View m_selectedImageName[kNumPlayers];
        utf8::View m_conqueredImageName[kNumPlayers];
    };

    utf8::View m_name;
    utf8::View m_imageName;
    i32 m_numRegions;
    const TRegionTraits* m_akRegionTraits;
};

// A scenario's starting options begin with this byte. The game and the
// campaign editor dispatch on it before reading the options.
enum TScenarioOptionsType {
    eOptionsNone,
    eOptionsBonus,
    eOptionsCrossoverScenario,
    eOptionsStartingHero
};

// The briefing has three slots for bonuses, crossover scenarios or heroes.
enum { kMaxStartingChoices = 3 };

// Each starting bonus also begins with a type byte.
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

// A bonus can select one of these heroes instead of naming a THeroID.
// The editor offers kGeneratedHero when the main town generates a hero.
// getCampaignBonusHero then takes the first hero in the player's list.
enum { kMostPowerfulHero = -3, kGeneratedHero = -2 };

// A resource bonus can award a group instead of one EGameResource.
// kRareResources gives mercury, sulfur, crystal and gems.
enum { kWoodAndOre = -3, kRareResources = -2 };

extern const TCampaignMapTraits (&akCampaignMapTraits)[kNumShadowOfDeathCampaigns];

bool InitializeCampaignMapTraitsTable();

#endif
