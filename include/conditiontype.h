#ifndef HOMM3_CONDITIONTYPE_H
#define HOMM3_CONDITIONTYPE_H

// The victory and loss condition types: the map format's ordinals, the type
// byte of a map's (and a save's) victory and loss records. The game keeps
// them in VictoryConditionStruct::Type and LossConditionStruct::Type; the
// map editor writes and reads them (GameMap.cpp's readers assert
// "vcData.m_type >= eVCNone && vcData.m_type < kNumVictoryConditionTypes"
// and the loss counterpart against -1..2). The spellings are the map
// editor's: Loki's asserts prove eVCNone and kNumVictoryConditionTypes, and
// the rest follow its RTTI-proven TVC*/TLC* condition classes.
enum TVictoryConditionType {
    // VictoryConditionStruct initializes Type to -1; DC and Mac
    // DisplayVCWinLoss both dispatch this empty condition separately. A
    // map or save stores the byte 0xff.
    eVCNone = -1,
    // 0x5f1610 CheckForArtifactWin's main arm gates on `cmp Type,0`.
    eVCAquireArtifact = 0,
    // 0x5f1b10 CheckForTotalCreatures gates on `cmp Type,1`.
    eVCAccumulateCreature = 1,
    eVCAccumulateResource = 2,
    // 0x5f1d40 CheckForUpgradedTown gates on `cmp Type,3`; ai_player's
    // value_of_castle_upgrade and value_of_hall price the 5,000,000
    // upgrade-town victory bonus behind the same compare.
    eVCUpgradeTown = 3,
    // town.obj's initialize_buildings Grail-slot gate; ai_player's
    // find_all_destinations fixed grail-spot value.
    eVCBuildHolyGrailStruct = 4,
    eVCDefeatHero = 5,
    eVCCaptureTown = 6,
    // 0x5f2390 CheckForDefeatedMonsterWin dispatches on 7 and on 11.
    eVCDefeatMonster = 7,
    eVCFlagAllCreatureGenerators = 8,
    eVCFlagAllMines = 9,
    // 0x5f2860 CheckForArtifactTransportWin and AI_get_value_of_artifact
    // gate on `cmp Type,0xa`.
    eVCTransportArtifact = 10,
    kNumVictoryConditionTypes = 11,
    // The game's own types past the map editor's range, in the same style:
    // 11 is the engine's every-monster-dead sweep of
    // CheckForDefeatedMonsterWin, 12 Complete's survive-until victory
    // (0x5f2810 gates on `cmp Type,0xc`).
    eVCDefeatAllMonsters = 11,
    eVCSurviveTime = 12
};

enum TLossConditionType {
    // LossConditionStruct initializes Type to -1, the validation clears a
    // condition it cannot keep to -1 and NewSMapHeader::Save writes no
    // payload for it; a map or save stores the byte 0xff.
    eLCNone = -1,
    eLCLoseTown = 0,
    eLCLoseHero = 1,
    eLCTimeExpires = 2,
    kNumLossConditionTypes = 3
};

#endif  // HOMM3_CONDITIONTYPE_H
