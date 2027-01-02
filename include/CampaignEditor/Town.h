// The campaign editor's copy of the map editor's town header
// (Editor/Town.h), cut down to what the campaign editor reads: the building
// slots and each town type's building names.
#ifndef HOMM3_CAMPAIGN_EDITOR_TOWN_H
#define HOMM3_CAMPAIGN_EDITOR_TOWN_H

#include "Platform/Utf8.h"

#include "town_type.h"

// The 41 building slots of a town.
enum TBuilding {
    eBuildingNone = -1,
    eBuildingTownHall = 0,
    eBuildingCityHall = 1,
    eBuildingCapitol = 2,
    eBuildingFort = 3,
    eBuildingCitadel = 4,
    eBuildingCastle = 5,
    eBuildingTavern = 6,
    eBuildingBlacksmith = 7,
    eBuildingMarketplace = 8,
    eBuildingResourceSilo = 9,
    eBuildingArtifactMerchant = 10,
    eBuildingMageGuild1 = 11,
    eBuildingMageGuild2 = 12,
    eBuildingMageGuild3 = 13,
    eBuildingMageGuild4 = 14,
    eBuildingMageGuild5 = 15,
    eBuildingShipyard = 16,
    eBuildingGrail = 17,
    eBuildingSpecial1 = 18,
    eBuildingSpecial2 = 19,
    eBuildingSpecial3 = 20,
    eBuildingSpecial4 = 21,
    eBuildingDwelling1 = 22,
    eBuildingUpgradedDwelling1 = 23,
    eBuildingHorde1 = 24,
    eBuildingDwelling2 = 25,
    eBuildingUpgradedDwelling2 = 26,
    eBuildingHorde2 = 27,
    eBuildingDwelling3 = 28,
    eBuildingUpgradedDwelling3 = 29,
    eBuildingHorde3 = 30,
    eBuildingDwelling4 = 31,
    eBuildingUpgradedDwelling4 = 32,
    eBuildingHorde4 = 33,
    eBuildingDwelling5 = 34,
    eBuildingUpgradedDwelling5 = 35,
    eBuildingHorde5 = 36,
    eBuildingDwelling6 = 37,
    eBuildingUpgradedDwelling6 = 38,
    eBuildingDwelling7 = 39,
    eBuildingUpgradedDwelling7 = 40,
    kNumBuildings = 41
};

// The creatures one of a town type's generators makes.
class TTownGeneratorTraits {
public:
    virtual utf8::View getBaseCreatureName() const = 0;
    virtual utf8::View getUpgradeCreatureName() const = 0;
};

class TTown {
public:
    enum {
        s_kNumBuildings = kNumBuildings,
        s_kNumGeneratorTypes = kNumCreatureTypesPerTown
    };

    // A building's names in a town type, and the building it hangs under.
    struct TBuildingTraits {
        TBuildingTraits(TBuilding building) : m_pName(NULL), m_pDescription(NULL), m_building(building) {}

        bool isDisallowed() const { return m_pName == NULL; }

        utf8::View m_pName;
        utf8::View m_pDescription;
        TBuilding m_building;
    };

    typedef const TTownGeneratorTraits* TGeneratorTraitsTable[s_kNumGeneratorTypes];

    // A town type's name, buildings and generators.
    struct TTypeTraits {
        TTypeTraits(const TBuildingTraits (&akBuildingTraits)[s_kNumBuildings],
                    const TGeneratorTraitsTable& apGeneratorTraits)
            : m_akBuildingTraits(akBuildingTraits), m_apGeneratorTraits(apGeneratorTraits) {}

        utf8::View m_pName;
        const TBuildingTraits (&m_akBuildingTraits)[s_kNumBuildings];
        const TTownGeneratorTraits* const (&m_apGeneratorTraits)[s_kNumGeneratorTypes];
    };
};

// The town type traits (TownTypeTraits.cpp).
extern const TTown::TTypeTraits* akTownTypeTraits;

void InitializeTownTypeTraitsTable();

#endif
