#ifndef HOMM3_CONDITIONTYPE_H
#define HOMM3_CONDITIONTYPE_H

// A map or save starts each victory and loss record with a type byte.
// Both use 0xff for no special condition.
//
// Loki's GameMap.cpp assertions name the bounds of both enums. The
// remaining editor names follow the TVC and TLC classes, including
// the spelling of TVCAquireArtifact.
enum TVictoryConditionType {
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
    // The game accepts two more conditions beyond the editor's range.
    eVCDefeatAllMonsters = 11,
    eVCSurviveTime = 12
};

enum TLossConditionType {
    eLCNone = -1,
    eLCLoseTown = 0,
    eLCLoseHero = 1,
    eLCTimeExpires = 2,
    kNumLossConditionTypes = 3
};

#endif  // HOMM3_CONDITIONTYPE_H
