#ifndef HOMM3_ERA_BEFORE_BATTLE_H
#define HOMM3_ERA_BEFORE_BATTLE_H
#include <string>
#include "fixed_ints.h"
#include "era_battle_memory.h"
#include "era_actor.h"
class hero;
class armyGroup;
class combatManager;

// What ERA_SystemOptionsExtension does before a battle.
namespace Era {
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

// One encounter may contain multiple attempts.
class BattlePreparation {
    BattleStorage m_storage;
    MemoryActor m_map;
    combatManager* m_board;
    struct ReturnState {
        int inCombat, winner, skeletons, unit;
        bool retreated, surrendered;
    } m_return;
    void startAttempt();
    BattlePreparation* m_outer;
    LandmarkBattle* m_frame;
    static BattlePreparation* s_current;
    friend bool unseenBattle();
    const int m_quick, m_spells, m_attacker, m_defender;
    bool m_chosen, m_full;
    int m_shortcut, m_attempt;

    BattlePreparation(const BattlePreparation&);
    void operator=(const BattlePreparation&);
    void engage(const hero* left, const hero* right, const armyGroup* a, const armyGroup* b);

public:
    BattlePreparation(const hero* left, int defender);
    ~BattlePreparation();
    void route(const hero* left, const hero* right, armyGroup* a, armyGroup* b);
    bool fullBattle() const { return m_full; }
    int shortcut() const { return m_shortcut; }
    void byHand();
    void retry();
};
bool unseenBattle();
// The heading of the window for creatures that a rule lets join, given out once.
std::string guestHeading();
// Part of an army comes over to a hero, as many of each place as "counts"
// tells. A person makes room in a window and can leave some behind.
bool winOver(hero& who, armyGroup& from, const int* counts, const char* heading);
}
#endif
