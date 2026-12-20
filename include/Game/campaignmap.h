#ifndef HOMM3_CAMPAIGNMAP_H
#define HOMM3_CAMPAIGNMAP_H

#include "playercount.h"
#include "va.h"

// The editor indexes its three targets with 0, 1 and 2. The format
// number at the start of a campaign tells the reader what to expect.
//
//   format      3       4       5       6
//   target     RoE      -       AB     SoD
//   creatures  138     145     145     145   bits carried between maps
//   artifacts  129     129     129     144
//   music       -       -      byte    byte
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
//
//     0       1 ... 7       8 ... 13       14 ... 20
//   empty       RoE            AB              SoD
//   |<--- 14 entries through AB --->|
//   |<----------- 21 entries through SoD ---------->|
enum {
    kNumArmageddonsBladeCampaigns = 14,
    kNumShadowOfDeathCampaigns = 21
};

// Each region has 24 images, one per player color in each of the
// three states (enabled, selected and conquered).
//
// Evidence: Dreamcast has one image per state. The Windows table
// at 0x660eb8 holds 24 image names per 0x6c-byte row.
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
SIZE(TCampaignMapTraits::TRegionTraits, 108);
SIZE(TCampaignMapTraits, 16);

// A scenario's starting options begin with this byte. The game and the
// campaign editor dispatch on it before reading the options.
//
// Evidence: The names follow the editor's TScenarioOptions* classes. The original
// enum spelling is unknown.
enum TScenarioOptionsType {
    eOptionsNone,
    eOptionsBonus,
    eOptionsCrossoverScenario,
    eOptionsStartingHero
};

// The briefing has three slots for bonuses, crossover scenarios or heroes.
enum { kMaxStartingChoices = 3 };

// Each starting bonus also begins with a type byte.
//
// Evidence: The reader at 0x485190 and the campaign editor agree on this order.
// The names follow the editor's TScenarioBonus* classes.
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

#endif  /* HOMM3_CAMPAIGNMAP_H */
