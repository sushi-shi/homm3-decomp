#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "herodefs.h"

#include "herotraits.h"
#include "resourcemanager.h"
#include "textresource.h"

// The portrait, starting skills, creatures and availability are known
// at startup. The spreadsheet supplies names and starting stack sizes.
THeroTraits g_heroTraitsStorage[kNumHeroPortraits] = {
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillArchery, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS000Kn.PCX", "HPL000Kn.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillArchery, eMasteryBasic, false, eSpellNone, eCreatureLightCrossbowman, eCreatureLightCrossbowman, eCreatureLightCrossbowman, "HPS001Kn.PCX", "HPL001Kn.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillDefense, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureGriffin, eCreatureGriffin, "HPS002Kn.PCX", "HPL002Kn.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillNavigation, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS003Kn.PCX", "HPL003Kn.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillEstates, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS004Kn.PCX", "HPL004Kn.PCX", true, false, false },
    { eSexFemale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS005Kn.PCX", "HPL005Kn.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureBallista, eCreatureGriffin, "HPS006Kn.PCX", "HPL006Kn.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS007Kn.PCX", "HPL007Kn.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillFirstAid, eMasteryBasic, true, eSpellToughSkin, eCreaturePikeman, eCreatureFirstAidTent, eCreatureGriffin, "HPS008Cl.PCX", "HPL008Cl.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillDiplomacy, eMasteryBasic, true, eSpellBless, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS009Cl.PCX", "HPL009Cl.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillEstates, eMasteryBasic, true, eSpellWeakness, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS010Cl.PCX", "HPL010Cl.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryNone, true, eSpellFrostRing, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS011Cl.PCX", "HPL011Cl.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, true, eSpellCurse, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS012Cl.PCX", "HPL012Cl.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, true, eSpellDispel, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS013Cl.PCX", "HPL013Cl.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillLearning, eMasteryBasic, true, eSpellPrayer, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS014Cl.PCX", "HPL014Cl.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, true, eSpellCure, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS015Cl.PCX", "HPL015Cl.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassRanger, eSecSkillLeadership, eMasteryBasic, eSecSkillDefense, eMasteryBasic, false, eSpellNone, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS016Rn.PCX", "HPL016Rn.PCX", true, true, false },
    { eSexMale, eRaceDwarf, eClassRanger, eSecSkillMagicResistance, eMasteryBasic, eSecSkillLuck, eMasteryBasic, false, eSpellNone, eCreatureDwarf, eCreatureDwarf, eCreatureDwarf, "HPS017Rn.PCX", "HPL017Rn.PCX", true, true, false },
    { eSexFemale, eRaceElf, eClassRanger, eSecSkillArchery, eMasteryAdvanced, eSecSkillNone, eMasteryNone, false, eSpellNone, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS018Rn.PCX", "HPL018Rn.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassRanger, eSecSkillLeadership, eMasteryBasic, eSecSkillDiplomacy, eMasteryBasic, false, eSpellNone, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS019Rn.PCX", "HPL019Rn.PCX", true, true, false },
    { eSexMale, eRaceDwarf, eClassRanger, eSecSkillMagicResistance, eMasteryAdvanced, eSecSkillNone, eMasteryNone, false, eSpellNone, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS020Rn.PCX", "HPL020Rn.PCX", true, true, false },
    { eSexMale, eRaceElf, eClassRanger, eSecSkillArchery, eMasteryBasic, eSecSkillOffense, eMasteryBasic, false, eSpellNone, eCreatureCentaur, eCreatureWoodElf, eCreatureWoodElf, "HPS021Rn.PCX", "HPL021Rn.PCX", true, true, false },
    { eSexMale, eRaceDwarf, eClassRanger, eSecSkillMagicResistance, eMasteryBasic, eSecSkillPathfinding, eMasteryBasic, false, eSpellNone, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS022Rn.PCX", "HPL022Rn.PCX", true, true, false },
    { eSexFemale, eRaceElf, eClassRanger, eSecSkillArchery, eMasteryBasic, eSecSkillLogistics, eMasteryBasic, false, eSpellNone, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS023Rn.PCX", "HPL023Rn.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, true, eSpellSlayer, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS024Dr.PCX", "HPL024Dr.PCX", true, true, false },
    { eSexMale, eRaceDwarf, eClassDruid, eSecSkillWisdom, eMasteryAdvanced, eSecSkillSiegeBallistics, eMasteryBasic, true, eSpellCure, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS025Dr.PCX", "HPL025Dr.PCX", true, true, false },
    { eSexMale, eRaceElf, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, true, eSpellCurse, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS026Dr.PCX", "HPL026Dr.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillFirstAid, eMasteryBasic, true, eSpellSummonBoat, eCreatureCentaur, eCreatureFirstAidTent, eCreatureWoodElf, "HPS027Dr.PCX", "HPL027Dr.PCX", true, true, false },
    { eSexMale, eRaceDwarf, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, true, eSpellMagicBolt, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS028Dr.PCX", "HPL028Dr.PCX", true, true, false },
    { eSexFemale, eRaceElf, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillLuck, eMasteryBasic, true, eSpellFortune, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS029Dr.PCX", "HPL029Dr.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, true, eSpellIceRay, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS030Dr.PCX", "HPL030Dr.PCX", true, true, false },
    { eSexMale, eRaceElf, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillScouting, eMasteryBasic, true, eSpellProtectionFromAir, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS031Dr.PCX", "HPL031Dr.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassAlchemist, eSecSkillMysticism, eMasteryBasic, eSecSkillScouting, eMasteryBasic, true, eSpellShield, eCreatureStoneGargoyle, eCreatureStoneGargoyle, eCreatureStoneGargoyle, "HPS032Al.PCX", "HPL032Al.PCX", true, true, false },
    { eSexMale, eRaceGenie, eClassAlchemist, eSecSkillMagicScholar, eMasteryAdvanced, eSecSkillNone, eMasteryNone, true, eSpellMagicBolt, eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS033Al.PCX", "HPL033Al.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassAlchemist, eSecSkillMysticism, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, true, eSpellTailWind, eCreatureApprenticeGremlin, eCreatureStoneGolem, eCreatureStoneGolem, "HPS034Al.PCX", "HPL034Al.PCX", true, true, false },
    { eSexFemale, eRaceGenie, eClassAlchemist, eSecSkillMagicScholar, eMasteryBasic, eSecSkillDefense, eMasteryBasic, true, eSpellShield, eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS035Al.PCX", "HPL035Al.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassAlchemist, eSecSkillMysticism, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, true, eSpellMagicBolt, eCreatureApprenticeGremlin, eCreatureBallista, eCreatureStoneGolem, "HPS036Al.PCX", "HPL036Al.PCX", true, true, false },
    { eSexMale, eRaceGenie, eClassAlchemist, eSecSkillMagicScholar, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, true, eSpellTailWind, eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS037Al.PCX", "HPL037Al.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassAlchemist, eSecSkillMysticism, eMasteryBasic, eSecSkillOffense, eMasteryBasic, true, eSpellMagicBolt, eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS038Al.PCX", "HPL038Al.PCX", true, true, false },
    { eSexFemale, eRaceGenie, eClassAlchemist, eSecSkillMagicScholar, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, true, eSpellMagicBolt, eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS039Al.PCX", "HPL039Al.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassWizard, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryNone, true, eSpellHypnotize, eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS040Wz.PCX", "HPL040Wz.PCX", true, true, false },
    { eSexMale, eRaceGenie, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, true, eSpellToughSkin, eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS041Wz.PCX", "HPL041Wz.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, true, eSpellDispel, eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS042Wz.PCX", "HPL042Wz.PCX", true, true, false },
    { eSexFemale, eRaceGenie, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, true, eSpellFortune, eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS043Wz.PCX", "HPL043Wz.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillSiegeBallistics, eMasteryBasic, true, eSpellShield, eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS044Wz.PCX", "HPL044Wz.PCX", true, true, false },
    { eSexMale, eRaceGenie, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, true, eSpellChainLightning, eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS045Wz.PCX", "HPL045Wz.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillDiplomacy, eMasteryBasic, true, eSpellTailWind, eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS046Wz.PCX", "HPL046Wz.PCX", true, true, false },
    { eSexFemale, eRaceGenie, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, true, eSpellCurse, eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS047Wz.PCX", "HPL047Wz.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassPagan, eSecSkillScouting, eMasteryAdvanced, eSecSkillNone, eMasteryNone, false, eSpellNone, eCreatureImp, eCreatureHellHound, eCreatureHellHound, "HPS048Hr.PCX", "HPL048Hr.PCX", true, true, false },
    { eSexMale, eRaceEfreet, eClassPagan, eSecSkillMagicScholar, eMasteryBasic, eSecSkillWisdom, eMasteryBasic, false, eSpellNone, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS049Hr.PCX", "HPL049Hr.PCX", true, true, false },
    { eSexFemale, eRaceDemon, eClassPagan, eSecSkillDefense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, false, eSpellNone, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS050Hr.PCX", "HPL050Hr.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassPagan, eSecSkillBattleTactics, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, false, eSpellNone, eCreatureImp, eCreatureImp, eCreatureImp, "HPS051Hr.PCX", "HPL051Hr.PCX", true, true, false },
    { eSexFemale, eRaceEfreet, eClassPagan, eSecSkillMagicScholar, eMasteryBasic, eSecSkillOffense, eMasteryBasic, false, eSpellNone, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS052Hr.PCX", "HPL052Hr.PCX", true, true, false },
    { eSexMale, eRaceDemon, eClassPagan, eSecSkillArchery, eMasteryBasic, eSecSkillScouting, eMasteryBasic, false, eSpellNone, eCreatureGog, eCreatureGog, eCreatureGog, "HPS053Hr.PCX", "HPL053Hr.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassPagan, eSecSkillLogistics, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, false, eSpellNone, eCreatureImp, eCreatureBallista, eCreatureHellHound, "HPS054Hr.PCX", "HPL054Hr.PCX", true, true, false },
    { eSexFemale, eRaceDemon, eClassPagan, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, false, eSpellNone, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS055Hr.PCX", "HPL055Hr.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, true, eSpellViewEarth, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS056Dm.PCX", "HPL056Dm.PCX", true, true, false },
    { eSexMale, eRaceEfreet, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, true, eSpellFireblast, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS057Dm.PCX", "HPL057Dm.PCX", true, true, false },
    { eSexMale, eRaceDemon, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, true, eSpellProtectionFromAir, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS058Dm.PCX", "HPL058Dm.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillSiegeBallistics, eMasteryBasic, true, eSpellWeakness, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS059Dm.PCX", "HPL059Dm.PCX", true, true, false },
    { eSexFemale, eRaceDemon, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillLearning, eMasteryBasic, true, eSpellTailWind, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS060Dm.PCX", "HPL060Dm.PCX", true, true, false },
    { eSexFemale, eRaceDemon, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, true, eSpellBloodLust, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS061Dm.PCX", "HPL061Dm.PCX", true, true, false },
    { eSexMale, eRaceEfreet, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, true, eSpellToughSkin, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS062Dm.PCX", "HPL062Dm.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillLeadership, eMasteryBasic, true, eSpellSpontaneousCombustion, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS063Dm.PCX", "HPL063Dm.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, true, eSpellTailWind, eCreatureZombie, eCreatureZombie, eCreatureZombie, "HPS064Dk.PCX", "HPL064Dk.PCX", true, true, false },
    { eSexMale, eRaceVampire, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, true, eSpellToughSkin, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS065Dk.PCX", "HPL065Dk.PCX", true, true, false },
    { eSexMale, eRaceLich, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillLearning, eMasteryBasic, true, eSpellMuckAndMire, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS066Dk.PCX", "HPL066Dk.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, true, eSpellMagicBolt, eCreatureSkeleton, eCreatureWight, eCreatureWight, "HPS067Dk.PCX", "HPL067Dk.PCX", true, true, false },
    { eSexFemale, eRaceVampire, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillOffense, eMasteryBasic, true, eSpellMagicBolt, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS068Dk.PCX", "HPL068Dk.PCX", true, true, false },
    { eSexFemale, eRaceLich, eClassDeathKnight, eSecSkillNecromancy, eMasteryAdvanced, eSecSkillNone, eMasteryBasic, true, eSpellMagicBolt, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS069Dk.PCX", "HPL069Dk.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillOffense, eMasteryBasic, true, eSpellMagicBolt, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS070Dk.PCX", "HPL070Dk.PCX", true, true, false },
    { eSexMale, eRaceVampire, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillDefense, eMasteryBasic, true, eSpellShield, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, "HPS071Dk.PCX", "HPL071Dk.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, true, eSpellDeathRipple, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS072Nc.PCX", "HPL072Nc.PCX", true, true, false },
    { eSexFemale, eRaceVampire, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillWisdom, eMasteryBasic, true, eSpellMeteorShower, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS073Nc.PCX", "HPL073Nc.PCX", true, true, false },
    { eSexMale, eRaceLich, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, true, eSpellMuckAndMire, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS074Nc.PCX", "HPL074Nc.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, true, eSpellShield, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS075Nc.PCX", "HPL075Nc.PCX", true, true, false },
    { eSexMale, eRaceVampire, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, true, eSpellAnimateDead, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS076Nc.PCX", "HPL076Nc.PCX", true, true, false },
    { eSexFemale, eRaceLich, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillLearning, eMasteryBasic, true, eSpellToughSkin, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS077Nc.PCX", "HPL077Nc.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassNecromancer, eSecSkillNecromancy, eMasteryAdvanced, eSecSkillNone, eMasteryNone, true, eSpellCurse, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS078Nc.PCX", "HPL078Nc.PCX", true, true, false },
    { eSexMale, eRaceLich, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, true, eSpellProtectionFromAir, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS079Nc.PCX", "HPL079Nc.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassOverlord, eSecSkillLeadership, eMasteryBasic, eSecSkillScouting, eMasteryBasic, false, eSpellNone, eCreatureHarpy, eCreatureHarpy, eCreatureHarpy, "HPS080Ov.PCX", "HPL080Ov.PCX", true, true, false },
    { eSexMale, eRaceTroglodyte, eClassOverlord, eSecSkillOffense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, false, eSpellNone, eCreatureTroglodyte, eCreatureBallista, eCreatureBeholder, "HPS081Ov.PCX", "HPL081Ov.PCX", true, true, false },
    { eSexMale, eRaceMinotaur, eClassOverlord, eSecSkillBattleTactics, eMasteryBasic, eSecSkillOffense, eMasteryBasic, false, eSpellNone, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS082Ov.PCX", "HPL082Ov.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassOverlord, eSecSkillLeadership, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, false, eSpellNone, eCreatureTroglodyte, eCreatureBeholder, eCreatureBeholder, "HPS083Ov.PCX", "HPL083Ov.PCX", true, true, false },
    { eSexMale, eRaceTroglodyte, eClassOverlord, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, false, eSpellNone, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS084Ov.PCX", "HPL084Ov.PCX", true, true, false },
    { eSexMale, eRaceMinotaur, eClassOverlord, eSecSkillBattleTactics, eMasteryBasic, eSecSkillLogistics, eMasteryBasic, false, eSpellNone, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS085Ov.PCX", "HPL085Ov.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassOverlord, eSecSkillLeadership, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, false, eSpellNone, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS086Ov.PCX", "HPL086Ov.PCX", true, true, false },
    { eSexMale, eRaceTroglodyte, eClassOverlord, eSecSkillOffense, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, false, eSpellNone, eCreatureTroglodyte, eCreatureTroglodyte, eCreatureTroglodyte, "HPS087Ov.PCX", "HPL087Ov.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, true, eSpellResurrection, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS088Wl.PCX", "HPL088Wl.PCX", true, true, false },
    { eSexMale, eRaceTroglodyte, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, true, eSpellShield, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS089Wl.PCX", "HPL089Wl.PCX", true, true, false },
    { eSexMale, eRaceMinotaur, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, true, eSpellBloodLust, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS090Wl.PCX", "HPL090Wl.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassWarlock, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryNone, true, eSpellResurrection, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS091Wl.PCX", "HPL091Wl.PCX", true, true, false },
    { eSexMale, eRaceTroglodyte, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, true, eSpellMuckAndMire, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS092Wl.PCX", "HPL092Wl.PCX", true, true, false },
    { eSexMale, eRaceMinotaur, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillScouting, eMasteryAdvanced, true, eSpellMeteorShower, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS093Wl.PCX", "HPL093Wl.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, true, eSpellProtectionFromAir, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS094Wl.PCX", "HPL094Wl.PCX", true, true, false },
    { eSexMale, eRaceMinotaur, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillLearning, eMasteryBasic, true, eSpellToughSkin, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS095Wl.PCX", "HPL095Wl.PCX", true, true, false },
    { eSexMale, eRaceGenie, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillSiegeBallistics, eMasteryBasic, false, eSpellNone, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS096Br.PCX", "HPL096Br.PCX", true, true, false },
    { eSexMale, eRaceGoblin, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, false, eSpellNone, eCreatureGoblin, eCreatureBallista, eCreatureOrc, "HPS097Br.PCX", "HPL097Br.PCX", true, true, false },
    { eSexMale, eRaceOgre, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillArchery, eMasteryBasic, false, eSpellNone, eCreatureGoblin, eCreatureOrc, eCreatureOrc, "HPS098Br.PCX", "HPL098Br.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillScouting, eMasteryBasic, false, eSpellNone, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS099Br.PCX", "HPL099Br.PCX", true, true, false },
    { eSexFemale, eRaceGoblin, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillPathfinding, eMasteryBasic, false, eSpellNone, eCreatureGoblin, eCreatureGoblin, eCreatureGoblin, "HPS100Br.PCX", "HPL100Br.PCX", true, true, false },
    { eSexMale, eRaceOgre, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, false, eSpellNone, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS101Br.PCX", "HPL101Br.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassBarbarian, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, false, eSpellNone, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS102Br.PCX", "HPL102Br.PCX", true, true, false },
    { eSexMale, eRaceGoblin, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, false, eSpellNone, eCreatureGoblinWolfRider, eCreatureGoblinWolfRider, eCreatureGoblinWolfRider, "HPS103Br.PCX", "HPL103Br.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, true, eSpellBloodLust, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS104Bm.PCX", "HPL104Bm.PCX", true, true, false },
    { eSexMale, eRaceOgre, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillLeadership, eMasteryBasic, true, eSpellMagicBolt, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS105Bm.PCX", "HPL105Bm.PCX", true, true, false },
    { eSexMale, eRaceOgre, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillLogistics, eMasteryBasic, true, eSpellToughSkin, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS106Bm.PCX", "HPL106Bm.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, true, eSpellTailWind, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS107Bm.PCX", "HPL107Bm.PCX", true, true, false },
    { eSexMale, eRaceGoblin, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, true, eSpellPrecision, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS108Bm.PCX", "HPL108Bm.PCX", true, true, false },
    { eSexFemale, eRaceOgre, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillOffense, eMasteryBasic, true, eSpellMuckAndMire, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS109Bm.PCX", "HPL109Bm.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, true, eSpellProtectionFromAir, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS110Bm.PCX", "HPL110Bm.PCX", true, true, false },
    { eSexMale, eRaceOgre, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, true, eSpellBloodLust, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS111Bm.PCX", "HPL111Bm.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, false, eSpellNone, eCreatureGnoll, eCreatureBasilisk, eCreatureSerpentFly, "HPS112Bs.PCX", "HPL112Bs.PCX", true, true, false },
    { eSexMale, eRaceGnoll, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillLeadership, eMasteryBasic, false, eSpellNone, eCreatureGnoll, eCreatureGnoll, eCreatureGnoll, "HPS113Bs.PCX", "HPL113Bs.PCX", true, true, false },
    { eSexMale, eRaceLizardman, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillArchery, eMasteryBasic, false, eSpellNone, eCreaturePrimitiveLizardman, eCreaturePrimitiveLizardman, eCreaturePrimitiveLizardman, "HPS114Bs.PCX", "HPL114Bs.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassBeastmaster, eSecSkillDefense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, false, eSpellNone, eCreatureGnoll, eCreaturePrimitiveLizardman, eCreatureSerpentFly, "HPS115Bs.PCX", "HPL115Bs.PCX", true, true, false },
    { eSexMale, eRaceGnoll, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillOffense, eMasteryBasic, false, eSpellNone, eCreatureGnoll, eCreaturePrimitiveLizardman, eCreatureSerpentFly, "HPS116Bs.PCX", "HPL116Bs.PCX", true, true, false },
    { eSexMale, eRaceLizardman, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillPathfinding, eMasteryBasic, false, eSpellNone, eCreatureGnoll, eCreatureSerpentFly, eCreatureSerpentFly, "HPS117Bs.PCX", "HPL117Bs.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, false, eSpellNone, eCreatureGnoll, eCreatureBallista, eCreatureSerpentFly, "HPS118Bs.PCX", "HPL118Bs.PCX", true, true, false },
    { eSexMale, eRaceLizardman, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillScouting, eMasteryBasic, false, eSpellNone, eCreatureGnoll, eCreaturePrimitiveLizardman, eCreatureSerpentFly, "HPS119Bs.PCX", "HPL119Bs.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassWitch, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryBasic, true, eSpellWeakness, eCreatureGnoll, eCreaturePrimitiveLizardman, eCreatureSerpentFly, "HPS120Wh.PCX", "HPL120Wh.PCX", true, true, false },
    { eSexFemale, eRaceGnoll, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, true, eSpellMagicBolt, eCreatureGnoll, eCreaturePrimitiveLizardman, eCreatureSerpentFly, "HPS121Wh.PCX", "HPL121Wh.PCX", true, true, false },
    { eSexFemale, eRaceLizardman, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillNavigation, eMasteryBasic, true, eSpellMuckAndMire, eCreatureGnoll, eCreaturePrimitiveLizardman, eCreatureSerpentFly, "HPS122Wh.PCX", "HPL122Wh.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillFirstAid, eMasteryBasic, true, eSpellProtectionFromFire, eCreatureGnoll, eCreatureFirstAidTent, eCreatureSerpentFly, "HPS123Wh.PCX", "HPL123Wh.PCX", true, true, false },
    { eSexFemale, eRaceGnoll, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillLearning, eMasteryBasic, true, eSpellToughSkin, eCreatureGnoll, eCreaturePrimitiveLizardman, eCreatureSerpentFly, "HPS124Wh.PCX", "HPL124Wh.PCX", true, true, false },
    { eSexFemale, eRaceLizardman, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, true, eSpellShield, eCreatureGnoll, eCreaturePrimitiveLizardman, eCreatureSerpentFly, "HPS125Wh.PCX", "HPL125Wh.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, true, eSpellDispel, eCreatureGnoll, eCreaturePrimitiveLizardman, eCreatureSerpentFly, "HPS126Wh.PCX", "HPL126Wh.PCX", true, true, false },
    { eSexFemale, eRaceGnoll, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, true, eSpellToughSkin, eCreatureGnoll, eCreaturePrimitiveLizardman, eCreatureSerpentFly, "HPS127Wh.PCX", "HPL127Wh.PCX", true, true, false },
    { eSexFemale, eRaceHuman, eClassPlaneswalker, eSecSkillOffense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, false, eSpellNone, eCreaturePixie, eCreatureAirElemental, eCreatureAirElemental, "HPS000Pl.PCX", "HPL000pl.PCX", false, true, false },
    { eSexFemale, eRaceHuman, eClassPlaneswalker, eSecSkillBattleTactics, eMasteryBasic, eSecSkillEstates, eMasteryBasic, false, eSpellNone, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS001pl.PCX", "HPL001pl.PCX", false, true, false },
    { eSexFemale, eRaceHuman, eClassPlaneswalker, eSecSkillOffense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, false, eSpellNone, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS002pl.PCX", "HPL002pl.PCX", false, true, false },
    { eSexFemale, eRaceHuman, eClassPlaneswalker, eSecSkillBattleTactics, eMasteryAdvanced, eSecSkillNone, eMasteryNone, false, eSpellNone, eCreaturePixie, eCreatureWaterElemental, eCreatureWaterElemental, "HPS003pl.PCX", "HPL003pl.PCX", false, true, false },
    { eSexMale, eRaceHuman, eClassPlaneswalker, eSecSkillOffense, eMasteryBasic, eSecSkillLogistics, eMasteryBasic, false, eSpellNone, eCreaturePixie, eCreatureAirElemental, eCreatureAirElemental, "HPS004pl.PCX", "HPL004pl.PCX", false, true, false },
    { eSexMale, eRaceHuman, eClassPlaneswalker, eSecSkillBattleTactics, eMasteryBasic, eSecSkillEstates, eMasteryBasic, false, eSpellNone, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS005pl.PCX", "HPL005pl.PCX", false, true, false },
    { eSexMale, eRaceHuman, eClassPlaneswalker, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, false, eSpellNone, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS006pl.PCX", "HPL006pl.PCX", false, true, false },
    { eSexMale, eRaceHuman, eClassPlaneswalker, eSecSkillBattleTactics, eMasteryBasic, eSecSkillLearning, eMasteryBasic, false, eSpellNone, eCreaturePixie, eCreatureWaterElemental, eCreatureWaterElemental, "HPS007pl.PCX", "HPL007pl.PCX", false, true, false },
    { eSexFemale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfFireMagic, eMasteryBasic, true, eSpellFireWall, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS000el.PCX", "HPL000el.PCX", false, true, false },
    { eSexFemale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfAirMagic, eMasteryBasic, true, eSpellTailWind, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS001el.PCX", "HPL001el.PCX", false, true, false },
    { eSexFemale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfWaterMagic, eMasteryBasic, true, eSpellMagicBolt, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS002el.PCX", "HPL002el.PCX", false, true, false },
    { eSexFemale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfEarthMagic, eMasteryBasic, true, eSpellToughSkin, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS003el.PCX", "HPL003el.PCX", false, true, false },
    { eSexMale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfFireMagic, eMasteryBasic, true, eSpellBloodLust, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS004el.PCX", "HPL004el.PCX", false, true, false },
    { eSexMale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfAirMagic, eMasteryBasic, true, eSpellDisruptiveRay, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS005el.PCX", "HPL005el.PCX", false, true, false },
    { eSexMale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfWaterMagic, eMasteryBasic, true, eSpellDispel, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS006el.PCX", "HPL006el.PCX", false, true, false },
    { eSexMale, eRaceHuman, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfEarthMagic, eMasteryBasic, true, eSpellMuckAndMire, eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental, "HPS007el.PCX", "HPL007el.PCX", false, true, false },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryAdvanced, eSecSkillNone, eMasteryNone, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS130Kn.PCX", "HPL130Kn.PCX", false, true, false },
    { eSexFemale, eRaceHuman, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfFireMagic, eMasteryExpert, true, eSpellFireblast, eCreatureGnoll, eCreaturePrimitiveLizardman, eCreatureSerpentFly, "HPS000Sh.PCX", "HPL000Sh.PCX", false, true, true },
    { eSexFemale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS128Qc.PCX", "HPL128Qc.PCX", false, true, true },
    { eSexMale, eRaceHuman, eClassWizard, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryNone, true, eSpellTailWind, eCreatureEnchanter, eCreatureEnchanter, eCreatureEnchanter, "HPS003Sh.PCX", "HPL003Sh.PCX", false, true, true },
    { eSexMale, eRaceElf, eClassRanger, eSecSkillLeadership, eMasteryBasic, eSecSkillArchery, eMasteryBasic, false, eSpellNone, eCreatureSharpshooter, eCreatureSharpshooter, eCreatureSharpshooter, "HPS004Sh.PCX", "HPL004Sh.PCX", false, true, true },
    { eSexMale, eRaceHuman, eClassBarbarian, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, false, eSpellNone, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS005Sh.PCX", "HPL005Sh.PCX", false, true, true },
    { eSexMale, eRaceHuman, eClassDeathKnight, eSecSkillNecromancy, eMasteryAdvanced, eSecSkillNone, eMasteryNone, true, eSpellMuckAndMire, eCreatureSkeleton, eCreatureZombie, eCreatureWight, "HPS006Sh.PCX", "HPL006Sh.PCX", false, true, true },
    { eSexFemale, eRaceHuman, eClassOverlord, eSecSkillBattleTactics, eMasteryBasic, eSecSkillEstates, eMasteryBasic, true, eSpellMagicBolt, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS007Sh.PCX", "HPL007Sh.PCX", false, true, true },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillDefense, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS009Sh.PCX", "HPL009Sh.PCX", false, true, true },
    { eSexFemale, eRaceHuman, eClassOverlord, eSecSkillBattleTactics, eMasteryBasic, eSecSkillEstates, eMasteryBasic, true, eSpellMagicBolt, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS008Sh.PCX", "HPL008Sh.PCX", false, true, true },
    { eSexMale, eRaceHuman, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, false, eSpellNone, eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, "HPS001Sh.PCX", "HPL001Sh.PCX", false, true, true },
    { eSexMale, eRaceHuman, eClassPagan, eSecSkillLeadership, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, false, eSpellNone, eCreatureImp, eCreatureHellHound, eCreatureHellHound, "HPS131Dm.PCX", "HPL131Dm.PCX", false, true, true },
    // Seven additional portrait records follow the 156 playable heroes.
    { eSexFemale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS129Mk.PCX", "HPL129Mk.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS002Sh.PCX", "HPL002Sh.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS132Wl.PCX", "HPL132Wl.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS133Nc.PCX", "HPL133Nc.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS134Nc.PCX", "HPL134Nc.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS135Wi.PCX", "HPL135Wi.PCX", true, true, false },
    { eSexMale, eRaceHuman, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, false, eSpellNone, eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin, "HPS136Wi.PCX", "HPL136Wi.PCX", true, true, false },
};
THeroClassTraits g_heroClassTraits[kNumHeroClasses] = {
    { eTownCastle },
    { eTownCastle },
    { eTownRampart },
    { eTownRampart },
    { eTownTower },
    { eTownTower },
    { eTownInferno },
    { eTownInferno },
    { eTownNecropolis },
    { eTownNecropolis },
    { eTownDungeon },
    { eTownDungeon },
    { eTownStronghold },
    { eTownStronghold },
    { eTownFortress },
    { eTownFortress },
    { eTownConflux },
    { eTownConflux },
};

// The loaders fill the mutable arrays. Other units see const references.
TSSkillTraits aSecSkillTable[kNumSecSkills];
const THeroTraits (&akHeroTraits)[kNumHeroPortraits] = g_heroTraitsStorage;
const THeroClassTraits (&akHeroClassTraits)[kNumHeroClasses] = g_heroClassTraits;
const TSSkillTraits (&akSSkillTraits)[kNumSecSkills] = aSecSkillTable;

static void InitializeHeroTraits(i32 id, const TSpreadsheetResource::TStringVector& resource);
static void InitializeHeroClassTraits(i32 id, const TSpreadsheetResource::TStringVector& resource);
static void InitializeSSkillTraits(i32 id, const TSpreadsheetResource::TStringVector& resource);

bool InitializeHeroTraitsTable()
{
    TSpreadsheetResource* resource = ResourceManager::GetSpreadsheet(
        "hotraits.txt");
    if (!resource)
        return false;

    if (resource->GetNumberOfRows() < kNumHeroes + kFirstHeroTraitsRow) {
        ResourceManager::Dispose(resource);
        return false;
    }

    i32 i;
    i32 row = kFirstHeroTraitsRow;
    i32 id = 0;
    for (i = 0; i < kNumHeroes; ++i) {
        InitializeHeroTraits(id, resource->GetRow(row));
        ++id;
        ++row;
    }

    ResourceManager::Dispose(resource);
    return true;
}

// Debug only.
// Headers for the probability checks.
#ifdef _DEBUG
#include <stdio.h>
#include "Platform/Notice.h"
#endif

bool InitializeHeroClassTraitsTable()
{
    TSpreadsheetResource* resource = ResourceManager::GetSpreadsheet(
        "hctraits.txt");
    if (!resource)
        return false;

    if (resource->GetNumberOfRows() < kNumHeroClasses + 2) {
        ResourceManager::Dispose(resource);
        return false;
    }

    i32 i;
    i32 row = 0;
    i32 id = 0;
    row += 2;
    for (i = 0; i < kNumHeroClasses; ++i) {
        InitializeHeroClassTraits(id, resource->GetRow(row));
        ++id;
        ++row;
    }

    // Debug only.
    // Check three probability rows per class and one selection column per town.
#ifdef _DEBUG
    for (i = 0; i < kNumHeroClasses; ++i) {
        i32 total = 0;
        for (i32 skill = 0; skill < kNumPrimarySkills; ++skill)
            total += g_heroClassTraits[i].m_gainPrimarySkillChance[skill];
        if (total != 100) {
            char message[256];
            sprintf(message,
                    "The numbers under 'Probability of gaining a skill (levels 2 - 9)' should add up\n"
                    "to 100 for the %s, but they add up to %d.",
                    g_heroClassTraits[i].m_name, total);
            platform::showNotice(NULL, message, "hctraits.txt", platform::noticeTopmost);
        }
    }
    for (i = 0; i < kNumHeroClasses; ++i) {
        i32 total = 0;
        for (i32 skill = 0; skill < kNumPrimarySkills; ++skill)
            total += g_heroClassTraits[i].m_gainPrimarySkillChance10P[skill];
        if (total != 100) {
            char message[256];
            sprintf(message,
                    "The numbers under 'Probability of gaining a skill (levels 10+)' should add up\n"
                    "to 100 for the %s, but they add up to %d.",
                    g_heroClassTraits[i].m_name, total);
            platform::showNotice(NULL, message, "hctraits.txt", platform::noticeTopmost);
        }
    }
    for (i = 0; i < kNumHeroClasses; ++i) {
        i32 total = 0;
        for (i32 skill = 0; skill < kNumSecSkills; ++skill)
            total += g_heroClassTraits[i].m_gainSecondarySkillChance[skill];
        if (total != 112) {
            char message[256];
            sprintf(message,
                    "The numbers under 'Probability of gaining a secondary skill' should add up\n"
                    "to 112 for the %s, but they add up to %d.",
                    g_heroClassTraits[i].m_name, total);
            platform::showNotice(NULL, message, "hctraits.txt", platform::noticeTopmost);
        }
    }
    for (i = 0; i < kNumTownTypes; ++i) {
        i32 total = 0;
        for (i32 heroClass = 0; heroClass < kNumHeroClasses; ++heroClass)
            total += g_heroClassTraits[heroClass].m_foundInTownType[i];
        if (total != 100) {
            char message[256];
            sprintf(message,
                    "The column under 'Selection Probability' should add up\n"
                    "to 100 for town type %d, but they add up to %d.",
                    i, total);
            platform::showNotice(NULL, message, "hctraits.txt", platform::noticeTopmost);
        }
    }
#endif

    ResourceManager::Dispose(resource);
    return true;
}

bool InitializeSSkillTraitsTable()
{
    TSpreadsheetResource* resource = ResourceManager::GetSpreadsheet(
        "sstraits.txt");
    if (!resource)
        return false;

    if (resource->GetNumberOfRows() < kNumSecSkills + 2) {
        ResourceManager::Dispose(resource);
        return false;
    }

    i32 i;
    i32 row = 0;
    i32 id = 0;
    row += 2;
    for (i = 0; i < kNumSecSkills; ++i) {
        InitializeSSkillTraits(id, resource->GetRow(row));
        ++id;
        ++row;
    }

    ResourceManager::Dispose(resource);
    return true;
}

namespace {
class TAutoStrPtr {
public:

    TAutoStrPtr() : m_string(NULL) {}

    ~TAutoStrPtr() { delete[] m_string; }

    void set(char* pStr) { m_string = pStr; }

    char* get() const { return m_string; }

private:
    char* m_string;
};
}

// Each loader keeps the names after the spreadsheet is released.
static void InitializeHeroTraits(i32 id, const TSpreadsheetResource::TStringVector& resource)
{
    assert(id >= 0 && id < kNumHeroes);
    assert(resource.size() >= 10);
    THeroTraits& traits = g_heroTraitsStorage[id];

    static TAutoStrPtr aNameAutoStrs[kNumHeroes];

    aNameAutoStrs[id].set(new char[strlen(resource[0]) + 1]);
    strcpy(aNameAutoStrs[id].get(), resource[0]);

    traits.m_name = aNameAutoStrs[id].get();
    traits.m_1stStackLow = atoi(resource[1]);
    traits.m_1stStackHigh = atoi(resource[2]);
    traits.m_2ndStackLow = atoi(resource[4]);
    traits.m_2ndStackHigh = atoi(resource[5]);
    traits.m_3rdStackLow = atoi(resource[7]);
    traits.m_3rdStackHigh = atoi(resource[8]);
}

static void InitializeHeroClassTraits(i32 id, const TSpreadsheetResource::TStringVector& resource)
{
    assert(id >= 0 && id < kNumHeroClasses);
    assert(resource.size() >= 42 + kNumTownTypes);
    THeroClassTraits& traits = g_heroClassTraits[id];

    static TAutoStrPtr aNameAutoStrs[kNumHeroClasses];

    aNameAutoStrs[id].set(new char[strlen(resource[0]) + 1]);
    strcpy(aNameAutoStrs[id].get(), resource[0]);
    traits.m_name = aNameAutoStrs[id].get();
    // Some translations write the aggression with a decimal comma. In the
    // HD edition the first comma counts as the decimal point; the original
    // reads only the whole part, so 1,2 becomes 1.
    char aggression[32];
    strncpy(aggression, resource[1], sizeof(aggression) - 1);
    aggression[sizeof(aggression) - 1] = 0;
    char* comma = strchr(aggression, ',');
    if (comma && ResourceManager::HDCorrections())
        *comma = '.';
    traits.m_aggression = static_cast<float>(atof(aggression));

    i32 column;
    for (column = 0; column < kNumPrimarySkills; ++column)
        traits.m_initialPrimarySkill[column] =
            static_cast<i8>(atoi(resource[column + 2]));
    for (column = 0; column < kNumPrimarySkills; ++column)
        traits.m_gainPrimarySkillChance[column] =
            static_cast<i8>(atoi(resource[column + 6]));
    for (column = 0; column < kNumPrimarySkills; ++column)
        traits.m_gainPrimarySkillChance10P[column] =
            static_cast<i8>(atoi(resource[column + 10]));
    for (column = 0; column < kNumSecSkills; ++column)
        traits.m_gainSecondarySkillChance[column] =
            static_cast<i8>(atoi(resource[column + 14]));
    for (column = 0; column < kNumTownTypes; ++column)
        traits.m_foundInTownType[column] =
            static_cast<i8>(atoi(resource[column + 42]));
}

static void InitializeSSkillTraits(i32 id, const TSpreadsheetResource::TStringVector& resource)
{
    assert(id >= 0 && id < kNumSecSkills);
    assert(resource.size() >= 4);
    TSSkillTraits& traits = aSecSkillTable[id];

    static TAutoStrPtr aNameAutoStrs[kNumSecSkills];

    aNameAutoStrs[id].set(new char[strlen(resource[0]) + 1]);
    strcpy(aNameAutoStrs[id].get(), resource[0]);
    traits.m_name = aNameAutoStrs[id].get();

    static TAutoStrPtr aDescAutoStrs[kNumSecSkills][kNumMasteries];

    i32 level;
    for (level = 0; level < kNumMasteries; ++level) {
        aDescAutoStrs[id][level].set(
            new char[strlen(resource[level + 1]) + 1]);
        strcpy(aDescAutoStrs[id][level].get(),
               resource[level + 1]);
        traits.m_levelDescriptions[level] =
            aDescAutoStrs[id][level].get();
    }
}

// A language switch loads the hero names again. Every number stays
// the English table's.
void RefreshHeroTraitsText()
{
    THeroTraits* rules =
        new THeroTraits[kNumHeroPortraits];
    i32 i;
    for (i = 0; i < kNumHeroPortraits; i++)
        rules[i] = g_heroTraitsStorage[i];
    bool loaded = InitializeHeroTraitsTable();
    for (i = 0; i < kNumHeroPortraits; i++) {
        if (loaded)
            rules[i].m_name = g_heroTraitsStorage[i].m_name;
        g_heroTraitsStorage[i] = rules[i];
    }
    delete[] rules;
}

// A language switch loads the class names again. Every number stays
// the English table's.
void RefreshHeroClassTraitsText()
{
    THeroClassTraits* rules =
        new THeroClassTraits[kNumHeroClasses];
    i32 i;
    for (i = 0; i < kNumHeroClasses; i++)
        rules[i] = g_heroClassTraits[i];
    bool loaded = InitializeHeroClassTraitsTable();
    for (i = 0; i < kNumHeroClasses; i++) {
        if (loaded)
            rules[i].m_name = g_heroClassTraits[i].m_name;
        g_heroClassTraits[i] = rules[i];
    }
    delete[] rules;
}

// A language switch loads the skill names and descriptions again. Every number stays
// the English table's.
void RefreshSSkillTraitsText()
{
    TSSkillTraits* rules =
        new TSSkillTraits[kNumSecSkills];
    i32 i;
    for (i = 0; i < kNumSecSkills; i++)
        rules[i] = aSecSkillTable[i];
    bool loaded = InitializeSSkillTraitsTable();
    for (i = 0; i < kNumSecSkills; i++) {
        if (loaded) {
            rules[i].m_name = aSecSkillTable[i].m_name;
            for (i32 j = 0; j < kNumMasteries; j++)
                rules[i].m_levelDescriptions[j] = aSecSkillTable[i].m_levelDescriptions[j];
        }
        aSecSkillTable[i] = rules[i];
    }
    delete[] rules;
}
