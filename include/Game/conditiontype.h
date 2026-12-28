#ifndef HOMM3_CONDITIONTYPE_H
#define HOMM3_CONDITIONTYPE_H

// A map or save starts each victory and loss record with a type byte.
// Both use 0xff for no special condition.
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

enum TLossConditionType {
    eLCNone = -1,
    eLCLoseTown = 0,
    eLCLoseHero = 1,
    eLCTimeExpires = 2,
    kNumLossConditionTypes = 3
};

#endif
