#ifndef HOMM3_VICTORYLOSSCONDITIONS_H
#define HOMM3_VICTORYLOSSCONDITIONS_H

#include "va.h"

#include "artifact.h"
#include "conditiontype.h"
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
    // Evidence: Chinese SoD reads Type as signed but zero-extends
    // the flags (0x717d90 and 0x592580). The editors name them
    // m_bAllowNormalVictory and m_bAppliesToComputer.
    bool AllowNormalVictory;
    bool AppliesToComputer;
    // Evidence: Dreamcast records 0x1ac2, 0x6175 and 0x6d59 all put
    // a char ArtifactNum at byte 3. Windows uses a four-byte field at
    // byte 4. Chinese SoD 0x719348 and Complete 0x5f2961 pass that
    // field directly to hero::HasArtifact(TArtifact).
    TArtifact ArtifactNum;
    // Evidence: Complete 0x5f1b10 passes the next four-byte field to
    // get_creature_total(TCreatureType) and compares the total to the
    // count at byte 12. Dreamcast already used an int for the count.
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
    int HeroID;
    int MonsterX;
    int MonsterY;
    int MonsterZ;
    // A survival objective counts whole days completed.
    int m_numDays;
    bool GameWon;
    char playerWinner;

    VA(0x004bc340, 0xE)
    DC_ADDRESS(0x0bccdc, 0x1e)
    DC_LOC(77, 1)
    VictoryConditionStruct()
      : Type(eVCNone), GameWon(false), playerWinner(NO_PLAYER) {}
    bool applies_to_player(long player_id) const;
    bool CheckForArtifactWin();
    bool CheckForTotalCreatures();
    bool CheckForTotalResources();
    bool CheckForUpgradedTown();
    bool CheckForGrailBuildingWin();
    bool CheckForHeroDefeatWin(const int winning_player, const hero* loser);
    // Evidence: Dreamcast declares IsTargetHeroDead here. No body
    // or caller has been identified in any build.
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
SIZE(VictoryConditionStruct, 0x4C);

struct LossConditionStruct {
public:
    char Type;
    int TownX;
    int TownY;
    int TownZ;
    int HeroX;
    int HeroY;
    int HeroZ;
    int HeroID;
    short NumDays;
    // Evidence: CheckForDefeatedTownLoss returns GameLost directly
    // through its bool interface. Dreamcast's byte type is ambiguous.
    bool GameLost;
    char playerLoser;

    VA(0x0045bac0, 0xE)
    DC_ADDRESS(0x0bccfc, 0x22)
    DC_LOC(141, 1)
    LossConditionStruct()
      : Type(eLCNone), GameLost(false), playerLoser(NO_PLAYER) {}
    bool CheckForDefeatedHeroLoss(const hero* loser);
    bool heroKilled(const hero* loser);
    bool CheckForDefeatedTownLoss(const int old_owner, const town* lost_town);
    bool CheckForTimeLimitExpired();
};
SIZE(LossConditionStruct, 0x24);

#endif  /* HOMM3_VICTORYLOSSCONDITIONS_H */
