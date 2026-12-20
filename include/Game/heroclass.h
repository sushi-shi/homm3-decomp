#ifndef HOMM3_HEROCLASS_H
#define HOMM3_HEROCLASS_H

// The last two classes belong to Conflux. GetNewHeroId also uses
// kNumHeroClasses to mean no class specified.
enum THeroClass {
    eClassKnight = 0,
    eClassCleric = 1,
    eClassRanger = 2,
    eClassDruid = 3,
    eClassAlchemist = 4,
    eClassWizard = 5,
    eClassPagan = 6,
    eClassHeretic = 7,
    eClassDeathKnight = 8,
    eClassNecromancer = 9,
    eClassOverlord = 10,
    eClassWarlock = 11,
    eClassBarbarian = 12,
    eClassBattleMage = 13,
    eClassBeastmaster = 14,
    eClassWitch = 15,
    eClassPlaneswalker = 16,
    eClassElementalist = 17,
    kNumHeroClasses = 18
};

#endif  // HOMM3_HEROCLASS_H
