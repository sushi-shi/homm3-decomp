#ifndef HOMM3_VICTORYLOSSCONDITIONS_H
#define HOMM3_VICTORYLOSSCONDITIONS_H

#include "va.h"

#include "artifact.h"
#include "struct.h"
#include "town.h"

class hero;
class town;

// The condition types of VictoryConditionStruct::m_type and
// LossConditionStruct::m_type: the map format's victory and loss ordinals.
enum EVictoryConditionType {
    // VictoryConditionStruct initializes m_type to -1; DC and Mac
    // displayVCWinLoss both dispatch this empty condition separately. A
    // map or save stores the byte 0xff.
    VICTORY_CONDITION_NONE = -1,
    // 0x5f1610 CheckForArtifactWin's main arm gates on `cmp Type,0`,
    // the map-format acquire-artifact ordinal.
    VICTORY_CONDITION_ARTIFACT = 0,
    // 0x5f1b10 CheckForTotalCreatures gates on `cmp Type,1` and
    // 0x5f1d40 CheckForUpgradedTown on `cmp Type,3`; the values agree
    // with the map-format victory-condition ordinal (0 artifact,
    // 1 creatures, 2 resources, 3 upgrade town, ...).
    VICTORY_CONDITION_TOTAL_CREATURES = 1,
    // ai_player.obj joins for purchase_building's two inlined helpers:
    // value_of_castle_upgrade and value_of_hall both price the 5,000,000
    // upgrade-town victory bonus behind `cmp Type,3`.
    VICTORY_CONDITION_UPGRADE_TOWN = 3,
    // town.obj joins for initialize_buildings' Grail-slot gate;
    // ai_player.obj for find_all_destinations' fixed grail-spot value.
    VICTORY_CONDITION_BUILD_GRAIL = 4,
    // 0x5f2390 CheckForDefeatedMonsterWin dispatches on both: 7 is the
    // map-format defeat-monster ordinal, 11 the engine's
    // every-monster-dead sweep of the same routine.
    VICTORY_CONDITION_DEFEAT_MONSTER = 7,
    VICTORY_CONDITION_DEFEAT_ALL_MONSTERS = 11,
    // Complete adds the survive-until victory immediately after the
    // original map-format range. 0x5f2810 gates on `cmp Type,0xc`.
    VICTORY_CONDITION_SURVIVE_TIME = 12,
    // 0x5f2860 CheckForArtifactTransportWin and AI_get_value_of_artifact
    // gate on `cmp Type,0xa`, the map-format transport-artifact ordinal.
    VICTORY_CONDITION_TRANSPORT_ARTIFACT = 10,
    VICTORY_CONDITION_TOTAL_RESOURCES = 2,
    VICTORY_CONDITION_DEFEAT_HERO = 5,
    VICTORY_CONDITION_CAPTURE_TOWN = 6,
    VICTORY_CONDITION_FLAG_ALL_GENERATORS = 8,
    VICTORY_CONDITION_FLAG_ALL_MINES = 9
};

enum ELossConditionType {
    // LossConditionStruct initializes m_type to -1, the validation clears a
    // condition it cannot keep to -1 and NewSMapHeader::save writes no
    // payload for it; a map or save stores the byte 0xff.
    LOSS_CONDITION_NONE = -1,
    LOSS_CONDITION_LOSE_TOWN = 0,
    LOSS_CONDITION_LOSE_HERO = 1,
    LOSS_CONDITION_TIME_LIMIT = 2
};

// Original DisplayVCWinLoss and CPlayerWonMsg publics use AAU: source struct.
struct VictoryConditionStruct {
public:
    // Dreamcast records Type, AllowNormalVictory and AppliesToComputer (and
    // LossConditionStruct::Type) as plain char. Retail keeps signed char:
    // with plain char NewSMapHeader::save's type copy and -1 tests compile
    // to different code (95.45 -> 94.57), while signed char reproduces the
    // retail body.
    signed char m_type;
    signed char m_allowNormalVictory;
    signed char m_appliesToComputer;
    char m_paddingBeforeArtifact;
    // CheckForArtifactTransportWin and AI_get_value_of_artifact both read
    // the full retail dword at +4 as the requested artifact ordinal.
    // Dreamcast CodeView carries the source enum type; value_of_town is the
    // first retail consumer whose register schedule distinguishes the typed
    // member from an int-to-enum bridge. Storage remains the same dword;
    // game.cpp's loaders cross the map-format ordinal into it.
    TArtifact m_artifactNum;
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
    TCreatureType m_creatureType;
    int m_numCreatures;
    int m_resourceType;
    int m_resourceAmount;
    int m_townX;
    int m_townY;
    int m_townZ;
    // CheckForUpgradedTown (0x5f1d40) dispatches both of its switches
    // with `movsx` BYTE reads at +0x24/+0x25 - retail kept the DC pair
    // HallLevel/CastleLevel char-sized where it widened the neighbours.
    // ai_player.obj's two purchase_building helpers read them too:
    // value_of_hall reads HallLevel + HALL_TOWN_ID as its victory bar,
    // value_of_castle_upgrade indexes bitNumber[CASTLE_FORT_ID +
    // CastleLevel].
    signed char m_hallLevel;
    signed char m_castleLevel;
    char m_paddingBeforeHeroPosition[2];
    // ValidateVictoryLossConditions constructs a type_point from these
    // three dwords at +0x28/+0x2c/+0x30 before resolving HeroID.  They are
    // the retail-widened form of the DC HeroX/HeroY/HeroZ trio.
    int m_heroX;
    int m_heroY;
    int m_heroZ;
    int m_heroId;
    // CheckForDefeatedMonsterWin (0x5f2390) packs the words at
    // +0x38/+0x3c and the byte at +0x40 into a type_point - the DC
    // MonsterX/MonsterY/MonsterZ trio, int-widened like the town trio.
    int m_monsterX;
    int m_monsterY;
    int m_monsterZ;
    // CheckForTimeSurvival (0x5f2810) compares the computed absolute day
    // against the full dword at +0x44.
    int m_numDays;
    unsigned char m_gameWon;
    signed char m_playerWinner;
    char m_paddingAfterWinner[2];

    // E:\gamedcs\VictoryLossConditions.h
    VA(0x004bc340, 0xE)  // anchor-caller (SavedGameHeader ctor)
    DC_ADDRESS(0x0bccdc, 0x1e)
    VictoryConditionStruct()
      : m_type(VICTORY_CONDITION_NONE), m_gameWon(0), m_playerWinner(-1) {}
    int appliesToPlayer(long playerId) const;
    // 0x5f1b10, CheckForTotalResources' twin. advManager::DoEvent
    // (0x4aaaa0) calls the pair back to back on the same
    // `gpGame->mapHeader.victoryCondition`, each followed by its own
    // CheckEndGame(0).
    unsigned char checkForTotalCreatures();
    unsigned char checkForTotalResources();
    unsigned char checkForUpgradedTown();
    bool checkForHeroDefeatWin(int winningPlayer, const hero* loser);
    bool isTownCaptureTarget(town* thisTown);
    unsigned char checkForTownCaptureWin();
    // `?CheckForDefeatedMonsterWin@VictoryConditionStruct@@QAA_NPBVhero@@
    // Utype_point@@@Z` fixes the whole signature - public, bool, a const
    bool checkForDefeatedMonsterWin(const hero* thisHero,
                                    const type_point monsterLoc);
    unsigned char checkForFlaggedGeneratorWin();
    unsigned char checkForFlaggedMineWin();
    unsigned char checkForArtifactTransportWin(const hero* thisHero,
                                               const type_point townLoc);
    unsigned char isGrailTarget(town* thisTown);
    // Shared comparison expanded in Mac 0x1fdf0c and retained 0x1fe124.
    // Callers own the point lifetimes; no instance state is needed here.
    static unsigned char isGrailTarget(const type_point& thisTownLoc,
                                       const type_point& grailTownLoc,
                                       const type_point& anyTownLoc)
    {
        if (thisTownLoc == grailTownLoc || anyTownLoc == grailTownLoc)
            return 1;
        return 0;
    }
    unsigned char checkForTimeSurvival();
    bool checkForArtifactWin();
    unsigned char checkForGrailBuildingWin();
};
SIZE(VictoryConditionStruct, 0x4C);

// Original DisplayLCWinLoss and CPlayerLostMsg publics use AAU: source struct.
struct LossConditionStruct {
public:
    signed char m_type;
    char m_paddingBeforeTownPosition[3];
    int m_townX;
    int m_townY;
    int m_townZ;
    int m_heroX;
    int m_heroY;
    int m_heroZ;
    int m_heroId;
    short m_numDays;
    // Bool inferred from the native direct return through the proven bool
    // town-loss interface; all writers assign zero or one. DC 0x20 is lowered.
    bool m_gameLost;
    signed char m_playerLoser;

    VA(0x0045bac0, 0xE)  // retained retail body
    DC_ADDRESS(0x0bccfc, 0x22)
    LossConditionStruct()
      : m_type(LOSS_CONDITION_NONE), m_gameLost(false), m_playerLoser(-1) {}
    bool checkForDefeatedHeroLoss(const hero* loser);
    unsigned char heroKilled(const hero* loser);
    bool checkForDefeatedTownLoss(int oldOwner,
                                           const town* lostTown);
    bool checkForTimeLimitExpired();
    void recordLoss(signed char player);
};
SIZE(LossConditionStruct, 0x24);

// --- VictoryConditionStruct ---
// Retail returns the full EAX value (`int`); the Dreamcast byte return above
// documents a platform/build divergence, not the PC signature.

#endif  /* HOMM3_VICTORYLOSSCONDITIONS_H */
