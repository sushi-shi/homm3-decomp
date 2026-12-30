#ifndef HOMM3_ERA_REMATCH_H
#define HOMM3_ERA_REMATCH_H
#include "armygrp.h"
#include "era_actor.h"
class combatManager;
class hero;
class town;
class armyGroup;
namespace Era {
// Behind the armies of the two sides.
enum { CityArmy = COMBAT_DEFENDER + 1, Armies };
class BattlePreparation;
// The plugin Combat_BattleReplay.era: the results window of a battle against
// the computer has a second button that takes everything back and fights again.
enum { FightAgain = 0x7803 };
class Rematch {
public:
    Rematch(hero* left, armyGroup* leftArmy, int rightPlayer, town* city, hero* right, armyGroup* rightArmy);
    ~Rematch();
    // Undoes the battle when the player asked for another one.
    bool again();
private:
    hero* m_leaders[COMBAT_DEFENDER + 1];
    hero* m_leadersBefore[COMBAT_DEFENDER + 1];
    armyGroup* m_armies[Armies];
    armyGroup* m_armiesBefore[Armies];
    int m_players[COMBAT_DEFENDER + 1], m_speed;
    i32 m_resources[COMBAT_DEFENDER + 1][NUM_RESOURCES];
    Rematch* m_outer;
    int m_attempt, m_ground;
    bool m_ready, m_offered, m_asked, m_wanted;
    friend class BattleOutcome;
    friend bool rematchOffered();
    friend bool offerRematch();
    friend bool rematchAsked();
    friend int battleAttempt();
    friend int rematchTerrain();
    friend void answerResults(int);
    Rematch(const Rematch&);
    void operator=(const Rematch&);
};
// A rule lets the player fight this battle again. False if that cannot be.
bool offerRematch();
bool rematchOffered();
bool rematchAsked();
// Whether the battle now is not the first one.
int battleAttempt();
// Zero keeps the map and its ordinary picture rules.
int rematchTerrain();
void answerResults(int answer);
void keepState(bool restore);

// An attempt's winner and opponent stay associated with its decisions even
// after the battlefield has been released. Only the screen may offer a retry.
class BattleOutcome {
public:
    BattleOutcome(int side, const hero* left, const hero* right, bool town = false,
                  bool simulated = false, bool retreated = false, bool surrendered = false);
    int casualties();
    int experience(int amount);
    void screen();
private:
    MemoryActor m_scene;
    const hero* m_winner;
    const hero* m_loser;
    int m_side;
    bool m_simulated, m_own;
};
}
#endif
