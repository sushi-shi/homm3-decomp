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
    { 0, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillArchery, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS000Kn.PCX", "HPL000Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillArchery, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, CREATURE_ARCHER, CREATURE_ARCHER, CREATURE_ARCHER, "HPS001Kn.PCX", "HPL001Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillDefense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, eCreatureGriffin, eCreatureGriffin, "HPS002Kn.PCX", "HPL002Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillNavigation, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS003Kn.PCX", "HPL003Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillEstates, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS004Kn.PCX", "HPL004Kn.PCX", { 1 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS005Kn.PCX", "HPL005Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_BALLISTA, eCreatureGriffin, "HPS006Kn.PCX", "HPL006Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS007Kn.PCX", "HPL007Kn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillFirstAid, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_STONE_SKIN, eCreaturePikeman, CREATURE_FIRST_AID_TENT, eCreatureGriffin, "HPS008Cl.PCX", "HPL008Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillDiplomacy, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_BLESS, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS009Cl.PCX", "HPL009Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillEstates, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_WEAKNESS, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS010Cl.PCX", "HPL010Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassCleric, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, SPELL_FROST_RING, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS011Cl.PCX", "HPL011Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_CURSE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS012Cl.PCX", "HPL012Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_DISPEL, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS013Cl.PCX", "HPL013Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_PRAYER, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS014Cl.PCX", "HPL014Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassCleric, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_CURE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS015Cl.PCX", "HPL015Cl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassRanger, eSecSkillLeadership, eMasteryBasic, eSecSkillDefense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS016Rn.PCX", "HPL016Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 1, eClassRanger, eSecSkillMagicResistance, eMasteryBasic, eSecSkillLuck, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureDwarf, eCreatureDwarf, eCreatureDwarf, "HPS017Rn.PCX", "HPL017Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 3, eClassRanger, eSecSkillArchery, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS018Rn.PCX", "HPL018Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassRanger, eSecSkillLeadership, eMasteryBasic, eSecSkillDiplomacy, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS019Rn.PCX", "HPL019Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 1, eClassRanger, eSecSkillMagicResistance, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS020Rn.PCX", "HPL020Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 3, eClassRanger, eSecSkillArchery, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureCentaur, eCreatureWoodElf, eCreatureWoodElf, "HPS021Rn.PCX", "HPL021Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 1, eClassRanger, eSecSkillMagicResistance, eMasteryBasic, eSecSkillPathfinding, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS022Rn.PCX", "HPL022Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 3, eClassRanger, eSecSkillArchery, eMasteryBasic, eSecSkillLogistics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS023Rn.PCX", "HPL023Rn.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SLAYER, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS024Dr.PCX", "HPL024Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 1, eClassDruid, eSecSkillWisdom, eMasteryAdvanced, eSecSkillSiegeBallistics, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_CURE, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS025Dr.PCX", "HPL025Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 3, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_CURSE, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS026Dr.PCX", "HPL026Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillFirstAid, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SUMMON_BOAT, eCreatureCentaur, CREATURE_FIRST_AID_TENT, eCreatureWoodElf, "HPS027Dr.PCX", "HPL027Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 1, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS028Dr.PCX", "HPL028Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 3, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillLuck, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_FORTUNE, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS029Dr.PCX", "HPL029Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_ICE_BOLT, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS030Dr.PCX", "HPL030Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 3, eClassDruid, eSecSkillWisdom, eMasteryBasic, eSecSkillScouting, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_PROTECTION_FROM_AIR, eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, "HPS031Dr.PCX", "HPL031Dr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassAlchemist, eSecSkillMysticism, eMasteryBasic, eSecSkillScouting, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SHIELD, eCreatureStoneGargoyle, eCreatureStoneGargoyle, eCreatureStoneGargoyle, "HPS032Al.PCX", "HPL032Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 4, eClassAlchemist, eSecSkillMagicScholar, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, CREATURE_GREMLIN, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS033Al.PCX", "HPL033Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassAlchemist, eSecSkillMysticism, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_HASTE, CREATURE_GREMLIN, eCreatureStoneGolem, eCreatureStoneGolem, "HPS034Al.PCX", "HPL034Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 4, eClassAlchemist, eSecSkillMagicScholar, eMasteryBasic, eSecSkillDefense, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SHIELD, CREATURE_GREMLIN, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS035Al.PCX", "HPL035Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassAlchemist, eSecSkillMysticism, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, CREATURE_GREMLIN, CREATURE_BALLISTA, eCreatureStoneGolem, "HPS036Al.PCX", "HPL036Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 4, eClassAlchemist, eSecSkillMagicScholar, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_HASTE, CREATURE_GREMLIN, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS037Al.PCX", "HPL037Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassAlchemist, eSecSkillMysticism, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, CREATURE_GREMLIN, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS038Al.PCX", "HPL038Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 4, eClassAlchemist, eSecSkillMagicScholar, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, CREATURE_GREMLIN, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS039Al.PCX", "HPL039Al.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassWizard, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, SPELL_HYPNOTIZE, CREATURE_GREMLIN, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS040Wz.PCX", "HPL040Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 4, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_STONE_SKIN, CREATURE_GREMLIN, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS041Wz.PCX", "HPL041Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_DISPEL, CREATURE_GREMLIN, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS042Wz.PCX", "HPL042Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 4, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_FORTUNE, CREATURE_GREMLIN, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS043Wz.PCX", "HPL043Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillSiegeBallistics, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SHIELD, CREATURE_GREMLIN, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS044Wz.PCX", "HPL044Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 4, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_CHAIN_LIGHTNING, CREATURE_GREMLIN, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS045Wz.PCX", "HPL045Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillDiplomacy, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_HASTE, CREATURE_GREMLIN, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS046Wz.PCX", "HPL046Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 4, eClassWizard, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_CURSE, CREATURE_GREMLIN, eCreatureStoneGargoyle, eCreatureStoneGolem, "HPS047Wz.PCX", "HPL047Wz.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassPagan, eSecSkillScouting, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureImp, eCreatureHellHound, eCreatureHellHound, "HPS048Hr.PCX", "HPL048Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 2, eClassPagan, eSecSkillMagicScholar, eMasteryBasic, eSecSkillWisdom, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS049Hr.PCX", "HPL049Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 0, eClassPagan, eSecSkillDefense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS050Hr.PCX", "HPL050Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassPagan, eSecSkillBattleTactics, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureImp, eCreatureImp, eCreatureImp, "HPS051Hr.PCX", "HPL051Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 2, eClassPagan, eSecSkillMagicScholar, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS052Hr.PCX", "HPL052Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 0, eClassPagan, eSecSkillArchery, eMasteryBasic, eSecSkillScouting, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGog, eCreatureGog, eCreatureGog, "HPS053Hr.PCX", "HPL053Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassPagan, eSecSkillLogistics, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureImp, CREATURE_BALLISTA, eCreatureHellHound, "HPS054Hr.PCX", "HPL054Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 0, eClassPagan, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS055Hr.PCX", "HPL055Hr.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_VIEW_EARTH, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS056Dm.PCX", "HPL056Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 2, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_INFERNO, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS057Dm.PCX", "HPL057Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 0, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_PROTECTION_FROM_AIR, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS058Dm.PCX", "HPL058Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillSiegeBallistics, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_WEAKNESS, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS059Dm.PCX", "HPL059Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 0, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_HASTE, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS060Dm.PCX", "HPL060Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 0, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_BLOODLUST, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS061Dm.PCX", "HPL061Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 2, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_STONE_SKIN, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS062Dm.PCX", "HPL062Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassHeretic, eSecSkillWisdom, eMasteryBasic, eSecSkillLeadership, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_FIREBALL, eCreatureImp, eCreatureGog, eCreatureHellHound, "HPS063Dm.PCX", "HPL063Dm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_HASTE, CREATURE_WALKING_DEAD, CREATURE_WALKING_DEAD, CREATURE_WALKING_DEAD, "HPS064Dk.PCX", "HPL064Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 13, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_STONE_SKIN, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS065Dk.PCX", "HPL065Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 8, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SLOW, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS066Dk.PCX", "HPL066Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, eCreatureSkeleton, eCreatureWight, eCreatureWight, "HPS067Dk.PCX", "HPL067Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 13, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS068Dk.PCX", "HPL068Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 8, eClassDeathKnight, eSecSkillNecromancy, eMasteryAdvanced, eSecSkillNone, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS069Dk.PCX", "HPL069Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS070Dk.PCX", "HPL070Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 13, eClassDeathKnight, eSecSkillNecromancy, eMasteryBasic, eSecSkillDefense, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SHIELD, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, "HPS071Dk.PCX", "HPL071Dk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_DEATH_RIPPLE, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS072Nc.PCX", "HPL072Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 13, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillWisdom, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_METEOR_SHOWER, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS073Nc.PCX", "HPL073Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 8, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SLOW, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS074Nc.PCX", "HPL074Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SHIELD, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS075Nc.PCX", "HPL075Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 13, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_ANIMATE_DEAD, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS076Nc.PCX", "HPL076Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 8, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_STONE_SKIN, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS077Nc.PCX", "HPL077Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassNecromancer, eSecSkillNecromancy, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, SPELL_CURSE, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS078Nc.PCX", "HPL078Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 8, eClassNecromancer, eSecSkillNecromancy, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_PROTECTION_FROM_AIR, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS079Nc.PCX", "HPL079Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassOverlord, eSecSkillLeadership, eMasteryBasic, eSecSkillScouting, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureHarpy, eCreatureHarpy, eCreatureHarpy, "HPS080Ov.PCX", "HPL080Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 12, eClassOverlord, eSecSkillOffense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureTroglodyte, CREATURE_BALLISTA, eCreatureBeholder, "HPS081Ov.PCX", "HPL081Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 10, eClassOverlord, eSecSkillBattleTactics, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS082Ov.PCX", "HPL082Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassOverlord, eSecSkillLeadership, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureTroglodyte, eCreatureBeholder, eCreatureBeholder, "HPS083Ov.PCX", "HPL083Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 12, eClassOverlord, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS084Ov.PCX", "HPL084Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 10, eClassOverlord, eSecSkillBattleTactics, eMasteryBasic, eSecSkillLogistics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS085Ov.PCX", "HPL085Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassOverlord, eSecSkillLeadership, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS086Ov.PCX", "HPL086Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 12, eClassOverlord, eSecSkillOffense, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureTroglodyte, eCreatureTroglodyte, eCreatureTroglodyte, "HPS087Ov.PCX", "HPL087Ov.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicScholar, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_RESURRECTION, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS088Wl.PCX", "HPL088Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 12, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SHIELD, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS089Wl.PCX", "HPL089Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 10, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_BLOODLUST, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS090Wl.PCX", "HPL090Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassWarlock, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, SPELL_RESURRECTION, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS091Wl.PCX", "HPL091Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 12, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SLOW, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS092Wl.PCX", "HPL092Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 10, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillScouting, eMasteryAdvanced, 1, { 0, 0, 0 }, SPELL_METEOR_SHOWER, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS093Wl.PCX", "HPL093Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_PROTECTION_FROM_AIR, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS094Wl.PCX", "HPL094Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 10, eClassWarlock, eSecSkillWisdom, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_STONE_SKIN, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS095Wl.PCX", "HPL095Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 4, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillSiegeBallistics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS096Br.PCX", "HPL096Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 6, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGoblin, CREATURE_BALLISTA, eCreatureOrc, "HPS097Br.PCX", "HPL097Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 11, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillArchery, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGoblin, eCreatureOrc, eCreatureOrc, "HPS098Br.PCX", "HPL098Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillScouting, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS099Br.PCX", "HPL099Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 6, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillPathfinding, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGoblin, eCreatureGoblin, eCreatureGoblin, "HPS100Br.PCX", "HPL100Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 11, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS101Br.PCX", "HPL101Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassBarbarian, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS102Br.PCX", "HPL102Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 6, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, CREATURE_WOLF_RIDER, CREATURE_WOLF_RIDER, CREATURE_WOLF_RIDER, "HPS103Br.PCX", "HPL103Br.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_BLOODLUST, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS104Bm.PCX", "HPL104Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 11, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillLeadership, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS105Bm.PCX", "HPL105Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 11, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillLogistics, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_STONE_SKIN, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS106Bm.PCX", "HPL106Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_HASTE, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS107Bm.PCX", "HPL107Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 6, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_PRECISION, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS108Bm.PCX", "HPL108Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 11, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SLOW, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS109Bm.PCX", "HPL109Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_PROTECTION_FROM_AIR, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS110Bm.PCX", "HPL110Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 11, eClassBattleMage, eSecSkillWisdom, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_BLOODLUST, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS111Bm.PCX", "HPL111Bm.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillMagicResistance, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGnoll, eCreatureBasilisk, eCreatureSerpentFly, "HPS112Bs.PCX", "HPL112Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 5, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillLeadership, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGnoll, eCreatureGnoll, eCreatureGnoll, "HPS113Bs.PCX", "HPL113Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 9, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillArchery, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, CREATURE_LIZARDMAN, CREATURE_LIZARDMAN, CREATURE_LIZARDMAN, "HPS114Bs.PCX", "HPL114Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassBeastmaster, eSecSkillDefense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGnoll, CREATURE_LIZARDMAN, eCreatureSerpentFly, "HPS115Bs.PCX", "HPL115Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 5, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGnoll, CREATURE_LIZARDMAN, eCreatureSerpentFly, "HPS116Bs.PCX", "HPL116Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 9, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillPathfinding, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGnoll, eCreatureSerpentFly, eCreatureSerpentFly, "HPS117Bs.PCX", "HPL117Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGnoll, CREATURE_BALLISTA, eCreatureSerpentFly, "HPS118Bs.PCX", "HPL118Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 9, eClassBeastmaster, eSecSkillDefense, eMasteryBasic, eSecSkillScouting, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGnoll, CREATURE_LIZARDMAN, eCreatureSerpentFly, "HPS119Bs.PCX", "HPL119Bs.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassWitch, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_WEAKNESS, eCreatureGnoll, CREATURE_LIZARDMAN, eCreatureSerpentFly, "HPS120Wh.PCX", "HPL120Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 5, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillMysticism, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, eCreatureGnoll, CREATURE_LIZARDMAN, eCreatureSerpentFly, "HPS121Wh.PCX", "HPL121Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 9, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillNavigation, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SLOW, eCreatureGnoll, CREATURE_LIZARDMAN, eCreatureSerpentFly, "HPS122Wh.PCX", "HPL122Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillFirstAid, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_PROTECTION_FROM_FIRE, eCreatureGnoll, CREATURE_FIRST_AID_TENT, eCreatureSerpentFly, "HPS123Wh.PCX", "HPL123Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 5, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_STONE_SKIN, eCreatureGnoll, CREATURE_LIZARDMAN, eCreatureSerpentFly, "HPS124Wh.PCX", "HPL124Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 9, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillSorcery, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SHIELD, eCreatureGnoll, CREATURE_LIZARDMAN, eCreatureSerpentFly, "HPS125Wh.PCX", "HPL125Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillIntelligence, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_DISPEL, eCreatureGnoll, CREATURE_LIZARDMAN, eCreatureSerpentFly, "HPS126Wh.PCX", "HPL126Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 5, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillEagleEye, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_STONE_SKIN, eCreatureGnoll, CREATURE_LIZARDMAN, eCreatureSerpentFly, "HPS127Wh.PCX", "HPL127Wh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassPlanesWalker, eSecSkillOffense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, CREATURE_PIXIE, eCreatureAirElemental, eCreatureAirElemental, "HPS000Pl.PCX", "HPL000pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassPlanesWalker, eSecSkillBattleTactics, eMasteryBasic, eSecSkillEstates, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, CREATURE_PIXIE, eCreatureAirElemental, eCreatureWaterElemental, "HPS001pl.PCX", "HPL001pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassPlanesWalker, eSecSkillOffense, eMasteryBasic, eSecSkillBattlefieldBallistics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, CREATURE_PIXIE, eCreatureAirElemental, eCreatureWaterElemental, "HPS002pl.PCX", "HPL002pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassPlanesWalker, eSecSkillBattleTactics, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, SPELL_NONE, CREATURE_PIXIE, eCreatureWaterElemental, eCreatureWaterElemental, "HPS003pl.PCX", "HPL003pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassPlanesWalker, eSecSkillOffense, eMasteryBasic, eSecSkillLogistics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, CREATURE_PIXIE, eCreatureAirElemental, eCreatureAirElemental, "HPS004pl.PCX", "HPL004pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassPlanesWalker, eSecSkillBattleTactics, eMasteryBasic, eSecSkillEstates, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, CREATURE_PIXIE, eCreatureAirElemental, eCreatureWaterElemental, "HPS005pl.PCX", "HPL005pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassPlanesWalker, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, SPELL_NONE, CREATURE_PIXIE, eCreatureAirElemental, eCreatureWaterElemental, "HPS006pl.PCX", "HPL006pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassPlanesWalker, eSecSkillBattleTactics, eMasteryBasic, eSecSkillLearning, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, CREATURE_PIXIE, eCreatureWaterElemental, eCreatureWaterElemental, "HPS007pl.PCX", "HPL007pl.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfFireMagic, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_FIRE_WALL, CREATURE_PIXIE, eCreatureAirElemental, eCreatureWaterElemental, "HPS000el.PCX", "HPL000el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfAirMagic, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_HASTE, CREATURE_PIXIE, eCreatureAirElemental, eCreatureWaterElemental, "HPS001el.PCX", "HPL001el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfWaterMagic, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, CREATURE_PIXIE, eCreatureAirElemental, eCreatureWaterElemental, "HPS002el.PCX", "HPL002el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfEarthMagic, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_STONE_SKIN, CREATURE_PIXIE, eCreatureAirElemental, eCreatureWaterElemental, "HPS003el.PCX", "HPL003el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfFireMagic, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_BLOODLUST, CREATURE_PIXIE, eCreatureAirElemental, eCreatureWaterElemental, "HPS004el.PCX", "HPL004el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfAirMagic, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_DISRUPTING_RAY, CREATURE_PIXIE, eCreatureAirElemental, eCreatureWaterElemental, "HPS005el.PCX", "HPL005el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfWaterMagic, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_DISPEL, CREATURE_PIXIE, eCreatureAirElemental, eCreatureWaterElemental, "HPS006el.PCX", "HPL006el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassElementalist, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfEarthMagic, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_SLOW, CREATURE_PIXIE, eCreatureAirElemental, eCreatureWaterElemental, "HPS007el.PCX", "HPL007el.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassKnight, eSecSkillLeadership, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS130Kn.PCX", "HPL130Kn.PCX", { 256 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassWitch, eSecSkillWisdom, eMasteryBasic, eSecSkillSchoolOfFireMagic, eMasteryExpert, 1, { 0, 0, 0 }, SPELL_INFERNO, eCreatureGnoll, CREATURE_LIZARDMAN, eCreatureSerpentFly, "HPS000Sh.PCX", "HPL000Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS128Qc.PCX", "HPL128Qc.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassWizard, eSecSkillWisdom, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, SPELL_HASTE, CREATURE_ENCHANTER, CREATURE_ENCHANTER, CREATURE_ENCHANTER, "HPS003Sh.PCX", "HPL003Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 3, eClassRanger, eSecSkillLeadership, eMasteryBasic, eSecSkillArchery, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, CREATURE_SHARPSHOOTER, CREATURE_SHARPSHOOTER, CREATURE_SHARPSHOOTER, "HPS004Sh.PCX", "HPL004Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassBarbarian, eSecSkillOffense, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS005Sh.PCX", "HPL005Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassDeathKnight, eSecSkillNecromancy, eMasteryAdvanced, eSecSkillNone, eMasteryNone, 1, { 0, 0, 0 }, SPELL_SLOW, eCreatureSkeleton, CREATURE_WALKING_DEAD, eCreatureWight, "HPS006Sh.PCX", "HPL006Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassOverlord, eSecSkillBattleTactics, eMasteryBasic, eSecSkillEstates, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS007Sh.PCX", "HPL007Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillDefense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS009Sh.PCX", "HPL009Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 1, 7, eClassOverlord, eSecSkillBattleTactics, eMasteryBasic, eSecSkillEstates, eMasteryBasic, 1, { 0, 0, 0 }, SPELL_MAGIC_ARROW, eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, "HPS008Sh.PCX", "HPL008Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassBarbarian, eSecSkillOffense, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureGoblin, CREATURE_WOLF_RIDER, eCreatureOrc, "HPS001Sh.PCX", "HPL001Sh.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassPagan, eSecSkillLeadership, eMasteryBasic, eSecSkillBattleTactics, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreatureImp, eCreatureHellHound, eCreatureHellHound, "HPS131Dm.PCX", "HPL131Dm.PCX", { 65792 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    // Seven additional portrait records follow the 156 playable heroes.
    { 1, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS129Mk.PCX", "HPL129Mk.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS002Sh.PCX", "HPL002Sh.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS132Wl.PCX", "HPL132Wl.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS133Nc.PCX", "HPL133Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS134Nc.PCX", "HPL134Nc.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS135Wi.PCX", "HPL135Wi.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
    { 0, 7, eClassKnight, eSecSkillLeadership, eMasteryBasic, eSecSkillOffense, eMasteryBasic, 0, { 0, 0, 0 }, SPELL_NONE, eCreaturePikeman, CREATURE_ARCHER, eCreatureGriffin, "HPS136Wi.PCX", "HPL136Wi.PCX", { 257 }, { 0, 0, 0, 0 }, NULL, 0, 0, 0, 0, 0, 0 },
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
    void set(char* value) { m_string = value; }

    // E:\gamedcs\herodefs.cpp:398
    DC_ADDRESS(0x0d60f8, 0x4)
    char* get() const { return m_string; }

private:
    char* m_string;
};

}

static void InitializeHeroTraits(int id, const TSpreadsheetResource::TStringVector& values);
static void InitializeHeroClassTraits(int id, const TSpreadsheetResource::TStringVector& values);
static void InitializeSSkillTraits(int id, const TSpreadsheetResource::TStringVector& values);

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
static void InitializeHeroTraits(int id, const TSpreadsheetResource::TStringVector& values)
{
    assert(id >= 0 && id < kNumHeroes);
    assert(values.size() >= 10);
    THeroTraits& traits = g_heroTraitsStorage[id];

    DATA_COMPGEN_GUARD(0x00698b99, heroStringsGuard, heroStrings)
    VA_COMPGEN(0x004e6ce0, 0x17, STATIC_DTOR, heroStrings)
    DATA(0x00698eb0)
    static TAutoStrPtr heroStrings[kNumHeroes];

    heroStrings[id].set(new char[strlen(values[0]) + 1]);
    strcpy(heroStrings[id].get(), values[0]);

    traits.m_name = heroStrings[id].get();
    traits.m_1stStackLow = atoi(values[1]);
    traits.m_1stStackHigh = atoi(values[2]);
    traits.m_2ndStackLow = atoi(values[4]);
    traits.m_2ndStackHigh = atoi(values[5]);
    traits.m_3rdStackLow = atoi(values[7]);
    traits.m_3rdStackHigh = atoi(values[8]);
}

// Original: InitializeHeroClassTraits; herodefs.cpp:441
DC_ADDRESS(0x0d5d28, 0x1a6)
MAC_ADDRESS(0x107c38, 0x1d8)
static void InitializeHeroClassTraits(int id, const TSpreadsheetResource::TStringVector& values)
{
    assert(id >= 0 && id < kNumHeroClasses);
    assert(values.size() >= 42 + kNumTownTypes);
    THeroClassTraits& traits = g_heroClassTraits[id];

    DATA_COMPGEN_GUARD(0x00698b9a, heroClassStringsGuard,
                      heroClassStrings)
    VA_COMPGEN(0x004e6d00, 0x14, STATIC_DTOR, heroClassStrings)
    DATA(0x00699120)
    static TAutoStrPtr heroClassStrings[kNumHeroClasses];

    heroClassStrings[id].set(new char[strlen(values[0]) + 1]);
    strcpy(heroClassStrings[id].get(), values[0]);
    traits.m_name = heroClassStrings[id].get();
    traits.m_aggression = static_cast<float>(atof(values[1]));

    int column;
    for (column = 0; column < kNumPrimarySkills; ++column)
        traits.m_initialPrimarySkill[column] =
            static_cast<signed char>(atoi(values[column + 2]));
    for (column = 0; column < kNumPrimarySkills; ++column)
        traits.m_gainPrimarySkillChance[column] =
            static_cast<signed char>(atoi(values[column + 6]));
    for (column = 0; column < kNumPrimarySkills; ++column)
        traits.m_gainPrimarySkillChance10P[column] =
            static_cast<signed char>(atoi(values[column + 10]));
    for (column = 0; column < kNumSecSkills; ++column)
        traits.m_gainSecondarySkillChance[column] =
            static_cast<signed char>(atoi(values[column + 14]));
    for (column = 0; column < kNumTownTypes; ++column)
        traits.m_foundInTownType[column] =
            static_cast<signed char>(atoi(values[column + 42]));
}

// Original: InitializeSSkillTraits; herodefs.cpp:489
DC_ADDRESS(0x0d5ee8, 0x194)
MAC_ADDRESS(0x107e40, 0x16c)
static void InitializeSSkillTraits(int id, const TSpreadsheetResource::TStringVector& values)
{
    assert(id >= 0 && id < kNumSecSkills);
    assert(values.size() >= 4);
    TSSkillTraits& traits = g_sSkillTraitsStorage[id];

    DATA_COMPGEN_GUARD(0x00698b98, secondarySkillStringsGuard,
                      secondarySkillNames)
    VA_COMPGEN(0x004e6d40, 0x14, STATIC_DTOR, secondarySkillNames)
    DATA(0x00698b28)
    static TAutoStrPtr secondarySkillNames[kNumSecSkills];

    secondarySkillNames[id].set(new char[strlen(values[0]) + 1]);
    strcpy(secondarySkillNames[id].get(), values[0]);
    traits.m_name = secondarySkillNames[id].get();

    VA_COMPGEN(0x004e6d20, 0x14, STATIC_DTOR, secondarySkillLevelNames)
    DATA(0x00698b9c)
    static TAutoStrPtr secondarySkillLevelNames[kNumSecSkills][3];

    int level;
    for (level = 0; level < 3; ++level) {
        secondarySkillLevelNames[id][level].set(
            new char[strlen(values[level + 1]) + 1]);
        strcpy(secondarySkillLevelNames[id][level].get(),
               values[level + 1]);
        traits.m_levelNames[level] =
            secondarySkillLevelNames[id][level].get();
    }
}
