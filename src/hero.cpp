#include "text.h"
#include "va.h"
#include "objnames.h"
#include "includes.h"
#include "homm3_limit.h"
#include "bitset_iterator.h"
#include "packed_bits.h"

#include <algorithm>
#include <bitset>
#include <functional>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "hero.h"

#include "advmgr.h"
#include "army.h"
#include "artifact.h"
#include "border.h"
#include "button.h"
#include "castle.h"
#include "creaturetype.h"
#include "cursor.h"
#include "exec.h"
#include "findpath.h"
#include "game.h"
#include "herospec.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "levelupwindow.h"
#include "magicterrain.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "questlogwindow.h"
#include "quickherowindow.h"
#include "remote.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "spellbookwindow.h"
#include "sskilltraits.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "town.h"
#include "widget.h"
#include "winmgr.h"

DATA(0x00698a88) type_artifact g_heroScreenDraggedArtifact;
DATA(0x00698a94) int g_stablesMovementBonus;

// Retail scalar state; startup initial values come from the pinned image.
DATA(0x00698b20) hero* g_currentHero;
DATA(0x00698a84) int g_heroScreenHeroPosition;
DATA(0x00698a90) int g_heroScreenNoDismiss;
DATA(0x00698a50) int g_heroScreenHeroId;
DATA(0x00698a78) THeroScreenWindow* g_heroScreenWindow;
DATA(0x00698a44) int g_heroScreenArmyStripLive;

// Runtime tables loaded by initialize_ballistics_table and its inlined
// initialize_move_constants tail. The relocation at 0x679c84 makes the
// public const view an array reference to the four writable 8-byte rows.
// Original move_constants; the loader and consumers share these fields.
DATA(0x00698a98) type_movement_constants move_constants;

DATA(0x00698a58) static type_ballistics_traits g_ballisticsTraits[4];
// The specialty table itself and the const reference every reader goes
// through, the campaignmap.obj pattern: retail's writable array is at
// 0x678420 and the reference cell immediately after it at 0x679c80, which is
// what fixes the 156-row extent (0x679c80 - 0x678420 = 156 * 40).
DATA(0x00678420)
THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes] = {
    { eHeroAbilitySecondarySkill, { eSecSkillArchery } },
    { eHeroAbilityCreature, { 2 } },
    { eHeroAbilityCreature, { eCreatureGriffin } },
    { eHeroAbilitySecondarySkill, { eSecSkillNavigation } },
    { eHeroAbilitySecondarySkill, { eSecSkillEstates } },
    { eHeroAbilityCreature, { 6 } },
    { eHeroAbilityCreature, { eCreatureBallista } },
    { eHeroAbilityCreature, { eCreatureCavalier } },
    { eHeroAbilitySecondarySkill, { eSecSkillFirstAid } },
    { eHeroAbilitySpell, { 41 } },
    { eHeroAbilitySpell, { 45 } },
    { eHeroAbilitySpell, { 20 } },
    { eHeroAbilityCreature, { 8 } },
    { eHeroAbilitySecondarySkill, { eSecSkillEagleEye } },
    { eHeroAbilitySpell, { 48 } },
    { eHeroAbilityResource, { 6 } },
    { eHeroAbilitySecondarySkill, { eSecSkillDefense } },
    { eHeroAbilityCreature, { eCreatureDwarf } },
    { eHeroAbilityResource, { 6 } },
    { eHeroAbilityCreature, { eCreatureDendroidGuard } },
    { eHeroAbilitySecondarySkill, { eSecSkillMagicResistance } },
    { eHeroAbilityCreature, { eCreatureWoodElf } },
    { eHeroAbilityCreature, { 24 } },
    { eHeroAbilitySecondarySkill, { eSecSkillLogistics } },
    { eHeroAbilitySpell, { 55 } },
    { eHeroAbilitySpell, { 37 } },
    { eHeroAbilitySecondarySkill, { eSecSkillIntelligence } },
    { eHeroAbilitySecondarySkill, { eSecSkillFirstAid } },
    { eHeroAbilitySecondarySkill, { eSecSkillEagleEye } },
    { eHeroAbilitySpell, { 51 } },
    { eHeroAbilitySpell, { 16 } },
    { eHeroAbilityCreature, { eCreaturePegasus } },
    { eHeroAbilityCreature, { eCreatureStoneGargoyle } },
    { eHeroAbilityCreature, { 36 } },
    { eHeroAbilityCreature, { eCreatureStoneGolem } },
    { eHeroAbilitySecondarySkill, { eSecSkillDefense } },
    { eHeroAbilityCreature, { eCreatureBallista } },
    { eHeroAbilityCreature, { eCreatureNagaSentinel } },
    { eHeroAbilityResource, { 1 } },
    { eHeroAbilityCreature, { 36 } },
    { eHeroAbilitySpell, { 60 } },
    { eHeroAbilitySecondarySkill, { eSecSkillMysticism } },
    { eHeroAbilitySecondarySkill, { eSecSkillEagleEye } },
    { eHeroAbilitySpell, { 51 } },
    { eHeroAbilityCreature, { eCreatureMage } },
    { eHeroAbilitySpell, { 19 } },
    { eHeroAbilitySpell, { 53 } },
    { eHeroAbilityResource, { 6 } },
    { eHeroAbilityCreature, { 46 } },
    { eHeroAbilityCreature, { 52 } },
    { eHeroAbilityCreature, { 48 } },
    { eHeroAbilityCreature, { eCreatureImp } },
    { eHeroAbilityResource, { 6 } },
    { eHeroAbilityCreature, { 44 } },
    { eHeroAbilityCreature, { eCreatureBallista } },
    { eHeroAbilityCreature, { 50 } },
    { eHeroAbilitySecondarySkill, { eSecSkillIntelligence } },
    { eHeroAbilitySpell, { 22 } },
    { eHeroAbilitySecondarySkill, { eSecSkillMysticism } },
    { eHeroAbilitySpell, { 45 } },
    { eHeroAbilityResource, { 3 } },
    { eHeroAbilitySpell, { 43 } },
    { eHeroAbilitySecondarySkill, { eSecSkillSorcery } },
    { eHeroAbilitySpell, { 21 } },
    { eHeroAbilityCreature, { eCreatureWalkingDead } },
    { eHeroAbilityCreature, { eCreatureVampire } },
    { eHeroAbilityCreature, { eCreatureLich } },
    { eHeroAbilityCreature, { eCreatureWight } },
    { eHeroAbilityCreature, { eCreatureBlackKnight } },
    { eHeroAbilitySecondarySkill, { eSecSkillNecromancy } },
    { eHeroAbilityResource, { 6 } },
    { eHeroAbilityCreature, { eCreatureSkeleton } },
    { eHeroAbilitySpell, { 24 } },
    { eHeroAbilitySpell, { 23 } },
    { eHeroAbilitySecondarySkill, { eSecSkillSorcery } },
    { eHeroAbilitySecondarySkill, { eSecSkillEagleEye } },
    { eHeroAbilitySpell, { 39 } },
    { eHeroAbilitySpell, { 46 } },
    { eHeroAbilitySecondarySkill, { eSecSkillNecromancy } },
    { eHeroAbilityResource, { 6 } },
    { eHeroAbilityCreature, { 72 } },
    { eHeroAbilityCreature, { eCreatureBallista } },
    { eHeroAbilityCreature, { eCreatureMinotaur } },
    { eHeroAbilityCreature, { 74 } },
    { eHeroAbilityResource, { 6 } },
    { eHeroAbilitySecondarySkill, { eSecSkillLogistics } },
    { eHeroAbilityCreature, { 80 } },
    { eHeroAbilityCreature, { eCreatureTroglodyte } },
    { eHeroAbilitySpell, { 38 } },
    { eHeroAbilitySecondarySkill, { eSecSkillMysticism } },
    { eHeroAbilitySecondarySkill, { eSecSkillSorcery } },
    { eHeroAbilitySpell, { 38 } },
    { eHeroAbilitySecondarySkill, { eSecSkillEagleEye } },
    { eHeroAbilitySpell, { 23 } },
    { eHeroAbilityResource, { 4 } },
    { eHeroAbilitySpell, { 46 } },
    { eHeroAbilityCreature, { eCreatureCyclops } },
    { eHeroAbilityCreature, { eCreatureBallista } },
    { eHeroAbilityCreature, { 88 } },
    { eHeroAbilityCreature, { 92 } },
    { eHeroAbilityCreature, { 84 } },
    { eHeroAbilityCreature, { 90 } },
    { eHeroAbilitySecondarySkill, { eSecSkillOffense } },
    { eHeroAbilityCreature, { 86 } },
    { eHeroAbilitySecondarySkill, { eSecSkillSorcery } },
    { eHeroAbilityCreature, { 90 } },
    { eHeroAbilitySecondarySkill, { eSecSkillLogistics } },
    { eHeroAbilitySpell, { 53 } },
    { eHeroAbilitySpell, { 44 } },
    { eHeroAbilitySecondarySkill, { eSecSkillOffense } },
    { eHeroAbilitySecondarySkill, { eSecSkillEagleEye } },
    { eHeroAbilityResource, { 5 } },
    { eHeroAbilityCreature, { eCreatureBasilisk } },
    { eHeroAbilityCreature, { 98 } },
    { eHeroAbilityCreature, { 100 } },
    { eHeroAbilitySecondarySkill, { eSecSkillDefense } },
    { eHeroAbilityCreature, { 102 } },
    { eHeroAbilityCreature, { 104 } },
    { eHeroAbilityCreature, { eCreatureBallista } },
    { eHeroAbilityCreature, { eCreatureWyvern } },
    { eHeroAbilitySpell, { 45 } },
    { eHeroAbilitySecondarySkill, { eSecSkillMysticism } },
    { eHeroAbilitySecondarySkill, { eSecSkillNavigation } },
    { eHeroAbilitySecondarySkill, { eSecSkillFirstAid } },
    { eHeroAbilitySpell, { 46 } },
    { eHeroAbilitySecondarySkill, { eSecSkillSorcery } },
    { eHeroAbilitySecondarySkill, { eSecSkillIntelligence } },
    { eHeroAbilitySecondarySkill, { eSecSkillEagleEye } },
    { eHeroAbilityCreatureUniversal, { eCreaturePsychicElemental }, 3, 3, 0 },
    { eHeroAbilityCreatureUniversal, { eCreatureEarthElemental }, 2, 1, 5 },
    { eHeroAbilityCreatureUniversal, { eCreatureFireElemental }, 1, 2, 2 },
    { eHeroAbilityCreatureUniversal, { eCreatureWaterElemental }, 2, 0, 0 },
    { eHeroAbilityCreatureUniversal, { eCreaturePsychicElemental }, 3, 3, 0 },
    { eHeroAbilityCreatureUniversal, { eCreatureEarthElemental }, 2, 1, 5 },
    { eHeroAbilityCreatureUniversal, { eCreatureFireElemental }, 1, 2, 2 },
    { eHeroAbilityCreatureUniversal, { eCreatureWaterElemental }, 2, 0, 0 },
    { eHeroAbilitySpell, { 13 } },
    { eHeroAbilitySpell, { 53 } },
    { eHeroAbilitySpell, { 15 } },
    { eHeroAbilitySpell, { 46 } },
    { eHeroAbilitySpell, { 43 } },
    { eHeroAbilitySpell, { 47 } },
    { eHeroAbilityResource, { 6 } },
    { eHeroAbilityResource, { 6 } },
    { eHeroAbilityKind5, { 2 } },
    { -1, { 0 } },
    { eHeroAbilityCreature, { 6 } },
    { eHeroAbilityCreatureUpgrade, { 8 }, 0, 0, 0, eCreatureMage, eCreatureEnchanter },
    { eHeroAbilityCreatureUpgrade, { 2 }, 0, 0, 0, eCreatureWoodElf, eCreatureSharpshooter },
    { eHeroAbilityCreatureUniversal, { 96 }, 5, 5, 10 },
    { eHeroAbilityCreatureUniversal, { eCreatureBlackKnight }, 5, 5, 10 },
    { eHeroAbilityDragons, { 0 }, 5, 5, 0 },
    { eHeroAbilityCreature, { 7 } },
    { eHeroAbilityDragons, { 0 }, 5, 5, 0 },
    { eHeroAbilityCreature, { 90 } },
    { eHeroAbilityCreatureUniversal, { eCreatureDevil }, 4, 2, 0 }
};
DATA(0x00679c80)
const THeroSpecificAbility (&g_heroSpecificAbilities)[kNumHeroes] =
    g_heroSpecificAbilitiesImp;
DATA(0x00679c84)
const type_ballistics_traits (&const_ballistics_traits)[4] =
    g_ballisticsTraits;
// Experience needed to REACH each level, levels 1..12. Retail keeps it
// in .DATA at 0x679c88 (not .rdata - hence no `const`), immediately
// after the two reference cells at 0x679c80 / 0x679c84, and addresses
// it as `&table[-1]` (base 0x679c86) because the index is the 1-based
// level. Values read from the pinned image; they are HoMM3's own
// ladder, and the 1.2 extrapolation past level 12 reproduces the
// published level-13 threshold of 24320 exactly.
DATA(0x00679c88)
static short g_experienceForLevel[12] = {
    0, 1000, 2000, 3200, 4600, 6200,
    8000, 10000, 12200, 14700, 17500, 20600
};
// Per-campaign disabled secondary skills, one byte per TSecondarySkill.
// Retail .DATA at 0x679ca0, directly after g_experienceForLevel's 24 bytes
// - hence NOT const, the same reason that table is not. Read only through
// get_skill_award's campaign arm, where it REPLACES the scenario's own
// gpGame->m_ssDisabled row. Values read from the pinned image.
DATA(0x00679ca0) static char g_campaignDisabledSkills[kNumSecSkills] = {
    0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 1, 1, 0,
    1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 0, 0
};
// The four magic schools as a table, retail .DATA 0x679cbc. NOT const:
// get_skill_award walks it with a live `mov eax,[esi]` each iteration,
// which a const array would let VC6 fold away.
DATA(0x00679cbc) static TSecondarySkill g_magicSchools[kNumSpellSchools] = {
    eSecSkillSchoolOfFireMagic, eSecSkillSchoolOfAirMagic,
    eSecSkillSchoolOfWaterMagic, eSecSkillSchoolOfEarthMagic
};

// Initial contents recovered from the pinned Complete image. One row per
// artifact: the combination walks below read rows 0..143, and retail bounds
// that pointer walk at 0x63e998, exactly kNumArtifacts rows past the start.
// hero.obj's .rdata opens with it (0x63e758), and hero.cpp is its only reader.
DATA(0x0063e758) const signed char g_artifactPrimarySkillBonuses[kNumArtifacts][4] = {
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 2, 0, 0, 0 },
    { 3, 0, 0, 0 },
    { 4, 0, 0, 0 },
    { 5, 0, 0, 0 },
    { 6, 0, 0, 0 },
    { 12, -3, 0, 0 },
    { 0, 2, 0, 0 },
    { 0, 3, 0, 0 },
    { 0, 4, 0, 0 },
    { 0, 5, 0, 0 },
    { 0, 6, 0, 0 },
    { -3, 12, 0, 0 },
    { 0, 0, 0, 1 },
    { 0, 0, 0, 2 },
    { 0, 0, 0, 3 },
    { 0, 0, 0, 4 },
    { 0, 0, 0, 5 },
    { 0, 0, -2, 10 },
    { 0, 0, 1, 0 },
    { 0, 0, 2, 0 },
    { 0, 0, 3, 0 },
    { 0, 0, 4, 0 },
    { 0, 0, 5, 0 },
    { 0, 0, 10, -2 },
    { 1, 1, 1, 1 },
    { 2, 2, 2, 2 },
    { 3, 3, 3, 3 },
    { 4, 4, 4, 4 },
    { 5, 5, 5, 5 },
    { 6, 6, 6, 6 },
    { 1, 1, 0, 0 },
    { 2, 2, 0, 0 },
    { 3, 3, 0, 0 },
    { 4, 4, 0, 0 },
    { 0, 0, 1, 1 },
    { 0, 0, 2, 2 },
    { 0, 0, 3, 3 },
    { 0, 0, 4, 4 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 3, 3, 3, 6 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 6, 6, 6, 6 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 }
};

// The per-mastery specialty factor rows, one four-float .rdata run per
// skill (retail 0x63e9f8 / 0x63ea08 / 0x63ea58 / 0x63ea88 / 0x63ea98,
// read from the pinned image; they sit in one contiguous band of
// four-float rows starting at 0x63e9e8, one row per factor getter in
// this TU). File-static const, the kTown0Buildings precedent: retail
// emits them into .rdata with no external name, and each is read only
// by its own getter.
// The two INT rows of the same band (0x63e9c8 and 0x63e9d8): mana per
// day by Mysticism mastery and scouting radius in tiles.
// Leadership's morale bonus by mastery (retail 0x63e9a8, the same
// four-int band as the two rows below).
// Luck's own mastery row (retail 0x63e998) and Leadership's (0x63e9a8),
// the two four-int rows below the float band.
DATA(0x0063e998) static const int g_luckBonuses[kNumMasteries] = { 0, 1, 2, 3 };
DATA(0x0063e9a8) static const int g_leadershipBonuses[kNumMasteries] = { 0, 1, 2, 3 };
// Sorcery's spell-damage bonus by mastery (retail 0x63ea78).
// Necromancy's raise-rate by mastery (retail 0x63e9b8, same band).
DATA(0x0063e9b8) static const float g_necromancyFactors[kNumMasteries] =
    { 0.0f, 0.1f, 0.2f, 0.3f };
DATA(0x0063e9c8) static const int g_mysticismBonuses[kNumMasteries] = { 1, 2, 3, 4 };
DATA(0x0063e9d8) static const int g_scoutingVisibility[kNumMasteries] = { 5, 6, 7, 8 };
DATA(0x0063e9e8) static const float g_archeryFactors[kNumMasteries] =
    { 0.0f, 0.1f, 0.25f, 0.5f };
DATA(0x0063e9f8) static const float g_offenseFactors[kNumMasteries] =
    { 0.0f, 0.1f, 0.2f, 0.3f };
DATA(0x0063ea08) static const float g_defenseFactors[kNumMasteries] =
    { 0.0f, 0.05f, 0.1f, 0.15f };
// Estates gold per day by mastery (retail 0x63ea18, the same band).
DATA(0x0063ea18) static const int g_estatesGold[kNumMasteries] = { 0, 125, 250, 500 };
DATA(0x0063ea28) static const float g_eagleEyeFactors[kNumMasteries] =
    { 0.0f, 0.4f, 0.5f, 0.6f };
DATA(0x0063ea38) static const float g_diplomacyFactors[kNumMasteries] =
    { 0.0f, 0.2f, 0.4f, 0.6f };
DATA(0x0063ea48) static const float g_magicResistanceFactors[kNumMasteries] =
    { 0.0f, 0.05f, 0.1f, 0.2f };
DATA(0x0063ea58) static const float g_learningFactors[kNumMasteries] =
    { 0.0f, 0.05f, 0.1f, 0.15f };
// Logistics' land-movement factor by mastery (retail .rdata 0x63ea68,
// the same four-float band as the specialty rows above).
DATA(0x0063ea68) static const float g_logisticsFactors[kNumMasteries] =
    { 0.0f, 0.1f, 0.2f, 0.3f };
DATA(0x0063ea78) static const float g_sorceryFactors[kNumMasteries] =
    { 0.0f, 0.05f, 0.1f, 0.15f };
DATA(0x0063ea88) static const float g_intelligenceFactors[kNumMasteries] =
    { 0.0f, 0.25f, 0.5f, 1.0f };
DATA(0x0063ea98) static const float g_firstAidFactors[kNumMasteries] =
    { 0.0f, 1.0f, 2.0f, 3.0f };
// The two SPELL-specialty ladders GetHeroSpellBonus (0x4e5ff0) indexes
// by the target creature's level, seven entries each: retail 0x63eaa8
// (shared by the six buff spells) and 0x63eac4 (Slayer's own).
DATA(0x0063eaa8) static const int g_buffSpecialtyBonus[7] = { 3, 3, 2, 2, 1, 1, 0 };
DATA(0x0063eac4) static const int g_slayerSpecialtyBonus[7] = { 4, 3, 2, 1, 0, 0, 0 };
// markArtifactSpells' Spellbinder's Hat arm sweeps akSpellTraits for level
// 5; no shared name carries the level.
static const int g_fifthLevelSpell = 5;
// HeroView's two remaining bare numbers. The hero screen's "dismiss"
// result is the dismiss button's id, which windowHandler stores as the
// dialogReturn; it is the only one that reaches hero::Deallocate. 6 is the
// text bank SetWinText loads for this window.
static const int g_dialogReturnDismissHero = THeroScreenWindow::DISMISS_ID;
static const int g_heroScreenWinText = 6;
// hero::initialize's start-level override: one campaign/scenario pair
// whose hero starts at another scenario hero's level plus five. The
// displacements are exact (gpGame + 0x4c893 IS m_heroes[151].Level), but
// the campaign's identity is inference, so the names stay role-based.
static const int g_startLevelCampaign = CAMPAIGN_BLOOD;
static const int g_startLevelScenario = 3;
static const int g_startLevelHeroId = 151;
static const int g_startLevelBonus = 5;
// hero::applyCreatureStatBonuses's source-private values. The Vial of
// Dragon Blood gives +5 attack and +5 defense to dragons (creatureDragon,
// NH3API's CF_DRAGON); hero 155 is the one hero whose universal-creature
// specialty also grants +1 speed - NH3API names him Xeron, and only that
// spelling is borrowed.
static const int g_vialOfDragonBloodBonus = 5;

void SetWinText(heroWindow* win, int winId);

VA(0x004d71a0, 0x71)
DC_ADDRESS(0x0ca728, 0x96)
MAC_ADDRESS(0x0f1cac, 0xec)
unsigned char InitializeHeroSpecificAbilitiesTable()
{
    TSpreadsheetResource* text = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00679ccc, heroSpecificAbilityTextName, "HeroSpec.txt"));
    if (text == NULL)
        return 0;

    if (text->GetNumberOfRows() < kNumHeroes + 2) {
        ResourceManager::Dispose(text);
        return 0;
    }

    for (int i = 2; i < kNumHeroes + 2; i++) {
        const TSpreadsheetResource::TStringVector& row = text->GetRow(i);
        g_heroSpecificAbilitiesImp[i - 2].m_shortText = row[0];
        g_heroSpecificAbilitiesImp[i - 2].m_mediumText = row[1];
        g_heroSpecificAbilitiesImp[i - 2].m_longText = row[2];
    }
    return 1;
}

// Original: hero::GetSpecificAbilityText; hero.cpp:254
// Inline: Mac's hero-screen handler expands it (the candidate called it out
// of line), as Dreamcast's line 3718 does; Windows retail has no body and
// expands it either way (byte-flat).
DC_ADDRESS(0x0ca7c0, 0x12)
inline const char* hero::GetSpecificAbilityText()
{
    return g_heroSpecificAbilities[id].m_longText;
}

VA(0x004d7220, 0x11)
DC_ADDRESS(0x0ca7d4, 0x12)
MAC_ADDRESS(0x0f1d98, 0x1c)
const char* hero::GetSpecificAbilityTextShort()
{
    return g_heroSpecificAbilities[id].m_shortText;
}

// E:\gamedcs\hero.cpp:267
// Source-private in the Dreamcast roster and called only as the successful
// tail of initialize_ballistics_table; inlined there.
DC_ADDRESS(0x0ca7e8, 0x19c)
MAC_ADDRESS(0x0f1db4, 0x294)
static unsigned char initialize_move_constants()
{
    TSpreadsheetResource* resource = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00679cdc, movementSpreadsheetName, "movement.txt"));
    if (!resource)
        return 0;

    if (resource->GetNumberOfRows() < 23) {
        resource->dispose();
        return 0;
    }

    int i;
    for (i = 0; i <= 20; ++i)
        move_constants.m_land[i] = atoi(resource->GetRow(i + 2)[1]);

    int* seaMovement = move_constants.m_sea;
    for (int row = 2; row < 2 + kNumMasteries; ++row, ++seaMovement) {
        const TSpreadsheetResource::TStringVector& values =
            resource->GetRow(row);
        *seaMovement = atoi(values[3]);
    }

    i = 2;
    move_constants.m_equestriansGlovesBonus = atoi(resource->GetRow(i++)[5]);
    move_constants.m_bootsOfSpeedBonus = atoi(resource->GetRow(i++)[5]);
    move_constants.m_oceanGuidanceBonus = atoi(resource->GetRow(i++)[5]);
    move_constants.m_seaCaptainsHatBonus = atoi(resource->GetRow(i++)[5]);
    g_stablesMovementBonus = atoi(resource->GetRow(i++)[5]);
    move_constants.m_lighthouseBonus = atoi(resource->GetRow(i)[5]);

    resource->dispose();
    return 1;
}

// DC's public is bool, but Complete forwards initialize_move_constants'
// unsigned char result unchanged.
VA(0x004d7240, 0x223)
DC_ADDRESS(0x0ca984, 0x11c)
MAC_ADDRESS(0x0f2048, 0x1cc)
unsigned char initialize_ballistics_table()
{
    TSpreadsheetResource* resource = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00679cec, ballisticsSpreadsheetName, "ballist.txt"));
    if (!resource)
        return 0;

    if (resource->GetNumberOfRows() < 6) {
        ResourceManager::Dispose(resource);
        return 0;
    }

    int i;
    for (i = 0; i < 4; ++i) {
        const TSpreadsheetResource::TStringVector& values =
            resource->GetRow(i + 2);
        int column = 2;
        g_ballisticsTraits[i].chance_to_hit_main_building = atoi(values[column++]);
        g_ballisticsTraits[i].chance_to_hit_tower = atoi(values[column++]);
        g_ballisticsTraits[i].chance_to_hit_drawbridge = atoi(values[column++]);
        g_ballisticsTraits[i].chance_to_hit_wall = atoi(values[column++]);
        g_ballisticsTraits[i].shots = atoi(values[column++]);
        int level;
        for (level = 0; level < 3; ++level)
            g_ballisticsTraits[i].chance_to_inflict_damage[level] =
                atoi(values[column++]);
    }

    ResourceManager::Dispose(resource);
    return initialize_move_constants();
}

VA(0x004d7470, 0x1F)
DC_ADDRESS(0x0caaa0, 0x28)
MAC_ADDRESS(0x0f2214, 0x30)
type_obscuring_object::type_obscuring_object()
{
    initialize();
}

// Original: type_obscuring_object::get_obscured_mine; hero.cpp:380
DC_ADDRESS(0x0caac8, 0x3a)
mine* type_obscuring_object::get_obscured_mine() const
{
    if (valid && type == MINE && was_trigger)
        return gpGame->GetMine(extra_info);
    return NULL;
}

VA(0x004d7490, 0x35)
DC_ADDRESS(0x0cab04, 0x36)
MAC_ADDRESS(0x0f2244, 0x60)
town* type_obscuring_object::get_obscured_town() const
{
    if (valid && type == TOWN && was_trigger)
        return gpGame->GetTown(extra_info);
    return NULL;
}

VA(0x004d74d0, 0x1D)
DC_ADDRESS(0x0cab3c, 0x18)
MAC_ADDRESS(0x0f22a4, 0x3c)
void type_obscuring_object::initialize()
{
    mapX = -1;
    mapY = -1;
    mapZ = -1;
    valid = false;
    type = NOTHING;
    was_trigger = false;
    extra_info = 0;
}

VA(0x004d74f0, 0xD6)
DC_ADDRESS(0x0cab54, 0x102)
MAC_ADDRESS(0x0f22e0, 0x194)
bool type_obscuring_object::load(void* infile)
{
    TAbstractFile* inputFile = static_cast<TAbstractFile*>(infile);
    if (inputFile->read(&mapX, sizeof(mapX)) < sizeof(mapX))
        return false;
    if (inputFile->read(&mapY, sizeof(mapY)) < sizeof(mapY))
        return false;
    if (inputFile->read(&mapZ, sizeof(mapZ)) < sizeof(mapZ))
        return false;
    if (inputFile->read(&valid, sizeof(valid)) < sizeof(valid))
        return false;
    if (inputFile->read(&obscured_location, sizeof(obscured_location))
            < sizeof(obscured_location))
        return false;
    if (inputFile->read(&type, sizeof(type))
            < sizeof(type))
        return false;
    if (inputFile->read(&was_trigger, sizeof(was_trigger))
            < sizeof(was_trigger))
        return false;
    bool success = inputFile->read(&extra_info, sizeof(extra_info))
        >= sizeof(extra_info);
    return success;
}

// Dreamcast hero.cpp:445/449 calls get_location and game::get_cell.
VA(0x004d75d0, 0x10A)
DC_ADDRESS(0x0cac58, 0xa4)
MAC_ADDRESS(0x0f2474, 0x170)
void type_obscuring_object::obscure_cell(TAdventureObjectType new_type, long id)
{
    if (!valid) {
        obscured_location = get_location();
        NewmapCell* cell = gpGame->get_cell(obscured_location);
        valid = true;
        type = cell->type;
        was_trigger = cell->is_trigger;
        extra_info = cell->m_extraInfo;
        cell->is_trigger = 1;
        cell->type = new_type;
        cell->m_extraInfo = id;

        if (type == TOWN && was_trigger)
            gpGame->GetTown(extra_info)->occupyingHero = id;
    }
}

// Dreamcast hero.cpp:475 calls game::get_cell.
VA(0x004d76e0, 0xD0)
DC_ADDRESS(0x0cacfc, 0x82)
MAC_ADDRESS(0x0f25e4, 0x104)
void type_obscuring_object::restore_cell()
{
    if (valid) {
        NewmapCell* cell = gpGame->get_cell(obscured_location);
        valid = false;
        cell->type = type;
        cell->is_trigger = was_trigger;
        cell->m_extraInfo = extra_info;

        if (type == TOWN && was_trigger)
            gpGame->GetTown(extra_info)->occupyingHero = -1;
    }
}

VA(0x004d77b0, 0xD6)
DC_ADDRESS(0x0cad80, 0xe0)
MAC_ADDRESS(0x0f26e8, 0x194)
bool type_obscuring_object::save(void* outfile)
{
    TAbstractFile* outputFile = static_cast<TAbstractFile*>(outfile);
    if (outputFile->write(&mapX, sizeof(mapX)) < sizeof(mapX))
        return false;
    if (outputFile->write(&mapY, sizeof(mapY)) < sizeof(mapY))
        return false;
    if (outputFile->write(&mapZ, sizeof(mapZ)) < sizeof(mapZ))
        return false;
    if (outputFile->write(&valid, sizeof(valid)) < sizeof(valid))
        return false;
    if (outputFile->write(&obscured_location, sizeof(obscured_location))
            < sizeof(obscured_location))
        return false;
    if (outputFile->write(&type, sizeof(type))
            < sizeof(type))
        return false;
    if (outputFile->write(&was_trigger, sizeof(was_trigger))
            < sizeof(was_trigger))
        return false;
    bool success = outputFile->write(&extra_info, sizeof(extra_info))
        >= sizeof(extra_info);
    return success;
}

VA(0x004d7890, 0x64)
DC_ADDRESS(0x0cae60, 0x7a)
MAC_ADDRESS(0x0f287c, 0xac)
void hero::hire(int iPlayer, type_point point)
{
    playerData* player = &gpGame->player[iPlayer];
    int recruitSlot = 0;
    while (player->recruits[recruitSlot] != id)
        recruitSlot++;

    player->resources[GOLD] =
        player->resources[GOLD] - gHeroGoldCost;
    PlaceInMap(iPlayer, point, true);
    gpGame->replaceRecruit(iPlayer, recruitSlot);
}

// Dreamcast hero.cpp:569 calls Hero.h's obscure_cell wrapper.
// Original public ?PlaceInMap@hero@@QAAXHUtype_point@@_N@Z proves bool resetFlags.
VA(0x004d7900, 0x11B)
DC_ADDRESS(0x0caedc, 0xbc)
MAC_ADDRESS(0x0f2928, 0x18c)
void hero::PlaceInMap(int iPlayer, type_point point, bool reset_flags)
{
    playerData* player = &gpGame->player[iPlayer];
    gpGame->record_show_hero(this, static_cast<signed char>(iPlayer),
                             point, 0);

    player->heroes[player->numHeroes] = id;
    ++player->numHeroes;
    gpGame->heroAllocInfo[id] = static_cast<signed char>(iPlayer);
    gpGame->m_heroPoolMap[id][iPlayer] = true;

    playerOwner = static_cast<signed char>(iPlayer);
    mapX = point.x;
    mapY = point.y;
    mapZ = point.z;
    facing = MAP_DIRECTION_EAST;
    if (reset_flags)
        flags &= ~(HERO_FLAG_FLED_TO_TAVERN | HERO_FLAG_IN_BOAT);

    obscure_cell();

    CMCRecruitHero change(id, point, g_netLocalGamePos);
    SendMapChange(&change);
}

// E:\gamedcs\hero.cpp:577
// save's twin, field for field and in the same order. Three SAVE-VERSION
// gates are the only asymmetry, and each is a real format migration:
//   >= 25  the sex byte, the custom-name flag and the name itself;
//   <= 30  only EIGHTEEN equipped slots on the wire, after which the
//          nineteenth - the one Shadow of Death added, and the one
//          hero::canEquipArtifactInEmptySlot refuses in a pre-SoD game - is cleared here
//          by hand. Independent corroboration of that slot's identity;
//   >= 32  the per-class artifact counts.
// Only type_obscuring_object::load's result is checked; every scalar Read
// is unchecked.
VA(0x004d7a20, 0x69F)
DC_ADDRESS(0x0caf98, 0x700)
MAC_ADDRESS(0x0f2ab4, 0xa04)  // linkorder
int hero::load(TAbstractFile* infile, int saveVersion)
{
    if (!type_obscuring_object::load(infile))
        return -1;

    if (saveVersion >= 25) {
        m_sex = static_cast<signed char>(readValue<char>(infile));
        m_hasCustomBiography = readValue<unsigned char>(infile) != 0;
        m_biography = readLengthPrefixedString(infile);
    }

    playerOwner = readValue<char>(infile);
    patrolRadius = readValue<char>(infile);
    moraleBonus = readValue<char>(infile);
    luckBonus = readValue<char>(infile);
    backpack_count = readValue<char>(infile);
    disguiseLevel = static_cast<TSkillMastery>(
        static_cast<signed char>(readValue<char>(infile)));
    flightLevel = static_cast<TSkillMastery>(
        static_cast<signed char>(readValue<char>(infile)));
    waterWalkLevel = static_cast<TSkillMastery>(
        static_cast<signed char>(readValue<char>(infile)));
    dWalkSpellsCast = readValue<char>(infile);
    identifyLevel = static_cast<TSkillMastery>(
        static_cast<signed char>(readValue<char>(infile)));
    id = static_cast<THeroID>(readValue<unsigned char>(infile));
    hero_class = static_cast<THeroClass>(
        static_cast<signed char>(readValue<char>(infile)));
    portrait = readValue<unsigned char>(infile);
    patrolX = readValue<unsigned char>(infile);
    patrolY = readValue<unsigned char>(infile);
    facing = readValue<unsigned char>(infile);
    formation = readValue<unsigned char>(infile);
    iLevelSeed = readValue<unsigned char>(infile);
    lastWisdom = readValue<unsigned char>(infile);

    targetX = readValue<int>(infile);
    targetY = readValue<int>(infile);
    targetZ = readValue<short>(infile);
    last_magic_school_level = readValue<short>(infile);
    maxMobility = readValue<int>(infile);
    currMobility = readValue<int>(infile);
    experience = readValue<int>(infile);
    numSSs = readValue<int>(infile);
    mana = readValue<short>(infile);
    Level = readValue<short>(infile);
    target_distance = readValue<unsigned short>(infile);

    TrainingGroundFlags = readValue<unsigned int>(infile);
    DefenseTowerFlags = readValue<unsigned int>(infile);
    GardenOfRevelationFlags = readValue<unsigned int>(infile);
    MercCampFlags = readValue<unsigned int>(infile);
    PowerSchoolFlags = readValue<unsigned int>(infile);
    TreeOfKnowledgeFlags = readValue<unsigned int>(infile);
    LibraryFlags = readValue<unsigned int>(infile);
    ArenaFlags = readValue<unsigned int>(infile);
    MagicSchoolFlags = readValue<unsigned int>(infile);
    WarSchoolFlags = readValue<unsigned int>(infile);
    UniversityFlags = readValue<unsigned int>(infile);
    Shrine1Flags = readValue<unsigned int>(infile);
    Shrine2Flags = readValue<unsigned int>(infile);
    Shrine3Flags = readValue<unsigned int>(infile);
    flags = readValue<unsigned int>(infile);

    heroArmy.load(infile);

    infile->read(name, sizeof(name));
    infile->read(SSLevel, sizeof(SSLevel));
    infile->read(SSOrder, sizeof(SSOrder));
    infile->read(stats, sizeof(stats));
    infile->read(in_spellbook, sizeof(in_spellbook));
    infile->read(available_spells, sizeof(available_spells));

    if (saveVersion <= 30) {
        infile->read(equipped, 18 * sizeof(type_artifact));
        equipped[EQUIPPED_SLOT_SOD_MISC] = type_artifact();
    } else {
        infile->read(equipped, sizeof(equipped));
    }
    infile->read(backpack, sizeof(backpack));
    if (saveVersion >= 32)
        infile->read(m_artifactSlotCounts, sizeof(m_artifactSlotCounts));

    IsSleeping = readValue<unsigned char>(infile) != 0;

    TownSpecialGrantedMask = readPackedBits<48>(infile);
    return 0;
}

// E:\gamedcs\hero.cpp:914
// The record serialiser. Typed scratch locals carry every scalar into the
// stream, so the write widths are independent of the member widths (the
// byte writes of `sex`, `id`, `heroClass`, `disguiseLevel`, `flightLevel`,
// `waterWalkLevel` and `identifyLevel` truncate four-byte members).

// Only the leading type_obscuring_object::save is checked; every
// hero-level Write ignores its result and the body always returns 0.
// The custom name goes out as its length followed by c_str()'s bytes.
VA(0x004d80c0, 0x526)
DC_ADDRESS(0x0cb698, 0x720)
MAC_ADDRESS(0x0f34b8, 0x974)
int hero::save(TAbstractFile* outfile)
{
    if (!type_obscuring_object::save(outfile))
        return -1;

    writeValue(outfile, static_cast<char>(m_sex));
    writeValue(outfile, static_cast<unsigned char>(m_hasCustomBiography));

    writeValue(outfile, static_cast<unsigned int>(m_biography.length()));
    outfile->write(m_biography.c_str(), m_biography.length());

    writeValue(outfile, static_cast<char>(playerOwner));
    writeValue(outfile, static_cast<char>(patrolRadius));
    writeValue(outfile, static_cast<char>(moraleBonus));
    writeValue(outfile, static_cast<char>(luckBonus));
    writeValue(outfile, static_cast<char>(backpack_count));
    writeValue(outfile, static_cast<char>(disguiseLevel));
    writeValue(outfile, static_cast<char>(flightLevel));
    writeValue(outfile, static_cast<char>(waterWalkLevel));
    writeValue(outfile, static_cast<char>(dWalkSpellsCast));
    writeValue(outfile, static_cast<char>(identifyLevel));
    writeValue(outfile, static_cast<char>(id));
    writeValue(outfile, static_cast<char>(hero_class));
    writeValue(outfile, static_cast<unsigned char>(portrait));
    writeValue(outfile, static_cast<unsigned char>(patrolX));
    writeValue(outfile, static_cast<unsigned char>(patrolY));
    writeValue(outfile, static_cast<unsigned char>(facing));
    writeValue(outfile, static_cast<unsigned char>(formation));
    writeValue(outfile, static_cast<unsigned char>(iLevelSeed));
    writeValue(outfile, static_cast<unsigned char>(lastWisdom));

    writeValue(outfile, static_cast<int>(targetX));
    writeValue(outfile, static_cast<int>(targetY));
    writeValue(outfile, static_cast<short>(targetZ));
    writeValue(outfile, static_cast<short>(last_magic_school_level));
    writeValue(outfile, static_cast<int>(maxMobility));
    writeValue(outfile, static_cast<int>(currMobility));
    writeValue(outfile, static_cast<int>(experience));
    writeValue(outfile, static_cast<int>(numSSs));
    writeValue(outfile, static_cast<short>(mana));
    writeValue(outfile, static_cast<short>(Level));
    writeValue(outfile, target_distance);

    writeValue(outfile, static_cast<unsigned int>(TrainingGroundFlags));
    writeValue(outfile, static_cast<unsigned int>(DefenseTowerFlags));
    writeValue(outfile, static_cast<unsigned int>(GardenOfRevelationFlags));
    writeValue(outfile, static_cast<unsigned int>(MercCampFlags));
    writeValue(outfile, static_cast<unsigned int>(PowerSchoolFlags));
    writeValue(outfile, static_cast<unsigned int>(TreeOfKnowledgeFlags));
    writeValue(outfile, static_cast<unsigned int>(LibraryFlags));
    writeValue(outfile, static_cast<unsigned int>(ArenaFlags));
    writeValue(outfile, static_cast<unsigned int>(MagicSchoolFlags));
    writeValue(outfile, static_cast<unsigned int>(WarSchoolFlags));
    writeValue(outfile, static_cast<unsigned int>(UniversityFlags));
    writeValue(outfile, static_cast<unsigned int>(Shrine1Flags));
    writeValue(outfile, static_cast<unsigned int>(Shrine2Flags));
    writeValue(outfile, static_cast<unsigned int>(Shrine3Flags));
    writeValue(outfile, static_cast<unsigned int>(flags));

    heroArmy.save(outfile);

    outfile->write(name, sizeof(name));
    outfile->write(SSLevel, sizeof(SSLevel));
    outfile->write(SSOrder, sizeof(SSOrder));
    outfile->write(stats, sizeof(stats));
    outfile->write(in_spellbook, sizeof(in_spellbook));
    outfile->write(available_spells, sizeof(available_spells));
    outfile->write(equipped, sizeof(equipped));
    outfile->write(backpack, sizeof(backpack));
    outfile->write(m_artifactSlotCounts, sizeof(m_artifactSlotCounts));

    writeValue(outfile, static_cast<unsigned char>(IsSleeping));

    writePackedBits(outfile, TownSpecialGrantedMask);
    return 0;
}

// E:\gamedcs\hero.cpp:1208
// The base and the four constructed members run in declaration order; the
// body then re-clears the identity band and also writes the two hero-SCREEN
// globals (the window pointer HeroView news up and the selected army slot).

// Identity fields are assigned before coordinates; the artifact fills pass
// eArtifactNone to std::fill_n.
VA(0x004d85f0, 0x12E)
DC_ADDRESS(0x0cbdb8, 0xc8)
MAC_ADDRESS(0x0f3e2c, 0x1b8)  // anchor-bracket
hero::hero()
{
    id = eHeroNone;
    playerOwner = -1;
    mapX = 0;
    mapY = 0;
    hero_class = eClassKnight;
    portrait = 0;
    name[0] = 0;

    std::fill_n(equipped, kNumArtifactSlots + 1, eArtifactNone);
    std::fill_n(m_artifactSlotCounts, sizeof(m_artifactSlotCounts), static_cast<unsigned char>(0));
    std::fill_n(backpack, 64, eArtifactNone);
    TownSpecialGrantedMask.reset();

    g_heroScreenWindow = NULL;
    giHeroScreenSrcIndex = -1;
    IsSleeping = 0;
}

// E:\gamedcs\hero.cpp:1233
// Slot pinned by the two flanking claims (hero::hero 0x4d85f0 above,
// get_equipped_artifacts 0x4d9070 below) and by the body: `movsx edx,
// word [ebp+8]` takes the SHORT index DC's prototype declares, and the
// initialiser writes exactly the modelled layout - -1 into the three
// packed coordinate words, 19 stride-8 equipped slots from +0x12d, 64
// stride-8 backpack slots from +0x1d4, and the two 28-byte
// secondary-skill bands at +0xc9 / +0xe5.

// DC hero.cpp:1260-1262 calls SetPrimarySkill from a signed-short loop.
// Mac keeps counted std::fill_n loops, including per-element construction
// from eArtifactNone for the two artifact arrays. A preconstructed artifact
// changes that lifetime and VC6's stores.
// Mac 0xf40ac/0xf4114/0xf413c loads integer zero values for the byte fills;
// byte-typed fill values instead compile to lbz and omit the signed conversion.
// DC hero.cpp:1237/1238 clear both spell tables here, in initialize's own
// rows with no header inline residue; Mac expands the same two byte-valued
// fill loops. The project-named clearSpells helper is not evidenced for this
// caller, so the fills are direct.
// Failed probes (measured before the body matched): skillCount before
// heroClass and initialSex read directly both lose; int or bool fill values,
// `short i` at the loop, post-increment and assign("") are byte-flat.
VA(0x004d8720, 0x410)
DC_ADDRESS(0x0cbe80, 0x23a)
MAC_ADDRESS(0x0f3fe4, 0x568)  // anchor-bracket + layout
void hero::initialize(short index)
{
    const int& initialSex = akHeroTraits[index].m_sex;

    type_obscuring_object::initialize();
    std::fill_n(in_spellbook, sizeof(in_spellbook),
                static_cast<unsigned char>(0));
    std::fill_n(available_spells, sizeof(available_spells),
                static_cast<unsigned char>(0));

    short i;
    std::fill_n(equipped, kNumArtifactSlots + 1, eArtifactNone);

    std::fill_n(m_artifactSlotCounts, sizeof(m_artifactSlotCounts), 0);
    std::fill_n(backpack, 64, eArtifactNone);
    backpack_count = 0;
    std::fill_n(SSLevel, sizeof(SSLevel), 0);
    std::fill_n(SSOrder, sizeof(SSOrder), 0);

    patrolY = kPatrolNone;
    patrolX = kPatrolNone;
    id = static_cast<THeroID>(index);
    portrait = static_cast<unsigned char>(index);
    m_sex = initialSex;
    TownSpecialGrantedMask.reset();
    playerOwner = -1;
    facing = MAP_DIRECTION_EAST;

    strncpy(name, akHeroTraits[index].m_name, sizeof(name));
    name[sizeof(name) - 1] = 0;
    hero_class = akHeroTraits[index].m_class;
    numSSs = 0;
    for (i = 0; i < kNumPrimarySkills; ++i) {
        SetPrimarySkill(i, akHeroClassTraits[hero_class].m_initialPrimarySkill[i]);
    }

    if (akHeroTraits[index].m_1stSkill != eSecSkillNone) {
        GiveSS(akHeroTraits[index].m_1stSkill,
               akHeroTraits[index].m_1stSkillLevel);
    }
    if (akHeroTraits[index].m_2ndSkill != eSecSkillNone) {
        GiveSS(akHeroTraits[index].m_2ndSkill,
               akHeroTraits[index].m_2ndSkillLevel);
    }
    if (akHeroTraits[index].m_startsWithSpellbook) {
        equipped[eArtifactSlotSpellbook].type = TArtifact(eArtifactSpellbook);
    }
    if (akHeroTraits[index].m_startingSpell != -1)
        AddSpell(akHeroTraits[index].m_startingSpell);

    aggression = static_cast<float>(Random(75, 100)) *
                akHeroClassTraits[hero_class].m_aggression /
                static_cast<float>(Random(100, 125));

    equipped[eArtifactSlotWarMachine4].type = eArtifactCatapult;
    MEMSET(heroArmy.m_armies, eCreatureNone, sizeof(heroArmy.m_armies), i);
    targetY = -1;
    targetX = -1;
    Level = 1;

    mana = static_cast<short>(GetMaxMana());

    maxMobility = 0;
    currMobility = 0;
    flightLevel = eMasteryInvalid;
    waterWalkLevel = eMasteryInvalid;
    disguiseLevel = eMasteryInvalid;
    dWalkSpellsCast = 0;
    identifyLevel = eMasteryInvalid;
    m_hasCustomBiography = 0;
    m_biography = "";
    IsSleeping = 0;
    formation = 2;
    flags = 0;
    TrainingGroundFlags = 0;
    DefenseTowerFlags = 0;
    GardenOfRevelationFlags = 0;
    MercCampFlags = 0;
    PowerSchoolFlags = 0;
    TreeOfKnowledgeFlags = 0;
    LibraryFlags = 0;
    ArenaFlags = 0;
    MagicSchoolFlags = 0;
    WarSchoolFlags = 0;
    UniversityFlags = 0;
    Shrine1Flags = 0;
    Shrine2Flags = 0;
    Shrine3Flags = 0;
    moraleBonus = 0;
    luckBonus = 0;
}

// Three Complete-only hero members sit between initialize and
// belongs_to_human; the Dreamcast build cannot name them, so the names below
// are ordinal placeholders.

// Copies one map/scenario setup record into the hero; its single caller
// walks the 156 records.

// Original: initialize_hero; game.cpp:9912
// Complete moved map-hero setup from the game.cpp free function into this
// hero member. The expanded HeroExtra adds primary skills, spells, custom
// name and sex; fixed DC campaign-trait carryover is handled by Complete's
// campaign owner. DC records one function-scope long i. The start-level
// campaign test is SCampaign::isCurrentScenario.
VA(0x004d8b30, 0x434)
DC_ADDRESS(0x0b6c84, 0x57e)
MAC_ADDRESS(0x0f454c, 0x528)  // Complete member interface, ret 4
void hero::initialize(const HeroExtra* setup)
{
    long i;
    m_order = setup->m_objRef;
    mapX = setup->location.x;
    mapY = setup->location.y;
    mapZ = setup->location.z;
    playerOwner = setup->Owner;
    id = static_cast<THeroID>(setup->id);
    hero_class = akHeroTraits[setup->id].m_class;

    patrolRadius = setup->PatrolRadius;
    if (setup->PatrolRadius >= 0) {
        patrolX = mapX;
        patrolY = mapY;
    } else {
        patrolY = kPatrolNone;
        patrolX = kPatrolNone;
    }

    if (setup->bCustomName) {
        strncpy(name, setup->Name, sizeof(name));
        name[sizeof(name) - 1] = 0;
    }
    if (setup->bCustomPortraitNumber)
        portrait = setup->PortraitNumber;

    if (setup->m_customPrimarySkills) {
        for (i = 0; i < kNumPrimarySkills; i++)
            SetPrimarySkill(i, setup->m_primarySkills[i]);
    }

    if (setup->bCustomSecondarySkills) {
        std::fill_n(SSLevel, sizeof(SSLevel), 0);
        std::fill_n(SSOrder, sizeof(SSOrder), 0);
        numSSs = 0;
        for (i = 0; i < setup->NumSecondarySkills; i++)
            GiveSS(setup->secondarySkill[i], setup->secondarySkillLevel[i]);
    }

    if (setup->bCustomArmies) {
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            heroArmy.numTroops[i] = setup->numTroops[i];
            if (heroArmy.numTroops[i] > 0)
                heroArmy.m_armies[i] = setup->armies[i];
            else
                heroArmy.m_armies[i] = eCreatureNone;
        }
    }

    if (setup->m_customSpells) {
        clearSpells();
        for (i = 0; i < kNumSpells; i++) {
            if (setup->m_spells.test(i))
                AddSpell(i);
        }
    }

    if (setup->bCustomArtifacts) {
        for (i = 0; i < kNumArtifactSlots + 1; i++) {
            if (equipped[i].type != eArtifactNone)
                remove_artifact(i);
        }
        for (i = 0; i < kNumArtifactSlots + 1; i++) {
            if (setup->artifacts[i].type != eArtifactNone)
                equip_artifact(setup->artifacts[i], i);
        }
        std::fill_n(backpack, 64, eArtifactNone);
        for (i = 0; i < sizeof(setup->backpack) / sizeof(setup->backpack[0]); i++) {
            if (setup->backpack[i].type != eArtifactNone)
                add_to_backpack(setup->backpack[i], -1);
        }
    }

    if (setup->m_sex != -1)
        m_sex = setup->m_sex;

    if (setup->m_hasCustomBiography) {
        m_hasCustomBiography = 1;
        m_biography = setup->m_biography;
    }

    if (setup->m_customExperience) {
        experience = 0;
        int amount = setup->Experience;
        // The one campaign that starts its hero at a level derived from
        // another scenario's hero.
        if (gbInCampaign
            && gpGame->sCampaign.isCurrentScenario(g_startLevelCampaign,
                                                    g_startLevelScenario)) {
            int level = gpGame->GetHero(g_startLevelHeroId)->Level
                       + g_startLevelBonus;
            amount = GetExperience(level);
        }
        GiveExperience(amount, 1, false);
        CheckLevel();
    }

    mana = static_cast<short>(GetMaxMana());
    maxMobility = currMobility = GetMobility();
}

// Returns the campaign override (hero id 0x1b under scenario 0xf) or
// akHeroClassTraits[hero_class].m_name.
VA(0x004d8f70, 0x3E)
MAC_ADDRESS(0x0f4a74, 0x84)
const char* hero::getClassName()
{
    if (id == eHeroGem && gbInCampaign &&
        gpGame->sCampaign.iCurrentCampaign == CAMPAIGN_GEM)
        return g_generalText->GetText(GENERAL_TEXT_SORCERESS_CLASS_NAME);
    return akHeroClassTraits[hero_class].m_name;
}

// The custom name when its flag is set; otherwise the shared name table
// entry, but only while the live name still equals the akHeroTraits default.
// Mac 0xf4b70/0xf4ba4 rematerializes `addi r3,r31,0x23` for the return, so
// strcmp and the return read name directly with no name/default locals;
// this body stays exact and WindowHandler's expansion then keeps retail's
// separate strcmp cursor copy (97.85 -> 98.32%).
VA(0x004d8fb0, 0xA0)
MAC_ADDRESS(0x0f4af8, 0xc8)
const char* hero::getBiography()
{
    if (m_hasCustomBiography)
        return m_biography.c_str();

    if (gbInCampaign &&
        gpGame->sCampaign.iCurrentCampaign != CAMPAIGN_CUSTOM &&
        g_currentHero->portrait == CUSTOM_NAME_CAMPAIGN_PORTRAIT)
        return gHeroBio[156];

    if (strcmp(name, akHeroTraits[id].m_name) == 0)
        return gHeroBio[id];
    return name;
}

VA(0x004d9050, 0x20)
DC_ADDRESS(0x0cc0bc, 0x26)
MAC_ADDRESS(0x0f4bc0, 0x5c)
bool hero::belongs_to_human() const
{
    if (playerOwner < 0)
        return 0;
    return gpGame->IsHuman(playerOwner) != 0;
}

// DC public ?get_equipped_artifacts@hero@@QBAJ_N@Z proves bool
// countWarMachines.
VA(0x004d9070, 0x45)
DC_ADDRESS(0x0cc0e4, 0x52)
MAC_ADDRESS(0x0f4c1c, 0x68)
long hero::get_equipped_artifacts(bool countWarMachines) const
{
    long count = 0;
    for (int slot = 0; slot < kNumArtifactSlots + 1; slot++) {
        int artifactId = equipped[slot].type;
        if (artifactId != -1 && artifactId != eArtifactSpellbook && !countWarMachines &&
            artifactId != eArtifactCatapult && artifactId != eArtifactBallista &&
            artifactId != eArtifactAmmoCart && artifactId != eArtifactFirstAidTent)
            count++;
    }
    return count;
}

// DC public ?get_number_in_backpack@hero@@QBAJ_N@Z proves bool.
VA(0x004d90c0, 0x4A)
DC_ADDRESS(0x0cc138, 0x78)
MAC_ADDRESS(0x0f4c84, 0x6c)
long hero::get_number_in_backpack(bool countWarMachines) const
{
    long count = 0;
    if (countWarMachines)
        return backpack_count;
    for (int slot = 0; slot < HERO_BACKPACK_CAPACITY; slot++) {
        int artifactId = backpack[slot].type;
        if (artifactId != -1 && artifactId != eArtifactCatapult && artifactId != eArtifactBallista &&
            artifactId != eArtifactAmmoCart && artifactId != eArtifactFirstAidTent)
            count++;
    }
    return count;
}

VA(0x004d9110, 0x4C)
DC_ADDRESS(0x0cc1b0, 0x38)
MAC_ADDRESS(0x0f4cf0, 0x50)
hero_seqid hero::GetStandSequence()
{
    switch (facing) {
    case MAP_DIRECTION_NORTH:
        return hs_stand_n;
    case MAP_DIRECTION_NORTHEAST:
    case MAP_DIRECTION_NORTHWEST:
        return hs_stand_ne;
    case MAP_DIRECTION_SOUTHEAST:
    case MAP_DIRECTION_SOUTHWEST:
        return hs_stand_se;
    case MAP_DIRECTION_SOUTH:
        return hs_stand_s;
    }
    return hs_stand_e;
}

VA(0x004d9160, 0x4C)
DC_ADDRESS(0x0cc1e8, 0x38)
MAC_ADDRESS(0x0f4d40, 0x54)
hero_seqid boat::GetStandSequence()
{
    switch (facing) {
    case MAP_DIRECTION_NORTH:
        return hs_stand_n;
    case MAP_DIRECTION_NORTHEAST:
    case MAP_DIRECTION_NORTHWEST:
        return hs_stand_ne;
    case MAP_DIRECTION_SOUTHEAST:
    case MAP_DIRECTION_SOUTHWEST:
        return hs_stand_se;
    case MAP_DIRECTION_SOUTH:
        return hs_stand_s;
    }
    return hs_stand_e;
}

VA(0x004d91b0, 0x3F)
DC_ADDRESS(0x0cc220, 0x4a)
MAC_ADDRESS(0x0f4d94, 0x68)
unsigned char hero::HasArtifact(int whichArtifact) const
{
    for (int slot = 0; slot < kNumArtifactSlots + 1; slot++) {
        if (equipped[slot].type == whichArtifact)
            return 1;
    }
    for (int pack = 0; pack < HERO_BACKPACK_CAPACITY; pack++) {
        if (backpack[pack].type == whichArtifact)
            return 1;
    }
    return 0;
}

VA(0x004d91f0, 0x70)
DC_ADDRESS(0x0cc26c, 0x3c)
MAC_ADDRESS(0x0f4dfc, 0xc4)
unsigned char hero::IsWieldingArtifact(int whichArtifact) const
{
    if (whichArtifact == eArtifactSpellbook) {
        return get_artifact(eArtifactSlotSpellbook).type == eArtifactSpellbook;
    } else {
        for (int slot = 0; slot < kNumArtifactSlots + 1; slot++) {
            if (get_artifact(TArtifactSlot(slot)).type == whichArtifact)
                return 1;
        }
    }
    return akArtifactTraits[whichArtifact].m_targetCombo != -1
        && IsWieldingArtifact(g_combinationArtifacts[
               akArtifactTraits[whichArtifact].m_targetCombo].m_artifactId);
}

// E:\gamedcs\hero.cpp:1466
// DC's switch and the Mac body leave artifact unset in the default arm.
VA(0x004d9260, 0x68)
DC_ADDRESS(0x0cc2a8, 0x56)
MAC_ADDRESS(0x0f4ec0, 0x8c)  // dc-bracket forced
void hero::DestroySiegeWeaponArtifact(int creature_type)
{
    int artifact;
    switch (creature_type) {
    case eCreatureCatapult:
        return;
    case eCreatureBallista:
        artifact = eArtifactBallista;
        break;
    case eCreatureFirstAidTent:
        artifact = eArtifactFirstAidTent;
        break;
    case eCreatureAmmoCart:
        artifact = eArtifactAmmoCart;
        break;
    default:
        break;
    }
    // Nineteen equipped slots, one more than the DC build's eighteen.
    for (int slot = 0; slot < kNumArtifactSlots + 1; slot++) {
        if (equipped[slot].type == artifact) {
            remove_artifact(slot);
            return;
        }
    }
}

VA(0x004d92d0, 0x59)
DC_ADDRESS(0x0cc300, 0x48)
MAC_ADDRESS(0x0f4f4c, 0xa0)
void hero::UseSpell(int cost)
{
    int remainingMana = max(mana - cost, 0);
    mana = remainingMana;
    if (gpAdvManager->status == baseManager::STATUS_ACTIVE &&
        g_currentPlayer->IsLocalHuman())
        gpAdvManager->advWindow->UpdateHeroLocator(-1, true, true);
}

VA(0x004d9330, 0x1A)
DC_ADDRESS(0x0cc348, 0x18)
MAC_ADDRESS(0x0f4fec, 0x1c)
void hero::AddSpell(int whichSpell)
{
    in_spellbook[whichSpell] = 1;
    available_spells[whichSpell] = 1;
}

// E:\gamedcs\hero.cpp:1527
// DC mark_spells is the ordinary global school helper called by the Tome
// arms of UpdateSpellList; Complete collects each school's grants in a
// returned bitset.
DC_ADDRESS(0x0cc360, 0x2c)
MAC_ADDRESS(0x0f5008, 0xb4)
std::bitset<kNumSpells> mark_spells(TSpellSchool school)
{
    std::bitset<kNumSpells> granted;
    for (int spell = 0; spell < kNumSpells; spell++) {
        if ((akSpellTraits[spell].m_schoolBits & school) != 0)
            granted[spell] = true;
    }
    return granted;
}

// Eight real cases; every other id in 0x56..0x87 falls to the bare epilogue.

// The four Tome arms build a separate bitset and copy-assign it into the
// result; the level arm and the four literal arms write the result in
// place. All four Tome arms are written identically.

VA(0x004d9350, 0x272)
MAC_ADDRESS(0x0f50bc, 0x214)  // retail artifact-id dispatch + bitset return, retail-only
std::bitset<kNumSpells> markArtifactSpells(int artifactId)
{
    std::bitset<kNumSpells> result;
    switch (artifactId) {
    case eArtifactTomeOfAirMagic:
        result = mark_spells(eSchoolAir);
        break;
    case eArtifactTomeOfFireMagic:
        result = mark_spells(eSchoolFire);
        break;
    case eArtifactTomeOfWaterMagic:
        result = mark_spells(eSchoolWater);
        break;
    case eArtifactTomeOfEarthMagic:
        result = mark_spells(eSchoolEarth);
        break;
    case eArtifactSpellbindersHat: {
        for (int spell = 0; spell < kNumSpells; spell++) {
            if (akSpellTraits[spell].m_level == g_fifthLevelSpell)
                result[spell] = true;
        }
        break;
    }
    case eArtifactArmageddonsBlade:
        result[eSpellArmageddon] = true;
        break;
    case eArtifactSeaCaptainsHat:
        result[eSpellSummonBoat] = true;
        result[eSpellScuttleBoat] = true;
        break;
    case eArtifactTitansThunder:
        result[eSpellTitansLightningBolt] = true;
        break;
    }
    if (artifactId != eArtifactTitansThunder)
        result[eSpellTitansLightningBolt] = false;
    return result;
}

VA(0x004d95d0, 0x212)
DC_ADDRESS(0x0cc38c, 0x10e)
MAC_ADDRESS(0x0f52d0, 0x298)
void hero::update_spell_list()
{
    std::copy(in_spellbook, in_spellbook + kNumSpells, available_spells);

    for (int slot = 0; slot < kNumArtifactSlots + 1; ++slot) {
        type_artifact current = equipped[slot];
        int artifactId = current.type;
        long extra = current.spell;
        if (artifactId != eArtifactNone) {
            if (artifactId == eArtifactSpellScroll) {
                available_spells[extra] = 1;
            } else {
                if (akArtifactTraits[artifactId].m_givesSpells) {
                    std::bitset<kNumSpells> granted = markArtifactSpells(artifactId);
                    std::transform(available_spells,
                                   available_spells + kNumSpells,
                                   bitset_iterator<kNumSpells>(granted, 0),
                                   available_spells, std::logical_or<bool>());
                }
                int comboType = akArtifactTraits[artifactId].m_comboType;
                if (comboType != -1) {
                    const std::bitset<kNumArtifacts>& components =
                        g_combinationArtifacts[comboType].m_components;
                    for (int component = 0; component < kNumArtifacts; component++) {
                        if (components.test(component) &&
                            akArtifactTraits[component].m_givesSpells) {
                            std::bitset<kNumSpells> granted = markArtifactSpells(component);
                            std::transform(available_spells,
                                           available_spells + kNumSpells,
                                           bitset_iterator<kNumSpells>(granted, 0),
                                           available_spells,
                                           std::logical_or<bool>());
                        }
                    }
                }
            }
        }
    }
}

// Original: THeroScreenWindow::HeroMessageUpdate; hero.cpp:1594
DC_ADDRESS(0x0cc49c, 0x44)
MAC_ADDRESS(0x0f5568, 0xb4)
void THeroScreenWindow::HeroMessageUpdate(char* cText)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    // Complete adds one equipped-artifact widget; the status ids move by one.
    msg.codeY = STATUS_BAR_ID;
    msg.m_extraText = cText;
    BroadcastMessage(msg);
    DrawWindow(true, STATUS_BAR_BORDER_ID, STATUS_BAR_ID);
}

// Original: hero::HeroScreenUpdate; hero.cpp:1606
DC_ADDRESS(0x0cc4e0, 0x60)
MAC_ADDRESS(0x0f561c, 0x9c)
void hero::HeroScreenUpdate()
{
    // DC1607 constructs this message before UpdateArmies at1609, although
    // the following sends use the integer-payload overload.
    message msg;
    msg.id = MESSAGE_WIDGET;
    UpdateArmies();
    if (giHeroScreenSrcIndex == THeroScreenWindow::HERO_SCREEN_NO_ARMY_SLOT) {
        gpWindowManager->BroadcastMessage(
            MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
            THeroScreenWindow::SPLIT_ID,
            widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
    } else {
        gpWindowManager->BroadcastMessage(
            MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
            THeroScreenWindow::SPLIT_ID,
            widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
    }
    g_heroScreenWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                  heroWindow::MAX_WIDGET_ID);
}

// E:\gamedcs\hero.cpp:1632
// Dreamcast's UpdateArmies source shape: one message local, a seven-army-slot
// loop, and the same empty/populated/selected widget branches. Seven army
// slots, widget ids 0x44..0x4a, each with an icon at id-14, a count text at
// id-7 and the slot itself.

// The selected-widget ID is named, and DC's codeX/codeY/extra assignment
// order is kept.
VA(0x004d97f0, 0x1A0)
DC_ADDRESS(0x0cc540, 0x1c8)
MAC_ADDRESS(0x0f56b8, 0x240)  // source-shape + retail body
void hero::UpdateArmies()
{
    message msg;
    msg.id = MESSAGE_WIDGET;

    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (heroArmy.m_armies[slot] == eCreatureNone) {
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.codeY = slot + 0x36;
            msg.extra = widget::WIDGET_DRAWN;
            g_heroScreenWindow->BroadcastMessage(msg);
            msg.codeY = slot + 0x3d;
            g_heroScreenWindow->BroadcastMessage(msg);
            if (g_heroScreenArmyStripLive)
                msg.codeX = widget::WIDGET_SET_STATUS;
            msg.codeY = slot + 0x44;
            g_heroScreenWindow->BroadcastMessage(msg);
            continue;
        }

        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = slot + 0x36;
        msg.extra = heroArmy.m_armies[slot] + 2;
        g_heroScreenWindow->BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        g_heroScreenWindow->BroadcastMessage(msg);

        sprintf(gText, "%d", heroArmy.numTroops[slot]);
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = slot + 0x3d;
        msg.m_extraText = gText;
        g_heroScreenWindow->BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        g_heroScreenWindow->BroadcastMessage(msg);

        int widgetId = slot + 0x44;
        if (giHeroScreenSrcIndex == slot) {
            if (g_heroScreenArmyStripLive)
                g_heroScreenWindow->WidgetClearStatus(widgetId,
                                                      widget::WIDGET_DRAWN);
            else
                g_heroScreenWindow->WidgetSetStatus(widgetId,
                                                    widget::WIDGET_DRAWN);
        } else if (g_heroScreenArmyStripLive && giHeroScreenSrcIndex >= 0 &&
                   heroArmy.m_armies[slot] == heroArmy.m_armies[giHeroScreenSrcIndex]) {
            g_heroScreenWindow->WidgetSetStatus(widgetId,
                                                widget::WIDGET_DRAWN);
        } else {
            g_heroScreenWindow->WidgetClearStatus(widgetId,
                                                  widget::WIDGET_DRAWN);
        }
    }
}

// Reads both arguments and passes gStatDesc plus the quick/normal dialog
// type to NormalDialog, as DC does.
// E:\gamedcs\hero.cpp:1709
VA(0x004d9990, 0x65)
DC_ADDRESS(0x0cc708, 0x54)
MAC_ADDRESS(0x0f58f8, 0xd0)  // stat-dialog semantics and two-argument ABI
void hero::ViewStat(int whichStat, int isQuickView)
{
    unsigned short statValue = GetPrimarySkill(whichStat);
    NormalDialog(gStatDesc[whichStat],
                 isQuickView ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                             : hero::PRIMARY_STAT_DIALOG_TYPE,
                 -1, PRIMARY_STAT_DIALOG_Y,
                 whichStat + PRIMARY_STAT_RESOURCE_FIRST,
                 statValue | PRIMARY_STAT_RESOURCE_QUANTITY,
                 -1, 0, -1, 0, -1, 0);
}

// the same dialog-type pair ViewStat uses (4 quick, 1 normal),
VA(0x004d9a00, 0x128)
DC_ADDRESS(0x0cc75c, 0xa2)
MAC_ADDRESS(0x0f59c8, 0x124)
void hero::ViewArtifact(const type_artifact& artifact, int isQuickView)
{
    if (artifact.type == eArtifactSpellScroll) {
        NormalDialog(artifact.get_description().c_str(),
                     isQuickView ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                 : hero::PRIMARY_STAT_DIALOG_TYPE,
                     -1, PRIMARY_STAT_DIALOG_Y, RES_SPELL, artifact.spell,
                     -1, 0, -1, 0, -1, 0);
    } else {
        NormalDialog(artifact.get_description().c_str(),
                     isQuickView ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                 : hero::PRIMARY_STAT_DIALOG_TYPE,
                     -1, PRIMARY_STAT_DIALOG_Y, -1, 0, -1, 0, -1, 0,
                     -1, 0);
    }
}

VA(0x004d9b30, 0x18D)
MAC_ADDRESS(0x0f5aec, 0x104)  // combination-artifact caller + settled retail ABI
int hero::showDisassembleArtifactDialog(int artifact)
{
    // Complete's combination prompt receives an integer id; its record constructor retains the older DC TArtifact API.
    type_artifact record(static_cast<TArtifact>(artifact) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */);
    std::string text = record.get_description();
    text += "\n\n";
    text += g_generalText->GetText(GENERAL_TEXT_COMBINATION_ARTIFACT_DISASSEMBLY_PROMPT);
    NormalDialog(text.c_str(), NORMAL_DIALOG_YESNO, -1, PRIMARY_STAT_DIALOG_Y,
                 -1, 0, -1, 0, -1, 0, -1, 0);
    return gpWindowManager->dialogReturn;
}

// Complete-only: the ASSEMBLE partner of showDisassembleArtifactDialog. It
// reads the component's targetCombo, describes the ASSEMBLED artifact, and
// asks general text 733 - the same prompt
// hero::offerCombinationArtifactAssembly uses - with the assembled
// artifact's name formatted in and its icon shown beside the question. The
// record describes the COMPONENT, not the assembled artifact.
VA(0x004d9cc0, 0x200)
MAC_ADDRESS(0x0f5bf0, 0x14c)  // retail body + settled arity
int hero::showAssembleArtifactDialog(int artifact)
{
    int assembled =
        g_combinationArtifacts[akArtifactTraits[artifact].m_targetCombo]
            .m_artifactId;
    // Complete's prompt ID crosses the canonical DC-typed record boundary.
    std::string text =
        type_artifact(static_cast<TArtifact>(artifact) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */)
            .get_description();
    text += "\n\n";
    text += format_string((*g_generalText)[GENERAL_TEXT_COMBINATION_ARTIFACT_ASSEMBLY_PROMPT_FORMAT],
                          akArtifactTraits[assembled].m_name);
    NormalDialog(text.c_str(), NORMAL_DIALOG_YESNO, -1, PRIMARY_STAT_DIALOG_Y,
                 RES_ARTIFACT, assembled, -1, 0, -1, 0, -1, 0);
    return gpWindowManager->dialogReturn;
}

// Dreamcast hero.cpp:1737 constructs CMCDeadHero with get_location.
// Complete releases the visited town slot before broadcasting death; the
// older Dreamcast source does those operations in reverse order.
VA(0x004d9ec0, 0x4D3)
DC_ADDRESS(0x0cc800, 0x380)
MAC_ADDRESS(0x0f5d3c, 0x554)
void hero::Deallocate(bool bGameLoaded, bool remote_move)
{
    unsigned char freedTownVisitor = 0;
    int townId = gpGame->GetTownId(mapX, mapY, mapZ);
    if (townId >= 0) {
        town* visited = gpGame->GetTown(townId);
        if (visited->garrisonHero == id) {
            visited->garrisonHero = -1;
            freedTownVisitor = 1;
        }
    }

    if (bGameLoaded && !remote_move) {
        CMCDeadHero change(id, get_location());
        SendMapChange(&change);
        gpGame->record_hide_hero(this, -1, freedTownVisitor);
    }

    int oldOwner = playerOwner;
    playerData* player = &gpGame->player[oldOwner];
    if (bGameLoaded) {
        gpAdvManager->MobilizeCurrHero(0, false, true);
        gpAdvManager->HideRoute(0, 0, 0);
    }

    if (flags & HERO_FLAG_IN_BOAT) {
        gpGame->GetHeroBoat(id, true)->allocated = 0;
        flags &= ~HERO_FLAG_IN_BOAT;
    }

    type_obscuring_object::restore_cell();

    if (!gbSurrenderWin) {
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++)
            heroArmy.Dismiss(slot);
    }

    int pos = player->FindHero(id);
    if (pos >= 0) {
        for (int i = pos; i < player->numHeroes - 1; i++)
            player->heroes[i] = player->heroes[i + 1];
        player->heroes[player->numHeroes - 1] = eHeroNone;
        player->numHeroes--;
    }
    if (player->m_currHeroId == id) {
        player->m_currHeroId = -1;
        if (g_netLocalGamePos == playerOwner)
            gpAdvManager->cursorVisible = 0;
        if (oldOwner == g_netLocalGamePos)
            gpAdvManager->bCurHeroMobile = 0;
    }
    gpAdvManager->advWindow->UpdateHeroLocators(0, true, true);
    gpGame->heroAllocInfo[id] = -1;

    if (gbRetreatWin || gbSurrenderWin) {
        int slot = Random(0, 1);
        int other = gpGame->player[playerOwner].recruits[slot];
        if (other != -1) {
            if (gpGame->heroPool[other].flags & HERO_FLAG_FLED_TO_TAVERN) {
                slot = 1 - slot;
                other = gpGame->player[playerOwner].recruits[slot];
            }
            if (other != -1 && gpGame->heroAllocInfo[other] == HERO_AVAILABILITY_TAVERN_POOL)
                gpGame->heroAllocInfo[other] = -1;
        }
        gpGame->player[playerOwner].recruits[slot] = id;
        gpGame->heroAllocInfo[id] = HERO_AVAILABILITY_TAVERN_POOL;
        flags |= HERO_FLAG_FLED_TO_TAVERN;
    }

    if (gbInCampaign) {
        switch (gpGame->sCampaign.iCurrentCampaign) {
        case CAMPAIGN_BLOOD:
            if (portrait == DEALLOCATE_KEPT_PORTRAIT)
                gpGame->heroAllocInfo[id] = HERO_AVAILABILITY_TAVERN_POOL;
            break;
        case CAMPAIGN_FIRE:
            if (id == eHeroLordHaartLich)
                gpGame->heroAllocInfo[eHeroLordHaartLich] =
                    HERO_AVAILABILITY_TAVERN_POOL;
            break;
        }
    }

    playerOwner = -1;
    targetY = -1;
    targetX = -1;
    if (!(flags & HERO_FLAG_FLED_TO_TAVERN)) {
        mana = static_cast<short>(GetMaxMana());
        maxMobility = currMobility = GetMobility();
    }

    if (!gbSurrenderWin)
        gpGame->SetRandomHeroArmies(id, 0, true);
}

VA(0x004da3a0, 0x76)
DC_ADDRESS(0x0ccb80, 0xe8)
MAC_ADDRESS(0x0f6290, 0xb8)
int hero::GetExperience(int iLevel)
{
    if (iLevel <= 12)
        return g_experienceForLevel[iLevel - 1];
    int increment = static_cast<int>(
        (g_experienceForLevel[11] - g_experienceForLevel[10]) * 1.2);
    int total = g_experienceForLevel[11] + increment;
    for (int i = 13; i < iLevel; i++) {
        increment *= 1.2;
        total += increment;
    }
    return total;
}

VA(0x004da420, 0xE4)
DC_ADDRESS(0x0ccc68, 0x22)
MAC_ADDRESS(0x0f6348, 0x48)
int hero::GetExperienceIncrement(int level)
{
    return GetExperience(level + 1) - GetExperience(level);
}

// E:\gamedcs\hero.cpp:1862
// No retail row: inlined in hero::GiveExperience. Same table and 1.2
// extrapolation as GetExperience above, walked forwards instead of indexed;
// Classic Mac and Dreamcast retain a callable GetLevel body.
DC_ADDRESS(0x0ccc8c, 0x110)
MAC_ADDRESS(0x0f6390, 0xd0)
int hero::GetLevel(int iExperience)
{
    int heroLevel;
    for (heroLevel = 1; heroLevel <= 12; heroLevel++) {
        if (iExperience < g_experienceForLevel[heroLevel - 1])
            return heroLevel - 1;
    }
    int total = g_experienceForLevel[11];
    int increment =
        static_cast<int>((total - g_experienceForLevel[10]) * 1.2);
    total += increment;
    for (heroLevel = 13; iExperience >= total; heroLevel++) {
        increment = static_cast<int>(increment * 1.2);
        total += increment;
    }
    return heroLevel - 1;
}

VA(0x004da510, 0x1F1)
DC_ADDRESS(0x0ccd9c, 0x1ca)
MAC_ADDRESS(0x0f6460, 0x220)
void hero::ApplyBattleWinTemps()
{
    moraleBonus = luckBonus = 0;
    if (flags & HERO_FLAG_VISITED_MERMAID)
        flags -= HERO_FLAG_VISITED_MERMAID;
    if (flags & HERO_FLAG_EMPTY_SEPULCHER)
        flags -= HERO_FLAG_EMPTY_SEPULCHER;
    if (flags & HERO_FLAG_EMPTY_SHIPWRECK)
        flags -= HERO_FLAG_EMPTY_SHIPWRECK;
    if (flags & HERO_FLAG_VISITED_BUOY)
        flags -= HERO_FLAG_VISITED_BUOY;
    if (flags & HERO_FLAG_VISITED_OASIS)
        flags -= HERO_FLAG_VISITED_OASIS;
    if (flags & HERO_FLAG_VISITED_TEMPLE)
        flags -= HERO_FLAG_VISITED_TEMPLE;
    if (flags & HERO_FLAG_TEMPLE_SUNDAY)
        flags -= HERO_FLAG_TEMPLE_SUNDAY;
    if (flags & HERO_FLAG_VISITED_CLOVER_FIELD)
        flags -= HERO_FLAG_VISITED_CLOVER_FIELD;
    if (flags & HERO_FLAG_IDOL_LUCK)
        flags -= HERO_FLAG_IDOL_LUCK;
    if (flags & HERO_FLAG_IDOL_MORALE)
        flags -= HERO_FLAG_IDOL_MORALE;
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_MINUS_1)
        flags -= HERO_FLAG_FOUNTAIN_LUCK_MINUS_1;
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_PLUS_1)
        flags -= HERO_FLAG_FOUNTAIN_LUCK_PLUS_1;
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_PLUS_2)
        flags -= HERO_FLAG_FOUNTAIN_LUCK_PLUS_2;
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_PLUS_3)
        flags -= HERO_FLAG_FOUNTAIN_LUCK_PLUS_3;
    if (flags & HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH)
        flags -= HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH;
    if (flags & HERO_FLAG_VISITED_WATERING_HOLE)
        flags -= HERO_FLAG_VISITED_WATERING_HOLE;
    if (flags & HERO_FLAG_EMPTY_DERELICT_SHIP)
        flags -= HERO_FLAG_EMPTY_DERELICT_SHIP;
    if (flags & HERO_FLAG_VISITED_SIRENS)
        flags -= HERO_FLAG_VISITED_SIRENS;
    if (flags & HERO_FLAG_EMPTY_PYRAMID)
        flags -= HERO_FLAG_EMPTY_PYRAMID;
    if (flags & HERO_FLAG_VISITED_FAERIE_RING)
        flags -= HERO_FLAG_VISITED_FAERIE_RING;
    if (flags & HERO_FLAG_VISITED_RALLY_FLAG)
        flags -= HERO_FLAG_VISITED_RALLY_FLAG;
    if (flags & HERO_FLAG_VISITED_WARRIOR_TOMB)
        flags -= HERO_FLAG_VISITED_WARRIOR_TOMB;
}

VA(0x004da710, 0x5)
DC_ADDRESS(0x0ccf68, 0x10)
MAC_ADDRESS(0x0f6680, 0x20)
void hero::ApplyBattleLossTemps()
{
    ApplyBattleWinTemps();
}

TSecondarySkill AI_choose_secondary_skill(const hero* our_hero,
                                          TSecondarySkill first,
                                          TSecondarySkill second,
                                          unsigned char complex_choice);

// get_skill_award is defined further down (0x4dad00): retail emits this
// caller FIRST, so the helper needs a declaration here. Being only
// declared is also what keeps /Ob2 from expanding it - retail calls it
// four times.
static TSecondarySkill get_skill_award(const hero* current_hero,
                                       TSkillMastery min_level,
                                       TSkillMastery max_level,
                                       TSecondarySkill excluded);

// Mac retains the isLevelUpCampaignOverride member and calls it from both
// level-up selection paths; its original source spelling is unknown.
MAC_ADDRESS(0x0f66a0, 0x50)
bool hero::isLevelUpCampaignOverride() const
{
    if (!gbInCampaign)
        return false;
    if (gpGame->sCampaign.iCurrentCampaign != CAMPAIGN_YOG)
        return false;
    return id == eHeroSolmyr;
}

// E:\gamedcs\hero.cpp:2147
// The level-up loop. Three TLevelUpWindow locals live in three mutually
// exclusive arms; getLevel is inlined at the top and get_skill_award stays a
// call. The magic-school test on skills[0] really is made twice - once
// before skills[1] is drawn and again inside the two-entry loop. The inner
// braces in the third arm matter: that window's destructor runs before the
// dialogReturn chain, where the second arm's GiveSS runs inside its window's
// lifetime. The primary-skill roll reseeds from the level and iLevelSeed.
VA(0x004da720, 0x5DD)
DC_ADDRESS(0x0cd17c, 0x510)
MAC_ADDRESS(0x0f6ac0, 0x664)  // anchor-callgraph + arity
void hero::CheckLevel()
{
    int newLevel = GetLevel(experience);
    if (Level != newLevel) {
        while (Level < newLevel) {
            Level = Level + 1;
            sprintf(gText,
                    (*g_generalText)[GENERAL_TEXT_LEVEL_UP_TITLE_FORMAT],
                    name);
            SRand(static_cast<unsigned>(Level) * 214013
                  + iLevelSeed * 156823 + 154079);

            // DC names SRandom here.
            int roll = SRandom(1, 100);
            int stat = 0;
            const signed char* chances;
            if (Level <= LEVEL_UP_LOW_LEVEL_LAST)
                chances = akHeroClassTraits[hero_class].m_gainPrimarySkillChance;
            else
                chances = akHeroClassTraits[hero_class].m_gainPrimarySkillChance10P;
            if (isLevelUpCampaignOverride()) {
                if (Level <= LEVEL_UP_LOW_LEVEL_LAST)
                    chances = akHeroClassTraits[eClassBarbarian]
                                  .m_gainPrimarySkillChance;
                else
                    chances = akHeroClassTraits[eClassBarbarian]
                                  .m_gainPrimarySkillChance10P;
                roll = chances[0] + chances[1];
                roll = SRandom(1, roll);
            }
            while (roll > chances[stat]) {
                roll -= chances[stat];
                stat++;
            }

            AdjustPrimarySkill(stat, 1);
            char text[200];
            sprintf(text, "\n%s +1", gStatNames[stat]);
            strcat(gText, text);

            TSecondarySkill skills[LEVEL_UP_SKILL_CHOICES];
            skills[0] = get_skill_award(this, eMasteryBasic, eMasteryExpert,
                                        eSecSkillNone);
            if (skills[0] == eSecSkillNone)
                skills[0] = get_skill_award(this, eMasteryNone,
                                            eMasteryExpert, eSecSkillNone);
            if (skills[0] == eSecSkillSchoolOfFireMagic ||
                skills[0] == eSecSkillSchoolOfAirMagic ||
                skills[0] == eSecSkillSchoolOfWaterMagic ||
                skills[0] == eSecSkillSchoolOfEarthMagic)
                last_magic_school_level = Level;

            skills[1] = get_skill_award(this, eMasteryNone, eMasteryBasic,
                                        skills[0]);
            if (skills[1] == eSecSkillNone)
                skills[1] = get_skill_award(this, eMasteryNone,
                                            eMasteryExpert, skills[0]);

            for (int i = 0; i < LEVEL_UP_SKILL_CHOICES; i++) {
                if (skills[i] == eSecSkillWisdom)
                    lastWisdom = static_cast<unsigned char>(Level);
                if (skills[i] == eSecSkillSchoolOfFireMagic ||
                    skills[i] == eSecSkillSchoolOfAirMagic ||
                    skills[i] == eSecSkillSchoolOfWaterMagic ||
                    skills[i] == eSecSkillSchoolOfEarthMagic)
                    last_magic_school_level = Level;
            }

            if (!gbInNewGameSetup && playerOwner >= 0 &&
                gpGame->IsLocalHuman(playerOwner)) {
                launch_sample("nwherolv.82m", -1, 3);
                if (gbRemoteOn)
                    g_currentPlayer->IsLocalHuman();

                if (skills[0] == eSecSkillNone) {
                    TLevelUpWindow window(this, stat, -1, -1);
                    if (gpGame->IsMultiplayer() &&
                        g_turnDuration.IsExpired())
                        giDialogTimeout = 15000;
                    window.DoModal(false);
                } else if (skills[1] == eSecSkillNone) {
                    TLevelUpWindow window(
                        this, stat,
                        skills[0] * 3 + 3 + SSLevel[skills[0]], -1);
                    if (gpGame->IsMultiplayer() &&
                        g_turnDuration.IsExpired())
                        giDialogTimeout = 15000;
                    window.DoModal(false);
                    GiveSS(skills[0], 1);
                } else {
                    sprintf(text,
                            (*g_generalText)[GENERAL_TEXT_LEVEL_UP_CHOICE_FORMAT],
                            gSecondarySkillLevels[SSLevel[skills[0]]],
                            akSSkillTraits[skills[0]].m_name,
                            gSecondarySkillLevels[SSLevel[skills[1]]],
                            akSSkillTraits[skills[1]].m_name);
                    strcat(gText, text);
                    {
                        TLevelUpWindow window(
                            this, stat,
                            skills[0] * 3 + 3 + SSLevel[skills[0]],
                            skills[1] * 3 + 3 + SSLevel[skills[1]]);
                        if (gpGame->IsMultiplayer() &&
                            g_turnDuration.IsExpired())
                            giDialogTimeout = 15000;
                        window.DoModal(false);
                    }
                    if (gpWindowManager->dialogReturn ==
                        DIALOG_RETURN_TIMEOUT) {
                        GiveSS(AI_choose_secondary_skill(
                                   this, skills[0], skills[1],
                                   !gbInNewGameSetup && playerOwner >= 0), 1);
                    } else if (gpWindowManager->dialogReturn ==
                               TLevelUpWindow::SKILLICON_1_ID) {
                        GiveSS(skills[0], 1);
                    } else if (gpWindowManager->dialogReturn ==
                               TLevelUpWindow::SKILLICON_2_ID) {
                        GiveSS(skills[1], 1);
                    }
                }
            } else if (skills[0] != eSecSkillNone) {
                if (skills[1] != eSecSkillNone)
                    GiveSS(AI_choose_secondary_skill(
                               this, skills[0], skills[1],
                               !gbInNewGameSetup && playerOwner >= 0), 1);
                else
                    GiveSS(skills[0], 1);
            }
        }
        Level = newLevel;
    }
}

// E:\gamedcs\hero.cpp:2014
// Reads the hero-class record (akHeroClassTraits) for the per-class skill
// probabilities plus a campaign-specific override; its only caller is
// CheckLevel.

// Three weighted draws in one body: the guaranteed-Wisdom window
// (lastWisdom + 3 or 6 <= level), the guaranteed-magic-school window
// (last_magic_school_level + 3 or 4 <= level) drawn out of the four-school
// table, then the general 28-skill draw. The per-scenario disabled-skill
// row is gpGame->m_ssDisabled, swapped for a private campaign row under
// the SAME campaign/hero gate hero::CheckLevel uses - which is what pins
// CAMPAIGN_YOG / eHeroSolmyr as a shared pair rather
// than two coincidences. `minLevel` is assigned in the body, so it stays
// a by-value parameter.

// The general draw returns its loop counter as a TSecondarySkill through a
// union overlay rather than a cast into the enum domain.

// The campaign gate is the ordinary hero::isLevelUpCampaignOverride member
// (Mac retains it); DC does not name this predicate.
VA(0x004dad00, 0x283)
DC_ADDRESS(0x0ccf78, 0x204)
MAC_ADDRESS(0x0f66f0, 0x3d0)  // anchor-caller + arity
static TSecondarySkill get_skill_award(const hero* current_hero, TSkillMastery min_level, TSkillMastery max_level, TSecondarySkill excluded)
{
    const THeroClassTraits& classTraits =
        akHeroClassTraits[current_hero->hero_class];
    const char* skillDisabled = gpGame->m_ssDisabled;
    if (current_hero->isLevelUpCampaignOverride())
        skillDisabled = g_campaignDisabledSkills;

    if (current_hero->numSSs >= kNumSecSkillsPerHero)
        min_level = eMasteryBasic;
    if (min_level >= max_level)
        return eSecSkillNone;

    int wisdomGap;
    // Dreamcast local: long levels_between_schools.
    long levelsBetweenSchools;
    if (current_hero->hero_class == eClassCleric ||
        current_hero->hero_class == eClassDruid ||
        current_hero->hero_class == eClassWizard ||
        current_hero->hero_class == eClassHeretic ||
        current_hero->hero_class == eClassNecromancer ||
        current_hero->hero_class == eClassWarlock ||
        current_hero->hero_class == eClassBattleMage ||
        current_hero->hero_class == eClassWitch) {
        wisdomGap = 3;
        levelsBetweenSchools = 3;
    } else {
        wisdomGap = 6;
        levelsBetweenSchools = 4;
    }

    // Dreamcast hero.cpp:2051 calls the typed Hero.h get_secondary_skill
    // accessor here.
    if (current_hero->lastWisdom + wisdomGap <= current_hero->Level &&
        current_hero->get_secondary_skill(eSecSkillWisdom) < max_level &&
        current_hero->get_secondary_skill(eSecSkillWisdom) >= min_level &&
        excluded != eSecSkillWisdom &&
        !skillDisabled[eSecSkillWisdom])
        return eSecSkillWisdom;

    int i;
    if (current_hero->last_magic_school_level + levelsBetweenSchools <=
            current_hero->Level &&
        excluded != eSecSkillSchoolOfFireMagic &&
        excluded != eSecSkillSchoolOfAirMagic &&
        excluded != eSecSkillSchoolOfWaterMagic &&
        excluded != eSecSkillSchoolOfEarthMagic) {
        int schoolTotal = 0;
        for (i = 0; i < kNumSpellSchools; i++) {
            TSecondarySkill school = g_magicSchools[i];
            if (current_hero->get_secondary_skill(school) < max_level &&
                current_hero->get_secondary_skill(school) >= min_level &&
                !skillDisabled[school]) {
                if (current_hero->get_secondary_skill(school) > 0)
                    schoolTotal++;
                else
                    schoolTotal += classTraits.m_gainSecondarySkillChance[school];
            }
        }
        if (schoolTotal > 0) {
            int schoolRoll = Random(1, schoolTotal);
            for (i = 0; i < kNumSpellSchools; i++) {
                TSecondarySkill school = g_magicSchools[i];
                if (current_hero->get_secondary_skill(school) < max_level &&
                    current_hero->get_secondary_skill(school) >= min_level &&
                    !skillDisabled[school]) {
                    if (current_hero->get_secondary_skill(school) > 0)
                        schoolRoll--;
                    else
                        schoolRoll -=
                            classTraits.m_gainSecondarySkillChance[school];
                    if (schoolRoll <= 0)
                        return school;
                }
            }
        }
    }

    int total = 0;
    for (i = 0; i < kNumSecSkills; i++) {
        if (current_hero->get_secondary_skill(TSecondarySkill(i)) < max_level &&
            current_hero->get_secondary_skill(TSecondarySkill(i)) >= min_level &&
            i != excluded) {
            int chance;
            if (!skillDisabled[i])
                chance = classTraits.m_gainSecondarySkillChance[i];
            else
                chance = 0;
            if (chance == 0
                && current_hero->get_secondary_skill(TSecondarySkill(i)) > 0)
                chance = 1;
            total += chance;
        }
    }
    if (total == 0)
        return eSecSkillNone;

    int roll = Random(1, total);
    for (i = 0; i < kNumSecSkills; i++) {
        if (current_hero->get_secondary_skill(TSecondarySkill(i)) < max_level &&
            current_hero->get_secondary_skill(TSecondarySkill(i)) >= min_level &&
            i != excluded) {
            int chance;
            if (!skillDisabled[i])
                chance = classTraits.m_gainSecondarySkillChance[i];
            else
                chance = 0;
            if (chance == 0
                && current_hero->get_secondary_skill(TSecondarySkill(i)) > 0)
                chance = 1;
            roll -= chance;
            if (roll <= 0) {
                return TSecondarySkill(i);
            }
        }
    }
    return eSecSkillNone;
}

// E:\gamedcs\hero.cpp:2340. Ordinary update_artifact_slot(long, TArtifact)
// helper, inlined at its four update_slot calls. The message constructor owns
// zero initialization; lines 2349/2358 set WIDGET_DRAWN inside each arm.
DC_ADDRESS(0x0cd68c, 0x5c)
MAC_ADDRESS(0x0f7124, 0xc8)
void update_artifact_slot(long id, TArtifact artifact)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = id;
    if (artifact == eArtifactNone) {
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
    } else {
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.extra = artifact;
        g_heroScreenWindow->BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
    }
    g_heroScreenWindow->BroadcastMessage(msg);
}

VA(0x004daf90, 0x23A)
DC_ADDRESS(0x0cd6e8, 0x58)
MAC_ADDRESS(0x0f71ec, 0x124)
void THeroScreenWindow::update_slot(TArtifactSlot slot)
{
    TArtifact artifact = TArtifact(g_currentHero->get_artifact(slot).type);
    if (artifact == eArtifactNone) {
        int slotType = akArtifactSlotTraits[slot].m_type;
        unsigned int remaining = g_currentHero->m_artifactSlotCounts[slotType];
        if (remaining > 0) {
            int i = ARTIFACT_SLOT_COUNT;
            while (true) {
                --i;
                if (!g_artifactSlotMasks[slotType].test(i))
                    continue;
                if (i == slot) {
                    artifact = TArtifact(0x91);
                    break;
                }
                if (g_currentHero->get_artifact(TArtifactSlot(i)).type == eArtifactNone
                    && --remaining == 0)
                    break;
            }
        }
    }

    if (g_heroScreenDraggedArtifact.type != eArtifactNone
        && g_currentHero->canReplaceArtifactInSlot(
               g_heroScreenDraggedArtifact.type, slot)) {
        update_artifact_slot(slot + 0x15, artifact);
        update_artifact_slot(slot + 2, TArtifact(0x90));
    } else {
        update_artifact_slot(slot + 0x15, eArtifactNone);
        update_artifact_slot(slot + 2, artifact);
    }
}

// E:\gamedcs\hero.cpp:2383
// NOT PINNED, and the attempt is recorded so it is not repeated: retail
// CALLS this three times from WindowHandler's artifact and backpack arms
// while our CL expands it (23 bytes of loop is under any budget), but
// `#pragma auto_inline(off)` here is too blunt - it also stops the
// expansion in SetupHeroView, which retail DOES inline, and the ratchet
// caught the cost (WindowHandler 71.10 -> 72.89 but SetupHeroView 99.53
// -> 98.69). A per-call-site lever would be needed; VC6 has none.
VA(0x004db1d0, 0x17)
DC_ADDRESS(0x0cd740, 0x2a)
MAC_ADDRESS(0x0f7310, 0x50)
void THeroScreenWindow::update_all_slots()
{
    for (long slot = ARTIFACT_SLOT_FIRST;
         slot < ARTIFACT_SLOT_COUNT; slot++)
        update_slot(TArtifactSlot(slot));
}

// E:\gamedcs\hero.cpp:2393
// No retail row: inlined into UpdateBackpack, its one call site.
DC_ADDRESS(0x0cd76c, 0x22)
MAC_ADDRESS(0x0f7360, 0x38)
inline void UpdateBackpackItem(int i)
{
    update_artifact_slot(i + 0x28,
                       TArtifact(g_currentHero->get_backpack(i).type));
}

VA(0x004db1f0, 0x160)
DC_ADDRESS(0x0cd790, 0xdc)
MAC_ADDRESS(0x0f7398, 0x13c)
void UpdateBackpack()
{
    message arrows;
    arrows.codeX = 0;
    arrows.codeY = 0;
    arrows.qualifier = 0;
    arrows.mouseX = 0;
    arrows.mouseY = 0;
    arrows.extra = 0;
    arrows.window = NULL;
    arrows.id = MESSAGE_WIDGET;

    for (int i = 0; i < 5; i++)
        UpdateBackpackItem(i);

    arrows.codeX = g_currentHero->get_last_backpack_index() + 1 > 5
                       ? widget::WIDGET_CLEAR_STATUS
                       : widget::WIDGET_SET_STATUS;
    arrows.extra = widget::WIDGET_DIMMED_NODRAW;
    arrows.codeY = 0x4d;
    g_heroScreenWindow->BroadcastMessage(arrows);
    arrows.codeY = 0x4e;
    g_heroScreenWindow->BroadcastMessage(arrows);

    arrows.codeX = g_currentHero->get_last_backpack_index() + 1 > 5
                       ? widget::WIDGET_SET_STATUS
                       : widget::WIDGET_CLEAR_STATUS;
    arrows.extra = widget::WIDGET_ACTIVE;
    arrows.codeY = 0x4d;
    g_heroScreenWindow->BroadcastMessage(arrows);
    arrows.codeY = 0x4e;
    g_heroScreenWindow->BroadcastMessage(arrows);
}

VA(0x004db350, 0x86)
DC_ADDRESS(0x0cd86c, 0x4c)
MAC_ADDRESS(0x0f74d4, 0x7c)
void type_artifact::get_rollover_text(char* buffer) const
{
    if (type == eArtifactNone)
        strcpy(buffer, g_heroScreen[11]);
    else if (type == eArtifactSpellbook)
        strcpy(buffer, g_heroScreen[14]);
    else
        sprintf(buffer, g_heroScreen[15],
                akArtifactTraits[type].m_name);
}

// E:\gamedcs\hero.cpp:2450
// Everything but a SPELL SCROLL returns the traits description straight
// into the return slot. A scroll's description carries a `[...]`
// placeholder, and the body walks it by hand: copy up to the '[', splice
// in akSpellTraits[spell].name, skip to the ']' and append whatever
// follows. The 136-byte spell stride and the +0x10 name are the ones
// armygrp.h already models, indexed by the record's second dword.
// DC hero.cpp:2458 reads and advances the same cursor in the prefix loop;
// :2467 appends the suffix after the optional bracket arm.
VA(0x004db3e0, 0x277)
DC_ADDRESS(0x0cd8b8, 0x10a)
MAC_ADDRESS(0x0f7550, 0x15c)  // anchor-bracket
std::string type_artifact::get_description() const
{
    if (type != eArtifactSpellScroll)
        return akArtifactTraits[type].m_description;

    std::string result;
    const char* cursor = akArtifactTraits[type].m_description;
    while (*cursor != 0 && *cursor != '[')
        result += *cursor++;
    if (*cursor == '[') {
        result += akSpellTraits[spell].m_name;
        while (*cursor != 0 && *cursor != ']')
            cursor++;
        if (*cursor == ']')
            cursor++;
    }
    result += cursor;
    return result;
}

VA(0x004db660, 0x728)
DC_ADDRESS(0x0cd9c4, 0x56c)
MAC_ADDRESS(0x0f76ac, 0x7b8)
void THeroScreenWindow::UpdateHeroScreenStatusBar(message* msg)
{
    if (g_heroScreenDraggedArtifact.type != eArtifactNone)
        return;

    switch (msg->codeY) {
    case PRIMARY_SKILL_0_ID:
    case PRIMARY_SKILL_1_ID:
    case PRIMARY_SKILL_2_ID:
    case PRIMARY_SKILL_3_ID:
        sprintf(gText, g_heroScreen[1],
                gStatNames[msg->codeY - PRIMARY_SKILL_0_ID]);
        break;

    case PORTRAIT_ID:
        sprintf(gText,
                g_generalText->GetText(GENERAL_TEXT_HERO_ROLLOVER_FORMAT),
                g_currentHero->name, g_currentHero->getClassName());
        break;

    case MORALE_ID:
        if (g_currentHero->GetMorale(NULL, false, true) > 0)
            strcpy(gText, g_heroScreen[3]);
        else if (g_currentHero->GetMorale(NULL, false, true) == 0)
            strcpy(gText, g_heroScreen[4]);
        else
            strcpy(gText, g_heroScreen[5]);
        break;

    case LUCK_ID:
        if (g_currentHero->GetLuck(NULL, false, true) > 0)
            strcpy(gText, g_heroScreen[6]);
        else if (g_currentHero->GetLuck(NULL, false, true) == 0)
            strcpy(gText, g_heroScreen[7]);
        else
            strcpy(gText, g_heroScreen[8]);
        break;

    case ARMY_SLOT_0_ID:
    case ARMY_SLOT_1_ID:
    case ARMY_SLOT_2_ID:
    case ARMY_SLOT_3_ID:
    case ARMY_SLOT_4_ID:
    case ARMY_SLOT_5_ID:
    case ARMY_SLOT_6_ID: {
        int slot = msg->codeY - ARMY_SLOT_0_ID;
        if (giHeroScreenSrcIndex == HERO_SCREEN_NO_ARMY_SLOT) {
            if (g_currentHero->heroArmy.m_armies[slot] != eCreatureNone)
                sprintf(gText, g_heroScreen[10],
                        GetArmyName(g_currentHero->heroArmy.m_armies[slot], 1));
            else
                strcpy(gText, g_heroScreen[11]);
        } else if (giHeroScreenSrcIndex == slot) {
            sprintf(gText, g_heroScreen[10],
                    GetArmyName(g_currentHero->heroArmy.m_armies[slot], 1));
        } else if (castleOpen != 0) {
            if (g_currentHero->heroArmy.m_armies[slot] != eCreatureNone)
                sprintf(gText, g_heroScreen[10],
                        GetArmyName(g_currentHero->heroArmy.m_armies[slot], 1));
            else
                strcpy(gText, g_heroScreen[11]);
        } else if (g_currentHero->heroArmy.m_armies[slot] == eCreatureNone) {
            if (g_heroScreenArmyStripLive)
                sprintf(gText, g_heroScreen[20],
                        GetArmyName(g_currentHero->heroArmy.m_armies[
                                        giHeroScreenSrcIndex],
                                    2));
            else
                sprintf(gText, g_heroScreen[12],
                        GetArmyName(g_currentHero->heroArmy.m_armies[
                                        giHeroScreenSrcIndex],
                                    2));
        } else if (g_currentHero->heroArmy.m_armies[slot]
                   == g_currentHero->heroArmy.m_armies[giHeroScreenSrcIndex]) {
            sprintf(gText, g_heroScreen[19],
                    GetArmyName(g_currentHero->heroArmy.m_armies[slot], 2));
        } else {
            sprintf(gText, g_heroScreen[13],
                    GetArmyName(g_currentHero->heroArmy.m_armies[
                                    giHeroScreenSrcIndex],
                                1),
                    GetArmyName(g_currentHero->heroArmy.m_armies[slot], 1));
        }
        break;
    }

    case ARTIFACT_SLOT_0_ID:  case ARTIFACT_SLOT_1_ID:
    case ARTIFACT_SLOT_2_ID:  case ARTIFACT_SLOT_3_ID:
    case ARTIFACT_SLOT_4_ID:  case ARTIFACT_SLOT_5_ID:
    case ARTIFACT_SLOT_6_ID:  case ARTIFACT_SLOT_7_ID:
    case ARTIFACT_SLOT_8_ID:  case ARTIFACT_SLOT_9_ID:
    case ARTIFACT_SLOT_10_ID: case ARTIFACT_SLOT_11_ID:
    case ARTIFACT_SLOT_12_ID: case ARTIFACT_SLOT_13_ID:
    case ARTIFACT_SLOT_14_ID: case ARTIFACT_SLOT_15_ID:
    case ARTIFACT_SLOT_16_ID: case ARTIFACT_SLOT_17_ID:
    case ARTIFACT_SLOT_18_ID:
        g_currentHero->get_artifact(TArtifactSlot(msg->codeY - ARTIFACT_SLOT_0_ID))
            .get_rollover_text(gText);
        break;

    case BACKPACK_SLOT_0_ID: case BACKPACK_SLOT_1_ID:
    case BACKPACK_SLOT_2_ID: case BACKPACK_SLOT_3_ID:
    case BACKPACK_SLOT_4_ID:
        g_currentHero->get_backpack(msg->codeY - BACKPACK_SLOT_0_ID)
            .get_rollover_text(gText);
        break;

    case SPECIALTY_LABEL_ID:
    case SPECIALTY_ICON_ID:
    case SPECIALTY_TEXT_ID:
        strcpy(gText, g_heroScreen[27]);
        break;

    case EXPERIENCE_LABEL_ID:
    case EXPERIENCE_TEXT_ID:
    case EXPERIENCE_ICON_ID:
        strcpy(gText, g_heroScreen[9]);
        break;

    case MANA_LABEL_ID:
    case MANA_TEXT_ID:
    case MANA_ICON_ID:
        strcpy(gText, g_heroScreen[22]);
        break;

    case FORMATION_LOOSE_ID:
        strcpy(gText, g_heroScreen[23]);
        break;

    case FORMATION_TIGHT_ID:
        strcpy(gText, g_heroScreen[24]);
        break;

    case TACTICS_ID:
        if (g_currentHero->formation & hero::PlacementFormation)
            strcpy(gText, g_heroScreen[25]);
        else
            strcpy(gText, g_heroScreen[26]);
        break;

    case SPLIT_ID:
        sprintf(gText, g_heroScreen[20],
                g_generalText->GetText(GENERAL_TEXT_GENERIC_CREATURE_PLURAL));
        break;

    case QUEST_LOG_ID:
        strcpy(gText, g_heroScreen[0]);
        break;

    case DISMISS_ID:
        sprintf(gText, g_heroScreen[16],
                g_currentHero->name, g_currentHero->getClassName());
        break;

    case EXIT_ID:
        strcpy(gText, g_heroScreen[17]);
        break;

    default: {
        int nth;
        if (msg->codeY >= SKILL_ICON_FIRST_ID
            && msg->codeY <= SKILL_ICON_LAST_ID)
            nth = msg->codeY - SKILL_ICON_FIRST_ID;
        else if (msg->codeY >= SKILL_NAME_FIRST_ID
                 && msg->codeY <= SKILL_NAME_LAST_ID)
            nth = msg->codeY - SKILL_NAME_FIRST_ID;
        else if (msg->codeY >= SKILL_LEVEL_FIRST_ID
                 && msg->codeY <= SKILL_LEVEL_LAST_ID)
            nth = msg->codeY - SKILL_LEVEL_FIRST_ID;
        else {
            gText[0] = 0;
            break;
        }
        if (nth < g_currentHero->numSSs) {
            int skill = g_currentHero->GetNthSS(nth);
            sprintf(gText, g_heroScreen[21],
                    gSecondarySkillLevels[
                        g_currentHero->SSLevel[skill] - 1],
                    akSSkillTraits[skill].m_name);
        } else {
            gText[0] = 0;
        }
        break;
    }
    }

    HeroMessageUpdate(gText);
}

// DC hero.cpp:2726 handle_artifact_click; Complete adds combination arms.
// Both combination refreshes use the canonical update_all_slots loop. Together
// with removing the three old call-site pins: WindowHandler 74.3672 ->
// 77.2022%. Helper recovery alone: 77.5329%; unpin alone: 76.4950%.
// Restoring DC 2730..2765's inspection-before-drag branch order raises the
// caller to 80.3952%; nesting the occupied-slot guard is byte-identical.
// DC 2767..2786's empty-slot-first order further gives 80.8337%. Inspection
// else-chain and positive combined/nested drag guards are score-flat; the
// combined guard follows both tests attributed to DC 2765.
DC_ADDRESS(0x0cdf30, 0x20e)
MAC_ADDRESS(0x0f7e64, 0x42c)
static void handle_artifact_click(long code, unsigned char right_mouse)
{
    // DC locals: old_artifact, spell_book_window.
    // Mac f7e6c decodes the widget id here; its caller passes codeY unchanged.
    long slot = code - THeroScreenWindow::ARTIFACT_SLOT_0_ID;
    type_artifact oldArtifact = g_currentHero->get_artifact(TArtifactSlot(slot));

    if (g_heroScreenDraggedArtifact.type == eArtifactNone) {
        if (oldArtifact.type != eArtifactNone) {
            if (right_mouse) {
                if (gpGame->getGameVersion() >= 2) {
                    // Retail +0x95d..+0x963 loads both indices before the test.
                    // Mac f7ee4..f7f0c independently indexes both trait fields;
                    // retaining those reads instead of a cached traits reference
                    // raises WindowHandler 85.54032 -> 85.96526% under VC6.
                    int comboType =
                        akArtifactTraits[oldArtifact.type].m_comboType;
                    int targetCombo =
                        akArtifactTraits[oldArtifact.type].m_targetCombo;
                    if (comboType != -1) {
                        if (g_currentHero->showDisassembleArtifactDialog(
                                oldArtifact.type)
                            == DIALOG_RETURN_ACCEPT) {
                            g_currentHero->disassembleCombinationArtifact(slot);
                            g_currentHero->UpdateStats();
                            g_heroScreenWindow->update_all_slots();
                            g_heroScreenWindow->DrawWindow(
                                true, heroWindow::MIN_WIDGET_ID,
                                heroWindow::MAX_WIDGET_ID);
                        }
                        return;
                    }
                    if (targetCombo != -1) {
                        // Mac 0xf7f80 retains this call to the canonical
                        // combination predicate; VC6 expands it here.
                        if (g_currentHero->hasCombinationArtifactComponents(targetCombo)) {
                            if (g_currentHero->showAssembleArtifactDialog(
                                    oldArtifact.type)
                                == DIALOG_RETURN_ACCEPT) {
                                g_currentHero->assembleCombinationArtifact(targetCombo,
                                                               slot);
                                g_currentHero->UpdateStats();
                                g_heroScreenWindow->update_all_slots();
                                g_heroScreenWindow->DrawWindow(
                                    true, heroWindow::MIN_WIDGET_ID,
                                    heroWindow::MAX_WIDGET_ID);
                            }
                            return;
                        }
                    }
                    g_currentHero->ViewArtifact(oldArtifact, right_mouse);
                } else {
                    g_currentHero->ViewArtifact(oldArtifact, right_mouse);
                }
            } else if (slot == eArtifactSlotSpellbook) {
                TSpellbookWindow spellBookWindow(
                    *g_currentHero, NULL, TSpellbookWindow::eContextNeither,
                    g_currentHero->get_special_terrain());
                spellBookWindow.DoModal(false);
            } else if (slot == eArtifactSlotWarMachine4) {
                NormalDialog(
                    g_generalText->GetText(GENERAL_TEXT_CATAPULT_MUST_BE_EQUIPPED),
                    NORMAL_DIALOG_DEFAULT, -1, -1, RES_ARTIFACT, 3, -1, 0, -1,
                    0, -1, 0);
            } else if (g_currentPlayer->IsLocalHuman()) {
                g_heroScreenDraggedArtifact = oldArtifact;
                g_currentHero->remove_artifact(slot);
                g_currentHero->UpdateStats();
                g_heroScreenWindow->update_all_slots();
                g_heroScreenWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                               heroWindow::MAX_WIDGET_ID);
                gpMouseManager->SetPointer(
                    g_heroScreenDraggedArtifact.type,
                    mouseManager::ARTIFACT_SET);
            }
        }
    } else if (!right_mouse && g_currentHero->canReplaceArtifactInSlot(
                g_heroScreenDraggedArtifact.type, slot)) {
        if (oldArtifact.type == eArtifactNone) {
            g_currentHero->equip_artifact(
                g_heroScreenDraggedArtifact, slot);
            if (gpGame->getGameVersion() >= 2)
                g_currentHero->offerCombinationArtifactAssembly(slot);
            g_currentHero->UpdateStats();
            g_heroScreenDraggedArtifact.type = eArtifactNone;
            g_heroScreenWindow->update_all_slots();
            g_heroScreenWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                           heroWindow::MAX_WIDGET_ID);
            gpMouseManager->SetPointer(0,
                                       mouseManager::DEFAULT_SET);
        } else {
            g_currentHero->remove_artifact(slot);
            g_currentHero->equip_artifact(
                g_heroScreenDraggedArtifact, slot);
            if (gpGame->getGameVersion() >= 2)
                g_currentHero->offerCombinationArtifactAssembly(slot);
            g_currentHero->UpdateStats();
            g_heroScreenDraggedArtifact = oldArtifact;
            g_heroScreenWindow->update_all_slots();
            g_heroScreenWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                           heroWindow::MAX_WIDGET_ID);
            gpMouseManager->SetPointer(
                g_heroScreenDraggedArtifact.type,
                mouseManager::ARTIFACT_SET);
        }
    }
}

VA(0x004dbd90, 0x1E)
DC_ADDRESS(0x0ce140, 0x28)
MAC_ADDRESS(0x0f8290, 0x38)
long hero::get_last_backpack_index() const
{
    for (long slot = HERO_BACKPACK_CAPACITY; slot--; ) {
        if (backpack[slot].type != -1)
            return slot;
    }
    return -1;
}

VA(0x004dbdb0, 0x57)
DC_ADDRESS(0x0ce168, 0x62)
MAC_ADDRESS(0x0f82c8, 0x94)
void hero::rotate_backpack_left()
{
    long last = get_last_backpack_index();
    if (last < 0)
        return;
    type_artifact saved = backpack[last];
    for (long slot = last; slot > 0; slot--)
        backpack[slot] = backpack[slot - 1];
    backpack[0] = saved;
}

VA(0x004dbe10, 0x68)
DC_ADDRESS(0x0ce1cc, 0x94)
MAC_ADDRESS(0x0f835c, 0x90)
void hero::rotate_backpack_right()
{
    long last = get_last_backpack_index();
    if (last <= 0)
        return;
    type_artifact saved = backpack[0];
    for (long slot = 0; slot < last; slot++)
        backpack[slot] = backpack[slot + 1];
    backpack[last] = saved;
}

// Complete's shared combination predicate: proxy assignment keeps this retained
// body exact while recovering set/any boundaries in its expanded callers.
// Mac 0:0xf83ec calls bitset<144> set and none through a two-word proxy.
// Explicit success/failure returns make GiveArtifact exact but lower this
// retained body from 100% to 87.19%; keep the direct none() conversion.
// An explicit nonzero result and an empty-slot continue guard are byte-flat.
// Mac reloads the equipped ID after its sentinel test. Repeating that member
// expression here keeps this body exact but does not recover the caller's
// proxy/set boundary; GiveArtifact changes from 95.9069% to 95.3968%.
VA(0x004dbe80, 0xA4)
MAC_ADDRESS(0x0f83ec, 0xc8)
unsigned char hero::hasCombinationArtifactComponents(int combination)
{
    std::bitset<kNumArtifacts> missingComponents =
        g_combinationArtifacts[combination].m_components;
    for (int slot = 0; slot < kNumArtifactSlots + 1; slot++) {
        int artifactId = get_artifact(TArtifactSlot(slot)).type;
        if (artifactId != eArtifactNone)
            missingComponents[artifactId] = false;
    }
    return missingComponents.none();
}

VA(0x004dbf30, 0x133)
MAC_ADDRESS(0x0f84b4, 0x184)
unsigned char hero::assembleCombinationArtifact(int combination, long slot)
{
    std::bitset<kNumArtifacts> components =
        g_combinationArtifacts[combination].m_components;
    if (slot != -1) {
        components[get_artifact(TArtifactSlot(slot)).type] = false;
        remove_artifact(slot);
    }

    int i = kNumArtifactSlots + 1;
    while (components.any()) {
        i--;
        int artifactId = get_artifact(TArtifactSlot(i)).type;
        if (artifactId == eArtifactNone)
            continue;
        if (!components[artifactId])
            continue;
        components[get_artifact(TArtifactSlot(i)).type] = false;
        remove_artifact(i);
    }

    return equip_artifact(
        // The Complete combination table stores the added artifact ordinal; equip_artifact receives the canonical DC-typed record.
        type_artifact(static_cast<TArtifact>(g_combinationArtifacts[combination].m_artifactId) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */),
        -1);
}

VA(0x004dc070, 0x87)
MAC_ADDRESS(0x0f8638, 0xb4)
void hero::disassembleCombinationArtifact(long slot)
{
    int combination =
        akArtifactTraits[equipped[slot].type].m_comboType;
    remove_artifact(slot);

    const std::bitset<kNumArtifacts>& components =
        g_combinationArtifacts[combination].m_components;
    for (int artifactId = 0; artifactId < kNumArtifacts; artifactId++) {
        if (components.test(artifactId)) {
            // Complete enumerates all 144 component bits, beyond DC's 128 artifact ids; each set bit becomes a typed artifact record.
            type_artifact artifact(static_cast<TArtifact>(artifactId) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */);
            equip_artifact(artifact, -1);
        }
    }
}

// `b[i]` and `b[i] = true` are used rather than test()/set() at all three
// sites.

// Complete-only combination prompt; it calls the canonical predicate.
VA(0x004dc100, 0x217)
MAC_ADDRESS(0x0f86ec, 0x1e0)  // retail-only, hero member, ret 4
void hero::offerCombinationArtifactAssembly(long slot)
{
    playerData& player = gpGame->player[playerOwner];
    int comboType =
        akArtifactTraits[equipped[slot].type].m_comboType;

    if (comboType != -1) {
        player.m_assembledCombinations[comboType] = true;
        return;
    }

    int targetCombo =
        akArtifactTraits[equipped[slot].type].m_targetCombo;
    if (targetCombo == -1)
        return;
    if (player.m_assembledCombinations[targetCombo])
        return;

    if (!hasCombinationArtifactComponents(targetCombo))
        return;

    player.m_assembledCombinations[targetCombo] = true;

    int assembled = g_combinationArtifacts[targetCombo].m_artifactId;
    std::string prompt = format_string((*g_generalText)[GENERAL_TEXT_COMBINATION_ARTIFACT_ASSEMBLY_PROMPT_FORMAT],
                                       akArtifactTraits[assembled].m_name);
    NormalDialog(prompt.c_str(), NORMAL_DIALOG_YESNO, -1, -1,
                 RES_ARTIFACT, assembled, -1, 0, -1, 0, -1, 0);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
        assembleCombinationArtifact(targetCombo, slot);
}

// E:\gamedcs\hero.cpp:2849
// Called from armyGroup::get_morale_description and the hero-screen status
// path.

// The description twin of hero::GetMorale (0x4e39b0): the same modifier
// ladder, but each rung appends its ARRAYTXT line and accumulates what
// it described, and the tail prints GetMorale's own answer MINUS that
// sum as the "other modifiers" line. The opening flag arm assigns rather
// than appends. DC hero.cpp:2989 names town::HasBuilding at the Grail guard,
// which credits TOWN_CASTLE.
VA(0x004dc320, 0x793)
DC_ADDRESS(0x0ce260, 0x3e8)
MAC_ADDRESS(0x0f88cc, 0x5dc)  // anchor-caller (armyGroup::get_morale_description)
std::string hero::get_morale_description() const
{
    int morale = 0;
    std::string result;

    if (flags & HERO_FLAG_CHEAT_MORALE) {
        result = (*g_generalText)[GENERAL_TEXT_CHEAT_MAXIMUM];
        // Dreamcast hero.cpp:2857 adds the override to the tracked bonus.
        morale += 500;
    }

    if (this->IsWieldingArtifact(eArtifactPendantOfCourage)) {
        result += g_moraleInfo[26];
        morale += 3;
    }
    if (this->IsWieldingArtifact(eArtifactStillEyeOfTheDragon)) {
        result += g_moraleInfo[4];
        morale++;
    }
    if (this->IsWieldingArtifact(eArtifactBadgeOfCourage)) {
        result += g_moraleInfo[5];
        morale++;
    }
    if (this->IsWieldingArtifact(eArtifactCrestOfValor)) {
        result += g_moraleInfo[6];
        morale++;
    }
    if (this->IsWieldingArtifact(eArtifactGlyphOfGallantry)) {
        result += g_moraleInfo[7];
        morale++;
    }

    if (flags & HERO_FLAG_IDOL_MORALE) {
        result += g_moraleInfo[8];
        morale++;
    }
    if (flags & HERO_FLAG_VISITED_BUOY) {
        result += g_moraleInfo[9];
        morale++;
    }
    if (flags & HERO_FLAG_VISITED_OASIS) {
        result += g_moraleInfo[10];
        morale++;
    }
    if (flags & HERO_FLAG_VISITED_TEMPLE) {
        result += g_moraleInfo[11];
        morale++;
    }
    if (flags & HERO_FLAG_TEMPLE_SUNDAY) {
        result += g_moraleInfo[12];
        morale += 2;
    }
    if (flags & HERO_FLAG_EMPTY_SEPULCHER) {
        result += g_moraleInfo[13];
        morale--;
    }
    if (flags & HERO_FLAG_EMPTY_SHIPWRECK) {
        result += g_moraleInfo[14];
        morale--;
    }
    if (flags & HERO_FLAG_VISITED_WATERING_HOLE) {
        result += g_moraleInfo[15];
        morale++;
    }
    if (flags & HERO_FLAG_EMPTY_DERELICT_SHIP) {
        result += g_moraleInfo[16];
        morale--;
    }
    if (flags & HERO_FLAG_VISITED_RALLY_FLAG) {
        result += g_moraleInfo[17];
        morale++;
    }
    if (flags & HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH) {
        result += g_moraleInfo[18];
        morale++;
    }
    if (flags & HERO_FLAG_VISITED_WARRIOR_TOMB) {
        result += g_moraleInfo[19];
        morale -= 3;
    }

    // DC hero.cpp:2962/2968/2974 reload the leadership byte directly (no
    // Hero.h GetSecondarySkill row).
    if (SSLevel[eSecSkillLeadership] == eMasteryBasic) {
        result += g_moraleInfo[20];
        morale++;
    }
    if (SSLevel[eSecSkillLeadership] == eMasteryAdvanced) {
        result += g_moraleInfo[21];
        morale += 2;
    }
    if (SSLevel[eSecSkillLeadership] == eMasteryExpert) {
        result += g_moraleInfo[22];
        morale += 3;
    }

    if (playerOwner >= 0) {
        // Direct row: DC get_morale_description has no get_player call.
        playerData& player = gpGame->player[playerOwner];
        for (int i = 0; i < player.numTowns; i++) {
            town* ownedTown = gpGame->GetTown(player.towns[i]);
            // Dreamcast hero.cpp:2989 names town::HasBuilding here.
            if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true)
                && ownedTown->townType == TOWN_CASTLE) {
                // An explicit LF preserves Mac retail's 0a byte; CodeWarrior
                // interprets an ordinary \n escape as Mac CR here.
                result += format_string(
                    "\x0A%s +2",
                    GetBuildingName(TOWN_CASTLE, HOLY_GRAIL_ID));
                morale += 2;
                break;
            }
        }
    }

    int effectiveMorale = this->GetMorale(NULL, false, false);
    if (effectiveMorale - morale < 0)
        result += format_string(g_moraleInfo[24], abs(effectiveMorale - morale));
    else if (effectiveMorale - morale > 0)
        result += format_string(g_moraleInfo[25], abs(effectiveMorale - morale));

    return result;
}

// E:\gamedcs\hero.cpp:3021
// Called from armyGroup::get_luck_description and the hero-screen status
// path.

// hero::GetLuck's describer, the exact shape of the morale twin. FOUR of
// the flag rungs carry a SIGN as a format argument instead of their own
// line: they share ONE carrier format, g_luckInfo[10], and pass the literals
// "-1"/"+1"/"+2"/"+3". The Grail arm credits TOWN_RAMPART.

// DC hero.cpp:3028 and :3149 name the text and town helpers.
VA(0x004dcac0, 0x7E0)
DC_ADDRESS(0x0ce648, 0x3f2)
MAC_ADDRESS(0x0f8ea8, 0x5d4)  // anchor-caller (armyGroup::get_luck_description)
std::string hero::get_luck_description() const
{
    int luck = 0;
    std::string result;

    if (flags & HERO_FLAG_CHEAT_LUCK) {
        // Dreamcast hero.cpp:3028 names TTextResource::operator[].
        result = (*g_generalText)[GENERAL_TEXT_CHEAT_MAXIMUM];
        // Dreamcast hero.cpp:3029 adds the override to tracked_bonus.
        luck += 500;
    }

    if (this->IsWieldingArtifact(eArtifactPendantOfCourage)) {
        result += g_luckInfo[21];
        luck += 3;
    }
    if (this->IsWieldingArtifact(eArtifactStillEyeOfTheDragon)) {
        result += g_luckInfo[4];
        luck++;
    }
    if (this->IsWieldingArtifact(eArtifactCloverOfFortune)) {
        result += g_luckInfo[5];
        luck++;
    }
    if (this->IsWieldingArtifact(eArtifactCardsOfProphecy)) {
        result += g_luckInfo[6];
        luck++;
    }
    if (this->IsWieldingArtifact(eArtifactLadybirdOfLuck)) {
        result += g_luckInfo[7];
        luck++;
    }

    if (flags & HERO_FLAG_VISITED_CLOVER_FIELD) {
        result += g_luckInfo[8];
        luck += 2;
    }
    if (flags & HERO_FLAG_IDOL_LUCK) {
        result += g_luckInfo[9];
        luck++;
    }
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_MINUS_1) {
        result += format_string(g_luckInfo[10], "-1");
        luck--;
    }
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_PLUS_1) {
        result += format_string(g_luckInfo[10], "+1");
        luck++;
    }
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_PLUS_2) {
        result += format_string(g_luckInfo[10], "+2");
        luck += 2;
    }
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_PLUS_3) {
        result += format_string(g_luckInfo[10], "+3");
        luck += 3;
    }
    if (flags & HERO_FLAG_EMPTY_PYRAMID) {
        result += g_luckInfo[11];
        luck -= 2;
    }
    if (flags & HERO_FLAG_VISITED_FAERIE_RING) {
        result += g_luckInfo[12];
        luck++;
    }
    if (flags & HERO_FLAG_VISITED_MERMAID) {
        result += g_luckInfo[13];
        luck++;
    }
    if (flags & HERO_FLAG_VISITED_RALLY_FLAG) {
        result.append(g_luckInfo[14]);
        luck++;
    }

    // DC reads the luck byte directly (no Hero.h row), as in
    // get_morale_description.
    if (SSLevel[eSecSkillLuck] == eMasteryBasic) {
        result += g_luckInfo[15];
        luck++;
    }
    if (SSLevel[eSecSkillLuck] == eMasteryAdvanced) {
        result += g_luckInfo[16];
        luck += 2;
    }
    if (SSLevel[eSecSkillLuck] == eMasteryExpert) {
        result += g_luckInfo[17];
        luck += 3;
    }

    if (playerOwner >= 0) {
        // Direct row: DC get_luck_description has no get_player call.
        playerData& player = gpGame->player[playerOwner];
        for (int i = 0; i < player.numTowns; i++) {
            town* ownedTown = gpGame->GetTown(player.towns[i]);
            // Dreamcast hero.cpp:3149 names town::HasBuilding here.
            if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true)
                && ownedTown->townType == TOWN_RAMPART) {
                // An explicit LF, as in the shared Mac Grail format.
                result += format_string(
                    "\x0A%s +2",
                    GetBuildingName(TOWN_RAMPART, HOLY_GRAIL_ID));
                luck += 2;
                break;
            }
        }
    }

    int otherModifier = this->GetLuck(NULL, false, false) - luck;
    if (otherModifier < 0)
        result += format_string(g_luckInfo[19], abs(otherModifier));
    else if (otherModifier > 0)
        result += format_string(g_luckInfo[20], abs(otherModifier));

    return result;
}

// DC hero.cpp:3181..3226: inspection precedes dragging, both refreshes
// call update_all_slots, and get_backpack_error initializes std::string msg.
// Together these recover WindowHandler 80.8337 -> 88.6383%; order alone
// gives 87.9454%, helpers + order without the named msg gives 88.5720%.
DC_ADDRESS(0x0cea3c, 0x1a4)
MAC_ADDRESS(0x0f947c, 0x208)
static void handle_backpack_click(long code, unsigned char right_mouse)
{
    // DC locals: old_artifact and msg.
    // Mac f94a0 decodes the widget id inside this retained helper.
    long index = code - THeroScreenWindow::BACKPACK_SLOT_0_ID;
    type_artifact oldArtifact = g_currentHero->get_backpack(index);

    if (g_heroScreenDraggedArtifact.type == eArtifactNone) {
        if (oldArtifact.type == eArtifactNone)
            return;

        if (right_mouse) {
            g_currentHero->ViewArtifact(oldArtifact, right_mouse);
            return;
        }

        if (!g_currentPlayer->IsLocalHuman())
            return;
        g_heroScreenDraggedArtifact = oldArtifact;
        g_currentHero->remove_backpack_artifact(static_cast<short>(index));
        UpdateBackpack();
        g_heroScreenWindow->update_all_slots();
        g_heroScreenWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                       heroWindow::MAX_WIDGET_ID);
        gpMouseManager->SetPointer(
            g_heroScreenDraggedArtifact.type,
            mouseManager::ARTIFACT_SET);
    } else {
        if (right_mouse)
            return;
        if (!g_currentHero->add_to_backpack(
                g_heroScreenDraggedArtifact, index)) {
            std::string msg = g_currentHero->get_backpack_error(
                g_heroScreenDraggedArtifact.type);
            NormalDialog(msg.c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
        UpdateBackpack();
        g_heroScreenDraggedArtifact.type = eArtifactNone;
        g_heroScreenWindow->update_all_slots();
        g_heroScreenWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                       heroWindow::MAX_WIDGET_ID);
        gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
        return;
    }
}

// E:\gamedcs\hero.cpp:3229
// Reached only through slot 14 of THeroScreenWindow's vtable; returns 2
// after filling the message with {MESSAGE_WIDGET, 10, 10}.
VA(0x004dd2a0, 0x2C)
DC_ADDRESS(0x0cebe0, 0x3c)
MAC_ADDRESS(0x0f9684, 0x2c)  // anchor-vtable (slot 14 of 0x63eae8)
int THeroScreenWindow::ExitDialog(message& msg)
{
    gpWindowManager->dialogReturn = DIALOG_RETURN_OK;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = 10;
    msg.codeX = 10;
    return MESSAGE_DISPATCH_FORWARD;
}

// E:\gamedcs\hero.cpp:3486. Retail has 5182 bytes; the DC caller has
// 3128 and retains calls to the two click handlers and its widget-update
// show_skills member. Preserve helper identities without conflating that
// widget update with the Complete skill-description popup.
// Both byte-indexed widget switches already have the retail case-to-arm
// assignments and source arm order. The id triplets group by statistic:
// {0x6b,0x76,0x8b} specialty, {0x6c,0x70,0x77} experience, and
// {0x6d,0x71,0x78} mana; SetupHeroView independently corroborates them.

// MAX 78.6458%: DC's exitFlag is NOT the base-handler result. It is zeroed
// before that call (dc 0xcf566), set by the accepted name dialog (line 3594),
// and tested after the switch (3949..3953) to forward the changed message.
// Restoring that flag alone leaves the shared consume return too late.
// The unchanged-hover EARLY RETURN (DC 3507..3508), together with the flag,
// places the consume return at retail's exact +0x79. Both sides now retain
// all fifteen NormalDialog calls; the old end-of-function return merged
// help-dialog tails. The explicit rightMouse 1/0 assignments follow DC
// 3499..3502 and are byte-identical to the normalized expression here.

// Controls in the current TU: reread-status ternaries plus exitFlag give
// 69.0893 raw-probe similarity; adding the hover early return gives 76.6445
// (76.6464 in the normalized build). Explicit status call arms give 78.0658
// normalized; the left-click refresh guard raises that to 78.6458. A logical
// AND/OR spelling of the view-army test changes its lowering but gives
// 77.9125 normalized before the refresh guard; with the guard it remains
// below the retained ternary's raw-probe score (77.9857 vs 78.6439).

// Historical residual at 78.6458%: retail's frame is 0x14c, ours 0x144;
// retail homes rightMouse in
// the dead message parameter slot while ours uses [ebp-0x20]. Artifact-click
// paths still merge one update_all_slots/SetPointer pair retail keeps separate.
// These cross-TU SetPointer calls cannot be an inliner decision. The apparent
// QuickTown/QuickHero wait difference is an ICF-folded body, not a class error.
// Full sema CFG views still truncate this row at embedded jump-table data;
// use complete sema disassembly or an arm range, not the reported block total.

// The following controls describe their recorded older source baselines.
// Their epilogue/call censuses do not describe the recovered helper model.
// THE FRONT END IS NOW RULED OUT TOO (2026-09-06). `genab run --gen rtm-fe`
// swaps C1XX 12.00.8168 in beside the RTM back end and sweeps all 146
// units: this function's bytes are IDENTICAL on both sides (it is absent
// from build/vc6/fe-generation-verdicts.tsv, which lists every function
// that differs at all), and hero.obj's five functions that DO differ
// (hero::canEquipArtifactInEmptySlot, equip_artifact, remove_artifact,
// THeroScreenWindow::update_slot, update_spell_list) are all back-end-only
// jb/jl loop-guard twins that move AWAY from retail. The captured IL is
// byte-identical between the two front ends apart from its own two-byte
// version word (rtm-generation.md §6), so there is no front-end lever
// here. The merge-set flip is a model gap, not a vintage.

// Retail's three army refresh arms also do NOT pass the status code as the
// constant the arm already knows: each emits
// `mov [gHeroScreenArmySlot],edi / call UpdateArmies / mov
// eax,[gHeroScreenArmySlot] / cmp eax,-1 / jne push 6 / push 5` in front
// of heroWindowManager::BroadcastMessage(0x200, .., 0x7f, 0x4008), at
// fn+0x6c5, fn+0x7e0 and fn+0x8bb - i.e. it RE-READS the global after
// the call and
// selects WIDGET_CLEAR_STATUS(6) / WIDGET_SET_STATUS(5) at run time. The
// values our three compiled arms pass as constants agree with what that select
// produces, so this is a spelling and not a polarity error. Writing it as
// the ternary in both arms costs 74.4733 -> 74.2419, so the select alone
// does not pay: the rest of those two blocks has to converge with it.
// why-branch's current `right_mouse`-as-int suggestion is also rejected:
// it costs 75.4051 -> 71.9404, and retail homes the normalized flag as a
// byte, agreeing with the unsigned-char source and the DC helper arities.
// Consolidating the three duplicated army-refresh tails into a tiny inline
// helper is a second six-statement shrink control (2026-08-21). Passing the
// status as an argument is byte-flat at 75.4051 with 129 branches and 87
// calls; selecting it inside the helper from gHeroScreenArmySlot regresses
// to 74.13 with 128 branches. The shared-tail helper therefore cannot move
// the whole-function cross-jump phase either, and is not retained.
// Conventional release VERIFY is bounded as well (2026-08-21): evaluating
// the header-inline `gpGame->GetCurrHero() == gpCurrentHero` invariant at
// doses 1, 3 and 5 is byte-flat at 75.4051%. The release evaluation is a real
// accessor candidate rather than an elided TRACE/ASSERT arm, but it does not
// move this whole-function cross-jump phase.
// The DC local census is exhausted too (2026-08-21): its only named locals
// are `exitFlag` and `infowin`. The earlier interpretation of exitFlag as
// the base-handler result was disproved by the source-order evidence below.
// Type 0x4D89 proves `infowin` is the block-scoped
// TQuickHeroWindow already constructed in the hero-locator right-click arm.
// Retail likewise constructs and destroys that object in this arm, so neither
// local exposes missing source structure; their identifier spelling cannot
// affect code generation.
// Lead for the next lane (2026-09-04, polish lane 2): the DC dossier's
// `exitFlag` is NOT the base-handler result - it is initialised to 0 in
// the CAdvPopup::WindowHandler call's delay slot, written once (`= 1`)
// in the DISMISS_ID arm when dialogReturn == DIALOG_RETURN_ACCEPT (dc
// line 3594), and tested once after the switch (line 3949: `if
// (exitFlag) { dialogReturn = codeY; codeY = codeX = 10; return 2; }
// return 1;`). Retail's shape agrees: one return-1 epilogue at fn+0x79
// with 64 arms jumping back to it and the return-2 block inline after
// the DISMISS_ID arm. Spelled that way here (townManager::Main closed
// 23 points on the identical device) VC6 does produce the single shared
// epilogue, but places it after the source-last SELECT arm
// (show_hero_skills) instead of retail's MOUSE_MOVE `return 1`, and the
// score falls 75.41 -> 69.34; the current inline `return 2` keeps the
// epilogue at the end and scores higher only because more arms then
// align. What decides where VC6 lands the threaded return-1 block is
// the open question (Main lands it after the TOWN_x arm where retail
// has the selector arm); solve that and this device is worth ~15 pts.
// CENSUS 2026-09-05 (the sema CFG/call/reloc views are UNUSABLE on this row -
// the block builder gives up at the first inline jump table and reports
// "target 24 blocks / 8 calls"; the RAW `sema disasm` of both sides is
// complete, 1431 rows, and is the only usable oracle here).
// Retail emits 15 `NormalDialog` CALLS; this compile emits SIX out of the
// eleven source sites, because our C2 cross-jumps every right-click help arm
// (`test bl,bl / je <exit> / 12 pushes / mov ecx,<help text> / mov edx,4 /
// JMP <shared call>`) while retail ends each arm with its own `call
// NormalDialog / jmp <exit>` - behaviour-catalog D7, cross-jumping we perform
// and retail does not, and the same class as the shared `je` in
// game::ValidateVictoryLossConditions.  Retail also expands
// hero::ViewStat's two dialog sites inline (0x4de1da..0x4de320:
// `add eax,-0x32 / mov cl,[eax+ecx+0x476]`, the 99-clamp, `setge cl`, the
// `or ecx,0x10000` pack and `mov ecx,[4*eax+0x6a7540]`).
// Two independent frame facts at that baseline: retail reserves 0x14c and
// this compile 0x144 - eight bytes short, with no proven missing locals -
// and retail homes `right_mouse` in the DEAD `msg` PARAMETER SLOT [ebp+8]
// with `this` at [ebp-0x18] and localPlayer at [ebp-0x10], where we use
// [ebp-0x20] / [ebp-0x24] / [ebp-0x18].  Retail's shared `return 1` epilogue
// sits at fn+0x7e, immediately after the MOUSE_MOVE arm's `mov eax,1`
// fall-through; ours is threaded to fn+0x128a at the very end.
// ARM ORDER IS NOT THE PROBLEM - MEASURED AND REFUTED 2026-09-05.  A
// standing brief said "the jump-table arm ORDER differs"; it does not.
// Both jump tables were decoded on both sides and they agree exactly.
// The two BYTE index tables are byte-identical (00 01 08 08 ... 08 04 05
// 06 07 and 00 00 00 11 ... 10 10 11 05), so the case-to-arm assignment
// is already right; and sorting each table's targets by address gives the
// SAME arm sequence on both sides - DESELECT 8,7,0,1,5,2,3,4,6 and SELECT
// 3,2,8,9,5,7,6,4,0,1,16,14,15,10,11,12,13,17.  Reordering the `case`
// labels can only make this worse.  Do not spend a round on it.

// AND THE 15-vs-6 NormalDialog CENSUS IS NOT AN INDEPENDENT DEFECT: it is
// the epilogue placement wearing a second face.  Retail's merged `return
// 1` block sits at fn+0x79, as the FALL-THROUGH successor of the
// MOUSE_MOVE arm, and all 64 other exits `jmp` back to it; ours sits at
// fn+0x128a, as the fall-through successor of the SOURCE-LAST arm
// (show_hero_skills).  Because our epilogue is the last block, the last
// arm's `call NormalDialog` + fall-through is a two-instruction tail that
// the six right-click help arms share, so C2's cross-jumper merges all six
// into it (`mov edx,4 / jmp 0x1285`).  Retail's arms end `call
// NormalDialog / jmp 0x5fd9` - the SAME two-instruction tail, six times,
// UNMERGED - purely because their shared successor is far away.  So there
// is exactly ONE decision left in this function, not two: which member of
// the epilogue merge-set C2 emits in place.  Retail keeps the FIRST
// (source-order) `return 1`; we keep the LAST.  Every documented attempt
// (the exitFlag device, caller shrink at four doses, the shared-tail
// helper, the status-code select, `right_mouse` as int, RTM-vs-SP3) moved
// something else and left that decision untouched - the exitFlag device in
// particular DOES produce the single shared epilogue and still places it
// after show_hero_skills (75.41 -> 69.34), which is what proves the
// placement is a separate knob from the merge.
// Two facts that any candidate explanation has to carry: retail's frame is
// 0x14c against our 0x144 (the size alone cannot prove missing locals), and retail
// homes `right_mouse` in the DEAD `msg` parameter slot [ebp+8] while we
// spend a numbered local on it - both consistent with the frame being
// allocated after a different set of blocks survived.
// A third fact that BOUNDS the search: both sides emit exactly TWO `ret 4`
// sites, and the SECOND one (the HERO_NAME arm's `return 2`) is at the same
// place on both - base fn+0x198 against retail fn+0x19b.  So the merge-set
// question is only about which copy of `return 1` survives in place, and
// everything downstream of fn+0x19b is already aligned.
// MEASURED AND REJECTED 2026-09-05: wrapping everything after the MOUSE_MOVE
// arm in an `else` (dropping that arm's own `return 1` so the arm falls into
// a single trailing one - the shape retail's layout literally has, if/body,
// join, else-body) scores 70.97 against 74.22, and the epilogue does NOT
// move: it is still the last block, at fn+0x1291.  So the `else` is not the
// construct that puts retail's join early, and no source bracketing tried so
// far reaches C2's choice of surviving copy.
// The Complete skill popup reads skillLevel directly at both sites, as DC
// does (89.9156%). Fresh C2 tracing admits handle_artifact_click
// but rejects its nested combination predicate at budget 17 versus cb 120;
// update_all_slots/update_slot also has a reciprocal nested frontier. These are
// additional residuals, not evidence of missing locals or a new inline pin.
// The army-slot view test is two guarded disjuncts, not a ternary: retail
// branches on rightMouse into each comparison and duplicates the slot-pick
// tail, where the ternary materialised a setne/sete value (91.27 -> 97.32%).
// rightMouse is a bool: retail pushes its dword home to viewArmy's bool
// parameter unconverted. DC 3775 passes the dismiss test inline as
// viewArmy's argument (3772 clears divideStatus, 3773..3774 are empty); that
// gives retail's 1/0 arms and its `this`/localPlayer frame homes. Alone it
// reshuffled the expanded artifact-click registers (97.33 -> 95.92%);
// together with the skill popup reading msg.codeY directly, as
// UpdateHeroScreenStatusBar does, instead of an unevidenced `code` copy, it
// scores 97.85%. DC 3930 tests the mastery range positively and then
// breaks. getBiography's direct name reads (Mac) give 98.32%. Residual:
// the inlined backpack rotations, disassembly and backpack removal keep the
// inline `this` copy in a second register where we coalesce it with the
// g_currentHero load; ViewStat's arg5/arg6 scheduling; the getBiography
// gpGame load register. Byte-flat: int slot, exitFlag after the base call,
// a nested `nth < numSSs` block, DC-shaped rotate bodies (if-block,
// `temp`, loop on `last`), ViewStat without its statValue local, a positive
// DC 3661 guard around ViewStat, and `!strcmp`; inlining comboType into its
// test costs 97.75%, and indexing disassembly's components per iteration
// drops that body to 78.62%.
VA(0x004dd2d0, 0x143E)
DC_ADDRESS(0x0cf54c, 0xc38)
MAC_ADDRESS(0x0f96b0, 0xf40)  // anchor-bracket + absent-callees
int THeroScreenWindow::WindowHandler(message& msg)
{
    int exitFlag = 0;
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    playerData* localPlayer = gpGame->GetLocalPlayer();
    bool rightMouse;
    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT)
        rightMouse = true;
    else
        rightMouse = false;

    if (msg.id == MESSAGE_MOUSE_MOVE) {
        gpWindowManager->ConvertToHover(msg);
        if (gpWindowManager->lastHover == msg.codeY)
            return MESSAGE_DISPATCH_CONSUME;
        gpWindowManager->lastHover = msg.codeY;
        UpdateHeroScreenStatusBar(&msg);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.id == MESSAGE_KEY_UP
        && (msg.codeX == KEYCODE_LEFT_SHIFT
            || msg.codeX == KEYCODE_RIGHT_SHIFT)) {
        gpWindowManager->lastHover = -1;
        gpInputManager->ForceMouseMove();
    }
    if (msg.id == MESSAGE_KEY_DOWN
        && (msg.codeX == KEYCODE_LEFT_SHIFT
            || msg.codeX == KEYCODE_RIGHT_SHIFT)) {
        gpWindowManager->lastHover = -1;
        gpInputManager->ForceMouseMove();
    }
    if (msg.id != MESSAGE_WIDGET)
        return MESSAGE_DISPATCH_CONSUME;

    gpWindowManager->lastHover = -1;

    switch (msg.codeX) {
    case widget::WIDGET_DESELECT:
        if (rightMouse)
            break;
        switch (msg.codeY) {
        case DISMISS_ID:
            NormalDialog((*g_generalText)[GENERAL_TEXT_DISMISS_HERO_PROMPT], 2, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                exitFlag = 1;
            }
            break;
        case BACKPACK_SCROLL_LEFT_ID:
            g_currentHero->rotate_backpack_left();
            UpdateBackpack();
            DrawWindow(true, 0xffff0001, 0xffff);
            break;
        case BACKPACK_SCROLL_RIGHT_ID:
            g_currentHero->rotate_backpack_right();
            UpdateBackpack();
            DrawWindow(true, 0xffff0001, 0xffff);
            break;
        case SPLIT_ID:
            g_heroScreenArmyStripLive = 1;
            g_currentHero->UpdateArmies();
            DrawWindow(true, 0xffff0001, 0xffff);
            break;
        case FORMATION_LOOSE_ID:
            g_currentHero->formation &= ~hero::GroupedFormation;
            SetupHeroView();
            DrawWindow(true, 0xffff0001, 0xffff);
            break;
        case FORMATION_TIGHT_ID:
            g_currentHero->formation |= hero::GroupedFormation;
            SetupHeroView();
            DrawWindow(true, 0xffff0001, 0xffff);
            break;
        case TACTICS_ID:
            g_currentHero->formation ^= hero::PlacementFormation;
            SetupHeroView();
            DrawWindow(true, 0xffff0001, 0xffff);
            break;
        case QUEST_LOG_ID:
            DoQuestLog(g_currentHero->playerOwner);
            break;
        }
        break;

    case widget::WIDGET_SELECT:
    case widget::WIDGET_RIGHT_SELECT:
        switch (msg.codeY) {
        case PRIMARY_SKILL_0_ID:
        case PRIMARY_SKILL_1_ID:
        case PRIMARY_SKILL_2_ID:
        case PRIMARY_SKILL_3_ID:
            if (g_heroScreenDraggedArtifact.type != eArtifactNone)
                break;
            g_currentHero->ViewStat(msg.codeY - PRIMARY_SKILL_0_ID,
                                            rightMouse);
            break;

        case PORTRAIT_ID:
            if (g_heroScreenDraggedArtifact.type != eArtifactNone)
                break;
            NormalDialog(g_currentHero->getBiography(),
                         rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                     : hero::PRIMARY_STAT_DIALOG_TYPE,
                         -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            break;

        case MORALE_ID:
            if (g_heroScreenDraggedArtifact.type != eArtifactNone)
                break;
            gpGame->ShowMoraleInfo(g_currentHero,
                                   rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                               : hero::PRIMARY_STAT_DIALOG_TYPE);
            break;

        case LUCK_ID:
            if (g_heroScreenDraggedArtifact.type != eArtifactNone)
                break;
            gpGame->ShowLuckInfo(g_currentHero,
                                 rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                             : hero::PRIMARY_STAT_DIALOG_TYPE);
            break;

        case SPECIALTY_LABEL_ID:
        case SPECIALTY_ICON_ID:
        case SPECIALTY_TEXT_ID:
            if (g_heroScreenDraggedArtifact.type != eArtifactNone)
                break;
            strcpy(gText, g_currentHero->GetSpecificAbilityText());
            NormalDialog(gText,
                         rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                     : hero::PRIMARY_STAT_DIALOG_TYPE,
                         -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            break;

        case MANA_LABEL_ID:
        case MANA_TEXT_ID:
        case MANA_ICON_ID:
            {
                if (g_heroScreenDraggedArtifact.type != eArtifactNone)
                    break;
                sprintf(gText, (*g_generalText)[GENERAL_TEXT_HERO_SPELL_POINTS_DETAILS_FORMAT],
                        g_currentHero->name, g_currentHero->mana,
                        g_currentHero->GetMaxMana());
                NormalDialog(gText,
                             rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                         : hero::PRIMARY_STAT_DIALOG_TYPE,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            }
            break;

        case EXPERIENCE_LABEL_ID:
        case EXPERIENCE_TEXT_ID:
        case EXPERIENCE_ICON_ID:
            if (g_heroScreenDraggedArtifact.type != eArtifactNone)
                break;
            sprintf(gText, (*g_generalText)[GENERAL_TEXT_HERO_EXPERIENCE_DETAILS_FORMAT],
                    g_currentHero->Level,
                    hero::GetExperience(g_currentHero->Level + 1),
                    g_currentHero->experience);
            NormalDialog(gText,
                         rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                     : hero::PRIMARY_STAT_DIALOG_TYPE,
                         -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            break;

        case ARMY_SLOT_0_ID:
        case ARMY_SLOT_1_ID:
        case ARMY_SLOT_2_ID:
        case ARMY_SLOT_3_ID:
        case ARMY_SLOT_4_ID:
        case ARMY_SLOT_5_ID:
        case ARMY_SLOT_6_ID:
            {
                long slot = msg.codeY - ARMY_SLOT_0_ID;
                if (!rightMouse
                    && giHeroScreenSrcIndex == HERO_SCREEN_NO_ARMY_SLOT) {
                    if (g_currentHero->heroArmy.m_armies[slot] != eCreatureNone) {
                        giHeroScreenSrcIndex = slot;
                        g_currentHero->HeroScreenUpdate();
                    }
                } else if ((rightMouse
                            && g_currentHero->heroArmy.m_armies[slot]
                                   != eCreatureNone)
                           || (!rightMouse && giHeroScreenSrcIndex == slot)) {
                    g_heroScreenArmyStripLive = 0;
                    gpGame->ViewArmy(g_currentHero->heroArmy, slot, g_currentHero,
                                     NULL, 0x77, 0x14,
                                     !castleOpen
                                         && g_currentHero->heroArmy.GetNumArmies() > 1,
                                     rightMouse);
                    if (!rightMouse)
                        giHeroScreenSrcIndex = HERO_SCREEN_NO_ARMY_SLOT;
                    SetupHeroView();
                    DrawWindow(true, 0xffff0001, 0xffff);
                } else if (!rightMouse && castleOpen) {
                    if (g_currentHero->heroArmy.m_armies[slot] != eCreatureNone) {
                        giHeroScreenSrcIndex = slot;
                        g_currentHero->HeroScreenUpdate();
                    }
                } else if (!rightMouse) {
                    if ((g_heroScreenArmyStripLive
                         || (msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS))
                        && (g_currentHero->heroArmy.m_armies[slot] == eCreatureNone
                            || g_currentHero->heroArmy.m_armies[slot]
                                   == g_currentHero->heroArmy
                                          .m_armies[giHeroScreenSrcIndex])) {
                        g_heroScreenArmyStripLive = 0;
                        g_currentHero->heroArmy.SplitArmy(
                            giHeroScreenSrcIndex, &g_currentHero->heroArmy, slot,
                            0, 0);
                    } else if (g_currentHero->heroArmy.m_armies[slot]
                               == g_currentHero->heroArmy
                                      .m_armies[giHeroScreenSrcIndex]) {
                        g_currentHero->heroArmy.numTroops[slot] +=
                            g_currentHero->heroArmy.numTroops[giHeroScreenSrcIndex];
                        g_currentHero->heroArmy.numTroops[giHeroScreenSrcIndex] = 0;
                        g_currentHero->heroArmy.m_armies[giHeroScreenSrcIndex] =
                            eCreatureNone;
                    } else {
                        g_currentHero->heroArmy.Swap(slot, &g_currentHero->heroArmy,
                                                 giHeroScreenSrcIndex);
                    }
                    giHeroScreenSrcIndex = HERO_SCREEN_NO_ARMY_SLOT;
                    g_currentHero->HeroScreenUpdate();
                }
                if (!rightMouse) {
                    gpWindowManager->lastHover = -1;
                    UpdateHeroScreenStatusBar(&msg);
                }
            }
            break;

        case ARTIFACT_SLOT_0_ID:  case ARTIFACT_SLOT_1_ID:
        case ARTIFACT_SLOT_2_ID:  case ARTIFACT_SLOT_3_ID:
        case ARTIFACT_SLOT_4_ID:  case ARTIFACT_SLOT_5_ID:
        case ARTIFACT_SLOT_6_ID:  case ARTIFACT_SLOT_7_ID:
        case ARTIFACT_SLOT_8_ID:  case ARTIFACT_SLOT_9_ID:
        case ARTIFACT_SLOT_10_ID: case ARTIFACT_SLOT_11_ID:
        case ARTIFACT_SLOT_12_ID: case ARTIFACT_SLOT_13_ID:
        case ARTIFACT_SLOT_14_ID: case ARTIFACT_SLOT_15_ID:
        case ARTIFACT_SLOT_16_ID: case ARTIFACT_SLOT_17_ID:
        case ARTIFACT_SLOT_18_ID:
            handle_artifact_click(msg.codeY, rightMouse);
            break;

        case BACKPACK_SLOT_0_ID: case BACKPACK_SLOT_1_ID:
        case BACKPACK_SLOT_2_ID: case BACKPACK_SLOT_3_ID:
        case BACKPACK_SLOT_4_ID:
            handle_backpack_click(msg.codeY, rightMouse);
            break;

        case HERO_LOCATOR_0_ID: case HERO_LOCATOR_1_ID:
        case HERO_LOCATOR_2_ID: case HERO_LOCATOR_3_ID:
        case HERO_LOCATOR_4_ID: case HERO_LOCATOR_5_ID:
        case HERO_LOCATOR_6_ID: case HERO_LOCATOR_7_ID:
            if (rightMouse) {
                // DC local: infowin.
                TQuickHeroWindow infoWin(
                    gpGame->GetHero(localPlayer->heroes[
                        m_topHero + msg.codeY - HERO_LOCATOR_0_ID]),
                    TQuickHeroWindow::ViewAll);
                infoWin.x = 0x1a4;
                infoWin.y = 0x172;
                infoWin.QuickWindowWait();
                break;
            }
            if (giHeroScreenSrcIndex != HERO_SCREEN_NO_ARMY_SLOT)
                break;
            if (g_heroScreenDraggedArtifact.type != eArtifactNone)
                break;
            g_heroScreenHeroPosition =
                m_topHero + msg.codeY - HERO_LOCATOR_0_ID;
            g_currentHero =
                gpGame->GetHero(localPlayer->heroes[g_heroScreenHeroPosition]);
            SetupHeroView();
            DrawWindow(true, 0xffff0001, 0xffff);
            break;

        case QUEST_LOG_ID:
            if (rightMouse)
                NormalDialog(gAdventureWindowHelp[4].RightClick, 4, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;
        case DISMISS_ID:
            if (rightMouse)
                NormalDialog(g_heroScreen[28], 4, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;
        case FORMATION_LOOSE_ID:
            if (rightMouse)
                NormalDialog(g_heroScreen[29], 4, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;
        case FORMATION_TIGHT_ID:
            if (rightMouse)
                NormalDialog(g_heroScreen[30], 4, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;
        case TACTICS_ID:
            if (rightMouse)
                NormalDialog(g_heroScreen[31], 4, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;
        case SPLIT_ID:
            if (rightMouse)
                NormalDialog(g_heroScreen[32], 4, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;

        default: {
            // Retail 0x4de4fc..0x4de5d4 handles the skill-popup range here.
            // DC show_skills instead calls GetWidget/show; it cannot own
            // this widget-id/rightMouse popup or justify a new wrapper.
            if (g_heroScreenDraggedArtifact.type != eArtifactNone)
                break;
            int nth;
            if (msg.codeY >= THeroScreenWindow::SKILL_ICON_FIRST_ID
                && msg.codeY <= THeroScreenWindow::SKILL_ICON_LAST_ID)
                nth = msg.codeY - THeroScreenWindow::SKILL_ICON_FIRST_ID;
            else if (msg.codeY >= THeroScreenWindow::SKILL_NAME_FIRST_ID
                     && msg.codeY <= THeroScreenWindow::SKILL_NAME_LAST_ID)
                nth = msg.codeY - THeroScreenWindow::SKILL_NAME_FIRST_ID;
            else if (msg.codeY >= THeroScreenWindow::SKILL_LEVEL_FIRST_ID
                     && msg.codeY <= THeroScreenWindow::SKILL_LEVEL_LAST_ID)
                nth = msg.codeY - THeroScreenWindow::SKILL_LEVEL_FIRST_ID;
            else
                break;
            if (nth >= g_currentHero->numSSs)
                break;
            int skill = g_currentHero->GetNthSS(nth);
            // DC 0xd00de/0xd010c index skillLevel directly, although hero.obj
            // keeps jsr calls to get_secondary_skill in IsMobile and
            // get_skill_award; Mac 0xfa524/0xfa58c's byte load cannot tell.
            strcpy(gText,
                   akSSkillTraits[skill]
                       .m_levelNames[g_currentHero->SSLevel[skill] - 1]);
            NormalDialog(gText,
                         rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                     : hero::PRIMARY_STAT_DIALOG_TYPE,
                         -1, -1, 0x14,
                         3 * skill + g_currentHero->SSLevel[skill] + 2,
                         -1, 0, -1, 0, -1, 0);
            break;
        }
        }
        break;
    }

    if (exitFlag) {
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = 10;
        msg.codeX = 10;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// Complete builds one 672x586 page with id0 as its sole background and id1
// as the hero's name, and eight skill icon/name/mastery triples in four
// rows; Dreamcast's ShowWidgets page switch and show_skills scroll arrows
// are gone.
VA(0x004de710, 0x2C52)
DC_ADDRESS(0x0d0184, 0x2a64)
MAC_ADDRESS(0x0fa5f0, 0x78b4)
THeroScreenWindow::THeroScreenWindow()
    : CAdvPopup(0x40, 7, 0x2a0, 0x24a,
                SAVEBACK | DROP_SHADOW)
{
    ResourceManager::del_Spr_from_Cache();  // DC hero.cpp:3965
    m_topHero = 0;
    Widgets.reserve(121);
    m_field64 = Widgets.back();

    const char* backgroundName =
        gpGame->m_gameVersion >= GAME_VERSION_SOD ? "heroscr4.pcx" : "heroscr3.pcx";
    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, 0, backgroundName, 0x800));
    Widgets.push_back(new textWidget(
        0x52, 0x1e, 0xdc, 0x28, NULL, "bigfont.fnt",
        font::HEADING, 0x1, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x52, 0x39, 0xdc, 0x1e, NULL, "medfont.fnt",
        font::PRIMARY, 0x8c, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new bitmapBorder(
        0x13, 0x13, 0x3a, 0x40, 0x2d, NULL, 0x800));
    Widgets.push_back(new textWidget(
        0x14, 0x5b, 0x42, 0x12, NULL, "smalfont.fnt",
        font::HEADING, 0x67, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x5a, 0x5b, 0x42, 0x12, NULL, "smalfont.fnt",
        font::HEADING, 0x68, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xa0, 0x5b, 0x42, 0x12, NULL, "smalfont.fnt",
        font::HEADING, 0x69, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xe6, 0x5b, 0x42, 0x12, NULL, "smalfont.fnt",
        font::HEADING, 0x6a, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x44, 0xb8, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x6b, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x44, 0xe8, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x6c, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xd3, 0xe8, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x6d, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x173, 0x1af, 0x42, 0x28, NULL, "smalfont.fnt",
        font::PRIMARY, 0x6e, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x1ff, 0x1af, 0x42, 0x28, NULL, "smalfont.fnt",
        font::PRIMARY, 0x6f, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x1f, 0x9e, 0x2c, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x2e, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x65, 0x9e, 0x2c, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x2f, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xab, 0x9e, 0x2c, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x30, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xf1, 0x9e, 0x2c, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x31, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new iconWidget(
        0xf, 0x1e5, 0x3a, 0x40, 0x36, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x51, 0x1e5, 0x3a, 0x40, 0x37, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x93, 0x1e5, 0x3a, 0x40, 0x38, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0xd5, 0x1e5, 0x3a, 0x40, 0x39, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x117, 0x1e5, 0x3a, 0x40, 0x3a, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x159, 0x1e5, 0x3a, 0x40, 0x3b, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x19b, 0x1e5, 0x3a, 0x40, 0x3c, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(
        0xf, 0x216, 0x3a, 0x12, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x3d, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x51, 0x216, 0x3a, 0x12, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x3e, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x93, 0x216, 0x3a, 0x12, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x3f, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xd5, 0x216, 0x3a, 0x12, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x40, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x117, 0x216, 0x3a, 0x12, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x41, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x159, 0x216, 0x3a, 0x12, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x42, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x19b, 0x216, 0x3a, 0x12, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x43, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new iconWidget(
        0x20, 0x6f, 0x2a, 0x2a, 0x32, "pskil42.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x66, 0x6f, 0x2a, 0x2a, 0x33, "pskil42.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0xac, 0x6f, 0x2a, 0x2a, 0x34, "pskil42.def",
        0x2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0xf2, 0x6f, 0x2a, 0x2a, 0x35, "pskil42.def",
        0x5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0xf, 0x1e5, 0x3a, 0x40, 0x44, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x51, 0x1e5, 0x3a, 0x40, 0x45, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x93, 0x1e5, 0x3a, 0x40, 0x46, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0xd5, 0x1e5, 0x3a, 0x40, 0x47, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x117, 0x1e5, 0x3a, 0x40, 0x48, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x159, 0x1e5, 0x3a, 0x40, 0x49, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x19b, 0x1e5, 0x3a, 0x40, 0x4a, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x12, 0x114, 0x2c, 0x2c, 0x4f, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0xa1, 0x114, 0x2c, 0x2c, 0x50, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x12, 0x144, 0x2c, 0x2c, 0x51, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0xa1, 0x144, 0x2c, 0x2c, 0x52, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x12, 0x174, 0x2c, 0x2c, 0x53, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0xa1, 0x174, 0x2c, 0x2c, 0x54, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x12, 0x1a4, 0x2c, 0x2c, 0x55, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0xa1, 0x1a4, 0x2c, 0x2c, 0x56, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(
        0x44, 0x12c, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x57, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xd3, 0x12c, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x58, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x44, 0x15b, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x59, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xd3, 0x15b, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x5a, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x44, 0x18b, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x5b, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xd3, 0x18b, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x5c, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x44, 0x1bb, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x5d, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xd3, 0x1bb, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x5e, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x44, 0x118, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x5f, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xd3, 0x118, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x60, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x44, 0x148, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x61, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xd3, 0x148, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x62, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x44, 0x178, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x63, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xd3, 0x178, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x64, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x44, 0x1a8, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x65, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xd3, 0x1a8, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x66, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new iconWidget(
        0x1bc, 0x16, 0x2c, 0x2c, 0x15, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1f7, 0xea, 0x2c, 0x2c, 0x16, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1bc, 0x48, 0x2c, 0x2c, 0x17, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x13e, 0x3d, 0x2c, 0x2c, 0x18, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1f1, 0xb0, 0x2c, 0x2c, 0x19, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1bc, 0x7b, 0x2c, 0x2c, 0x1a, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x16e, 0x3d, 0x2c, 0x2c, 0x1b, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x221, 0xb0, 0x2c, 0x2c, 0x1c, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1c2, 0x11f, 0x2c, 0x2c, 0x1d, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x13e, 0x87, 0x2c, 0x2c, 0x1e, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x14e, 0xb9, 0x2c, 0x2c, 0x1f, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x15e, 0xec, 0x2c, 0x2c, 0x20, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x16e, 0x11f, 0x2c, 0x2c, 0x21, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1f3, 0x16, 0x2c, 0x2c, 0x22, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x221, 0x16, 0x2c, 0x2c, 0x23, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x221, 0x44, 0x2c, 0x2c, 0x24, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x221, 0x72, 0x2c, 0x2c, 0x25, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x221, 0x12f, 0x2c, 0x2c, 0x26, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    if (gpGame->m_gameVersion >= GAME_VERSION_SOD)
        Widgets.push_back(new iconWidget(
            0x13c, 0x11f, 0x2c, 0x2c, 0x27, "artifact.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1bc, 0x16, 0x2c, 0x2c, 0x2, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1f7, 0xea, 0x2c, 0x2c, 0x3, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1bc, 0x48, 0x2c, 0x2c, 0x4, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x13e, 0x3d, 0x2c, 0x2c, 0x5, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1f1, 0xb0, 0x2c, 0x2c, 0x6, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1bc, 0x7b, 0x2c, 0x2c, 0x7, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x16e, 0x3d, 0x2c, 0x2c, 0x8, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x221, 0xb0, 0x2c, 0x2c, 0x9, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1c2, 0x11f, 0x2c, 0x2c, 0xa, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x13e, 0x87, 0x2c, 0x2c, 0xb, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x14e, 0xb9, 0x2c, 0x2c, 0xc, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x15e, 0xec, 0x2c, 0x2c, 0xd, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x16e, 0x11f, 0x2c, 0x2c, 0xe, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1f3, 0x16, 0x2c, 0x2c, 0xf, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x221, 0x16, 0x2c, 0x2c, 0x10, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x221, 0x44, 0x2c, 0x2c, 0x11, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x221, 0x72, 0x2c, 0x2c, 0x12, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x221, 0x12f, 0x2c, 0x2c, 0x13, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    if (gpGame->m_gameVersion >= GAME_VERSION_SOD)
        Widgets.push_back(new iconWidget(
            0x13c, 0x11f, 0x2c, 0x2c, 0x14, "artifact.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x152, 0x165, 0x2c, 0x2c, 0x28, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x180, 0x165, 0x2c, 0x2c, 0x29, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1ae, 0x165, 0x2c, 0x2c, 0x2a, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x1dc, 0x165, 0x2c, 0x2c, 0x2b, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x20a, 0x165, 0x2c, 0x2c, 0x2c, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0xb6, 0xb8, 0x2c, 0x2c, 0x74, "imrlb.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0xf0, 0xb8, 0x2c, 0x2c, 0x75, "ilckb.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x12, 0xb4, 0x2c, 0x2c, 0x76, "un44.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x13, 0xe5, 0x2a, 0x2a, 0x77, "pskil42.def",
        0x4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0xa2, 0xe5, 0x2a, 0x2a, 0x78, "pskil42.def",
        0x3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        0x25d, 0x7, 0x3a, 0x40, 0x8d, "crest58.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new bitmapBorder(
        0x263, 0x57, 0x30, 0x20, 0x82, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        0x263, 0x8d, 0x30, 0x20, 0x83, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        0x263, 0xc3, 0x30, 0x20, 0x84, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        0x263, 0xf9, 0x30, 0x20, 0x85, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        0x263, 0x12f, 0x30, 0x20, 0x86, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        0x263, 0x165, 0x30, 0x20, 0x87, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        0x263, 0x19b, 0x30, 0x20, 0x88, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        0x263, 0x1d1, 0x30, 0x20, 0x89, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        0x263, 0x57, 0x30, 0x20, 0x8a, "hpsyyy.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(
        0x8, 0x22f, 0x290, 0x13, 0x72, "HeroBar.pcx", 0x800));
    Widgets.push_back(new textWidget(
        0x8, 0x22f, 0x290, 0x13, NULL, "smalfont.fnt",
        font::PRIMARY, 0x73, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x44, 0xcc, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x8b, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0x44, 0xfc, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x70, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        0xd3, 0xfc, 0x5a, 0x12, NULL, "smalfont.fnt",
        font::PRIMARY, 0x71, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new button(
        0x21b, 0x207, 0x36, 0x20, 0x7f, "hsbtns9.def",
        0, 0x1, false, 0, 0x2));
    Widgets.push_back(new button(
        0x13b, 0x1ae, 0x34, 0x24, 0x80, "hsbtns4.def",
        0, 0x1, false, 0x10, 0x2));
    Widgets.push_back(new button(
        0x1c6, 0x1ae, 0x34, 0x24, 0x81, "hsbtns2.def",
        0, 0x1, false, 0x20, 0x2));
    button* exitButton = new button(
        0x262, 0x204, 0x34, 0x24, EXIT_ID, "hsbtns.def",
        0, 0x1, true, 0x1c, 0x2);
    exitButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(exitButton);
    Widgets.push_back(new button(
        0x13a, 0x164, 0x16, 0x2e, 0x4d, "hsbtns3.def",
        0, 0x1, false, 0x4b, 0x2));
    Widgets.push_back(new button(
        0x237, 0x164, 0x16, 0x2e, 0x4e, "hsbtns5.def",
        0, 0x1, false, 0x4d, 0x2));
    Widgets.push_back(new button(
        0x1e1, 0x1e3, 0x36, 0x20, 0x7a, "hsbtns6.def",
        0, 0x1, false, 0x26, 0x2));
    Widgets.push_back(new button(
        0x1e1, 0x207, 0x36, 0x20, 0x7c, "hsbtns7.def",
        0, 0x1, false, 0x14, 0x2));
    Widgets.push_back(new button(
        0x21b, 0x1e3, 0x36, 0x20, 0x7e, "hsbtns8.def",
        0, 0x1, false, 0x30, 0x2));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

#if 0  // @carcass

// Canonical body and VA: include/button.h.
VA_COMPGEN(0x004e1520, 0x21, SCALAR_DELETING_DTOR, THeroScreenWindow)

#endif  // @carcass

VA(0x004e1550, 0xA2)
DC_ADDRESS(0x0d2be8, 0x98)
MAC_ADDRESS(0x101ea4, 0xfc)
THeroScreenWindow::~THeroScreenWindow()
{
    if (g_heroScreenDraggedArtifact.type != eArtifactNone) {
        g_currentHero->GiveArtifact(g_heroScreenDraggedArtifact, 0, 0);
        g_heroScreenDraggedArtifact.type = eArtifactNone;
        gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
    }

    giHeroScreenSrcIndex = -1;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

VA(0x004e1600, 0xCB)
DC_ADDRESS(0x0d2c80, 0xa2)
MAC_ADDRESS(0x101fa0, 0x110)
void THeroScreenWindow::UpdateHeroLocator(int iWhich)
{
    playerData* localPlayer = gpGame->GetLocalPlayer();
    if (iWhich >= localPlayer->numHeroes) {
        WidgetClearStatus(iWhich + HERO_LOCATOR_0_ID, widget::WIDGET_ACTIVE);
        return;
    }

    hero* displayedHero = gpGame->GetHero(
        localPlayer->heroes[m_topHero + iWhich]);
    const char* portraitName =
        akHeroTraits[displayedHero->portrait].m_small_portrait_name;
    union {
        const char* m_pointer;
        int m_value;
    } portraitMessage;
    portraitMessage.m_pointer = portraitName;
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_IMAGE,
                     iWhich + HERO_LOCATOR_0_ID, portraitMessage.m_value);

    if (m_topHero + iWhich == g_heroScreenHeroPosition) {
        WidgetSetStatus(0x8a, widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_Y, 0x8a,
                         0x57 + 54 * iWhich);
    }
}

// E:\gamedcs\hero.cpp:4231
DC_ADDRESS(0x0d2d24, 0x32)
MAC_ADDRESS(0x1020b0, 0x5c)
void THeroScreenWindow::UpdateHeroLocators()
{
    WidgetClearStatus(0x8a,
                      widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    for (int locator = 0; locator < 8; locator++)
        UpdateHeroLocator(locator);
}

VA(0x004e16d0, 0x130)
DC_ADDRESS(0x0d2d58, 0x128)
MAC_ADDRESS(0x10210c, 0x224)
void hero::UpdateStats()
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.m_extraText = gText;

    for (int i = 0; i < kNumPrimarySkills; i++) {
        sprintf(gText, "%d", g_currentHero->GetPrimarySkill(i));
        msg.codeY = i + 0x2e;
        g_heroScreenWindow->BroadcastMessage(msg);
    }

    int luckFrame = limit(-3, GetLuck(NULL, false, true), 3) + 3;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = 0x75;
    msg.extra = luckFrame;
    g_heroScreenWindow->BroadcastMessage(msg);

    int moraleFrame = limit(-3, GetMorale(NULL, false, true), 3) + 3;
    msg.codeY = 0x74;
    msg.extra = moraleFrame;
    g_heroScreenWindow->BroadcastMessage(msg);
}

VA(0x004e1800, 0x24F)
DC_ADDRESS(0x0d2e80, 0x230)
MAC_ADDRESS(0x102330, 0x27c)
int HeroView(int iHeroID, int bNoDismiss, int bAlreadyFaded, unsigned char bQuickView)
{
    g_heroScreenNoDismiss = bNoDismiss;
    g_heroScreenHeroId = iHeroID;
    g_heroScreenDraggedArtifact.type = eArtifactNone;
    g_heroScreenArmyStripLive = 0;
    gpAdvManager->TrimLoopingSounds(4);

    g_currentHero = gpGame->GetHero(iHeroID);

    g_heroScreenWindow = new THeroScreenWindow();
    if (!g_heroScreenWindow)
        MemError();
    SetWinText(g_heroScreenWindow, g_heroScreenWinText);

    if (g_currentPlayer->IsLocalHuman()
        && g_currentPlayer->m_currHeroId == g_currentHero->id) {
        type_point position = g_currentHero->get_location();
        NewmapCell* cell = gpAdvManager->GetCell(position);
        if (cell->type != HERO || !cell->is_trigger)
            gpAdvManager->DemobilizeCurrHero(false, false);
    }

    playerData* localPlayer = gpGame->GetLocalPlayer();
    g_heroScreenHeroPosition = localPlayer->FindHero(g_currentHero->id);
    g_heroScreenWindow->SetupHeroView();

    if (bQuickView) {
        gpWindowManager->DoQuickView(g_heroScreenWindow);
    } else {
        g_heroScreenWindow->DoModal(false);
        gpAdvManager->Reseed(0, 0);
    }
    delete g_heroScreenWindow;

    if (gpWindowManager->dialogReturn == g_dialogReturnDismissHero) {
        g_currentHero->Deallocate(true, false);
        if (!bAlreadyFaded) {
            gpAdvManager->FizzleCenter(0);
            gpAdvManager->UpdateRadar(true, true, false, false, false);
            gpAdvManager->advWindow->UpdateHeroLocators(-1, true, true);
        }
        return 1;
    }
    g_currentHero->maxMobility =
        g_currentHero->GetMobility();
    g_currentHero = NULL;
    return 0;
}

VA(0x004e1a50, 0x7BB)
DC_ADDRESS(0x0d30b0, 0x630)
MAC_ADDRESS(0x1025ac, 0x918)
void THeroScreenWindow::SetupHeroView()
{
    int noDismiss = g_heroScreenNoDismiss;
    if (g_currentHero->obscures_town())
        noDismiss = 1;
    if (gpGame->sMapHeader.m_lossCondition.CheckForDefeatedHeroLoss(g_currentHero))
        noDismiss = 1;

    playerData* localPlayer = gpGame->GetLocalPlayer();

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.qualifier = 0;
    msg.mouseX = 0;
    msg.mouseY = 0;
    msg.extra = 0;
    msg.window = NULL;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    BroadcastMessage(msg);

    strcpy(gText, g_currentHero->name);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 0x1;
    msg.m_extraText = gText;
    BroadcastMessage(msg);

    sprintf(gText,
            (*g_generalText)[GENERAL_TEXT_HERO_LEVEL_CLASS_FORMAT],
            g_currentHero->Level, g_currentHero->getClassName());
    msg.codeY = 0x8c;
    msg.m_extraText = gText;
    BroadcastMessage(msg);

    if (castleOpen) {
        WidgetClearStatus(0x8a, widget::WIDGET_DRAWN);
    } else {
        UpdateHeroLocators();
    }

    msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.extra = widget::WIDGET_DRAWN;
    for (int slotIcon = 0; slotIcon < armyGroup::ARMY_GROUP_SLOT_COUNT; slotIcon++) {
        msg.codeY = slotIcon + ARMY_SLOT_0_ID;
        BroadcastMessage(msg);
    }

    if (!noDismiss && !castleOpen &&
        (localPlayer->numTowns || localPlayer->numHeroes != 1)) {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, DISMISS_ID,
                         widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, DISMISS_ID,
                         widget::WIDGET_DIMMED_NODRAW);
    } else {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, DISMISS_ID,
                         widget::WIDGET_DIMMED_NODRAW);
    }

    union {
        const char* m_pointer;
        int m_value;
    } portraitMessage;
    portraitMessage.m_pointer =
        akHeroTraits[g_currentHero->portrait].m_large_portrait_name;
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_IMAGE, PORTRAIT_ID,
                     portraitMessage.m_value);

    g_currentHero->UpdateStats();

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = SPECIALTY_ICON_ID;
    msg.extra = g_currentHero->id;
    BroadcastMessage(msg);

    sprintf(gText, g_heroSpecificAbilities[g_currentHero->id].m_shortText);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = SPECIALTY_TEXT_ID;
    msg.m_extraText = gText;
    BroadcastMessage(msg);

    sprintf(gText, "%d", g_currentHero->experience);
    msg.codeY = EXPERIENCE_TEXT_ID;
    BroadcastMessage(msg);

    if (g_currentHero->formation & hero::GroupedFormation) {
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.codeY = FORMATION_TIGHT_ID;
        msg.extra = widget::WIDGET_HIGHLIGHTED;
        BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.codeY = FORMATION_LOOSE_ID;
        BroadcastMessage(msg);
    } else {
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.codeY = FORMATION_LOOSE_ID;
        msg.extra = widget::WIDGET_HIGHLIGHTED;
        BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.codeY = FORMATION_TIGHT_ID;
        BroadcastMessage(msg);
    }

    if (g_currentHero->HasSecondarySkill(eSecSkillBattleTactics)) {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, TACTICS_ID,
                         widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, TACTICS_ID,
                         widget::WIDGET_DIMMED_NODRAW);
        if (g_currentHero->formation & hero::PlacementFormation)
            BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, TACTICS_ID,
                             widget::WIDGET_HIGHLIGHTED);
        else
            BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, TACTICS_ID,
                             widget::WIDGET_HIGHLIGHTED);
    } else {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, TACTICS_ID,
                         widget::WIDGET_DIMMED_NODRAW);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, TACTICS_ID,
                         widget::WIDGET_HIGHLIGHTED);
    }

    sprintf(gText, "%d/%d", g_currentHero->mana,
            g_currentHero->GetMaxMana());
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MANA_TEXT_ID;
    msg.m_extraText = gText;
    BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = 0x8d;
    if (g_currentHero->playerOwner == -1)
        msg.extra = 8;
    else
        msg.extra = g_currentHero->playerOwner;
    BroadcastMessage(msg);

    g_currentHero->UpdateArmies();

    for (int i = 0; i < 8; i++) {
        if (i < g_currentHero->numSSs) {
            int skill = g_currentHero->GetNthSS(i);

            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            msg.codeY = i + SKILL_ICON_FIRST_ID;
            msg.extra = skill * 3
                + g_currentHero->SSLevel[skill] + 2;
            BroadcastMessage(msg);

            strcpy(gText, akSSkillTraits[skill].m_name);
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = i + SKILL_NAME_FIRST_ID;
            msg.m_extraText = gText;
            BroadcastMessage(msg);

            strcpy(gText,
                   gSecondarySkillLevels[
                       g_currentHero->SSLevel[skill] - 1]);
            msg.codeY = i + SKILL_LEVEL_FIRST_ID;
            BroadcastMessage(msg);

            msg.codeX = widget::WIDGET_SET_STATUS;
            msg.codeY = i + SKILL_ICON_FIRST_ID;
            msg.extra = widget::WIDGET_DRAWN;
            BroadcastMessage(msg);
            msg.codeY = i + SKILL_NAME_FIRST_ID;
            msg.extra = widget::WIDGET_DRAWN;
            BroadcastMessage(msg);
            msg.codeY = i + SKILL_LEVEL_FIRST_ID;
            msg.extra = widget::WIDGET_DRAWN;
            BroadcastMessage(msg);
        } else {
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.codeY = i + SKILL_ICON_FIRST_ID;
            msg.extra = widget::WIDGET_DRAWN;
            BroadcastMessage(msg);
            msg.codeY = i + SKILL_NAME_FIRST_ID;
            msg.extra = widget::WIDGET_DRAWN;
            BroadcastMessage(msg);
            msg.codeY = i + SKILL_LEVEL_FIRST_ID;
            msg.extra = widget::WIDGET_DRAWN;
            BroadcastMessage(msg);
        }
    }

    update_all_slots();
    UpdateBackpack();

    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.codeY = SPLIT_ID;
    msg.extra = widget::WIDGET_DIMMED_NODRAW;
    BroadcastMessage(msg);

    if (!g_currentPlayer->IsLocalHuman()) {
        GetWidget(ARMY_SLOT_0_ID)->enable(0);
        GetWidget(ARMY_SLOT_1_ID)->enable(0);
        GetWidget(ARMY_SLOT_2_ID)->enable(0);
        GetWidget(ARMY_SLOT_3_ID)->enable(0);
        GetWidget(ARMY_SLOT_4_ID)->enable(0);
        GetWidget(ARMY_SLOT_5_ID)->enable(0);
        GetWidget(ARMY_SLOT_6_ID)->enable(0);
        GetWidget(SPLIT_ID)->enable(0);
        GetWidget(DISMISS_ID)->enable(0);
        GetWidget(FORMATION_LOOSE_ID)->enable(0);
        GetWidget(FORMATION_TIGHT_ID)->enable(0);
        GetWidget(TACTICS_ID)->enable(0);
        GetWidget(EXIT_ID)->enable(1);
    }
}

VA(0x004e2210, 0x3F)
DC_ADDRESS(0x0d36e0, 0x50)
void hero::SetSS(int iWhichSS, int iLevelToSet)
{
    if (iLevelToSet == 0) {
        TakeSS(iWhichSS, 3);
        return;
    }
    if (SSLevel[iWhichSS] == 0) {
        GiveSS(iWhichSS, iLevelToSet);
        return;
    }
    SSLevel[iWhichSS] = iLevelToSet;
}

VA(0x004e2250, 0x76)
DC_ADDRESS(0x0d3730, 0x8e)
int hero::TakeSS(int iWhichSS, int iNumLevelsToTake)
{
    int oldLevel = SSLevel[iWhichSS];
    if (SSLevel[iWhichSS] > 0) {
        SSLevel[iWhichSS] -= iNumLevelsToTake;
        if (SSLevel[iWhichSS] < 0)
            SSLevel[iWhichSS] = 0;
        if (SSLevel[iWhichSS] == 0) {
            for (int i = 0; i < kNumSecSkills; i++) {
                if (SSOrder[i] > SSOrder[iWhichSS])
                    SSOrder[i]--;
            }
            SSOrder[iWhichSS] = 0;
            numSSs--;
        }
    }
    return oldLevel - SSLevel[iWhichSS];
}

VA(0x004e22d0, 0x61)
DC_ADDRESS(0x0d37c0, 0x70)
MAC_ADDRESS(0x102ec4, 0x98)
int hero::GiveSS(int iWhichSS, int iNumLevelsToGive)
{
    assert(iWhichSS >= 0
        && iWhichSS < sizeof(m_skillLevel) / sizeof(m_skillLevel[0]));
    int oldLevel = SSLevel[iWhichSS];
    if (SSLevel[iWhichSS] > 0) {
        SSLevel[iWhichSS] += iNumLevelsToGive;
    } else {
        if (numSSs < kNumSecSkillsPerHero) {
            SSLevel[iWhichSS] = iNumLevelsToGive;
            SSOrder[iWhichSS] = numSSs + 1;
            numSSs++;
        }
    }
    if (SSLevel[iWhichSS] > 3)
        SSLevel[iWhichSS] = 3;
    return SSLevel[iWhichSS] - oldLevel;
}

// The DC formal type is non-const, and its source body tests skillOrder.
// E:\gamedcs\hero.cpp:4689
DC_ADDRESS(0x0d38d8, 0x12)
MAC_ADDRESS(0x103018, 0x20)
bool hero::HasSecondarySkill(int iWhich)
{
    return SSOrder[iWhich] > 0;
}

VA(0x004e2340, 0x2A)
DC_ADDRESS(0x0d3830, 0x44)
MAC_ADDRESS(0x102f5c, 0x4c)
int hero::CreatureTypeCount(int creatureType)
{
    int count = 0;
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
        if (heroArmy.m_armies[slot] == creatureType && heroArmy.numTroops[slot] > 0)
            count++;
    }
    return count;
}

VA(0x004e2370, 0x26)
DC_ADDRESS(0x0d3874, 0x3a)
MAC_ADDRESS(0x102fa8, 0x38)
void hero::UpgradeCreatures(int sourceCreatureType, int destCreatureType)
{
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
        if (heroArmy.m_armies[slot] == sourceCreatureType)
            heroArmy.m_armies[slot] = destCreatureType;
    }
}

VA(0x004e23a0, 0x27)
DC_ADDRESS(0x0d38b0, 0x28)
MAC_ADDRESS(0x102fe0, 0x38)
int hero::GetNthSS(int iWhich)
{
    for (int skill = 0; skill < kNumSecSkills; skill++) {
        if (SSOrder[skill] == iWhich + 1)
            return skill;
    }
    return -1;
}

VA(0x004e23d0, 0x176)
DC_ADDRESS(0x0d38ec, 0xea)
MAC_ADDRESS(0x103038, 0x198)
void hero::TransferArtifacts(hero* src)
{
    if (!src)
        return;
    type_artifact artifact;
    for (int slot = 0; slot < kNumArtifactSlots + 1; slot++) {
        artifact = src->equipped[slot];
        if (artifact.type == eArtifactNone ||
            artifact.type == eArtifactHolyGrail ||
            artifact.type == eArtifactSpellbook ||
            artifact.type == eArtifactCatapult ||
            artifact.type == eArtifactBallista ||
            artifact.type == eArtifactAmmoCart ||
            artifact.type == eArtifactFirstAidTent)
            continue;
        if (!add_to_backpack(artifact, -1))
            return;
        src->remove_artifact(slot);
    }
    for (int index = HERO_BACKPACK_CAPACITY - 1; index >= 0; index--) {
        artifact = src->backpack[index];
        if (artifact.type == eArtifactNone ||
            artifact.type == eArtifactHolyGrail ||
            artifact.type == eArtifactSpellbook ||
            artifact.type == eArtifactCatapult ||
            artifact.type == eArtifactBallista ||
            artifact.type == eArtifactAmmoCart ||
            artifact.type == eArtifactFirstAidTent)
            continue;
        if (!add_to_backpack(artifact, -1))
            return;
        src->remove_backpack_artifact(index);
    }
}

// Can `artifact` be worn in `slot` (or, with slot -1, in ANY of the 19)?
// NOT EH-bearing: retail leaves all four bitset::_Xran sites out of line,
// so no throw is expanded and no /GX frame is needed.

// The redundant-looking DOUBLE capacity check in each block is real. The
// empty-mask fold at +0x321 (`test eax,eax / je <continue>`) only exists
// because a FIRST `worn >= capacity` test precedes the `capacity -
// occupied` one; with capacity 0 VC6 folds it to always-taken. Do not
// simplify it away. `worn` is UNSIGNED - retail compares it with `jbe`
// and every later bound with `jae`, which is what bitset::count()'s
// size_t return gives.

// The component loop is a do/while on purpose. Retail emits
// `components.test(component)`'s bitset<144>::_Xran bounds check as its own
// UNSIGNED guard at the top of the body (`cmp esi,0x1200 / jb <body>`, 0x1200
// = 144*32 strength-reduced onto the akArtifactTraits offset) with the loop's
// exit test rotated to the bottom; a top-tested `for` lets VC6 merge the
// guard into the signed exit test and fold the throw away. The same do/while
// on the other three `component < 144` loops in this file (update_spell_list,
// equip_artifact, removeArtifact) is byte-flat: VC6 already rotates those.
// The two component-capacity failures set slotFits and break the component
// scan; a false result continues the enclosing slot scan. The retail
// capacity checks and one spared component establish the result, without
// inventing a source helper. The initial mask test is the canonical
// artifactAllowedInSlot helper, which VC6 expands byte-identically.
// Mac 0x1033d8 snapshots the component count before count(), then reloads
// counts[componentClass] for the increment at 0x10348c; keep that value
// lifetime instead of a reference. Mac 0x103238/0x1032e4/0x10344c expands
// the canonical equipped-record reader before each id load (vacancy plus
// both capacity scans), hence getArtifact at these read-only sites.
// Failed probes (measured before the body matched): testing the exhausted
// component index, a do/while or top-tested for(;;) outer loop with an
// explicit break, and explicit outer-loop break/return exits all lose;
// signed/unsigned snapshots, an unsigned count array, positive capacity arms
// and eligible-slot nesting are byte-flat.
VA(0x004e2550, 0x2EC)
MAC_ADDRESS(0x1031d0, 0x308)  // retail-only, hero member, ret 8
unsigned char hero::canEquipArtifactInEmptySlot(long artifact, long slot)
{
    if (gpGame->getGameVersion() < GAME_VERSION_SOD && slot == EQUIPPED_SLOT_SOD_MISC)
        return 0;

    long remaining = 1;
    if (slot == -1) {
        slot = 0;
        remaining = kNumArtifactSlots + 1;
    }

    bool found = false;
    if (remaining != 0) {
        do {
            bool skipSlot = false;
            if (get_artifact(TArtifactSlot(slot)).type != eArtifactNone)
                skipSlot = true;
            else if (!artifactAllowedInSlot(TArtifact(artifact), TArtifactSlot(slot)))
                skipSlot = true;
            else {
                int slotClass = akArtifactSlotTraits[slot].m_type;
                unsigned int worn = m_artifactSlotCounts[slotClass];
                if (worn > 0) {
                    std::bitset<kNumArtifactSlots + 1> classSlots = g_artifactSlotMasks[slotClass];
                    size_t capacity = classSlots.count();
                    if (worn >= capacity)
                        skipSlot = true;
                    else {
                        int occupied = 0;
                        for (int i = 0; i < kNumArtifactSlots + 1; i++) {
                            if (classSlots[i] &&
                                get_artifact(TArtifactSlot(i)).type != eArtifactNone)
                                occupied++;
                        }
                        if (worn >= capacity - occupied)
                            skipSlot = true;
                    }
                }

                if (!skipSlot) {
                    int combination = akArtifactTraits[artifact].m_comboType;
                    if (combination != -1) {
                        int counts[15];
                        const unsigned char* src = m_artifactSlotCounts;
                        int* dst = counts;
                        for (; src != m_artifactSlotCounts + 15; ++dst, ++src)
                            *dst = *src;

                        const std::bitset<kNumArtifacts>& components =
                            g_combinationArtifacts[combination].m_components;
                        bool keptSlot = false;
                        bool slotFits = true;
                        int component = 0;
                        do {
                            if (!components.test(component))
                                continue;
                            int componentClass =
                                akArtifactTraits[component].m_allowableSlotMask;
                            if (componentClass
                                    == akArtifactTraits[artifact].m_allowableSlotMask
                                && !keptSlot) {
                                keptSlot = true;
                                continue;
                            }
                            int componentCount = counts[componentClass];
                            std::bitset<kNumArtifactSlots + 1> classSlots =
                                g_artifactSlotMasks[componentClass];
                            size_t capacity = classSlots.count();
                            if (componentCount >= capacity) {
                                slotFits = false;
                                break;
                            }
                            int occupied =
                                (akArtifactTraits[artifact].m_allowableSlotMask
                                 == componentClass) ? 1 : 0;
                            for (int i = 0; i < kNumArtifactSlots + 1; i++) {
                                if (classSlots[i] &&
                                    get_artifact(TArtifactSlot(i)).type != eArtifactNone)
                                    occupied++;
                            }
                            if (componentCount >= capacity - occupied) {
                                slotFits = false;
                                break;
                            }
                            counts[componentClass]++;
                        } while (++component < kNumArtifacts);
                        if (!slotFits)
                            skipSlot = true;
                    }
                }
            }
            if (!skipSlot) {
                found = true;
                break;
            }
            ++slot;
        } while (--remaining != 0);
    }
    if (found)
        return 1;
    return 0;
}

// The wrapper: it validates the physical slot against the artifact's
// allowable-slot class, then hands the real work to hero::canEquipArtifactInEmptySlot -
// but when the slot is already occupied it SAVES the displaced record,
// removes it, runs the attempt, and puts the displaced artifact back
// whatever the answer was. The restore runs on BOTH paths: the image's EH
// metadata proves a catch-all `try` around the second attempt, whose
// handler restores and rethrows; the normal-path restore is repeated below.
// The slot's record is bound once, at entry, ahead of the placement gate.
VA(0x004e2840, 0x1B5)
MAC_ADDRESS(0x1034d8, 0x124)  // retail-only, hero member, ret 8
unsigned char hero::canReplaceArtifactInSlot(long artifact, long slot)
{
    const type_artifact& current = get_artifact(TArtifactSlot(slot));
    if (!artifactAllowedInSlot(TArtifact(artifact), TArtifactSlot(slot)))
        return 0;

    if (current.type == eArtifactNone)
        return canEquipArtifactInEmptySlot(artifact, slot);

    type_artifact displaced = current;
    remove_artifact(slot);
    unsigned char accepted;
    try {
        accepted = canEquipArtifactInEmptySlot(artifact, slot);
    } catch (...) {
        equip_artifact(displaced, slot);
        throw;
    }
    equip_artifact(displaced, slot);
    return accepted;
}

// Original public ?equip_artifact@hero@@QAA_NABUtype_artifact@@J@Z
// proves bool and const-reference formals. Complete dereferences the
// supplied record without a null branch.
VA(0x004e2a00, 0x1C7)
DC_ADDRESS(0x0d39d8, 0xf6)
MAC_ADDRESS(0x1035fc, 0x258)
bool hero::equip_artifact(const type_artifact& artifact, long slot)
{
    if (slot == -1) {
        slot = 0;
        while (1) {
            if (slot >= kNumArtifactSlots + 1)
                return false;
            if (canEquipArtifactInEmptySlot(artifact.type, slot))
                break;
            ++slot;
        }
    } else {
        if (!canEquipArtifactInEmptySlot(artifact.type, slot))
            return false;
    }

    equipped[slot].type = artifact.type;
    equipped[slot].spell = artifact.spell;

    if (artifact.type == eArtifactTitansThunder
        && equipped[eArtifactSlotSpellbook].type == eArtifactNone) {
        type_artifact spellbook(eArtifactSpellbook);
        equip_artifact(spellbook, eArtifactSlotSpellbook);
    }

    bool updateSpells = false;
    int combinationIndex =
        akArtifactTraits[artifact.type].m_comboType;
    if (combinationIndex != -1) {
        const std::bitset<kNumArtifacts>& components =
            g_combinationArtifacts[combinationIndex].m_components;
        bool keptSlot = false;
        for (int component = 0; component < kNumArtifacts; component++) {
            if (components.test(component)) {
                for (int skill = 0; skill < kNumPrimarySkills; skill++)
                    AdjustPrimarySkill(skill,
                        g_artifactPrimarySkillBonuses[component][skill]);
                updateSpells = updateSpells
                    || akArtifactTraits[component].m_givesSpells;
                int componentSlot =
                    akArtifactTraits[component].m_allowableSlotMask;
                if (componentSlot
                        == akArtifactTraits[artifact.type]
                               .m_allowableSlotMask
                    && !keptSlot)
                    keptSlot = true;
                else
                    m_artifactSlotCounts[componentSlot]++;
            }
        }
    }

    for (int skill = 0; skill < kNumPrimarySkills; skill++)
        AdjustPrimarySkill(skill,
            g_artifactPrimarySkillBonuses[artifact.type][skill]);

    if (updateSpells
        || akArtifactTraits[artifact.type].m_givesSpells)
        update_spell_list();
    return true;
}

// E:\gamedcs\hero.cpp:4919
// Dismantling a combination artifact removes every component's four primary
// skill bonuses, maintains the per-slot counts (preserving the one component
// that occupies the assembled artifact's slot), then removes the assembled
// artifact's own bonuses. The spell list is rebuilt if either the assembled
// artifact or any component affects it.

// Retail uses the DC-named AdjustPrimarySkill call and resets the whole
// record through type_artifact(eArtifactNone).
VA(0x004e2bd0, 0x174)
DC_ADDRESS(0x0d3ad0, 0xa2)
MAC_ADDRESS(0x103854, 0x200)  // anchor-bracket
void hero::remove_artifact(long slot)
{
    type_artifact artifact = equipped[slot];
    if (artifact.type == eArtifactNone)
        return;

    bool updateSpells = false;
    int combinationIndex =
        akArtifactTraits[artifact.type].m_comboType;
    if (combinationIndex != -1) {
        const std::bitset<kNumArtifacts>& components =
            g_combinationArtifacts[combinationIndex].m_components;
        bool keptSlot = false;
        for (int component = 0; component < kNumArtifacts; component++) {
            if (components.test(component)) {
                for (int skill = 0; skill < kNumPrimarySkills; skill++)
                    AdjustPrimarySkill(skill,
                        -g_artifactPrimarySkillBonuses[component][skill]);
                updateSpells = updateSpells
                    || akArtifactTraits[component].m_givesSpells;
                int componentSlot =
                    akArtifactTraits[component].m_allowableSlotMask;
                if (componentSlot
                        == akArtifactTraits[artifact.type].m_allowableSlotMask
                    && !keptSlot)
                    keptSlot = true;
                else
                    m_artifactSlotCounts[componentSlot]--;
            }
        }
    }

    equipped[slot] = type_artifact(eArtifactNone);
    for (int skill = 0; skill < kNumPrimarySkills; skill++)
        AdjustPrimarySkill(skill,
            -g_artifactPrimarySkillBonuses[artifact.type][skill]);
    if (updateSpells
        || akArtifactTraits[artifact.type].m_givesSpells)
        update_spell_list();
}

VA(0x004e2d50, 0x7E)
DC_ADDRESS(0x0d3b74, 0x76)
MAC_ADDRESS(0x103a54, 0xb0)
void hero::remove_backpack_artifact(short slot)
{
    if (backpack[slot].type == -1)
        return;
    long last = get_last_backpack_index();
    while (slot < last) {
        backpack[slot] = backpack[slot + 1];
        slot++;
    }
    backpack[slot].type = eArtifactNone;
    backpack_count--;
}

// Original public ?remove_artifact@hero@@QAA_NW4TArtifact@@@Z
// proves the by-id bool result; the slot overload remains void.
VA(0x004e2dd0, 0xFC)
DC_ADDRESS(0x0d3bec, 0x78)
MAC_ADDRESS(0x103b04, 0xd4)
bool hero::remove_artifact(TArtifact artifact)
{
    if (artifact == eArtifactSpellScroll)
        return false;
    long last = get_last_backpack_index();
    short slot;
    for (slot = 0; slot <= last; slot++) {
        if (backpack[slot].type == artifact) {
            remove_backpack_artifact(slot);
            return true;
        }
    }
    for (slot = 0; slot < kNumArtifactSlots + 1; slot++) {
        if (equipped[slot].type == artifact) {
            remove_artifact(slot);
            return true;
        }
    }
    return false;
}

VA(0x004e2ed0, 0xB2)
DC_ADDRESS(0x0d3c64, 0x98)
MAC_ADDRESS(0x103bd8, 0x9c)
std::string hero::get_backpack_error(TArtifact artifact) const
{
    if (backpack_count >= HERO_BACKPACK_CAPACITY) {
        return std::string((*g_generalText)[GENERAL_TEXT_BACKPACK_FULL]);
    }
    return format_string((*g_generalText)[GENERAL_TEXT_BACKPACK_ARTIFACT_FORMAT],
                         akArtifactTraits[artifact].m_name);
}

// Original public ?add_to_backpack@hero@@QAA_NABUtype_artifact@@J@Z
// has the same bool/reference contract. Retail copies the complete
// record after the capacity, war-machine and occupied-slot checks.
VA(0x004e2f90, 0xD1)
DC_ADDRESS(0x0d3cfc, 0xe8)
MAC_ADDRESS(0x103c74, 0x134)
bool hero::add_to_backpack(const type_artifact& artifact, long slot)
{
    if (backpack_count >= HERO_BACKPACK_CAPACITY)
        return false;
    if (artifact.type == eArtifactCatapult ||
        artifact.type == eArtifactBallista ||
        artifact.type == eArtifactAmmoCart ||
        artifact.type == eArtifactFirstAidTent)
        return false;
    if (slot < 0) {
        for (slot = 0; slot < HERO_BACKPACK_CAPACITY; slot++) {
            if (backpack[slot].type == -1)
                break;
        }
    }
    if (backpack[slot].type != -1) {
        long last = get_last_backpack_index();
        for (long i = last; i >= slot; i--)
            backpack[i + 1] = backpack[i];
    }
    backpack[slot] = artifact;
    backpack_count++;
    return true;
}

// E:\gamedcs\hero.cpp:5044
// The `else if` shape is exact - the owner-is-not-the-local-player
// branch and the still-holding-the-combination branch BOTH fall into the
// `!player.isHuman` arm, and a zero `bAnnounce` skips both arms while
// still reaching the assembledCombinations store. `player` is
// materialised BEFORE the `bAnnounce` test (retail leas it first); the
// second half re-derives the same address inline, so it is spelled out
// rather than reusing the reference. `owner >= 0 && owner < 8` is
// written twice because retail tests it twice, 8-bit both times.
// `prompt` must be a NAMED local: its _Tidy runs AFTER the dialogReturn
// block, not at the end of the NormalDialog full-expression.

// Mac GiveArtifact calls the retained hasCombinationArtifactComponents body at 0xf83ec. Its
// four Mac callers and complete copy/clear/none body establish the existing
// canonical helper boundary. VC6 expands the source call here, as retail
// does: Windows similarity rises from 79.8138% to 83.25%, and the first
// bitset<12>::_Xran now agrees. The helper's own Windows body stays exact.
// A temporary inline_depth(0) at this call site was not retained; it made
// bitset<144>::any a call but lowered Windows 79.8138% to 76.3360% and
// expanded more string/EH paths. The remaining bounds/string call decisions
// require a natural source or compiler-state explanation.
// Earlier direct-scan residual (MAX 76.3360%, rechecked 2026-09-07): retail
// keeps the first bitset<12>::_Xran out of line and expands two later bounds
// failures. The candidate expanded the first throw, adding an EH state and
// growing the frame from 0x64 to 0x78. The retained bitset<144> set/any pins
// reproduced those two retail calls; removing both expanded them (64.9514%).
// Controls on the current TU: reading through a const bitset<12> subscript,
// either a cast or a named reference, is byte-identical at 76.3360%; direct
// test() is 72.2875%. Removing both pins with the const read gives 64.5870%.
// Neither constness nor removing the pins restores the first _Xran boundary.
// The first write uses the bitset proxy assignment (old control 75.1012 ->
// 76.3360); the later write stays set(). Earlier site pins on the read also
// de-inlined its parent accessor and GetLocalPlayerGamePos, losing ground.
// Earlier discarded release-elided call carriers changed several exception
// expansions together and supplied no proof of a missing source invariant.
// DC's older GiveArtifact has no combination-assembly path; it proves only
// the equipment/backpack and end-check helper boundaries here. The remaining
// per-site inlining decision needs positive Complete/VC6 evidence.
// The shared helper's `none()` and proxy-clear spellings preserve its exact
// Windows body and make VC6 retain `bitset<144>::any` in this expanded caller.
// Mac's placed-result join and repeated trait lookup after owner checks then
// yield a 752-byte candidate (retail 752) with all 17 named calls aligned.
// Moving player acquisition before the scan falls to 85.0445%. A header
// isHuman body removes its retained game body and expands
// town::buy_building's retained call.
// Prompt copy and destructor order agree on Mac; retain their lifetime.
// Original public ?GiveArtifact@hero@@QAAXABUtype_artifact@@H_N@Z proves
// the artifact reference independently of the older return/flag contracts.
// Complete and Mac unconditionally forward that record to EquipArtifact
// before reading its id; no caller supplies a null artifact. Complete adds
// a placement result and uses its two byte flags for assembly announcements
// and victory checking. DC instead names int bCheckEnd and bool equip_it;
// retain the desktop result and flag behavior while restoring the reference.
// Retail and Mac index gpGame->m_players[playerOwner] without get_player's guard
// and test the human byte in place: Mac 0x103f74 is `lbz; cmplwi; bne`, not
// its retained playerData::IsHuman body (0xcdbf0, which normalizes), and
// neither compiler can expand that out-of-line function across units, so
// both builds read the field here.
// DC 5049..5052 is one braced `if (CheckForArtifactWin())` with no
// bCheckEnd test (scope depth 1 at the if, 3 inside its braces, against
// 1 -> 2 for line 5046's unbraced arm); Complete's flag joins that guard.
// Mac 0x104010..0x104034 reloads the artifact's combination type after the
// owner tests, so the store repeats the trait read instead of naming it.
// The component test joins the owner condition. With the guard-free row
// the replay needs caller cb 515..518 for the first bitset<12>::_Xran's
// out_of_range constructor to expand as retail does; this form measures 517
// (531 with the component test nested and both guards braced separately).
// FLAGGED FOR CLEANUP (lever accepted for 100%, 2026-11-28): the owner row
// and human byte are read directly instead of through getPlayer()/IsHuman();
// keeping both helpers measures 95.49% (getPlayer only 96.13%).
VA(0x004e3070, 0x339)
DC_ADDRESS(0x0d3de4, 0x5c)
MAC_ADDRESS(0x103da8, 0x2f0)
unsigned char hero::GiveArtifact(const type_artifact& artifact,
                                 unsigned char announce,
                                 unsigned char checkEnd)
{
    unsigned char placed;
    if (equip_artifact(artifact, -1)) {
        placed = 1;
        if (gpGame->getGameVersion() >= 2) {
            int targetCombo =
                akArtifactTraits[artifact.type].m_targetCombo;
            if (targetCombo != -1 && playerOwner >= 0 && playerOwner < kNumPlayers
                && hasCombinationArtifactComponents(targetCombo)) {
                playerData& player = gpGame->player[playerOwner];
                if (announce) {
                    if (playerOwner == gpGame->GetLocalPlayerGamePos() &&
                        !player.m_assembledCombinations[targetCombo]) {
                        int assembled =
                            g_combinationArtifacts[targetCombo].m_artifactId;
                        std::string prompt = format_string(
                            (*g_generalText)[GENERAL_TEXT_COMBINATION_ARTIFACT_ASSEMBLY_PROMPT_FORMAT],
                            akArtifactTraits[assembled].m_name);
                        NormalDialog(prompt.c_str(), 2, -1, -1, 8,
                                     assembled, -1, 0, -1, 0, -1, 0);
                        if (gpWindowManager->dialogReturn ==
                            DIALOG_RETURN_ACCEPT)
                            assembleCombinationArtifact(targetCombo, -1);
                    } else if (!player.isHuman) {
                        assembleCombinationArtifact(targetCombo, -1);
                    }
                }
                player.m_assembledCombinations[targetCombo] = true;
            }
        }
    } else {
        placed = add_to_backpack(artifact, -1);
    }
    if (!placed)
        return 0;

    if (akArtifactTraits[artifact.type].m_comboType != -1
        && playerOwner >= 0 && playerOwner < kNumPlayers)
        gpGame->player[playerOwner].m_assembledCombinations[
            akArtifactTraits[artifact.type].m_comboType] = true;

    if (checkEnd
        && gpGame->sMapHeader.m_victoryCondition.CheckForArtifactWin()) {
        CheckEndGame(0);
    }
    return 1;
}

// Original: hero::GiveRandomArtifact; hero.cpp:5064
DC_ADDRESS(0x0d3e40, 0x46)
int hero::GiveRandomArtifact()
{
    type_artifact artifact(gpGame->GetRandomArtifactId(
        ArtifactClassTreasure | ArtifactClassMinor | ArtifactClassMajor));
    if (artifact.type == eArtifactNone)
        GiveResource(GOLD, 1000);
    else
        GiveArtifact(artifact, 1, 1);
    return artifact.type;
}

// Original DC public ?GiveExperience@hero@@QAAHHH_N@Z proves the final
// parameter is bool. Both experience helpers are inlined here.
VA(0x004e33b0, 0x24A)
DC_ADDRESS(0x0d3e88, 0x130)
MAC_ADDRESS(0x104098, 0x18c)
int hero::GiveExperience(int howMuch, int bCheckLevel,
                         bool show_cap_window)
{
    int entryLevel = Level;
    if (gpGame->sMapHeader.m_maxHeroLevel > 0) {
        int cap = GetExperience(gpGame->sMapHeader.m_maxHeroLevel);
        if (experience + howMuch > cap) {
            if (experience < cap) {
                experience = cap;
                if (bCheckLevel)
                    CheckLevel();
            }
            if (experience > cap)
                experience = cap;
            if (static_cast<unsigned char>(show_cap_window)
                && gpGame->IsLocalHuman(playerOwner)) {
                std::string text =
                    format_string((*g_generalText)[GENERAL_TEXT_HERO_EXPERIENCE_LIMIT_FORMAT], name);
                NormalDialog(text.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_EXPERIENCE, 0, -1, 0, -1, 0, -1, 0);
            }
            return 0;
        }
    }

    experience += howMuch;
    int newLevel = GetLevel(experience);
    if (bCheckLevel)
        CheckLevel();
    return newLevel - entryLevel;
}

VA(0x004e3600, 0xB2)
DC_ADDRESS(0x0d3fb8, 0xb8)
MAC_ADDRESS(0x104224, 0x128)
void hero::GiveResource(int whichRes, int howMuch)
{
    if (whichRes >= 0 && whichRes <= NUM_RESOURCES - 1) {
        gpGame->player[playerOwner].resources[whichRes] += howMuch;
        if (gpGame->player[playerOwner].resources[whichRes] < 0)
            gpGame->player[playerOwner].resources[whichRes] = 0;
    }

    if (&gpGame->player[playerOwner] == g_currentPlayer
        && gpAdvManager->status == baseManager::STATUS_ACTIVE)
        gpAdvManager->advWindow->UpdateResourceDisplay(true, true);

    gpGame->IsHuman(playerOwner);
}

// The mastery-scaled getters below (getLuck through GetFirstAidFactor, and
// GetHeroSpellBonus) test the hero's specialty row by indexing the table
// afresh for each field: Mac reloads id and the table reference for the
// type and the subject reads, and DC records no row reference, so no
// `ability` alias. Their mastery reads go through Hero.h's get_secondary_skill
// (Mac's paired lbz/extsb per read). VC6 folds both, so Windows is unchanged.
// Original DC GetLuck/GetMorale publics end QBAHPBV1@_N1@Z: both flags
// are bool; the debug byte primitives are their lowered representation.
VA(0x004e36c0, 0x2E8)
DC_ADDRESS(0x0d4070, 0x18c)
MAC_ADDRESS(0x10434c, 0x300)
int hero::GetLuck(const hero* otherHero, bool on_cursed_ground,
                  bool apply_limits) const
{
    if (!(flags & HERO_FLAG_CHEAT_LUCK)) {
        if (on_cursed_ground)
            return 0;
        if (IsWieldingArtifact(eArtifactHourglassOfTheEvilHour) ||
            (otherHero &&
             otherHero->IsWieldingArtifact(
                 eArtifactHourglassOfTheEvilHour)))
            return 0;
    }

    int luck = g_luckBonuses[get_secondary_skill(eSecSkillLuck)];
    if (get_secondary_skill(eSecSkillLuck) > eMasteryNone) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillLuck)
            luck = static_cast<long>((Level * 0.05f + 1.0f) * luck);
    }

    if (IsWieldingArtifact(eArtifactPendantOfCourage))
        luck += 3;
    if (IsWieldingArtifact(eArtifactStillEyeOfTheDragon))
        luck++;
    if (IsWieldingArtifact(eArtifactCloverOfFortune))
        luck++;
    if (IsWieldingArtifact(eArtifactCardsOfProphecy))
        luck++;
    if (IsWieldingArtifact(eArtifactLadybirdOfLuck))
        luck++;

    if (playerOwner >= 0) {
        // Direct row, not getPlayer(): DC GetLuck has no get_player call.
        playerData& player = gpGame->player[playerOwner];
        for (int i = 0; i < player.numTowns; i++) {
            town* ownedTown = gpGame->GetTown(player.towns[i]);
            if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true) &&
                ownedTown->townType == TOWN_RAMPART) {
                luck += 2;
                break;
            }
        }
    }

    luck += luckBonus;
    if (flags & HERO_FLAG_CHEAT_LUCK)
        luck += 500;
    return apply_limits ? limit(-3, luck, 3) : luck;
}

VA(0x004e39b0, 0x2A9)
DC_ADDRESS(0x0d41fc, 0x194)
MAC_ADDRESS(0x10464c, 0x2b8)
int hero::GetMorale(const hero* otherHero, bool on_cursed_ground,
                    bool apply_limits) const
{
    int morale;

    if (on_cursed_ground)
        return 0;

    morale = g_leadershipBonuses[get_secondary_skill(eSecSkillLeadership)];
    if (get_secondary_skill(eSecSkillLeadership) > eMasteryNone) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillLeadership)
            morale = static_cast<long>((Level * 0.05f + 1.0f) * morale);
    }

    if (IsWieldingArtifact(eArtifactPendantOfCourage))
        morale += 3;
    if (IsWieldingArtifact(eArtifactStillEyeOfTheDragon))
        morale++;
    if (IsWieldingArtifact(eArtifactBadgeOfCourage))
        morale++;
    if (IsWieldingArtifact(eArtifactCrestOfValor))
        morale++;
    if (IsWieldingArtifact(eArtifactGlyphOfGallantry))
        morale++;

    if (playerOwner >= 0) {
        playerData& player = *get_player();
        for (int i = 0; i < player.numTowns; i++) {
            town* ownedTown = gpGame->GetTown(player.towns[i]);
            if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true) &&
                ownedTown->townType == TOWN_CASTLE) {
                morale += 2;
                break;
            }
        }
    }

    morale += moraleBonus;
    if (flags & HERO_FLAG_CHEAT_MORALE)
        morale += 500;
    return apply_limits ? limit(-3, morale, 3) : morale;
}

VA(0x004e3c60, 0x70)
MAC_ADDRESS(0x104904, 0x84)  // MAC_ABSTRACTION_FROM(tokens1:1e1c32ce6d8d,53.0303): canonical Hero.h:981 getSecondarySkill reads replace the direct packed-mastery loads; same lbz/extsb tests, but the inline boundary grows the CW frame by 16 bytes.
TCreatureType hero::getNecromancyCreature()
{
    if (IsWieldingArtifact(eArtifactCloakOfTheUndeadKing)) {
        if (get_secondary_skill(eSecSkillNecromancy) >= 3)
            return eCreatureLich;
        if (get_secondary_skill(eSecSkillNecromancy) >= 2)
            return eCreatureWight;
        if (get_secondary_skill(eSecSkillNecromancy) >= 1)
            return eCreatureWalkingDead;
    }
    return eCreatureSkeleton;
}

// Dreamcast hero.cpp:5364 calls town::HasBuilding for the Necropolis bonus.
VA(0x004e3cd0, 0x268)
DC_ADDRESS(0x0d4390, 0x112)
MAC_ADDRESS(0x104988, 0x280)
float hero::GetNecromancyFactor(unsigned char apply_limit) const
{
    float factor = g_necromancyFactors[get_secondary_skill(eSecSkillNecromancy)];
    if (get_secondary_skill(eSecSkillNecromancy) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillNecromancy)
            factor = (Level * 0.05f + 1.0f) * factor;

        if (IsWieldingArtifact(eArtifactAmuletOfTheUndertaker))
            factor += 0.05f;
        if (IsWieldingArtifact(eArtifactVampiresCowl))
            factor += 0.1f;
        if (IsWieldingArtifact(eArtifactDeadMansBoots))
            factor += 0.15f;

        if (playerOwner >= 0) {
            playerData& player = *get_player();
            for (int i = 0; i < player.numTowns; i++) {
                town* ownedTown = gpGame->GetTown(player.towns[i]);
                if (ownedTown->townType == TOWN_NECROPOLIS) {
                    if (ownedTown->HasBuilding(EXTRA_0_ID, true))
                        factor += 0.1f;
                    if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true))
                        factor += 0.2f;
                }
            }
        }
    } else if (IsWieldingArtifact(eArtifactCloakOfTheUndeadKing)) {
        factor += 0.3f;
    }

    if (apply_limit && factor > 1.0f)
        factor = 1.0f;
    return factor;
}

VA(0x004e3f40, 0x12F)
DC_ADDRESS(0x0d44a4, 0xbc)
MAC_ADDRESS(0x104c08, 0x138)
int hero::GetMysticismBonus() const
{
    int bonus = g_mysticismBonuses[get_secondary_skill(eSecSkillMysticism)];
    if (get_secondary_skill(eSecSkillMysticism) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillMysticism) {
            bonus = (Level * 0.05f + 1.0f) * bonus;
            bonus++;
        }
    }
    if (IsWieldingArtifact(eArtifactCharmOfMana))
        bonus++;
    if (IsWieldingArtifact(eArtifactTalismanOfMana))
        bonus += 2;
    if (IsWieldingArtifact(eArtifactMysticOrbOfMana))
        bonus += 3;
    return bonus;
}

VA(0x004e4070, 0xEF)
DC_ADDRESS(0x0d4560, 0x78)
MAC_ADDRESS(0x104d40, 0x11c)
int hero::GetVisibility() const
{
    int visibility = g_scoutingVisibility[get_secondary_skill(eSecSkillScouting)];
    if (get_secondary_skill(eSecSkillScouting) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillScouting)
            visibility = (Level * 0.05f + 1.0f) * visibility;
    }
    if (IsWieldingArtifact(eArtifactSpeculum))
        visibility++;
    if (IsWieldingArtifact(eArtifactSpyglass))
        visibility++;
    return visibility;
}

VA(0x004e4160, 0x143)
DC_ADDRESS(0x0d45d8, 0x8c)
MAC_ADDRESS(0x104e5c, 0x114)
float hero::GetArcheryFactor() const
{
    float factor = g_archeryFactors[get_secondary_skill(eSecSkillArchery)];
    if (get_secondary_skill(eSecSkillArchery) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillArchery)
            factor = (Level * 0.05f + 1.0f) * factor;
        if (IsWieldingArtifact(eArtifactBowOfElvenCherrywood))
            factor = factor + 0.05f;
        if (IsWieldingArtifact(eArtifactBowstringOfTheUnicornsMane))
            factor = factor + 0.1f;
        if (IsWieldingArtifact(eArtifactAngelFeatherArrows))
            factor = factor + 0.15f;
    }
    return factor;
}

VA(0x004e42b0, 0x60)
DC_ADDRESS(0x0d4664, 0x44)
MAC_ADDRESS(0x104f70, 0x90)
float hero::GetOffenseFactor() const
{
    float factor = g_offenseFactors[get_secondary_skill(eSecSkillOffense)];
    if (get_secondary_skill(eSecSkillOffense) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillOffense)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return factor;
}

VA(0x004e4310, 0x7D)
DC_ADDRESS(0x0d46a8, 0x4e)
MAC_ADDRESS(0x105000, 0xa8)
float hero::GetDefenseFactor() const
{
    float factor = g_defenseFactors[get_secondary_skill(eSecSkillDefense)];
    if (get_secondary_skill(eSecSkillDefense) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillDefense)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    if (factor > 1.0f)
        factor = 1.0f;
    return 1.0f - factor;
}

VA(0x004e4390, 0x89)
DC_ADDRESS(0x0d46f8, 0x6e)
MAC_ADDRESS(0x1050a8, 0xf8)
int hero::GetEstatesBonus() const
{
    int bonus = g_estatesGold[get_secondary_skill(eSecSkillEstates)];
    if (get_secondary_skill(eSecSkillEstates) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillEstates)
            bonus = static_cast<int>((Level * 0.05f + 1.0f) * bonus);
    }
    if (g_heroSpecificAbilities[id].m_type == eHeroAbilityResource
        && static_cast<int>(g_heroSpecificAbilities[id].m_skill) == GOLD)
        bonus += 350;
    return bonus;
}

VA(0x004e4420, 0x15A)
DC_ADDRESS(0x0d4768, 0xc4)
MAC_ADDRESS(0x1051a0, 0x124)
float hero::GetEagleEyeChance() const
{
    float factor = g_eagleEyeFactors[get_secondary_skill(eSecSkillEagleEye)];
    if (get_secondary_skill(eSecSkillEagleEye) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillEagleEye)
            factor = (Level * 0.05f + 1.0f) * factor;
        if (IsWieldingArtifact(eArtifactBirdOfPerception))
            factor = factor + 0.05f;
        if (IsWieldingArtifact(eArtifactStoicWatchman))
            factor = factor + 0.1f;
        if (IsWieldingArtifact(eArtifactEmblemOfCognizance))
            factor = factor + 0.15f;
    }
    if (factor > 1.0f)
        factor = 1.0f;
    return factor;
}

VA(0x004e4580, 0x15C)
DC_ADDRESS(0x0d482c, 0x9a)
MAC_ADDRESS(0x1052c4, 0x128)
float hero::GetSurrenderCostFactor() const
{
    float factor = g_diplomacyFactors[get_secondary_skill(eSecSkillDiplomacy)];
    if (get_secondary_skill(eSecSkillDiplomacy) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillDiplomacy)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    if (IsWieldingArtifact(eArtifactStatesmansMedal))
        factor = factor + 0.1f;
    if (IsWieldingArtifact(eArtifactDiplomatsRing))
        factor = factor + 0.1f;
    if (IsWieldingArtifact(eArtifactAmbassadorsSash))
        factor = factor + 0.1f;
    if (factor > 0.9f)
        factor = 0.9f;
    return 1.0f - factor;
}

VA(0x004e46e0, 0x15C)
DC_ADDRESS(0x0d48c8, 0x96)
MAC_ADDRESS(0x1053ec, 0x128)
float hero::GetMagicResistanceFactor() const
{
    float factor = g_magicResistanceFactors[get_secondary_skill(eSecSkillMagicResistance)];
    if (get_secondary_skill(eSecSkillMagicResistance) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillMagicResistance)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    if (IsWieldingArtifact(eArtifactGarnitureOfInterference))
        factor = factor + 0.05f;
    if (IsWieldingArtifact(eArtifactSurcoatOfCounterpoise))
        factor = factor + 0.1f;
    if (IsWieldingArtifact(eArtifactBootsOfPolarity))
        factor = factor + 0.15f;
    if (factor > 1.0f)
        factor = 1.0f;
    return 1.0f - factor;
}

VA(0x004e4840, 0x66)
DC_ADDRESS(0x0d4960, 0x48)
MAC_ADDRESS(0x105514, 0x98)
float hero::GetExperienceBonusFactor() const
{
    float factor = g_learningFactors[get_secondary_skill(eSecSkillLearning)];
    if (get_secondary_skill(eSecSkillLearning) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillLearning)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return factor + 1.0f;
}

// E:\gamedcs\hero.cpp:5709.
DC_ADDRESS(0x0d49a8, 0x48)
MAC_ADDRESS(0x1055ac, 0x98)
float hero::GetLogisticsFactor() const
{
    float factor = g_logisticsFactors[get_secondary_skill(eSecSkillLogistics)];
    if (get_secondary_skill(eSecSkillLogistics) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillLogistics)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return factor + 1.0f;
}

// E:\gamedcs\hero.cpp:5734.
DC_ADDRESS(0x0d49f0, 0x4e)
MAC_ADDRESS(0x105644, 0x8c)
long hero::GetNavigationFactor() const
{
    long movement = move_constants.m_sea[get_secondary_skill(eSecSkillNavigation)];
    if (get_secondary_skill(eSecSkillNavigation) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillNavigation)
            movement += Level * move_constants.m_sea[0] / 20;
    }
    return movement;
}

// Original: hero::GetSorceryFactor; hero.cpp:5758
DC_ADDRESS(0x0d4a40, 0x48)
MAC_ADDRESS(0x1056d0, 0x98)
float hero::GetSorceryFactor() const
{
    float factor = g_sorceryFactors[get_secondary_skill(eSecSkillSorcery)];
    if (get_secondary_skill(eSecSkillSorcery) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillSorcery)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return factor + 1.0f;
}

VA(0x004e48b0, 0x66)
DC_ADDRESS(0x0d4a88, 0x80)
MAC_ADDRESS(0x105768, 0x98)
float hero::GetIntelligenceFactor() const
{
    float factor = g_intelligenceFactors[get_secondary_skill(eSecSkillIntelligence)];
    if (get_secondary_skill(eSecSkillIntelligence) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillIntelligence)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return factor + 1.0f;
}

VA(0x004e4920, 0x66)
DC_ADDRESS(0x0d4b08, 0x48)
MAC_ADDRESS(0x105800, 0x98)
float hero::GetFirstAidFactor() const
{
    float factor = g_firstAidFactors[get_secondary_skill(eSecSkillFirstAid)];
    if (get_secondary_skill(eSecSkillFirstAid) > 0) {
        if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && g_heroSpecificAbilities[id].m_skill == eSecSkillFirstAid)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return factor + 1.0f;
}

// Original ?GetMobility@hero@@QBAH_N@Z proves the Boolean movement mode.
VA(0x004e4990, 0x3F6)
DC_ADDRESS(0x0d4b50, 0x210)
MAC_ADDRESS(0x105898, 0x348)
int hero::GetMobility(bool sea_movement) const
{
    if (flags & HERO_FLAG_CHEAT_MOVEMENT)
        return 1000000;

    int mobility;
    if (sea_movement) {
        mobility = GetNavigationFactor();

        if (playerOwner != -1)
            mobility += gpGame->MineTypesOwned(playerOwner, 100) *
                        move_constants.m_lighthouseBonus;

        if (IsWieldingArtifact(eArtifactSeaCaptainsHat))
            mobility += move_constants.m_lighthouseBonus;

        for (unsigned int t = 0; t < gpGame->townPool.size(); t++) {
            if (gpGame->townPool[t].townType == TOWN_CASTLE &&
                gpGame->townPool[t].HasBuilding(SPECIAL_BUILDING_ID, false))
                mobility += move_constants.m_lighthouseBonus;
        }

        if (IsWieldingArtifact(eArtifactNecklaceOfOceanGuidance))
            mobility += move_constants.m_oceanGuidanceBonus;
    } else {
        int slowest = 20;
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
            int creature = heroArmy.m_armies[slot];
            if (creature != eCreatureNone) {
                int speed = akCreatureTypeTraits[creature].speed;
                if (g_heroSpecificAbilities[id].m_type == eHeroAbilityCreature) {
                    if (creature == g_heroSpecificAbilities[id].m_creature)
                        speed++;
                    else if (g_heroSpecificAbilities[id].m_creature !=
                                 eCreatureBallista &&
                             creature == gpGame->upgradedCreatureType(
                                 g_heroSpecificAbilities[id].m_creature))
                        speed++;
                }
                if (speed < slowest)
                    slowest = speed;
            }
        }

        mobility = move_constants.m_land[slowest];
        mobility = static_cast<int>(mobility * GetLogisticsFactor());

        if (IsWieldingArtifact(eArtifactBootsOfSpeed))
            mobility += move_constants.m_bootsOfSpeedBonus;
        if (IsWieldingArtifact(eArtifactEquestriansGloves))
            mobility += move_constants.m_equestriansGlovesBonus;
        if (flags & HERO_FLAG_VISITED_STABLES)
            mobility += g_stablesMovementBonus;
    }

    // Likely original bug (retail behaviour, kept): the bound is 6, not
    // kNumPlayers, so computer players 6 and 7 never get the hard-difficulty
    // movement bonus.
    if (playerOwner >= 0 && playerOwner < 6 && !gpGame->IsHuman(playerOwner) &&
        gpGame->sSetup.difficulty > 2) {
        mobility += 75;
        // Not getPlayer(): DC GetMobility has no get_player call, and there
        // is no owner guard after isHuman.
        if (gpGame->player[playerOwner].personality == AI_PERSONALITY_AGGRESSIVE)
            mobility += 50;
    }
    return mobility;
}

// DC 5933 tests the boat flag inline.
VA(0x004e4d90, 0x12)
DC_ADDRESS(0x0d4d60, 0x50)
MAC_ADDRESS(0x105be0, 0x38)
int hero::GetMobility() const
{
    return GetMobility((flags & HERO_FLAG_IN_BOAT) != 0);
}

VA(0x004e4db0, 0x10D)
DC_ADDRESS(0x0d4db0, 0x40)
MAC_ADDRESS(0x105c18, 0x94)
int hero::GetSpellDurationBonus() const
{
    int bonus = 0;
    if (IsWieldingArtifact(eArtifactCollarOfConjuring))
        bonus++;
    if (IsWieldingArtifact(eArtifactRingOfConjuring))
        bonus += 2;
    if (IsWieldingArtifact(eArtifactCapeOfConjuring))
        bonus += 3;
    if (IsWieldingArtifact(eArtifactRingOfTheMagi))
        bonus += 50;
    return bonus;
}

VA(0x004e4ec0, 0xD6)
MAC_ADDRESS(0x105cac, 0x1b0)
TAdventureObjectType hero::getSpecialTerrainObjectType()
{
    type_point point = get_location();

    type_point invalid(-1, -1, -1);

    if (invalid == point)
        return NOTHING;

    const NewmapCell* cell = gpGame->get_cell(point);
    return cell->get_special_terrain();
}

VA(0x004e4fa0, 0xD7)
DC_ADDRESS(0x0d4df0, 0x5a)
MAC_ADDRESS(0x105e5c, 0x1b0)
inline int hero::get_special_terrain() const
{
    type_point location = get_location();
    if (location == type_point(-1, -1, -1))
        return MAGIC_TERRAIN_INVALID;
    NewmapCell* cell = gpGame->get_cell(location);
    return cell->getMagicTerrainType();
}

VA(0x004e5080, 0x7D)
DC_ADDRESS(0x0d4e4c, 0x1c)
MAC_ADDRESS(0x10600c, 0x84)
TSkillMastery hero::get_spell_level(SpellID spell, int magicTerrain) const
{
    if (spell == eSpellArmageddon
        && IsWieldingArtifact(eArtifactArmageddonsBlade))
        return eMasteryExpert;
    return GetSpellSchoolLevel(akSpellTraits[spell].m_school, magicTerrain);
}

VA(0x004e5100, 0xBC)
DC_ADDRESS(0x0d4e68, 0x68)
MAC_ADDRESS(0x106090, 0xf8)
TSkillMastery hero::GetSpellSchoolLevel(TSpellSchool schoolMask,
                                        int magicTerrain) const
{
    TSpellSchool terrainSchool = const_invalid_school;
    switch (magicTerrain) {
    case MAGIC_TERRAIN_MAGIC_PLAINS:
        terrainSchool = eSchoolAll;
        break;
    case MAGIC_TERRAIN_LUCID_POOLS:
        terrainSchool = eSchoolWater;
        break;
    case MAGIC_TERRAIN_FIERY_FIELDS:
        terrainSchool = eSchoolFire;
        break;
    case MAGIC_TERRAIN_ROCKLANDS:
        terrainSchool = eSchoolEarth;
        break;
    case MAGIC_TERRAIN_MAGIC_CLOUDS:
        terrainSchool = eSchoolAir;
        break;
    }
    TSkillMastery level;
    if (schoolMask & terrainSchool) {
        level = eMasteryExpert;
    } else {
        level = eMasteryNone;
        if (schoolMask & eSchoolAir) {
            if (SSLevel[eSecSkillSchoolOfAirMagic] > level)
                level = TSkillMastery(SSLevel[eSecSkillSchoolOfAirMagic]);
        }
        if (schoolMask & eSchoolFire) {
            if (SSLevel[eSecSkillSchoolOfFireMagic] > level)
                level = TSkillMastery(SSLevel[eSecSkillSchoolOfFireMagic]);
        }
        if (schoolMask & eSchoolEarth) {
            if (SSLevel[eSecSkillSchoolOfEarthMagic] > level)
                level = TSkillMastery(SSLevel[eSecSkillSchoolOfEarthMagic]);
        }
        if (schoolMask & eSchoolWater) {
            if (SSLevel[eSecSkillSchoolOfWaterMagic] > level)
                level = TSkillMastery(SSLevel[eSecSkillSchoolOfWaterMagic]);
        }
    }
    return level;
}

// E:\gamedcs\hero.cpp:6025
VA(0x004e51c0, 0x73)
DC_ADDRESS(0x0d4ed0, 0x94)
MAC_ADDRESS(0x106188, 0x94)  // anchor-global
TSpellSchool hero::GetHighestSchool(TSpellSchool school_mask) const
{
    int bestLevel = -1;
    TSpellSchool bestSchool;
    if ((school_mask & eSchoolAir)
        && SSLevel[eSecSkillSchoolOfAirMagic] > bestLevel) {
        bestLevel = SSLevel[eSecSkillSchoolOfAirMagic];
        bestSchool = eSchoolAir;
    }
    if ((school_mask & eSchoolFire)
        && SSLevel[eSecSkillSchoolOfFireMagic] > bestLevel) {
        bestLevel = SSLevel[eSecSkillSchoolOfFireMagic];
        bestSchool = eSchoolFire;
    }
    if ((school_mask & eSchoolEarth)
        && SSLevel[eSecSkillSchoolOfEarthMagic] > bestLevel) {
        bestLevel = SSLevel[eSecSkillSchoolOfEarthMagic];
        bestSchool = eSchoolEarth;
    }
    if ((school_mask & eSchoolWater)
        && SSLevel[eSecSkillSchoolOfWaterMagic] > bestLevel) {
        bestLevel = SSLevel[eSecSkillSchoolOfWaterMagic];
        bestSchool = eSchoolWater;
    }
    return bestSchool;
}

// Complete adds the Armageddon's Blade mastery override before indexing the mana row.
VA(0x004e5240, 0xEF)
DC_ADDRESS(0x0d4f64, 0x7a)
MAC_ADDRESS(0x10621c, 0xec)
int hero::GetManaCost(int whichSpell, const armyGroup* enemy,
    int magicTerrain) const
{
    if (whichSpell == eSpellTitansLightningBolt)
        return 0;
    TSkillMastery mastery = this->get_spell_level(whichSpell, magicTerrain);
    int cost = akSpellTraits[whichSpell].m_manaCost[mastery];
    if (enemy) {
        if (enemy->IsMember(eCreaturePegasus)
            || enemy->IsMember(eCreatureSilverPegasus))
            cost += 2;
        if (HasArmy(eCreatureMage) || HasArmy(eCreatureArchMage))
            cost -= 2;
    }
    if (cost < 1)
        cost = 1;
    return cost;
}

VA(0x004e5330, 0x43)
DC_ADDRESS(0x0d4fe0, 0x44)
MAC_ADDRESS(0x106308, 0x70)
int hero::GetMobilityFrame() const
{
    int frame;
    if (currMobility <= 0)
        frame = 0;
    else if (currMobility < 2300)
        frame = currMobility / 100;
    else if (currMobility < 2500)
        frame = 23;
    else
        frame = 24 + (currMobility >= 2800);
    return frame;
}

VA(0x004e5380, 0x3E)
DC_ADDRESS(0x0d5024, 0x3c)
MAC_ADDRESS(0x106378, 0x60)
int hero::GetManaFrame() const
{
    short currentMana = mana;
    int frame;
    if (currentMana < 116)
        frame = (currentMana + 4) / 5;
    else if (currentMana < 145)
        frame = 23;
    else
        frame = 24 + (currentMana >= 170);
    return frame;
}

VA(0x004e53c0, 0x1E)
DC_ADDRESS(0x0d5060, 0x12)
MAC_ADDRESS(0x1063d8, 0x28)
bool hero::VisitedArena(const NewmapCell* cell) const
{
    return (ArenaFlags & (1 << cell->m_extraInfo)) != 0;
}

VA(0x004e53e0, 0x18)
DC_ADDRESS(0x0d5074, 0x2c)
MAC_ADDRESS(0x106400, 0x1c)
void hero::SetVisitedArena(const NewmapCell* cell)
{
    ArenaFlags |= 1 << cell->m_extraInfo;
}

// Dreamcast hero.cpp:6173 calls GetPrimarySkill for attack and defense.
VA(0x004e5400, 0x93)
DC_ADDRESS(0x0d50a0, 0xfa)
MAC_ADDRESS(0x10641c, 0xec)
float hero::get_combat_value_modifier() const
{
    int attackValue = GetPrimarySkill(ePriSkillAttack);
    int defenseValue = GetPrimarySkill(ePriSkillDefense);
    return static_cast<float>(sqrt((attackValue * 0.05 + 1.0)
                                   * (defenseValue * 0.05 + 1.0)));
}

VA(0x004e54a0, 0xAA)
DC_ADDRESS(0x0d519c, 0xb0)
MAC_ADDRESS(0x106508, 0x10c)
boat* hero::find_summonable_boat() const
{
    boat* result = gpGame->GetHeroBoat(id, false);
    if (result)
        return result;

    int closestDistance = 0;
    for (boat* candidate = gpGame->boatPool.begin();
         candidate != gpGame->boatPool.end(); candidate++) {
        if (candidate->allocated && !candidate->occupied
            && (candidate->playerOwner == g_netLocalGamePos
                || candidate->playerOwner == -1)) {
            int distance = abs(candidate->mapX - mapX) + abs(candidate->mapY - mapY);
            if (!result || distance <= closestDistance) {
                result = candidate;
                closestDistance = distance;
            }
        }
    }
    return result;
}

VA(0x004e5550, 0x15E)
DC_ADDRESS(0x0d524c, 0x64)
MAC_ADDRESS(0x106614, 0xd0)
bool hero::can_summon_boat() const
{
    if (!SpellIsAvailable(eSpellSummonBoat))
        return 0;

    TSkillMastery baseMastery = get_spell_level(
        eSpellSummonBoat, MAGIC_TERRAIN_INVALID);

    int cost = GetManaCost(eSpellSummonBoat);
    if (mana < cost)
        return 0;
    if (find_summonable_boat())
        return 1;
    if (baseMastery < eMasteryAdvanced)
        return 0;
    return gpGame->get_new_boat_id() != -1;
}

VA(0x004e56b0, 0x21)
DC_ADDRESS(0x0d52b0, 0x20)
MAC_ADDRESS(0x1066e4, 0x38)
playerData* hero::get_player() const
{
    if (playerOwner < 0)
        return NULL;
    return &gpGame->player[playerOwner];
}

// DC names distance.
VA(0x004e56e0, 0x7C)
DC_ADDRESS(0x0d52d0, 0xd0)
MAC_ADDRESS(0x10671c, 0xd0)
bool hero::is_in_patrol_radius(type_point point) const
{
    if (patrolRadius < 0 || patrolX == kPatrolNone)
        return 1;
    if (point.z != mapZ)
        return 0;
    long distance = abs(point.x - patrolX) + abs(point.y - patrolY);
    return distance <= patrolRadius;
}

VA(0x004e5760, 0x1F2)
DC_ADDRESS(0x0d53a0, 0xac)
MAC_ADDRESS(0x1067ec, 0x15c)
long hero::modify_spell_damage(SpellID spell, int damage,
                               const class army* target_army) const
{
    float value = static_cast<float>(damage);
    int school = akSpellTraits[spell].m_school;
    if (((school & eSchoolAir) && IsWieldingArtifact(eArtifactOrbOfTheFirmament))
        || ((school & eSchoolEarth) && IsWieldingArtifact(eArtifactOrbOfSilt))
        || ((school & eSchoolFire) && IsWieldingArtifact(eArtifactOrbOfTempestuousFire))
        || ((school & eSchoolWater) && IsWieldingArtifact(eArtifactOrbOfDrivingRain)))
        value = value * 1.5f;
    value = GetSorceryFactor() * value;
    if (target_army)
        value = static_cast<float>(
                    GetHeroSpellBonus(spell, target_army->sMonInfo.level,
                                      static_cast<int>(value)))
                + value;
    return static_cast<long>(value);
}

VA(0x004e5960, 0x38)
DC_ADDRESS(0x0d544c, 0x3c)
MAC_ADDRESS(0x106948, 0x88)
short hero::get_primary_skill_total() const
{
    short total = 0;
    for (short skill = 0; skill < kNumPrimarySkills; ++skill) {
        total += GetPrimarySkill(skill);
    }
    return total;
}

VA(0x004e59a0, 0xF8)
DC_ADDRESS(0x0d5488, 0x22)
MAC_ADDRESS(0x1069d0, 0x50)
void hero::Fly(int level)
{
    // The original setter takes int; the stored field has the mastery domain.
    flightLevel = static_cast<TSkillMastery>(level);
    UseSpell(GetManaCost(eSpellFly));
}

VA(0x004e5aa0, 0xE0)
DC_ADDRESS(0x0d54ac, 0x5c)
MAC_ADDRESS(0x106a20, 0x9c)
long hero::get_combat_speed_bonus() const
{
    long bonus = 0;
    if (IsWieldingArtifact(eArtifactNecklaceOfSwiftness))
        bonus++;
    if (IsWieldingArtifact(eArtifactRingOfTheWayfarer))
        bonus++;
    if (IsWieldingArtifact(eArtifactCapeOfVelocity))
        bonus += 2;
    if (g_heroSpecificAbilities[id].m_type == eHeroAbilityKind5)
        bonus += 2;
    return bonus;
}

VA(0x004e5b80, 0x15C)
DC_ADDRESS(0x0d5508, 0x40)
MAC_ADDRESS(0x106abc, 0xdc)
long hero::get_hit_point_bonus(int creatureType) const
{
    long bonus = 0;
    if (IsWieldingArtifact(eArtifactRingOfVitality))
        bonus = 1;
    if (IsWieldingArtifact(eArtifactRingOfLife))
        bonus++;
    if (IsWieldingArtifact(eArtifactVialOfLifeblood))
        bonus += 2;
    if ((akCreatureTypeTraits[creatureType].attributes & creatureAlive)
        && IsWieldingArtifact(eArtifactElixirOfLife))
        bonus += akCreatureTypeTraits[creatureType].hitPoints / 4;
    return bonus;
}

// DC hero.cpp:6356 names get_location and game::get_cell.
VA(0x004e5ce0, 0xE7)
DC_ADDRESS(0x0d5548, 0x70)
MAC_ADDRESS(0x106b98, 0x140)
bool hero::can_land() const
{
    NewmapCell* cell = gpGame->get_cell(get_location());
    if ((cell->GroundSet == eTerrainWater)
        == ((flags & HERO_FLAG_IN_BOAT) == 0)) {
        return false;
    }
    if (!(cell->m_flags0011 & 0x40))
        return false;
    if (cell->is_trigger && akAdvObjectTypeTraits[cell->type].m_blocksLanding)
        return false;
    return true;
}

VA(0x004e5dd0, 0x10)
DC_ADDRESS(0x0d55b8, 0x6)
MAC_ADDRESS(0x106cd8, 0x8)
void hero::WalkOnWater(int level)
{
    // The original setter takes int; the stored field has the mastery domain.
    waterWalkLevel = static_cast<TSkillMastery>(level);
}

// Complete adds the Rogue-aware identify-level getter; its original name is
// unknown.
VA(0x004e5de0, 0x2D)
MAC_ADDRESS(0x106ce0, 0x54)
TSkillMastery hero::getIdentifyLevel() const
{
    if (identifyLevel < eMasteryExpert
        && heroArmy.get_creature_total(eCreatureRogue) != 0)
        return eMasteryExpert;
    return identifyLevel;
}

// Original IsInIdentifyRange@hero@@QBA_NABUtype_point@@@Z proves the
// Boolean result and const point reference; Complete retains that interface.
VA(0x004e5e10, 0x11C)
DC_ADDRESS(0x0d55c0, 0x82)
MAC_ADDRESS(0x106d34, 0x138)
bool hero::IsInIdentifyRange(const type_point& location) const
{
    TSkillMastery identifyMastery = getIdentifyLevel();
    int range = akSpellTraits[eSpellVisions].m_mastery_bonus[identifyMastery]
        * GetPrimarySkill(ePriSkillPower);
    if (range < 3)
        range = 3;

    if (mapZ == location.z) {
        type_point heroLocation(mapX, mapY, mapZ);

        // Dreamcast hero.cpp:6395 passes location as the DistanceSquared
        // receiver and the constructed hero point as its argument.
        if (location.DistanceSquared(heroLocation) < range * range)
            return true;
    }
    return false;
}

// Dreamcast hero.cpp:6407/6414/6418 calls get_location and the typed
// get_secondary_skill accessor.
// Original DC public IsMobile@hero@@QBA_NXZ proves the bool result.
VA(0x004e5f30, 0xBF)
DC_ADDRESS(0x0d5644, 0xca)
MAC_ADDRESS(0x106e6c, 0x12c)
bool hero::IsMobile() const
{
    NewmapCell* cell = gpAdvManager->GetCell(get_location());
    int cost;
    if (flags & HERO_FLAG_IN_BOAT) {
        cost = MinimumTerrainCost(
            cell, currMobility, get_secondary_skill(eSecSkillPathfinding), -1, -1,
            heroArmy.get_creature_total(eCreatureNomad) > 0);
    } else {
        cost = MinimumTerrainCost(
            cell, currMobility, get_secondary_skill(eSecSkillPathfinding),
            flightLevel, waterWalkLevel,
            heroArmy.get_creature_total(eCreatureNomad) > 0);
    }
    return currMobility >= cost;
}

VA(0x004e5ff0, 0x123)
DC_ADDRESS(0x0d5710, 0xf0)
MAC_ADDRESS(0x106f98, 0x108)
int hero::GetHeroSpellBonus(SpellID spell_id, int target_level, int value) const
{
    assert(m_id >= 0);
    assert(m_id < sizeof(g_heroSpecificAbilities)
        / sizeof(g_heroSpecificAbilities[0]));
    int bonus = 0;
    if (g_heroSpecificAbilities[id].m_type == eHeroAbilitySpell
        && static_cast<int>(g_heroSpecificAbilities[id].m_skill) == spell_id) {
        switch (spell_id) {
        case eSpellBloodLust:
        case eSpellPrecision:
        case eSpellWeakness:
        case eSpellStoneSkin:
        case eSpellPrayer:
        case eSpellHaste:
            return g_buffSpecialtyBonus[target_level];
        case eSpellSlayer:
            return g_slayerSpecialtyBonus[target_level];
        case eSpellFortune:
            return 3 - value;
        case eSpellFireWall:
            return value;
        case eSpellDisruptingRay:
            return 2;
        case eSpellMagicArrow:
            return value >> 1;
        }
        bonus = static_cast<int>(
            ceil(Level / (target_level + 1) * value * 0.03));
    }
    return bonus;
}

// E:\gamedcs\hero.cpp:6493
VA(0x004e6120, 0x39E)
MAC_ADDRESS(0x1070a0, 0x3b0)
void hero::applyCreatureStatBonuses(int creatureType,
                           TCreatureTypeTraits* traits) const
{
    traits->attackSkill += GetPrimarySkill(ePriSkillAttack);
    traits->defenseSkill += GetPrimarySkill(ePriSkillDefense);

    const THeroSpecificAbility& ability = g_heroSpecificAbilities[id];

    if (IsWieldingArtifact(eArtifactVialOfDragonBlood)
        && (traits->attributes & creatureDragon)) {
        int bonus = g_vialOfDragonBloodBonus;
        traits->attackSkill += bonus;
        traits->defenseSkill += bonus;
    }

    switch (ability.m_type) {
    case eHeroAbilityCreature:
    case eHeroAbilityCreatureUniversal:
        if (creatureType == ability.m_creature
            || (ability.m_creature != eCreatureBallista
                && creatureType == gpGame->upgradedCreatureType(ability.m_creature))) {
            if (ability.m_type == eHeroAbilityCreature) {
                double scale = Level / (traits->level + 1) * 0.05;
                traits->attackSkill = static_cast<int>(
                    ceil(akCreatureTypeTraits[creatureType].attackSkill * scale)
                    + traits->attackSkill);
                traits->defenseSkill = static_cast<int>(
                    ceil(akCreatureTypeTraits[creatureType].defenseSkill * scale)
                    + traits->defenseSkill);
                if (!(traits->attributes & creatureSiegeWeapon))
                    traits->speed++;
            } else {
                traits->attackSkill += ability.m_creatureAttackBonus;
                traits->defenseSkill += ability.m_creatureDefenseBonus;
                traits->damageLowBound += ability.m_creatureDamageBonus;
                traits->damageHighBound += ability.m_creatureDamageBonus;
                if (id == eHeroXeron)
                    traits->speed++;
            }
        }
        break;
    case eHeroAbilityDragons:
        if (akCreatureTypeTraits[creatureType].attributes
            & creatureDragon) {
            traits->attackSkill += ability.m_creatureAttackBonus;
            traits->defenseSkill += ability.m_creatureDefenseBonus;
            traits->damageLowBound += ability.m_creatureDamageBonus;
            traits->damageHighBound += ability.m_creatureDamageBonus;
        }
        break;
    }

    if (!(traits->attributes & creatureSiegeWeapon))
        traits->speed += get_combat_speed_bonus();
    traits->hitPoints += get_hit_point_bonus(creatureType);
}

// Original: hero::reset_artifacts; hero.cpp:6493
DC_ADDRESS(0x0d5800, 0xcc)
void hero::reset_artifacts()
{
    type_artifact artifact;
    // Complete adds the nineteenth equipped slot; use the owning array's
    // extent while preserving DC's spellbook/catapult exceptions.
    int slot;
    for (slot = 0; slot < sizeof(equipped) / sizeof(equipped[0]); ++slot) {
        artifact = equipped[slot];
        if (artifact.type != eArtifactNone
            && artifact.type != eArtifactSpellbook
            && artifact.type != eArtifactCatapult)
            remove_artifact(slot);
    }
    for (slot = HERO_BACKPACK_CAPACITY - 1; slot >= 0; --slot) {
        artifact = backpack[slot];
        if (artifact.type != eArtifactNone)
            remove_backpack_artifact(static_cast<short>(slot));
    }
}

#if 0  // @carcass

VA_COMPGEN(0x004e64c0, 0x1B, BITSET_ANY, Bitset144)
bool std::bitset<144>::any() const
{
    // @stub - <bitset>'s own definition; see h3_stl_comdat_anchor
}

// THeroScreenWindow's constructor calls the widget vector's begin/end;
// retail relocation sites are 0x4e1317/0x4e1321. The native COMDATs and bodies are
// respectively 8b4104c3 / 8b4108c3 (mov eax,[ecx+4/8]; ret).
VA_COMPGEN(0x004e64e0, 0x4, VECTOR_BEGIN, widget)

VA_COMPGEN(0x004e64f0, 0x4, VECTOR_END, widget)

// std::vector<T*>::push_back(T* const&) - 434 B, `ret 4`: one ICF-folded
// body for every pointer-element vector. hero.obj emits it for the hero
// screen's widget list, so that instantiation owns the claim.
VA_COMPGEN(0x004e6500, 0x1B2, VECTOR_PUSH_BACK, widget)
void std::vector<widget*>::push_back(widget* const& _X)
{
    // @stub - <vector>'s own definition; see h3_stl_comdat_anchor
}

VA_COMPGEN(0x004e66f0, 0x60, BITSET_SET, Bitset70)
std::bitset<70>& std::bitset<70>::set(size_t _P, bool _X)
{
    // @stub - <bitset>'s own definition; see h3_stl_comdat_anchor
}

VA(0x004e6750, 0x21)  // anchor-caller + reference ABI/body
inline const int& t_limit(const int& minimum, const int& value, const int& maximum);

// E:\gamedcs\hero.cpp:4186
// (moved to retail link order at 0x004e1520, immediately before the
// destructor it calls; the VA_COMPGEN claim lives there)

#endif  // @carcass

// ---------------------------------------------------------------------
// STL COMDAT pairings: out-of-line instantiations hero.obj emits.
VA_COMPGEN(0x0048d940, 0x26, VECTOR_UFILL, int)

// COMDAT pairing: bitset<144>::test.
VA_COMPGEN(0x0044d4d0, 0x37, BITSET_TEST, Bitset144)

// The bitset<70> cleanup shared by LoadMap, markArtifactSpells and
// readTownData.
VA_COMPGEN(0x004cfa10, 0x25, BITSET_TIDY, Bitset70)

// bitset<70>::reference::operator=, called by markArtifactSpells and
// game::LoadMap.
VA_COMPGEN(0x004cefa0, 0x67, BITSET_REFERENCE_ASSIGN, Bitset70)
