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
enum { CityArmy = 2, Armies };
class BattlePreparation;
// The plugin Combat_BattleReplay.era: the results window of a battle against
// the computer has a second button that takes everything back and fights again.
// With HD+ the HD edition says which battles have it (advManager::DoCombat),
// without it a rule does.
class Rematch {
public:
    Rematch(hero* left, armyGroup* leftArmy, int rightPlayer, town* city, hero* right, armyGroup* rightArmy);
    ~Rematch();
    // Undoes the battle when the player asked for another one.
    bool again();
    // Everything that another attempt needs has been kept.
    bool ready() const { return m_ready; }
private:
    hero* m_leaders[2];
    hero* m_leadersBefore[2];
    armyGroup* m_armies[Armies];
    armyGroup* m_armiesBefore[Armies];
    int m_players[2], m_speed;
    i32 m_resources[2][NUM_RESOURCES];
    Rematch* m_outer;
    int m_attempt, m_ground;
    bool m_ready, m_offered, m_asked, m_wanted;
    i8 m_cheater;
    bool m_campaignCheater;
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
// The button that the results window was left with.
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
