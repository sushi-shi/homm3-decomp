#ifndef HOMM3_VICTORYLOSSCONDITIONS_H
#define HOMM3_VICTORYLOSSCONDITIONS_H

#include "artifact.h"
#include "conditiontype.h"
#include "struct.h"
#include "town.h"

class hero;
class town;

struct VictoryConditionStruct {
public:
    char Type;
    char AllowNormalVictory;
    char AppliesToComputer;
    TArtifact ArtifactNum;
    TCreatureType CreatureType;
    int NumCreatures;
    int ResourceType;
    int NumResources;
    int TownX;
    int TownY;
    int TownZ;
    char HallLevel;
    char CastleLevel;
    int HeroX;
    int HeroY;
    int HeroZ;
    int HeroID;
    int MonsterX;
    int MonsterY;
    int MonsterZ;
    int m_numDays;
    bool GameWon;
    char playerWinner;

    VictoryConditionStruct()
      : Type(eVCNone), GameWon(false), playerWinner(-1) {}
    bool applies_to_player(long player_id) const;
    bool CheckForTotalCreatures();
    bool CheckForTotalResources();
    bool CheckForUpgradedTown();
    bool CheckForHeroDefeatWin(int winning_player, const hero* loser);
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
    // Callers own the point lifetimes; no instance state is needed here.
    static bool IsGrailTarget(const type_point& thisTownLoc,
                              const type_point& grailTownLoc,
                              const type_point& anyTownLoc)
    {
        if (thisTownLoc == grailTownLoc || anyTownLoc == grailTownLoc)
            return true;
        return false;
    }
    bool checkForTimeSurvival();
    bool CheckForArtifactWin();
    bool CheckForGrailBuildingWin();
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
    int HeroID;
    short NumDays;
    bool GameLost;
    char playerLoser;

    LossConditionStruct()
      : Type(eLCNone), GameLost(false), playerLoser(-1) {}
    bool CheckForDefeatedHeroLoss(const hero* loser);
    bool heroKilled(const hero* loser);
    bool CheckForDefeatedTownLoss(int old_owner,
                                           const town* lost_town);
    bool CheckForTimeLimitExpired();
    void recordLoss(signed char player);
};

#endif
