#ifndef HOMM3_ERA_FATE_H
#define HOMM3_ERA_FATE_H
#include <string>
#include <vector>

class hero;
class NewmapCell;
struct type_point;

// The blessings and curses of WoG's engine (HE:Y, CurseInfo at 0x027FE810). A hero has one
// entry of a kind, with a value and a number of days. Scripts, Sphinxes and the window of
// the hero screen all use this list.
namespace Era {
// The numbers of the engine. Each kind from 22 to 62 forbids to visit some object.
enum Fate {
    Dazzled = 1, LockedPlace, NoFollowers, LosesGold, GainsRare, LosesMana, GainsMana, ShortSighted,
    GainsExperience, Slowed, GainsWood = 15, GainsOre, GainsGems, GainsMercury, GainsSulfur,
    GainsCrystal, GainsGold, ScholarForbidden = 57, GainsWoodAndOre = 64, Hastened, FateKinds
};

struct FateLine {
    int kind;
    int value;
    int days;
    bool permanent;
    std::string hint(const hero& who) const;
};

// Flag 1 of HE:Y: the value and the days replace those of an entry of the same kind.
bool setFate(hero* who, int kind, int value, int days);
// Flag 2: both are added to them.
bool addFate(hero* who, int kind, int value, int days);
// Flag 3.
void liftFates(hero* who);
// Banners add up with independent expiries. Use the higher of their total and Hastened.
bool startBanner(hero* who, int value, int days);
bool fated(const hero* who, int kind);
// 0 without an entry.
int fateValue(const hero* who, int kind);
// In the order of the engine's list.
void listFates(const hero* who, std::vector<FateLine>& all);
// The start of a player's turn.
void fatesMorning(int player);

// Read the old packed seal only once. Equipment returns before the
// campaign takes a snapshot of the heroes leaving this scenario.
bool validFateEntry(int index, int value);
bool validSealedItem(int index, int value);
void loadArtifactLocks();
void expireArtifactLocks();

// The places of a class that combinations and curses keep locked.
int reservedSlots(const hero* who, int slotClass);
// One search can test many destinations for the same hero. Hold only
// the active curse IDs for that search. Entry takes a fresh snapshot.
class VisitCurses {
    int m_hero;
    bool m_kinds[63];
public:
    explicit VisitCurses(const hero* visitor);
    bool blocked(const hero& visitor, const NewmapCell& cell, const type_point* place, bool notify) const;
};

bool barred(const hero* who, const NewmapCell* cell, bool notify = true, const type_point* place = 0);
bool acceptsFollowers(const hero* who, bool notify);
}
#endif
