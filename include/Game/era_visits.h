#ifndef HOMM3_ERA_VISITS_H
#define HOMM3_ERA_VISITS_H

#include "fixed_ints.h"
#include "era_actor.h"

class hero;
class NewmapCell;
struct type_point;

namespace Era {
struct Adventure;
struct AdventureUse;
// A virtual visit needs no fabricated map object or adjacent guard pass.
bool snapshotVisit(Adventure& v, const hero& visitor, const type_point& point,
                   bool human, int origin, int object, int subtype);
struct AdventureQuery;
struct AdventureQueryResult;
struct AdventureOffer;
struct AdventureChange;
struct AdventureCache;
struct AdventureGoods;
struct AdventureEnd;
struct AdventureEndResult;
enum MonsterOutcome { MonsterPending, MonsterDefeated, MonsterRecruited, MonsterFled };
void resolveMonsters(MonsterOutcome outcome, const type_point& point);

// One per DispatchEvent or adjacent encounter, including recursion.
// Never keep a player, hero or map pointer between phases.
class AdventureVisit {
    MemoryActor m_actor;
    AdventureVisit* m_outer;
    MonsterOutcome m_resolution;
    int m_unit, m_count, m_gift;
    bool m_claimed, m_standardMonster;
    friend void resolveMonsters(MonsterOutcome, const type_point&);
    struct SearchDecision {
        int movement, cost, before, preference;
        const char* notice;
    };
    int m_id, m_player, m_x, m_y, m_z, m_kind, m_subtype, m_instance, m_number;
    int m_origin, m_outcome, m_choice, m_beforeMana, m_amount, m_day;
    bool m_active, m_human, m_pickup;
    enum Phase { Opening, AtSite, Finished };
    Phase m_phase;
    u32 m_flags;
    int m_mine, m_owner, m_spell, m_skill, m_mastery, m_town;
    bool m_book, m_known, m_stocked, m_market;
    void readProgress(AdventureEnd& e, const hero& h, NewmapCell& cell) const;
    void readEncounter(AdventureEnd& e, hero& h) const;
    bool validTask(const AdventureEnd& e, const AdventureEndResult& r) const;
    bool settle(const Listener& listener, const AdventureOffer& offer,
                const AdventureEnd& e, const AdventureEndResult& r);
    void complete(const AdventureEndResult& r);
    AdventureVisit(const AdventureVisit&);
    AdventureVisit& operator=(const AdventureVisit&);
    bool same(const NewmapCell& cell) const;
    bool offer(bool companion, const Listener* again);
    bool commit(const Listener& listener, const AdventureOffer& offer, const int* memory,
                const AdventureChange& change, const AdventureUse* use = 0,
                const SearchDecision* search = 0);
public:
    AdventureVisit(const hero& visitor, const NewmapCell& cell, const type_point& point,
                   bool human, bool adjacent = false);
    ~AdventureVisit();
    bool refresh(hero*& visitor, NewmapCell*& cell, bool requireObject = true) const;
    // A replay invalidates prior decisions. Only a combat return or a
    // fresh phase may bind the surviving visitor to the new attempt.
    bool resume(hero*& visitor, NewmapCell*& cell, bool requireObject = true);
    bool enter();
    // True lets Complete handle the visit. A No option can explicitly continue ordinary recruitment.
    // Artifacts wait for payment or guards. Obelisks wait for the puzzle.
    bool use(bool collecting = false);
    // The fountain runs before its ordinary effect, the well after it.
    // In a tavern the last answer decides whether to open the town screen.
    bool landmark();
    bool pickedUp() const { return m_pickup; }
    int amount() const { return m_amount; }
    void collected(int amount) { m_amount = amount; }
    bool preparePile(hero*& h, NewmapCell*& cell);
    void approach(hero& h, NewmapCell& cell, bool follow = false) const;
    void refuse();
    void finish();
};

// The cache owns its saved rolls. Only a selected, fully validated prize
// can consume them. Complete removes the object before checking for levels.
void describeCache(AdventureCache& cache, const hero& who, const NewmapCell& cell, const type_point& point);
bool checkCache(const AdventureCache& cache, const Adventure& site, const AdventureChange& change,
                const hero& who, int& rows);
void consumeCache(const type_point& point, int id, int curses);
void givePrize(hero& who, const AdventureCache& cache, const AdventureChange& change);

// A quantity is in map units (500 per chest unit, 100 per gold pile).
bool quoteAdventure(AdventureGoods& out, const hero& h, const NewmapCell& cell, const type_point& point,
                    bool human, int origin = 0, bool follow = false);
void priceApproach(hero& h, NewmapCell& cell, const type_point& point, bool human, int origin, bool follow);
int adventureExperience(const hero& visitor, const NewmapCell& cell, const type_point& point, bool human);
// Lightweight quotes and previews can supply their own visit snapshot.
bool answerQuery(const AdventureQuery& e, AdventureQueryResult& r);
bool queryAdventure(AdventureQuery& e, AdventureQueryResult& r, const hero* visitor,
                    const NewmapCell& cell, const type_point& point, int observer = -1);
// Message zero is a silent map or AI check. A town can have no visiting hero.
bool adventureBlocked(AdventureQuery& e, int player, const hero* visitor, int message);
i32 adventureValue(const hero& visitor, const NewmapCell& cell, const type_point& point);
bool adventurePopup(const NewmapCell* cell, const type_point& point, int observer);
bool hutPopup(const hero* visitor, const NewmapCell* cell, const type_point& point, int observer);
void adventureHint(const hero* visitor, const NewmapCell* cell, const type_point& point, bool popup, int observer = -1);
}

#endif
