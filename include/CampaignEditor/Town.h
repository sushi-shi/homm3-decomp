// Town.h - the campaign editor's copy of the map editor's town header
// (Editor/Town.h), cut down to what the campaign editor reads: the building
// slots and each town type's building names. Retail kept such copies beside
// the campaign editor's sources (it compiled its own
// CampaignEditor\TownTypeTraits.cpp; Army.cpp reads its own RawStream.h,
// config/retail/h3ccmped/source-paths.tsv and header-paths.tsv). The town
// object itself (its state, garrison, events and stream members) is the map
// editor's and is not here.
//
// The bonus dialog reads the copy and not the map editor's headers: its
// precompiled MFC bodies are emitted against its own stream, and with the
// map editor's town and hero headers (39 KB of bodies) the deleting
// destructor of CSpinButtonCtrl followed its initializers and the CButton
// constructor (h3ccmped 0x421420) came ahead of the dialog's deleting
// destructor (0x420fe0). With these copies both stand as retail has them within one visit:
// retail's CButton() sits between the artifact and spell scroll visits,
// the copies put it one visit later. A copy that also kept the town's
// building state (TBuildingState) puts it three visits earlier.
#ifndef HOMM3_CAMPAIGN_EDITOR_TOWN_H
#define HOMM3_CAMPAIGN_EDITOR_TOWN_H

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
    virtual const char* getBaseCreatureName() const = 0;
    virtual const char* getUpgradeCreatureName() const = 0;
};

class TTown {
public:
    enum { s_kNumBuildings = kNumBuildings, s_kNumGeneratorTypes = 7 };

    // A building's names in a town type, and the building it hangs under.
    struct TBuildingTraits {
        TBuildingTraits(TBuilding building) : m_pName(NULL), m_pDescription(NULL), m_building(building) {}

        bool isDisallowed() const { return m_pName == NULL; }

        const char* m_pName;
        const char* m_pDescription;
        TBuilding m_building;
    };

    typedef const TTownGeneratorTraits* TGeneratorTraitsTable[s_kNumGeneratorTypes];

    // A town type's name, buildings and generators.
    struct TTypeTraits {
        TTypeTraits(const TBuildingTraits (&akBuildingTraits)[s_kNumBuildings],
                    const TGeneratorTraitsTable& apGeneratorTraits)
            : m_akBuildingTraits(akBuildingTraits), m_apGeneratorTraits(apGeneratorTraits) {}

        const char* m_pName;
        const TBuildingTraits (&m_akBuildingTraits)[s_kNumBuildings];
        const TTownGeneratorTraits* const (&m_apGeneratorTraits)[s_kNumGeneratorTypes];
    };
};

// The town type traits (TownTypeTraits.cpp).
extern const TTown::TTypeTraits* akTownTypeTraits;

void InitializeTownTypeTraitsTable();

#endif  /* HOMM3_CAMPAIGN_EDITOR_TOWN_H */
