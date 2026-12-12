#ifndef HOMM3_VICTORYLOSSCONDITIONS_H
#define HOMM3_VICTORYLOSSCONDITIONS_H

#include "va.h"

#include "artifact.h"
#include "conditiontype.h"
#include "struct.h"
#include "town.h"

class hero;
class town;

// Original DisplayVCWinLoss and CPlayerWonMsg publics use AAU: source struct.
struct VictoryConditionStruct {
public:
    // Dreamcast records Type, AllowNormalVictory and AppliesToComputer (and
    // LossConditionStruct::Type) as plain char, in its older 36-byte record.
    // NewSMapHeader::Save's inline budget moves with Type's type: its note
    // records the form that is exact with plain char.
    char Type;
    // The two flags are bool: the /Od SoD 3.1 game reads Type with movsx and
    // zero-extends these two in every test (applies_to_player 0x717d90,
    // CheckEndGame 0x592580, GetVCText and seven CheckFor... bodies), which
    // plain char never does; both editors' records spell them
    // m_bAllowNormalVictory and m_bAppliesToComputer.
    bool AllowNormalVictory;
    bool AppliesToComputer;
    // CheckForArtifactTransportWin and AI_get_value_of_artifact both read
    // the full retail dword at +4 as the requested artifact ordinal.
    // Dreamcast CodeView carries the source enum type; value_of_town is the
    // first retail consumer whose register schedule distinguishes the typed
    // member from an int-to-enum bridge. Storage remains the same dword;
    // game.cpp's loaders cross the map-format ordinal into it.
    TArtifact ArtifactNum;
    // The Dreamcast field list (dump 0x3e34) orders ArtifactNum,
    // CreatureType, NumCreatures between AppliesToComputer and
    // ResourceType; retail widens the trailing pair to ints.
    // CheckForTotalCreatures (0x5f1b10) pushes the dword at +0x8
    // straight into armyGroup::get_creature_total(TCreatureType) and
    // compares the summed total against the dword at +0xc, fixing both
    // offsets. ArtifactNum is exposed above from its independent +4 retail
    // reads.
    // Complete stores the widened creature ordinal as a dword. The condition
    // checker needs the enum type for its armyGroup call; display-only
    // consumers use the same proven representation without pulling the enum
    // through fragile include cycles.
    TCreatureType CreatureType;
    int NumCreatures;
    int ResourceType;
    int NumResources;
    int TownX;
    int TownY;
    int TownZ;
    // CheckForUpgradedTown (0x5f1d40) dispatches both of its switches
    // with `movsx` BYTE reads at +0x24/+0x25 - retail kept the DC pair
    // HallLevel/CastleLevel char-sized where it widened the neighbours.
    // ai_player.obj's two purchase_building helpers read them too:
    // value_of_hall reads HallLevel + HALL_TOWN_ID as its victory bar,
    // value_of_castle_upgrade indexes bitNumber[CASTLE_FORT_ID +
    // CastleLevel].
    char HallLevel;
    char CastleLevel;
    // ValidateVictoryLossConditions constructs a type_point from these
    // three dwords at +0x28/+0x2c/+0x30 before resolving HeroID.  They are
    // the retail-widened form of the DC HeroX/HeroY/HeroZ trio.
    int HeroX;
    int HeroY;
    int HeroZ;
    int HeroID;
    // CheckForDefeatedMonsterWin (0x5f2390) packs the words at
    // +0x38/+0x3c and the byte at +0x40 into a type_point - the DC
    // MonsterX/MonsterY/MonsterZ trio, int-widened like the town trio.
    int MonsterX;
    int MonsterY;
    int MonsterZ;
    // CheckForTimeSurvival (0x5f2810) compares the computed absolute day
    // against the full dword at +0x44.
    int m_numDays;
    bool GameWon;
    char playerWinner;

    // E:\gamedcs\VictoryLossConditions.h
    VA(0x004bc340, 0xE)  // anchor-caller (SavedGameHeader ctor)
    DC_ADDRESS(0x0bccdc, 0x1e)
    DC_LOC(77, 1)
    VictoryConditionStruct()
      : Type(eVCNone), GameWon(false), playerWinner(-1) {}
    bool applies_to_player(long player_id) const;
    // 0x5f1b10, CheckForTotalResources' twin. advManager::DoEvent
    // (0x4aaaa0) calls the pair back to back on the same
    // `gpGame->sMapHeader.m_victoryCondition`, each followed by its own
    // CheckEndGame(0).
    bool CheckForTotalCreatures();
    bool CheckForTotalResources();
    bool CheckForUpgradedTown();
    bool CheckForHeroDefeatWin(int winning_player, const hero* loser);
    // Dreamcast declares IsTargetHeroDead here and never calls it; no native
    // image has a body.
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
    // Shared comparison expanded in Mac 0x1fdf0c and retained 0x1fe124.
    // Callers own the point lifetimes; no instance state is needed here.
    // Dreamcast writes both operator== calls in each caller (lines 213, 269);
    // CheckForGrailBuildingWin does, and IsGrailTarget(town*) keeps this
    // helper because the written comparison drops it from 100% (98.64).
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
SIZE(VictoryConditionStruct, 0x4C);

// Original DisplayLCWinLoss and CPlayerLostMsg publics use AAU: source struct.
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
    // Bool inferred from the native direct return through the proven bool
    // town-loss interface; all writers assign zero or one. DC 0x20 is lowered.
    bool GameLost;
    char playerLoser;

    VA(0x0045bac0, 0xE)  // retained retail body
    DC_ADDRESS(0x0bccfc, 0x22)
    DC_LOC(141, 1)
    LossConditionStruct()
      : Type(eLCNone), GameLost(false), playerLoser(-1) {}
    bool CheckForDefeatedHeroLoss(const hero* loser);
    bool heroKilled(const hero* loser);
    bool CheckForDefeatedTownLoss(int old_owner,
                                           const town* lost_town);
    bool CheckForTimeLimitExpired();
    void recordLoss(signed char player);
};
SIZE(LossConditionStruct, 0x24);

#endif  /* HOMM3_VICTORYLOSSCONDITIONS_H */
