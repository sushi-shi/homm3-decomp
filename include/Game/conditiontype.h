#ifndef HOMM3_CONDITIONTYPE_H
#define HOMM3_CONDITIONTYPE_H

// The victory and loss condition types: the map format's ordinals, the type
// byte of a map's (and a save's) victory and loss records. The game keeps
// them in VictoryConditionStruct::Type and LossConditionStruct::Type; the
// map editor writes and reads them.
enum TVictoryConditionType {
    // VictoryConditionStruct initializes Type to -1. A map or save
    // stores the byte 0xff.
    eVCNone = -1,
    eVCAquireArtifact = 0,
    eVCAccumulateCreature = 1,
    eVCAccumulateResource = 2,
    eVCUpgradeTown = 3,
    eVCBuildHolyGrailStruct = 4,
    eVCDefeatHero = 5,
    eVCCaptureTown = 6,
    eVCDefeatMonster = 7,
    eVCFlagAllCreatureGenerators = 8,
    eVCFlagAllMines = 9,
    eVCTransportArtifact = 10,
    kNumVictoryConditionTypes = 11,
    // The game's own types past the map editor's range, in the same style:
    // 11 is the engine's every-monster-dead sweep of
    // CheckForDefeatedMonsterWin, 12 Complete's survive-until victory.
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

#endif
