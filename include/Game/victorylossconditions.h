#ifndef HOMM3_VICTORYLOSSCONDITIONS_H
#define HOMM3_VICTORYLOSSCONDITIONS_H

#include "fixed_ints.h"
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
    char Type;
    bool AllowNormalVictory;
    bool AppliesToComputer;
    TArtifact ArtifactNum;
    TCreatureType CreatureType;
    i32 NumCreatures;
    i32 ResourceType;
    i32 NumResources;
    i32 TownX;
    i32 TownY;
    i32 TownZ;
    // Each level is a zero-based offset from the first building
    // in its row, Town Hall or Fort.
    char HallLevel;
    char CastleLevel;
    // The map identifies a hero by position. The game resolves
    // HeroID once it knows which heroes occupy those squares.
    i32 HeroX;
    i32 HeroY;
    i32 HeroZ;
    THeroID HeroID;
    i32 MonsterX;
    i32 MonsterY;
    i32 MonsterZ;
    // A survival objective counts whole days completed.
    i32 m_numDays;
    bool GameWon;
    char playerWinner;

    VictoryConditionStruct()
      : Type(eVCNone), GameWon(false), playerWinner(NO_PLAYER) {}
    bool applies_to_player(i32 player_id) const;
    bool CheckForArtifactWin();
    bool CheckForTotalCreatures();
    bool CheckForTotalResources();
    bool CheckForUpgradedTown();
    bool CheckForGrailBuildingWin();
    bool CheckForHeroDefeatWin(const i32 winning_player, const hero* loser);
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
    i32 TownX;
    i32 TownY;
    i32 TownZ;
    i32 HeroX;
    i32 HeroY;
    i32 HeroZ;
    THeroID HeroID;
    i16 NumDays;
    bool GameLost;
    char playerLoser;

    LossConditionStruct()
      : Type(eLCNone), GameLost(false), playerLoser(NO_PLAYER) {}
    bool CheckForDefeatedHeroLoss(const hero* loser);
    bool heroKilled(const hero* loser, i32 old_owner = NO_PLAYER);
    bool CheckForDefeatedTownLoss(const i32 old_owner, const town* lost_town);
    bool CheckForTimeLimitExpired();
};

#endif
