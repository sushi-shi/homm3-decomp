#ifndef HOMM3_ERA_BEFORE_BATTLE_H
#define HOMM3_ERA_BEFORE_BATTLE_H
#include "fixed_ints.h"
#include "era_battle_memory.h"
#include "era_actor.h"
class hero;
class armyGroup;
class combatManager;

// What ERA_SystemOptionsExtension does before a battle.
namespace Era {
struct BattlePrepare;
struct BattlePrepareResult;
struct Listener;
class LandmarkBattle;
// The way of a hero that the player moves, with the event at its end. A battle in it comes
// from the last step.
class Walk {
    Walk(const Walk&);
    void operator=(const Walk&);

public:
    Walk();
    ~Walk();
};
void beforeStep(const hero& walker);

// "Save Before Battle": writes the game BATTLE! as it was before the step that leads to the
// battle, so that the player can go elsewhere after loading it. Only for an attack of the
// player whose turn it is.
//
//   .  .  .        A: where the hero stands in the saved game, with the movement
//   .  A->B  M     points of that place. B: where it stands when M attacks.
// The hero has to stand on the map: DemobilizeCurrHero() comes first.
void saveBeforeBattle(hero* attacker);
// Save only moves that were made before the restored step. Keep all of them during play.
i32 eventsToSave(i32 count);
// On committing the pre-battle save, highlight the full slot in Load Game.
void savedBattleSlot(const char* slot);

struct BattleEncounter;

// A wandering troop can cause several attempts, but there is only one
// draw and one adventure reward. An unrelated fight has no such caller.
class MonsterEncounter {
    BattleStorage m_storage;
    MemoryActor m_map;
    int m_id, m_owner, m_unit, m_count, m_counter, m_roll, m_seed;
    bool m_human, m_simulated, m_started, m_ready;
    void describe(BattleEncounter& out) const;
    MonsterEncounter(const MonsterEncounter&);
    void operator=(const MonsterEncounter&);
    friend class BattlePreparation;
public:
    MonsterEncounter(const hero& attacker, int unit, int count);
    bool settle(bool won, bool human);
};

// One encounter may contain multiple attempts. Only its final attempt
// returns temporary primary skills and unused mana.
class BattlePreparation {
    BattleStorage m_storage;
    MemoryActor m_map;
    combatManager* m_board;
    struct ReturnState {
        int inCombat, winner, skeletons, unit;
        bool retreated, surrendered;
    } m_return;
    void startAttempt();
    struct Loan {
        int id, owner, stats[4], mana;
    } m_loan[2];
public:
    enum { SupplySlots = 3 };
private:
    struct Blessing {
        int id, owner, stats[4], sealed;
        bool spent[SupplySlots], restored;
    } m_blessing[2];
    void describeBlessings(BattlePrepare& e) const;
    bool offer(const Listener& listener, const BattlePrepare& e, const BattlePrepareResult& r);
    void restoreBlessing(int side);
    friend class BattleOutcome;
    struct Reserve {
        int id, owner, type[7], count[7];
    } m_reserve[2];
    BattlePreparation* m_outer;
    LandmarkBattle* m_frame;
    MonsterEncounter* m_monsters;
    static BattlePreparation* s_current;
    friend bool unseenBattle();
    friend void tellAbsent(combatManager& battle);
    friend void welcomeBack(int winner);
    bool transfer(const Listener& listener, const BattlePrepare& e, const BattlePrepareResult& r,
                  hero& actor, hero* rival, armyGroup& own, armyGroup& enemy, bool reserve);
    const int m_quick, m_spells, m_attacker, m_defender;
    bool m_chosen, m_full;
    int m_shortcut, m_attempt;

    BattlePreparation(const BattlePreparation&);
    void operator=(const BattlePreparation&);
    void phase(int stage, const hero* left, const hero* right, armyGroup* a, armyGroup* b);
    void engage(const hero* left, const hero* right, const armyGroup* a, const armyGroup* b);

public:
    BattlePreparation(const hero* left, int defender, MonsterEncounter* monsters = 0);
    ~BattlePreparation();
    void supplies(const hero* left, const hero* right, armyGroup* a, armyGroup* b);
    void reserves(const hero* left, const hero* right, armyGroup* a, armyGroup* b);
    void route(const hero* left, const hero* right, armyGroup* a, armyGroup* b);
    bool fullBattle() const { return m_full; }
    int shortcut() const { return m_shortcut; }
    void effects(const hero* left, const hero* right);
    void encounter(const hero* left, const hero* right, bool human, bool simulated);
    static bool wandering(BattleEncounter& out);
    void restore();
    void byHand();
    void retry();
};
bool unseenBattle();
}
#endif
