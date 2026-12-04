#include "va.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "herodefs.h"

#include "hero.h"
#include "resourcemanager.h"
#include "textresource.h"

// Retail initial data: parsers fill names and numeric traits later; hero
// portraits, starting skills/stacks and availability already exist at startup.
DATA(0x00679dd0)
THeroTraits g_heroTraitsStorage[163] = {
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillArchery, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS000Kn.PCX", "HPL000Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillArchery, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureArcher, eCreatureArcher, eCreatureArcher, "HPS001Kn.PCX", "HPL001Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillDefense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureGriffin, eCreatureGriffin, "HPS002Kn.PCX", "HPL002Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillNavigation, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS003Kn.PCX", "HPL003Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillEstates, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS004Kn.PCX", "HPL004Kn.PCX", { 1 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS005Kn.PCX", "HPL005Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureBallista, eCreatureGriffin, "HPS006Kn.PCX", "HPL006Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS007Kn.PCX", "HPL007Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillFirstAid, eMasteryBasic, 1, { 0, 0, 0 }, eSpellStoneSkin, eCreaturePikeman, eCreatureFirstAidTent, eCreatureGriffin, "HPS008Cl.PCX", "HPL008Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillDiplomacy, eMasteryBasic, 1, { 0, 0, 0 }, eSpellBless, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS009Cl.PCX", "HPL009Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillEstates, eMasteryBasic, 1, { 0, 0, 0 }, eSpellWeakness, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS010Cl.PCX", "HPL010Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, eSpellFrostRing, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS011Cl.PCX", "HPL011Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, 1, { 0, 0, 0 }, eSpellCurse, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS012Cl.PCX", "HPL012Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, eSpellDispel, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS013Cl.PCX", "HPL013Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 1, { 0, 0, 0 }, eSpellPrayer, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS014Cl.PCX", "HPL014Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, eSpellCure, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS015Cl.PCX", "HPL015Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassRanger, eSecSkillLeadership, eMasteryBasic, eSecSkillDefense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS016Rn.PCX", "HPL016Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceDwarf, eClassRanger, eSecSkillMagicResistance, eMasteryBasic, eSecSkillLuck, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureDwarf, eCreatureDwarf, eCreatureDwarf, "HPS017Rn.PCX", "HPL017Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceElf, eClassRanger, eSecSkillArchery, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, eSpellNone, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS018Rn.PCX", "HPL018Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassRanger, eSecSkillLeadership, eMasteryBasic, eSecSkillDiplomacy, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS019Rn.PCX", "HPL019Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceDwarf, eClassRanger, eSecSkillMagicResistance, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, eSpellNone, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS020Rn.PCX", "HPL020Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceElf, eClassRanger, eSecSkillArchery, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureCentaur, eCreatureWoodElf, eCreatureWoodElf, "HPS021Rn.PCX", "HPL021Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceDwarf, eClassRanger, eSecSkillMagicResistance, eMasteryBasic, eSecSkillPathfinding, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS022Rn.PCX", "HPL022Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceElf, eClassRanger, eSecSkillArchery, eMasteryBasic, eSecSkillLogistics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS023Rn.PCX", "HPL023Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, 1, { 0, 0, 0 }, eSpellSlayer, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS024Dr.PCX", "HPL024Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceDwarf, eClassDruid, eSecSkillWisdom, eMasteryAdvanced, eSecSkillSiegeBallistics, eMasteryBasic, 1, { 0, 0, 0 }, eSpellCure, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS025Dr.PCX", "HPL025Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceElf, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, eSpellCurse, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS026Dr.PCX", "HPL026Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillFirstAid, eMasteryBasic, 1, { 0, 0, 0 }, eSpellSummonBoat, eCreatureCentaur, eCreatureFirstAidTent, eCreatureWoodElf, "HPS027Dr.PCX", "HPL027Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceDwarf, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS028Dr.PCX", "HPL028Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceElf, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillLuck, eMasteryBasic, 1, { 0, 0, 0 }, eSpellFortune, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS029Dr.PCX", "HPL029Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, eSpellIceBolt, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS030Dr.PCX", "HPL030Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceElf, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillScouting, eMasteryBasic, 1, { 0, 0, 0 }, eSpellProtectionFromAir, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS031Dr.PCX", "HPL031Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassAlchemist, eSecSkillMysticism, eMasteryBasic, eSecSkillScouting, eMasteryBasic, 1, { 0, 0, 0 }, eSpellShield, eCreatureStoneGargoyle, eCreatureStoneGargoyle, eCreatureStoneGargoyle, "HPS032Al.PCX", "HPL032Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceGenie, eClassAlchemist, eSecSkillMagicScholar, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreatureGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS033Al.PCX", "HPL033Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassAlchemist, eSecSkillMysticism, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, eSpellHaste, eCreatureGremlin, eCreatureStoneGolem, eCreatureStoneGolem, "HPS034Al.PCX", "HPL034Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceGenie, eClassAlchemist, eSecSkillMagicScholar, eMasteryBasic, eSecSkillDefense, eMasteryBasic, 1, { 0, 0, 0 }, eSpellShield, eCreatureGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS035Al.PCX", "HPL035Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassAlchemist, eSecSkillMysticism, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreatureGremlin, eCreatureBallista, eCreatureStoneGolem, "HPS036Al.PCX", "HPL036Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceGenie, eClassAlchemist, eSecSkillMagicScholar, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 1, { 0, 0, 0 }, eSpellHaste, eCreatureGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS037Al.PCX", "HPL037Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassAlchemist, eSecSkillMysticism, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreatureGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS038Al.PCX", "HPL038Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceGenie, eClassAlchemist, eSecSkillMagicScholar, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreatureGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS039Al.PCX", "HPL039Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassWizard, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, eSpellHypnotize, eCreatureGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS040Wz.PCX", "HPL040Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceGenie, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, 1, { 0, 0, 0 }, eSpellStoneSkin, eCreatureGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS041Wz.PCX", "HPL041Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, eSpellDispel, eCreatureGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS042Wz.PCX", "HPL042Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceGenie, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, eSpellFortune, eCreatureGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS043Wz.PCX", "HPL043Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillSiegeBallistics, eMasteryBasic, 1, { 0, 0, 0 }, eSpellShield, eCreatureGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS044Wz.PCX", "HPL044Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceGenie, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, eSpellChainLightning, eCreatureGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS045Wz.PCX", "HPL045Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillDiplomacy, eMasteryBasic, 1, { 0, 0, 0 }, eSpellHaste, eCreatureGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS046Wz.PCX", "HPL046Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceGenie, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, 1, { 0, 0, 0 }, eSpellCurse, eCreatureGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS047Wz.PCX", "HPL047Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassPagan, eSecSkillScouting, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, eSpellNone, eCreatureImp, eCreatureHellHound, eCreatureHellHound, "HPS048Hr.PCX", "HPL048Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceEfreet, eClassPagan, eSecSkillMagicScholar, eMasteryBasic, eSecSkillWisdom, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS049Hr.PCX", "HPL049Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceDemon, eClassPagan, eSecSkillDefense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, eSpellNone, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS050Hr.PCX", "HPL050Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassPagan, eSecSkillBattleTactics, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureImp, eCreatureImp, eCreatureImp, "HPS051Hr.PCX", "HPL051Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceEfreet, eClassPagan, eSecSkillMagicScholar, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS052Hr.PCX", "HPL052Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceDemon, eClassPagan, eSecSkillArchery, eMasteryBasic, eSecSkillScouting, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGog, eCreatureGog, eCreatureGog, "HPS053Hr.PCX", "HPL053Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassPagan, eSecSkillLogistics, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureImp, eCreatureBallista, eCreatureHellHound, "HPS054Hr.PCX", "HPL054Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceDemon, eClassPagan, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, eSpellNone, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS055Hr.PCX", "HPL055Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, eSpellViewEarth, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS056Dm.PCX", "HPL056Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceEfreet, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, 1, { 0, 0, 0 }, eSpellInferno, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS057Dm.PCX", "HPL057Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceDemon, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, 1, { 0, 0, 0 }, eSpellProtectionFromAir, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS058Dm.PCX", "HPL058Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillSiegeBallistics, eMasteryBasic, 1, { 0, 0, 0 }, eSpellWeakness, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS059Dm.PCX", "HPL059Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceDemon, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 1, { 0, 0, 0 }, eSpellHaste, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS060Dm.PCX", "HPL060Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceDemon, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, eSpellBloodLust, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS061Dm.PCX", "HPL061Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceEfreet, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, eSpellStoneSkin, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS062Dm.PCX", "HPL062Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillLeadership, eMasteryBasic, 1, { 0, 0, 0 }, eSpellFireball, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS063Dm.PCX", "HPL063Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 1, { 0, 0, 0 }, eSpellHaste, eCreatureWalkingDead, eCreatureWalkingDead, eCreatureWalkingDead, "HPS064Dk.PCX", "HPL064Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceVampire, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 1, { 0, 0, 0 }, eSpellStoneSkin, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS065Dk.PCX", "HPL065Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceLich, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 1, { 0, 0, 0 }, eSpellSlow, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS066Dk.PCX", "HPL066Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreatureSkeleton, eCreatureWight, eCreatureWight, "HPS067Dk.PCX", "HPL067Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceVampire, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS068Dk.PCX", "HPL068Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceLich, eClassDeathKnight, eSecSkillNecromancy, eMasteryAdvanced, eSecSkillNone, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS069Dk.PCX", "HPL069Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS070Dk.PCX", "HPL070Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceVampire, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillDefense, eMasteryBasic, 1, { 0, 0, 0 }, eSpellShield, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, "HPS071Dk.PCX", "HPL071Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, 1, { 0, 0, 0 }, eSpellDeathRipple, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS072Nc.PCX", "HPL072Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceVampire, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillWisdom, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMeteorShower, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS073Nc.PCX", "HPL073Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceLich, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, eSpellSlow, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS074Nc.PCX", "HPL074Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, eSpellShield, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS075Nc.PCX", "HPL075Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceVampire, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, 1, { 0, 0, 0 }, eSpellAnimateDead, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS076Nc.PCX", "HPL076Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceLich, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 1, { 0, 0, 0 }, eSpellStoneSkin, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS077Nc.PCX", "HPL077Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassNecromancer, eSecSkillNecromancy, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, eSpellCurse, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS078Nc.PCX", "HPL078Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceLich, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, eSpellProtectionFromAir, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS079Nc.PCX", "HPL079Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassOverlord, eSecSkillLeadership, eMasteryBasic, eSecSkillScouting, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureHarpy, eCreatureHarpy, eCreatureHarpy, "HPS080Ov.PCX", "HPL080Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceTroglodyte, eClassOverlord, eSecSkillOffense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureTroglodyte, eCreatureBallista, eCreatureBeholder, "HPS081Ov.PCX", "HPL081Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceMinotaur, eClassOverlord, eSecSkillBattleTactics, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS082Ov.PCX", "HPL082Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassOverlord, eSecSkillLeadership, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureTroglodyte, eCreatureBeholder, eCreatureBeholder, "HPS083Ov.PCX", "HPL083Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceTroglodyte, eClassOverlord, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, eSpellNone, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS084Ov.PCX", "HPL084Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceMinotaur, eClassOverlord, eSecSkillBattleTactics, eMasteryBasic, eSecSkillLogistics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS085Ov.PCX", "HPL085Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassOverlord, eSecSkillLeadership, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS086Ov.PCX", "HPL086Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceTroglodyte, eClassOverlord, eSecSkillOffense, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureTroglodyte, eCreatureTroglodyte, eCreatureTroglodyte, "HPS087Ov.PCX", "HPL087Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, 1, { 0, 0, 0 }, eSpellResurrection, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS088Wl.PCX", "HPL088Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceTroglodyte, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, 1, { 0, 0, 0 }, eSpellShield, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS089Wl.PCX", "HPL089Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceMinotaur, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, eSpellBloodLust, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS090Wl.PCX", "HPL090Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassWarlock, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, eSpellResurrection, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS091Wl.PCX", "HPL091Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceTroglodyte, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, eSpellSlow, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS092Wl.PCX", "HPL092Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceMinotaur, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillScouting, eMasteryAdvanced, 1, { 0, 0, 0 }, eSpellMeteorShower, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS093Wl.PCX", "HPL093Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, eSpellProtectionFromAir, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS094Wl.PCX", "HPL094Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceMinotaur, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 1, { 0, 0, 0 }, eSpellStoneSkin, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS095Wl.PCX", "HPL095Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceGenie, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillSiegeBallistics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS096Br.PCX", "HPL096Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceGoblin, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGoblin, eCreatureBallista, eCreatureOrc, "HPS097Br.PCX", "HPL097Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceOgre, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillArchery, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGoblin, eCreatureOrc, eCreatureOrc, "HPS098Br.PCX", "HPL098Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillScouting, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS099Br.PCX", "HPL099Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceGoblin, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillPathfinding, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGoblin, eCreatureGoblin, eCreatureGoblin, "HPS100Br.PCX", "HPL100Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceOgre, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS101Br.PCX", "HPL101Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassBarbarian, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, eSpellNone, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS102Br.PCX", "HPL102Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceGoblin, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureWolfRider, eCreatureWolfRider, eCreatureWolfRider, "HPS103Br.PCX", "HPL103Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, eSpellBloodLust, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS104Bm.PCX", "HPL104Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceOgre, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillLeadership, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS105Bm.PCX", "HPL105Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceOgre, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillLogistics, eMasteryBasic, 1, { 0, 0, 0 }, eSpellStoneSkin, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS106Bm.PCX", "HPL106Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 1, { 0, 0, 0 }, eSpellHaste, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS107Bm.PCX", "HPL107Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceGoblin, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 1, { 0, 0, 0 }, eSpellPrecision, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS108Bm.PCX", "HPL108Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceOgre, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 1, { 0, 0, 0 }, eSpellSlow, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS109Bm.PCX", "HPL109Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, eSpellProtectionFromAir, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS110Bm.PCX", "HPL110Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceOgre, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 1, { 0, 0, 0 }, eSpellBloodLust, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS111Bm.PCX", "HPL111Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGnoll, eCreatureBasilisk, eCreatureSerpentFly, "HPS112Bs.PCX", "HPL112Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceGnoll, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillLeadership, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGnoll, eCreatureGnoll, eCreatureGnoll, "HPS113Bs.PCX", "HPL113Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceLizardman, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillArchery, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureLizardman, eCreatureLizardman, eCreatureLizardman, "HPS114Bs.PCX", "HPL114Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassBeastmaster, eSecSkillDefense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, eSpellNone, eCreatureGnoll, eCreatureLizardman, eCreatureSerpentFly, "HPS115Bs.PCX", "HPL115Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceGnoll, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGnoll, eCreatureLizardman, eCreatureSerpentFly, "HPS116Bs.PCX", "HPL116Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceLizardman, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillPathfinding, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGnoll, eCreatureSerpentFly, eCreatureSerpentFly, "HPS117Bs.PCX", "HPL117Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGnoll, eCreatureBallista, eCreatureSerpentFly, "HPS118Bs.PCX", "HPL118Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceLizardman, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillScouting, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGnoll, eCreatureLizardman, eCreatureSerpentFly, "HPS119Bs.PCX", "HPL119Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassWitch, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryBasic, 1, { 0, 0, 0 }, eSpellWeakness, eCreatureGnoll, eCreatureLizardman, eCreatureSerpentFly, "HPS120Wh.PCX", "HPL120Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceGnoll, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreatureGnoll, eCreatureLizardman, eCreatureSerpentFly, "HPS121Wh.PCX", "HPL121Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceLizardman, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillNavigation, eMasteryBasic, 1, { 0, 0, 0 }, eSpellSlow, eCreatureGnoll, eCreatureLizardman, eCreatureSerpentFly, "HPS122Wh.PCX", "HPL122Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillFirstAid, eMasteryBasic, 1, { 0, 0, 0 }, eSpellProtectionFromFire, eCreatureGnoll, eCreatureFirstAidTent, eCreatureSerpentFly, "HPS123Wh.PCX", "HPL123Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceGnoll, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 1, { 0, 0, 0 }, eSpellStoneSkin, eCreatureGnoll, eCreatureLizardman, eCreatureSerpentFly, "HPS124Wh.PCX", "HPL124Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceLizardman, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, eSpellShield, eCreatureGnoll, eCreatureLizardman, eCreatureSerpentFly, "HPS125Wh.PCX", "HPL125Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, eSpellDispel, eCreatureGnoll, eCreatureLizardman, eCreatureSerpentFly, "HPS126Wh.PCX", "HPL126Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceGnoll, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, eSpellStoneSkin, eCreatureGnoll, eCreatureLizardman, eCreatureSerpentFly, "HPS127Wh.PCX", "HPL127Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassPlanesWalker, eSecSkillOffense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePixie, eCreatureAirElemental, eCreatureAirElemental, "HPS000Pl.PCX", "HPL000pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassPlanesWalker, eSecSkillBattleTactics, eMasteryBasic, eSecSkillEstates, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS001pl.PCX", "HPL001pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassPlanesWalker, eSecSkillOffense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS002pl.PCX", "HPL002pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassPlanesWalker, eSecSkillBattleTactics, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, eSpellNone, eCreaturePixie, eCreatureWaterElemental, eCreatureWaterElemental, "HPS003pl.PCX", "HPL003pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassPlanesWalker, eSecSkillOffense, eMasteryBasic, eSecSkillLogistics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePixie, eCreatureAirElemental, eCreatureAirElemental, "HPS004pl.PCX", "HPL004pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassPlanesWalker, eSecSkillBattleTactics, eMasteryBasic, eSecSkillEstates, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS005pl.PCX", "HPL005pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassPlanesWalker, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, eSpellNone, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS006pl.PCX", "HPL006pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassPlanesWalker, eSecSkillBattleTactics, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePixie, eCreatureWaterElemental, eCreatureWaterElemental, "HPS007pl.PCX", "HPL007pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfFireMagic, eMasteryBasic, 1, { 0, 0, 0 }, eSpellFireWall, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS000el.PCX", "HPL000el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfAirMagic, eMasteryBasic, 1, { 0, 0, 0 }, eSpellHaste, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS001el.PCX", "HPL001el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfWaterMagic, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS002el.PCX", "HPL002el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfEarthMagic, eMasteryBasic, 1, { 0, 0, 0 }, eSpellStoneSkin, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS003el.PCX", "HPL003el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfFireMagic, eMasteryBasic, 1, { 0, 0, 0 }, eSpellBloodLust, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS004el.PCX", "HPL004el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfAirMagic, eMasteryBasic, 1, { 0, 0, 0 }, eSpellDisruptingRay, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS005el.PCX", "HPL005el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfWaterMagic, eMasteryBasic, 1, { 0, 0, 0 }, eSpellDispel, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS006el.PCX", "HPL006el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfEarthMagic, eMasteryBasic, 1, { 0, 0, 0 }, eSpellSlow, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS007el.PCX", "HPL007el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS130Kn.PCX", "HPL130Kn.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfFireMagic, eMasteryExpert, 1, { 0, 0, 0 }, eSpellInferno, eCreatureGnoll, eCreatureLizardman, eCreatureSerpentFly, "HPS000Sh.PCX", "HPL000Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS128Qc.PCX", "HPL128Qc.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassWizard, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, eSpellHaste, eCreatureEnchanter, eCreatureEnchanter, eCreatureEnchanter, "HPS003Sh.PCX", "HPL003Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceElf, eClassRanger, eSecSkillLeadership, eMasteryBasic, eSecSkillArchery, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureSharpshooter, eCreatureSharpshooter, eCreatureSharpshooter, "HPS004Sh.PCX", "HPL004Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassBarbarian, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, eSpellNone, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS005Sh.PCX", "HPL005Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassDeathKnight, eSecSkillNecromancy, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, eSpellSlow, eCreatureSkeleton, eCreatureWalkingDead, eCreatureWight, "HPS006Sh.PCX", "HPL006Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassOverlord, eSecSkillBattleTactics, eMasteryBasic, eSecSkillEstates, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS007Sh.PCX", "HPL007Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillDefense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS009Sh.PCX", "HPL009Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexFemale, eRaceHuman, eClassOverlord, eSecSkillBattleTactics, eMasteryBasic, eSecSkillEstates, eMasteryBasic, 1, { 0, 0, 0 }, eSpellMagicArrow, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS008Sh.PCX", "HPL008Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureGoblin, eCreatureWolfRider, eCreatureOrc, "HPS001Sh.PCX", "HPL001Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassPagan, eSecSkillLeadership, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreatureImp, eCreatureHellHound, eCreatureHellHound, "HPS131Dm.PCX", "HPL131Dm.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    // Seven additional portrait records follow the 156 playable heroes.
    { eSexFemale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS129Mk.PCX", "HPL129Mk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS002Sh.PCX", "HPL002Sh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS132Wl.PCX", "HPL132Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS133Nc.PCX", "HPL133Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS134Nc.PCX", "HPL134Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS135Wi.PCX", "HPL135Wi.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, eSpellNone, eCreaturePikeman, eCreatureArcher, eCreatureGriffin, "HPS136Wi.PCX", "HPL136Wi.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
};
DATA(0x0067d868)
THeroClassTraits g_heroClassTraits[kNumHeroClasses] = {
    { TOWN_CASTLE, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_CASTLE, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_RAMPART, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_RAMPART, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_TOWER, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_TOWER, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_INFERNO, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_INFERNO, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_NECROPOLIS, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_NECROPOLIS, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_DUNGEON, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_DUNGEON, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_STRONGHOLD, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_STRONGHOLD, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_FORTRESS, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_FORTRESS, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_CONFLUX, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
    { TOWN_CONFLUX, NULL, 0.0f, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 } },
};

DATA(0x00698cf0) TSSkillTraits g_sSkillTraitsStorage[kNumSecSkills];
DATA(0x0067dce8) const THeroTraits (&akHeroTraits)[163] = g_heroTraitsStorage;
DATA(0x0067dcec) const THeroClassTraits (&akHeroClassTraits)[kNumHeroClasses] = g_heroClassTraits;
DATA(0x0067dcf0) const TSSkillTraits (&akSSkillTraits)[kNumSecSkills] = g_sSkillTraitsStorage;

namespace {

// CodeView field pStr; each loader owns its own private string class.
class TAutoStrPtr {
public:

    // E:\gamedcs\herodefs.cpp:391
    DC_ADDRESS(0x0d60d4, 0x8)
    TAutoStrPtr() : m_string(NULL) {}

    // E:\gamedcs\herodefs.cpp:394
    DC_ADDRESS(0x0d60dc, 0x18)
    ~TAutoStrPtr() { delete[] m_string; }

    // E:\gamedcs\herodefs.cpp:396
    DC_ADDRESS(0x0d60f4, 0x4)
    void set(char* pStr) { m_string = pStr; }

    // E:\gamedcs\herodefs.cpp:398
    DC_ADDRESS(0x0d60f8, 0x4)
    char* get() const { return m_string; }

private:
    char* m_string;
};

}

static void InitializeHeroTraits(int id, const TSpreadsheetResource::TStringVector& resource);
static void InitializeHeroClassTraits(int id, const TSpreadsheetResource::TStringVector& resource);
static void InitializeSSkillTraits(int id, const TSpreadsheetResource::TStringVector& resource);

VA(0x004e67a0, 0x176)
DC_ADDRESS(0x0d5a40, 0x72)
MAC_ADDRESS(0x1077f8, 0xd4)
unsigned char InitializeHeroTraitsTable()
{
    TSpreadsheetResource* resource = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x0067f154, heroTraitsSpreadsheetName,
                     "hotraits.txt"));
    if (!resource)
        return 0;

    if (resource->GetNumberOfRows() < kNumHeroes + 2) {
        ResourceManager::Dispose(resource);
        return 0;
    }

    int id = 0;
    int row = 2;
    for (; id < kNumHeroes; ++id, ++row) {
        InitializeHeroTraits(id, resource->GetRow(row));
    }

    ResourceManager::Dispose(resource);
    return 1;
}

VA(0x004e6920, 0x1E2)
DC_ADDRESS(0x0d5ab4, 0x72)
MAC_ADDRESS(0x1078cc, 0xd4)
bool InitializeHeroClassTraitsTable()
{
    TSpreadsheetResource* resource = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x0067f164, heroClassTraitsSpreadsheetName,
                     "hctraits.txt"));
    if (!resource)
        return false;

    if (resource->GetNumberOfRows() < kNumHeroClasses + 2) {
        ResourceManager::Dispose(resource);
        return false;
    }

    int id = 0;
    int row = 2;
    for (; id < kNumHeroClasses; ++id, ++row) {
        InitializeHeroClassTraits(id, resource->GetRow(row));
    }

    ResourceManager::Dispose(resource);
    return true;
}

VA(0x004e6b10, 0x1C8)
DC_ADDRESS(0x0d5b28, 0x98)
MAC_ADDRESS(0x1079a0, 0xd4)
bool InitializeSSkillTraitsTable()
{
    TSpreadsheetResource* resource = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x0067f174, secondarySkillTraitsSpreadsheetName,
                     "sstraits.txt"));
    if (!resource)
        return false;

    if (resource->GetNumberOfRows() < kNumSecSkills + 2) {
        ResourceManager::Dispose(resource);
        return false;
    }

    int id = 0;
    int row = 2;
    for (; id < kNumSecSkills; ++id, ++row) {
        InitializeSSkillTraits(id, resource->GetRow(row));
    }

    ResourceManager::Dispose(resource);
    return true;
}

// The DC table loaders call these ordinary static functions. Complete's
// table bodies retain the same row parsing and private string ownership,
// including the expanded static initialization and destruction families.
// Original: InitializeHeroTraits; herodefs.cpp:409
DC_ADDRESS(0x0d5bc0, 0x10c)
MAC_ADDRESS(0x107a74, 0x134)
static void InitializeHeroTraits(int id, const TSpreadsheetResource::TStringVector& resource)
{
    assert(id >= 0 && id < kNumHeroes);
    assert(resource.size() >= 10);
    THeroTraits& traits = g_heroTraitsStorage[id];

    DATA_COMPGEN_GUARD(0x00698b99, heroStringsGuard, heroStrings)
    VA_COMPGEN(0x004e6ce0, 0x17, STATIC_DTOR, heroStrings)
    DATA(0x00698eb0)
    static TAutoStrPtr heroStrings[kNumHeroes];

    heroStrings[id].set(new char[strlen(resource[0]) + 1]);
    strcpy(heroStrings[id].get(), resource[0]);

    traits.m_name = heroStrings[id].get();
    traits.m_1stStackLow = atoi(resource[1]);
    traits.m_1stStackHigh = atoi(resource[2]);
    traits.m_2ndStackLow = atoi(resource[4]);
    traits.m_2ndStackHigh = atoi(resource[5]);
    traits.m_3rdStackLow = atoi(resource[7]);
    traits.m_3rdStackHigh = atoi(resource[8]);
}

// Original: InitializeHeroClassTraits; herodefs.cpp:441
DC_ADDRESS(0x0d5d28, 0x1a6)
MAC_ADDRESS(0x107c38, 0x1d8)
static void InitializeHeroClassTraits(int id, const TSpreadsheetResource::TStringVector& resource)
{
    assert(id >= 0 && id < kNumHeroClasses);
    assert(resource.size() >= 42 + kNumTownTypes);
    THeroClassTraits& traits = g_heroClassTraits[id];

    DATA_COMPGEN_GUARD(0x00698b9a, heroClassStringsGuard,
                      heroClassStrings)
    VA_COMPGEN(0x004e6d00, 0x14, STATIC_DTOR, heroClassStrings)
    DATA(0x00699120)
    static TAutoStrPtr heroClassStrings[kNumHeroClasses];

    heroClassStrings[id].set(new char[strlen(resource[0]) + 1]);
    strcpy(heroClassStrings[id].get(), resource[0]);
    traits.m_name = heroClassStrings[id].get();
    traits.m_aggression = static_cast<float>(atof(resource[1]));

    int column;
    for (column = 0; column < kNumPrimarySkills; ++column)
        traits.m_initialPrimarySkill[column] =
            static_cast<signed char>(atoi(resource[column + 2]));
    for (column = 0; column < kNumPrimarySkills; ++column)
        traits.m_gainPrimarySkillChance[column] =
            static_cast<signed char>(atoi(resource[column + 6]));
    for (column = 0; column < kNumPrimarySkills; ++column)
        traits.m_gainPrimarySkillChance10P[column] =
            static_cast<signed char>(atoi(resource[column + 10]));
    for (column = 0; column < kNumSecSkills; ++column)
        traits.m_gainSecondarySkillChance[column] =
            static_cast<signed char>(atoi(resource[column + 14]));
    for (column = 0; column < kNumTownTypes; ++column)
        traits.m_foundInTownType[column] =
            static_cast<signed char>(atoi(resource[column + 42]));
}

// Original: InitializeSSkillTraits; herodefs.cpp:489
DC_ADDRESS(0x0d5ee8, 0x194)
MAC_ADDRESS(0x107e40, 0x16c)
static void InitializeSSkillTraits(int id, const TSpreadsheetResource::TStringVector& resource)
{
    assert(id >= 0 && id < kNumSecSkills);
    assert(resource.size() >= 4);
    TSSkillTraits& traits = g_sSkillTraitsStorage[id];

    DATA_COMPGEN_GUARD(0x00698b98, secondarySkillStringsGuard,
                      secondarySkillNames)
    VA_COMPGEN(0x004e6d40, 0x14, STATIC_DTOR, secondarySkillNames)
    DATA(0x00698b28)
    static TAutoStrPtr secondarySkillNames[kNumSecSkills];

    secondarySkillNames[id].set(new char[strlen(resource[0]) + 1]);
    strcpy(secondarySkillNames[id].get(), resource[0]);
    traits.m_name = secondarySkillNames[id].get();

    VA_COMPGEN(0x004e6d20, 0x14, STATIC_DTOR, secondarySkillLevelNames)
    DATA(0x00698b9c)
    static TAutoStrPtr secondarySkillLevelNames[kNumSecSkills][3];

    int level;
    for (level = 0; level < 3; ++level) {
        secondarySkillLevelNames[id][level].set(
            new char[strlen(resource[level + 1]) + 1]);
        strcpy(secondarySkillLevelNames[id][level].get(),
               resource[level + 1]);
        traits.m_levelNames[level] =
            secondarySkillLevelNames[id][level].get();
    }
}
