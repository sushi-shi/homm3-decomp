// A town on the map: a linkable and playable object with its name,
// garrison, buildings, spells, timed events, visiting hero and, for a
// random town, its alignment.
//
// Evidence: Loki h3maped. The town is a linkable object (+0) and a
// playable one (+0xc); its members follow at +0x14 in the order its copy
// constructor (h3maped 0x4c1a90) copies them: Loki's four flags, the name,
// the garrison, the 41 building states, the obligatory and disabled spell
// masks (the first written for Armageddon's Blade maps and later,
// 0x4c2c10), the timed events, the visiting hero (+0xb4) and Shadow of
// Death's alignment (+0xb8).
#ifndef HOMM3_EDITOR_TOWN_H
#define HOMM3_EDITOR_TOWN_H

#include <bitset>
#include <string>
#include <vector>

#include "Editor/Army.h"
#include "Editor/Array.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/TimedEvent.h"
#include "town_type.h"

class THero;

// The 41 building slots of a town's state, its events and the town pages'
// trees.
//
// Evidence: Loki's Town.h.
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
//
// Evidence: The RTTI (.?AVTTownGeneratorTraits@@ in both editors) makes
// this class top-level; Loki 1.0 nests the same interface as
// TTown::TGeneratorTraits.
class TTownGeneratorTraits {
public:
    virtual const char* getBaseCreatureName() const = 0;
    virtual const char* getUpgradeCreatureName() const = 0;
};

class TTown : public TLinkableObject, public TPlayableObject {
public:
    enum {
        s_kNumBuildings = kNumBuildings,
        s_kNumGeneratorTypes = kNumCreatureTypesPerTown
    };
    enum { s_kMaxNameLen = 14 };
    // The most timed events a town holds.
    //
    // Evidence: Loki names this limit in the town setter and the add-event
    // assertion. The editor compares the event count with 500 at 0x4c7f3c.
    enum { s_kMaxTimedEvents = 500 };

    // A town type's creature generator (its enumerators are not recovered).
    enum TGeneratorType {
    };

    // One building's state: built, and disabled.
    class TBuildingState {
    public:
        TBuildingState() : _m_bBuilt(false), _m_bDisabled(false) {}

        bool getBBuilt() const { return _m_bBuilt; }
        bool getBDisabled() const { return _m_bDisabled; }
        void setBBuilt(bool bBuilt) { _m_bBuilt = bBuilt; }
        void setBDisabled(bool bDisabled) { _m_bDisabled = bDisabled; }

        bool operator==(const TBuildingState& other) const
        {
            return _m_bBuilt == other._m_bBuilt && _m_bDisabled == other._m_bDisabled;
        }

    private:
        bool _m_bBuilt : 1;
        bool _m_bDisabled : 1;
    };

    // A building's names in a town type, and the building it hangs under in
    // the town pages' trees.
    //
    // Evidence: Loki's TBuildingTraits.
    struct TBuildingTraits {
        VA(0x004c8b96, 0x13)
        TBuildingTraits(TBuilding building) : m_pName(NULL), m_pDescription(NULL), m_building(building) {}

        bool isDisallowed() const { return m_pName == NULL; }

        const char* m_pName;
        const char* m_pDescription;
        TBuilding m_building;
    };

    // Evidence: VC6 cannot parse a constructor parameter spelled as a
    // reference to an array of const pointers, so TTypeTraits takes the
    // generator table by name.
    typedef const TTownGeneratorTraits* TGeneratorTraitsTable[s_kNumGeneratorTypes];

    // A town type's name, buildings and generators.
    //
    // Evidence: 12 bytes; the player page reads the name (h3maped 0x47347f).
    struct TTypeTraits {
        TTypeTraits(const TBuildingTraits (&akBuildingTraits)[s_kNumBuildings],
                    const TGeneratorTraitsTable& apGeneratorTraits)
            : m_akBuildingTraits(akBuildingTraits), m_apGeneratorTraits(apGeneratorTraits) {}

        const char* m_pName;
        const TBuildingTraits (&m_akBuildingTraits)[s_kNumBuildings];
        const TTownGeneratorTraits* const (&m_apGeneratorTraits)[s_kNumGeneratorTypes];

        // Whether the town type's mage guild has the 0-based level.
        //
        // Evidence: h3maped 0x4cb3c9.
        bool hasMageGuildLevel(unsigned int level) const;
    };

    // The rows, one per town type, set from TownTypeTraits.cpp's table at
    // start-up.
    //
    // Evidence: h3maped 0x5a50d0.
    static const TTypeTraits* s_akTypeTraits;

    // The creatures a town event adds to each dwelling's available population
    // when it fires, up to s_kMax; weekly growth is not changed.
    //
    // Evidence: The game's town.cpp event reward. /OPT:ICF folds get and set
    // onto TResourceQuantities' identical accessors.
    class TGeneratorBonuses {
    public:
        enum { s_kMax = 9999 };

        TGeneratorBonuses() : _m_bonuses(0) {}

        unsigned int get(TGeneratorType type) const;
        void set(TGeneratorType type, unsigned int newBonus);

        bool operator==(const TGeneratorBonuses& other) const { return _m_bonuses == other._m_bonuses; }
        bool operator!=(const TGeneratorBonuses& other) const { return !(*this == other); }

    private:
        TArray<unsigned int, s_kNumGeneratorTypes> _m_bonuses;
    };

    // A town's timed event: the map's, plus the buildings it builds and the
    // creatures it adds to each generator.
    //
    // Evidence: 0x70 bytes.
    class TTimedEvent : public ::TTimedEvent {
    public:
        TTimedEvent() {}

        TTimedEvent& operator=(const TTimedEvent& other)
        {
            static_cast< ::TTimedEvent&>(*this) = other;
            _m_buildMask = other._m_buildMask;
            _m_generatorBonuses = other._m_generatorBonuses;
            return *this;
        }

        // The map file's record.
        //
        // Evidence: h3maped 0x4c1938 reads, 0x4c19e0 writes.
        void read(TRawIStream* pIStream, int version);
        void write(TRawOStream* pOStream, int version) const;

        void setBuildMask(const std::bitset<s_kNumBuildings>& newMask) { _m_buildMask = newMask; }
        void setGeneratorBonuses(const TGeneratorBonuses& newBonuses) { _m_generatorBonuses = newBonuses; }
        const std::bitset<s_kNumBuildings>& getBuildMask() const { return _m_buildMask; }
        const TGeneratorBonuses& getGeneratorBonuses() const { return _m_generatorBonuses; }

        bool operator==(const TTimedEvent& other) const
        {
            return static_cast<const ::TTimedEvent&>(*this) == other && _m_buildMask == other._m_buildMask
                   && _m_generatorBonuses == other._m_generatorBonuses;
        }
        bool operator!=(const TTimedEvent& other) const { return !(*this == other); }

    private:
        std::bitset<s_kNumBuildings> _m_buildMask;
        TGeneratorBonuses _m_generatorBonuses;
    };

    static void initialize();

    TTown(const TTown& other);
    TTown(const TObjectType& objType, TPlayer owner);
    TTown(const TObjectType& objType, TRawIStream* pIStream, int version);
    virtual ~TTown();

    virtual TLinkableObject* getPContainedObject();
    virtual const TLinkableObject* getPContainedObject() const;

    virtual void importText(std::istream* pIStream, EGameVersion version);
    virtual void write(TRawOStream* pOStream, int version) const;
    virtual std::string getTypeName() const;
    virtual bool isCustomized() const;
    virtual bool hasText() const;
    virtual void exportText(std::ostream* pOStream, EGameVersion version) const;

    // The faction: the object type's subtype for a town.
    TTownType getTownType() const;
    const TTypeTraits& getTownTypeTraits() const { return s_akTypeTraits[getTownType()]; }
    bool getBIsBuildingDisabled(TBuilding building) const;
    bool getBCustomName() const { return _m_bCustomName; }
    void setBCustomName(bool bCustomName) { _m_bCustomName = bCustomName; }
    const std::string& getName() const { return _m_name; }
    // Evidence: h3maped 0x4c238d.
    void setName(const std::string& newName);
    // A random town's alignment: the player whose town type it takes, or
    // none for its owner's or a random one.
    //
    // Evidence: Set by 0x4c24e2.
    TPlayer getAlignment() const { return _m_alignment; }
    void setAlignment(TPlayer newAlignment);
    const TArmy& getGarrison() const { return _m_garrison; }
    bool getBCustomGarrison() const { return _m_bCustomGarrison; }
    bool getBCustomBuildings() const { return _m_bCustomBuildings; }
    void setBCustomBuildings(bool bCustomBuildings) { _m_bCustomBuildings = bCustomBuildings; }
    const TArray<TBuildingState, s_kNumBuildings>& getBuildingStates() const { return _m_aBuildingState; }
    void setBuildingStates(const TArray<TBuildingState, s_kNumBuildings>& newBuildingStates);
    bool getBGroupedFormation() const { return _m_bGroupedFormation; }
    void setBCustomGarrison(bool bCustomGarrison) { _m_bCustomGarrison = bCustomGarrison; }
    void setBGroupedFormation(bool bGroupedFormation) { _m_bGroupedFormation = bGroupedFormation; }
    void setGarrison(const TArmy& newGarrison);
    const std::bitset<kNumSpells>& getObligatorySpellsMask() const { return _m_obligatorySpellsMask; }
    const std::bitset<kNumSpells>& getDisabledSpellsMask() const { return _m_disabledSpellsMask; }
    void setObligatorySpellsMask(const std::bitset<kNumSpells>& newMask);
    void setDisabledSpellsMask(const std::bitset<kNumSpells>& newMask);
    const std::vector<TTimedEvent>& getTimedEvents() const { return _m_events; }
    void setTimedEvents(const std::vector<TTimedEvent>& newTimedEvents);
    THero* getPVisitingHero() { return _m_pVisitingHero; }
    // Keeps a clone of the hero, or none.
    void setVisitingHero(const THero* pNewVisitingHero);
    const THero* getPVisitingHero() const { return _m_pVisitingHero; }

private:
    bool _m_bCustomName : 1;
    bool _m_bCustomGarrison : 1;
    bool _m_bCustomBuildings : 1;
    bool _m_bGroupedFormation : 1;
    std::string _m_name;
    TArmy _m_garrison;
    TArray<TBuildingState, s_kNumBuildings> _m_aBuildingState;
    std::bitset<kNumSpells> _m_obligatorySpellsMask;
    std::bitset<kNumSpells> _m_disabledSpellsMask;
    std::vector<TTimedEvent> _m_events;
    THero* _m_pVisitingHero;
    TPlayer _m_alignment;
};

TRawIStream& operator>>(TRawIStream& stream, TTown::TGeneratorBonuses& bonuses);
TRawOStream& operator<<(TRawOStream& stream, const TTown::TGeneratorBonuses& bonuses);

// The town type traits (TownTypeTraits.cpp).
//
// Evidence: h3maped 0x592e18 points at the rows, and the loader names them
// (0x4cb3e7).
extern const TTown::TTypeTraits* akTownTypeTraits;

// Each mage guild level's number of spells: 5, 4, 3, 2 and 1. The town
// spells page is its only reader.
//
// Evidence: The table is Town.cpp's: h3maped holds it at .rdata 0x54404c,
// in front of TTown's vtables (0x544064) and behind ToolkitWnd.cpp's last
// (0x544044), 0x61c bytes away from the page's own message map
// (0x544668).
extern const int g_spellsPerGuildLevel[MAGE_GUILD_LEVELS];

void InitializeTownTypeTraitsTable();

#endif  /* HOMM3_EDITOR_TOWN_H */
