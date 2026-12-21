#ifndef HOMM3_VICTORYLOSSCONDITIONS_H
#define HOMM3_VICTORYLOSSCONDITIONS_H

#include "artifact.h"
#include "conditiontype.h"
#include "heroid.h"
#include "playercount.h"
#include "struct.h"
#include "town.h"

class hero;
class town;

// Only the target fields for the selected condition are meaningful.
// The constructors leave both the condition and the winning or losing player unset.
//
// Network messages copy the entire in-memory record after the player
// number. Maps and saves encode just the fields their condition needs.
//
//    byte 0             20       24
//         +-------------+--------+----------------------------+
//     won |   CNetMsg   | winner | VictoryConditionStruct     | 100
//         +-------------+--------+----------------------------+
//    lost |   CNetMsg   | loser  | LossConditionStruct |        60
//         +-------------+--------+---------------------+
struct VictoryConditionStruct {
public:
    // The upgrade-town victory counts hall and fortification levels separately.
    enum EVictoryHallLevel {
        VICTORY_HALL_TOWN = 0,
        VICTORY_HALL_CITY = 1,
        VICTORY_HALL_CAPITOL = 2
    };
    enum EVictoryCastleLevel {
        VICTORY_CASTLE_FORT = 0,
        VICTORY_CASTLE_CITADEL = 1,
        VICTORY_CASTLE_CASTLE = 2
    };

    char Type;
    bool AllowNormalVictory;
    bool AppliesToComputer;
    TArtifact ArtifactNum;
    TCreatureType CreatureType;
    int NumCreatures;
    int ResourceType;
    int NumResources;
    int TownX;
    int TownY;
    int TownZ;
    // Each level is a zero-based offset from the first building
    // in its row, Town Hall or Fort.
    char HallLevel;
    char CastleLevel;
    // The map identifies a hero by position. The game resolves
    // HeroID once it knows which heroes occupy those squares.
    int HeroX;
    int HeroY;
    int HeroZ;
    THeroID HeroID;
    int MonsterX;
    int MonsterY;
    int MonsterZ;
    // A survival objective counts whole days completed.
    int m_numDays;
    bool GameWon;
    char playerWinner;

    VictoryConditionStruct()
      : Type(eVCNone), GameWon(false), playerWinner(NO_PLAYER) {}
    bool applies_to_player(long player_id) const;
    bool CheckForArtifactWin();
    bool CheckForTotalCreatures();
    bool CheckForTotalResources();
    bool CheckForUpgradedTown();
    bool CheckForGrailBuildingWin();
    bool CheckForHeroDefeatWin(const int winning_player, const hero* loser);
    bool IsTargetHeroDead();
    bool IsTownCaptureTarget(town* thisTown);
    bool CheckForTownCaptureWin();
    bool CheckForDefeatedMonsterWin(const hero* thisHero,
                                    const type_point monster_loc);
    bool CheckForFlaggedGeneratorWin();
    bool CheckForFlaggedMineWin();
    bool CheckForArtifactTransportWin(const hero* thisHero,
                                      const type_point town_loc);
    bool IsGrailTarget(town* thisTown);
    bool check_time_limit();
};

struct LossConditionStruct {
public:
    char Type;
    int TownX;
    int TownY;
    int TownZ;
    int HeroX;
    int HeroY;
    int HeroZ;
    THeroID HeroID;
    short NumDays;
    bool GameLost;
    char playerLoser;

    LossConditionStruct()
      : Type(eLCNone), GameLost(false), playerLoser(NO_PLAYER) {}
    bool CheckForDefeatedHeroLoss(const hero* loser);
    bool heroKilled(const hero* loser);
    bool CheckForDefeatedTownLoss(const int old_owner, const town* lost_town);
    bool CheckForTimeLimitExpired();
};

#endif
