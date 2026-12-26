#include "terrain.h"
#include "artifact.h"
#include "textresource.h"
#include "text.h"
#include "va.h"
#include "objnames.h"
#include "includes.h"
#include "bitset_iterator.h"
#include "map_io.h"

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
#include "adventuremapwindow.h"
#include "army.h"
#include "border.h"
#include "button.h"
#include "castle.h"
#include "creaturetype.h"
#include "cursor.h"
#include "findpath.h"
#include "difficulty.h"
#include "game.h"
#include "herospec.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "levelupwindow.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "philai.h"
#include "questlogwindow.h"
#include "quickherowindow.h"
#include "remote.h"
#include "netmsg.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "spellbookwindow.h"
#include "sskilltraits.h"
#include "textwdgt.h"
#include "town.h"
#include "widget.h"
#include "winmgr.h"

DATA(0x00698a88) type_artifact holding_artifact;
DATA(0x00698a94) int stables_bonus;

// The displayed hero can change while the dialog is open.
DATA(0x00698b20) static hero* gpHVHero = NULL;
// The player's roster index, distinct from the original hero ID.
DATA(0x00698a84) static int g_selectedHeroIndex;
DATA(0x00698a90) int gbNoDismiss;
DATA(0x00698a50) int iOrigHeroViewID;
DATA(0x00698a78) THeroScreenWindow* heroWin;
DATA(0x00698a44) int divideStatus;

DATA(0x00698a98) type_movement_constants move_constants;

DATA(0x00698a58) static type_ballistics_traits g_ballisticsTraitsTable[kNumMasteries + 1];
// HeroSpec.txt supplies the three descriptions for each specialty.
DATA(0x00678420)
static THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes] = {
    { eHeroAbilitySecondarySkill, { eSecSkillArchery } },
    { eHeroAbilityCreature, { eCreatureLightCrossbowman } },
    { eHeroAbilityCreature, { eCreatureGriffin } },
    { eHeroAbilitySecondarySkill, { eSecSkillNavigation } },
    { eHeroAbilitySecondarySkill, { eSecSkillEstates } },
    { eHeroAbilityCreature, { eCreatureSwordsman } },
    { eHeroAbilityCreature, { eCreatureBallista } },
    { eHeroAbilityCreature, { eCreatureCavalier } },
    { eHeroAbilitySecondarySkill, { eSecSkillFirstAid } },
    { eHeroAbilitySpell, { eSpellBless } },
    { eHeroAbilitySpell, { eSpellWeakness } },
    { eHeroAbilitySpell, { eSpellFrostRing } },
    { eHeroAbilityCreature, { eCreatureMonk } },
    { eHeroAbilitySecondarySkill, { eSecSkillEagleEye } },
    { eHeroAbilitySpell, { eSpellPrayer } },
    { eHeroAbilityResource, { GOLD } },
    { eHeroAbilitySecondarySkill, { eSecSkillDefense } },
    { eHeroAbilityCreature, { eCreatureDwarf } },
    { eHeroAbilityResource, { GOLD } },
    { eHeroAbilityCreature, { eCreatureTreefolk } },
    { eHeroAbilitySecondarySkill, { eSecSkillMagicResistance } },
    { eHeroAbilityCreature, { eCreatureWoodElf } },
    { eHeroAbilityCreature, { eCreatureUnicorn } },
    { eHeroAbilitySecondarySkill, { eSecSkillLogistics } },
    { eHeroAbilitySpell, { eSpellSlayer } },
    { eHeroAbilitySpell, { eSpellCure } },
    { eHeroAbilitySecondarySkill, { eSecSkillIntelligence } },
    { eHeroAbilitySecondarySkill, { eSecSkillFirstAid } },
    { eHeroAbilitySecondarySkill, { eSecSkillEagleEye } },
    { eHeroAbilitySpell, { eSpellFortune } },
    { eHeroAbilitySpell, { eSpellIceRay } },
    { eHeroAbilityCreature, { eCreaturePegasus } },
    { eHeroAbilityCreature, { eCreatureStoneGargoyle } },
    { eHeroAbilityCreature, { eCreatureGenie } },
    { eHeroAbilityCreature, { eCreatureStoneGolem } },
    { eHeroAbilitySecondarySkill, { eSecSkillDefense } },
    { eHeroAbilityCreature, { eCreatureBallista } },
    { eHeroAbilityCreature, { eCreatureNagaSentinel } },
    { eHeroAbilityResource, { MERCURY } },
    { eHeroAbilityCreature, { eCreatureGenie } },
    { eHeroAbilitySpell, { eSpellHypnotize } },
    { eHeroAbilitySecondarySkill, { eSecSkillMysticism } },
    { eHeroAbilitySecondarySkill, { eSecSkillEagleEye } },
    { eHeroAbilitySpell, { eSpellFortune } },
    { eHeroAbilityCreature, { eCreatureMage } },
    { eHeroAbilitySpell, { eSpellChainLightning } },
    { eHeroAbilitySpell, { eSpellTailWind } },
    { eHeroAbilityResource, { GOLD } },
    { eHeroAbilityCreature, { eCreatureHellHound } },
    { eHeroAbilityCreature, { eCreatureEfreet } },
    { eHeroAbilityCreature, { eCreatureSingleHornedDemon } },
    { eHeroAbilityCreature, { eCreatureImp } },
    { eHeroAbilityResource, { GOLD } },
    { eHeroAbilityCreature, { eCreatureGog } },
    { eHeroAbilityCreature, { eCreatureBallista } },
    { eHeroAbilityCreature, { eCreaturePitFiend } },
    { eHeroAbilitySecondarySkill, { eSecSkillIntelligence } },
    { eHeroAbilitySpell, { eSpellFireblast } },
    { eHeroAbilitySecondarySkill, { eSecSkillMysticism } },
    { eHeroAbilitySpell, { eSpellWeakness } },
    { eHeroAbilityResource, { SULFUR } },
    { eHeroAbilitySpell, { eSpellBloodLust } },
    { eHeroAbilitySecondarySkill, { eSecSkillSorcery } },
    { eHeroAbilitySpell, { eSpellSpontaneousCombustion } },
    { eHeroAbilityCreature, { eCreatureZombie } },
    { eHeroAbilityCreature, { eCreatureVampire } },
    { eHeroAbilityCreature, { eCreatureLich } },
    { eHeroAbilityCreature, { eCreatureWight } },
    { eHeroAbilityCreature, { eCreatureBlackKnight } },
    { eHeroAbilitySecondarySkill, { eSecSkillNecromancy } },
    { eHeroAbilityResource, { GOLD } },
    { eHeroAbilityCreature, { eCreatureSkeleton } },
    { eHeroAbilitySpell, { eSpellDeathRipple } },
    { eHeroAbilitySpell, { eSpellMeteorShower } },
    { eHeroAbilitySecondarySkill, { eSecSkillSorcery } },
    { eHeroAbilitySecondarySkill, { eSecSkillEagleEye } },
    { eHeroAbilitySpell, { eSpellAnimateDead } },
    { eHeroAbilitySpell, { eSpellToughSkin } },
    { eHeroAbilitySecondarySkill, { eSecSkillNecromancy } },
    { eHeroAbilityResource, { GOLD } },
    { eHeroAbilityCreature, { eCreatureHarpy } },
    { eHeroAbilityCreature, { eCreatureBallista } },
    { eHeroAbilityCreature, { eCreatureMinotaur } },
    { eHeroAbilityCreature, { eCreatureBeholder } },
    { eHeroAbilityResource, { GOLD } },
    { eHeroAbilitySecondarySkill, { eSecSkillLogistics } },
    { eHeroAbilityCreature, { eCreatureManticore } },
    { eHeroAbilityCreature, { eCreatureTroglodyte } },
    { eHeroAbilitySpell, { eSpellResurrection } },
    { eHeroAbilitySecondarySkill, { eSecSkillMysticism } },
    { eHeroAbilitySecondarySkill, { eSecSkillSorcery } },
    { eHeroAbilitySpell, { eSpellResurrection } },
    { eHeroAbilitySecondarySkill, { eSecSkillEagleEye } },
    { eHeroAbilitySpell, { eSpellMeteorShower } },
    { eHeroAbilityResource, { CRYSTAL } },
    { eHeroAbilitySpell, { eSpellToughSkin } },
    { eHeroAbilityCreature, { eCreatureCyclops } },
    { eHeroAbilityCreature, { eCreatureBallista } },
    { eHeroAbilityCreature, { eCreatureOrc } },
    { eHeroAbilityCreature, { eCreatureRoc } },
    { eHeroAbilityCreature, { eCreatureGoblin } },
    { eHeroAbilityCreature, { eCreatureOgre } },
    { eHeroAbilitySecondarySkill, { eSecSkillOffense } },
    { eHeroAbilityCreature, { eCreatureGoblinWolfRider } },
    { eHeroAbilitySecondarySkill, { eSecSkillSorcery } },
    { eHeroAbilityCreature, { eCreatureOgre } },
    { eHeroAbilitySecondarySkill, { eSecSkillLogistics } },
    { eHeroAbilitySpell, { eSpellTailWind } },
    { eHeroAbilitySpell, { eSpellPrecision } },
    { eHeroAbilitySecondarySkill, { eSecSkillOffense } },
    { eHeroAbilitySecondarySkill, { eSecSkillEagleEye } },
    { eHeroAbilityResource, { GEMS } },
    { eHeroAbilityCreature, { eCreatureBasilisk } },
    { eHeroAbilityCreature, { eCreatureGnoll } },
    { eHeroAbilityCreature, { eCreaturePrimitiveLizardman } },
    { eHeroAbilitySecondarySkill, { eSecSkillDefense } },
    { eHeroAbilityCreature, { eCreatureCopperGorgon } },
    { eHeroAbilityCreature, { eCreatureSerpentFly } },
    { eHeroAbilityCreature, { eCreatureBallista } },
    { eHeroAbilityCreature, { eCreatureWyvern } },
    { eHeroAbilitySpell, { eSpellWeakness } },
    { eHeroAbilitySecondarySkill, { eSecSkillMysticism } },
    { eHeroAbilitySecondarySkill, { eSecSkillNavigation } },
    { eHeroAbilitySecondarySkill, { eSecSkillFirstAid } },
    { eHeroAbilitySpell, { eSpellToughSkin } },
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
    { eHeroAbilitySpell, { eSpellFireWall } },
    { eHeroAbilitySpell, { eSpellTailWind } },
    { eHeroAbilitySpell, { eSpellMagicBolt } },
    { eHeroAbilitySpell, { eSpellToughSkin } },
    { eHeroAbilitySpell, { eSpellBloodLust } },
    { eHeroAbilitySpell, { eSpellDisruptiveRay } },
    { eHeroAbilityResource, { GOLD } },
    { eHeroAbilityResource, { GOLD } },
    { eHeroAbilitySpeed, { 2 } },
    { -1, { 0 } },
    { eHeroAbilityCreature, { eCreatureSwordsman } },
    { eHeroAbilityCreatureUpgrade, { eCreatureMonk }, 0, 0, 0, eCreatureMage, eCreatureEnchanter },
    { eHeroAbilityCreatureUpgrade, { eCreatureLightCrossbowman }, 0, 0, 0, eCreatureWoodElf, eCreatureSharpshooter },
    { eHeroAbilityCreatureUniversal, { eCreatureYoungBehemoth }, 5, 5, 10 },
    { eHeroAbilityCreatureUniversal, { eCreatureBlackKnight }, 5, 5, 10 },
    { eHeroAbilityDragons, { 0 }, 5, 5, 0 },
    // Retail bug: Roland's Swordsmen get no bonus. The game adds only the
    // upgrade of the creature named here, never its base form.
    { eHeroAbilityCreature, { eCreatureCrusader } },
    { eHeroAbilityDragons, { 0 }, 5, 5, 0 },
    { eHeroAbilityCreature, { eCreatureOgre } },
    { eHeroAbilityCreatureUniversal, { eCreatureDevil }, 4, 2, 0 }
};
DATA(0x00679c80)
const THeroSpecificAbility (&akHeroSpecificAbilities)[kNumHeroes] =
    g_heroSpecificAbilitiesImp;
DATA(0x00679c84)
const type_ballistics_traits (&const_ballistics_traits)[kNumMasteries + 1] =
    g_ballisticsTraitsTable;
// Experience required to reach levels 1 through 12. The step to the
// next level is 1000 twice, then grows by 200 up to level 9 and by 300
// up to level 12:
//
//   level   2     3     4    ...    9     10    11    12
//   step  1000  1000  1200   ...  2200  2500  2800  3100
//
// Past level 12 GetExperience multiplies the last step by 1.2 for each
// further level, rounding down each time (level 13 needs 24320).
DATA(0x00679c88)
static short gMinExpForLevel[12] = {
    0, 1000, 2000, 3200, 4600, 6200,
    8000, 10000, 12200, 14700, 17500, 20600
};
// In Yog's campaign this list replaces the scenario's disabled skills.
DATA(0x00679ca0) static bool g_campaignDisabledSkills[kNumSecSkills] = {
    false, false, false, false, false, false, false, true, true, false, false, true, true, false,
    true, true, true, true, true, false, false, false, false, false, true, true, false, false
};

// Changes to attack, defense, spell power and knowledge by artifact.
DATA(0x0063e758) const signed char g_artifactPrimarySkillBonuses[kNumArtifacts][kNumPrimarySkills] = {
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

static const int g_spellbindersHatSpellLevel = 5;
static const int g_vialOfDragonBloodBonus = 5;

// Morale and luck use the same cheat bonus before applying their limits.
static const int g_moraleLuckCheatBonus = 500;

VA(0x004d71a0, 0x71)
DC_ADDRESS(0x0ca728, 0x96)
MAC_ADDRESS(0x0f1cac, 0xec)
DC_LOC(219, 32)
bool InitializeHeroSpecificAbilitiesTable()
{
    TSpreadsheetResource* text = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00679ccc, heroSpecificAbilityTextName, "HeroSpec.txt"));
    if (text == NULL)
        return false;

    if (text->GetNumberOfRows() < kNumHeroes + 2) {
        ResourceManager::Dispose(text);
        return false;
    }

    int row = 0;
    row += 2;
    for (int i = 0; i < kNumHeroes; i++) {
        const TSpreadsheetResource::TStringVector& values = text->GetRow(row);
        THeroSpecificAbility& ability = g_heroSpecificAbilitiesImp[i];
        ability.m_shortText = values[0];
        ability.m_mediumText = values[1];
        ability.m_longText = values[2];
        row++;
    }
    return true;
}

// Dead in retail (never called; SoD 3.1 /Od 0x569fa0, unconfirmed in Complete):
// the hero screen reads the long description directly.
DC_ADDRESS(0x0ca7c0, 0x12)
DC_LOC(254, 2)
const char* hero::GetSpecificAbilityText()
{
    return akHeroSpecificAbilities[id].m_longText;
}

VA(0x004d7220, 0x11)
DC_ADDRESS(0x0ca7d4, 0x12)
MAC_ADDRESS(0x0f1d98, 0x1c)
OD_ADDRESS(0x569fd0, 0x26)
DC_LOC(259, 2)
const char* hero::GetSpecificAbilityTextShort()
{
    return akHeroSpecificAbilities[id].m_shortText;
}

DC_ADDRESS(0x0ca7e8, 0x19c)
MAC_ADDRESS(0x0f1db4, 0x294)
DC_LOC(267, 53)
static bool initialize_move_constants()
{
    TSpreadsheetResource* resource = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00679cdc, movementSpreadsheetName, "movement.txt"));
    if (!resource)
        return false;

    // Two header rows, then one row for each speed from 0 to 20.
    if (resource->GetNumberOfRows() < 2 + (type_movement_constants::MAX_LAND_SPEED + 1)) {
        ResourceManager::Dispose(resource);
        return false;
    }

    int row = 2;
    int i;
    const TSpreadsheetResource::TStringVector* values;
    for (i = 0; i <= type_movement_constants::MAX_LAND_SPEED; i++) {
        values = &resource->GetRow(row);
        move_constants.m_land[i] = atoi((*values)[1]);
        row++;
    }

    row = 2;
    for (i = 0; i < kNumMasteries + 1; i++) {
        values = &resource->GetRow(row);
        move_constants.m_sea[i] = atoi((*values)[3]);
        row++;
    }

    row = 2;
    values = &resource->GetRow(row++);
    move_constants.m_equestriansGlovesBonus = atoi((*values)[5]);
    values = &resource->GetRow(row++);
    move_constants.m_bootsOfSpeedBonus = atoi((*values)[5]);
    values = &resource->GetRow(row++);
    move_constants.m_oceanGuidanceBonus = atoi((*values)[5]);
    values = &resource->GetRow(row++);
    move_constants.m_seaCaptainsHatBonus = atoi((*values)[5]);
    values = &resource->GetRow(row++);
    stables_bonus = atoi((*values)[5]);
    values = &resource->GetRow(row++);
    move_constants.m_lighthouseBonus = atoi((*values)[5]);

    ResourceManager::Dispose(resource);
    return true;
}

VA(0x004d7240, 0x223)
DC_ADDRESS(0x0ca984, 0x11c)
MAC_ADDRESS(0x0f2048, 0x1cc)
DC_LOC(329, 39)
bool initialize_ballistics_table()
{
    TSpreadsheetResource* resource = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00679cec, ballisticsSpreadsheetName, "ballist.txt"));
    if (!resource)
        return false;

    if (resource->GetNumberOfRows() < 6) {
        ResourceManager::Dispose(resource);
        return false;
    }

    int i;
    int level;
    int row = 0;
    int column;
    row += 2;
    for (i = 0; i < kNumMasteries + 1; i++) {
        const TSpreadsheetResource::TStringVector& values =
            resource->GetRow(row);
        column = 2;
        g_ballisticsTraitsTable[i].chance_to_hit_main_building = atoi(values[column++]);
        g_ballisticsTraitsTable[i].chance_to_hit_tower = atoi(values[column++]);
        g_ballisticsTraitsTable[i].chance_to_hit_drawbridge = atoi(values[column++]);
        g_ballisticsTraitsTable[i].chance_to_hit_wall = atoi(values[column++]);
        g_ballisticsTraitsTable[i].shots = atoi(values[column++]);
        // The last three columns give the odds of 0, 1 or 2 damage.
        for (level = 0; level < MAX_BALLISTICS_DAMAGE + 1; level++)
            g_ballisticsTraitsTable[i].chance_to_inflict_damage[level] =
                atoi(values[column++]);
        row++;
    }

    ResourceManager::Dispose(resource);
    return initialize_move_constants();
}

VA(0x004d7470, 0x1F)
DC_ADDRESS(0x0caaa0, 0x28)
MAC_ADDRESS(0x0f2214, 0x30)
OD_ADDRESS(0x56a570, 0x29)
DC_LOC(375, 3)
type_obscuring_object::type_obscuring_object()
{
    initialize();
}

// Dead in retail (never called; SoD 3.1 /Od 0x56a5b0, unconfirmed in Complete):
// return the mine hidden by the hero at its entrance.
DC_ADDRESS(0x0caac8, 0x3a)
OD_ADDRESS(0x56a5b0, 0x50)
DC_LOC(380, 4)
mine* type_obscuring_object::get_obscured_mine() const
{
    if (valid && type == MINE && was_trigger)
        return &gpGame->minePool[extra_info];
    return NULL;
}

VA(0x004d7490, 0x35)
DC_ADDRESS(0x0cab04, 0x36)
MAC_ADDRESS(0x0f2244, 0x60)
OD_ADDRESS(0x56a620, 0x4a)
DC_LOC(390, 4)
town* type_obscuring_object::get_obscured_town() const
{
    if (valid && type == TOWN && was_trigger)
        return gpGame->GetTown(extra_info);
    return NULL;
}

VA(0x004d74d0, 0x1D)
DC_ADDRESS(0x0cab3c, 0x18)
MAC_ADDRESS(0x0f22a4, 0x3c)
OD_ADDRESS(0x56a680, 0x4f)
DC_LOC(403, 8)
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
OD_ADDRESS(0x56a6f0, 0x105)
DC_LOC(418, 18)
bool type_obscuring_object::load(TAbstractFile* infile)
{
    if (infile->read(&mapX, sizeof(mapX)) < sizeof(mapX))
        return false;
    if (infile->read(&mapY, sizeof(mapY)) < sizeof(mapY))
        return false;
    if (infile->read(&mapZ, sizeof(mapZ)) < sizeof(mapZ))
        return false;
    if (infile->read(&valid, sizeof(valid)) < sizeof(valid))
        return false;
    if (infile->read(&obscured_location, sizeof(obscured_location))
            < sizeof(obscured_location))
        return false;
    if (infile->read(&type, sizeof(type))
            < sizeof(type))
        return false;
    if (infile->read(&was_trigger, sizeof(was_trigger))
            < sizeof(was_trigger))
        return false;
    if (infile->read(&extra_info, sizeof(extra_info))
            < sizeof(extra_info))
        return false;
    return true;
}

// Remember the underlying map object so it can be restored when the
// hero moves. Only the entrance of a town changes its occupant.
VA(0x004d75d0, 0x10A)
DC_ADDRESS(0x0cac58, 0xa4)
MAC_ADDRESS(0x0f2474, 0x170)
DC_LOC(443, 25)
void type_obscuring_object::obscure_cell(TAdventureObjectType new_type, long id)
{
    if (valid)
        return;

    obscured_location = get_location();
    NewmapCell* cell = gpGame->get_cell(obscured_location);
    valid = true;
    type = cell->type;
    was_trigger = cell->is_trigger;
    extra_info = cell->extraInfo;
    cell->type = new_type;
    cell->is_trigger = 1;
    cell->extraInfo = id;

    if (type == TOWN && was_trigger) {
        town* occupied = gpGame->GetTown(extra_info);
        occupied->occupyingHero = static_cast<THeroID>(id);
    }
}

VA(0x004d76e0, 0xD0)
DC_ADDRESS(0x0cacfc, 0x82)
MAC_ADDRESS(0x0f25e4, 0x104)
DC_LOC(473, 19)
void type_obscuring_object::restore_cell()
{
    if (!valid)
        return;

    NewmapCell* cell = gpGame->get_cell(obscured_location);
    valid = false;
    cell->type = type;
    cell->is_trigger = was_trigger;
    cell->extraInfo = extra_info;

    if (type == TOWN && was_trigger) {
        town* occupied = gpGame->GetTown(extra_info);
        occupied->occupyingHero = eHeroNone;
    }
}

VA(0x004d77b0, 0xD6)
DC_ADDRESS(0x0cad80, 0xe0)
MAC_ADDRESS(0x0f26e8, 0x194)
OD_ADDRESS(0x56aa30, 0x105)
DC_LOC(498, 18)
bool type_obscuring_object::save(TAbstractFile* outfile)
{
    if (outfile->write(&mapX, sizeof(mapX)) < sizeof(mapX))
        return false;
    if (outfile->write(&mapY, sizeof(mapY)) < sizeof(mapY))
        return false;
    if (outfile->write(&mapZ, sizeof(mapZ)) < sizeof(mapZ))
        return false;
    if (outfile->write(&valid, sizeof(valid)) < sizeof(valid))
        return false;
    if (outfile->write(&obscured_location, sizeof(obscured_location))
            < sizeof(obscured_location))
        return false;
    if (outfile->write(&type, sizeof(type))
            < sizeof(type))
        return false;
    if (outfile->write(&was_trigger, sizeof(was_trigger))
            < sizeof(was_trigger))
        return false;
    if (outfile->write(&extra_info, sizeof(extra_info))
            < sizeof(extra_info))
        return false;
    return true;
}

VA(0x004d7890, 0x64)
DC_ADDRESS(0x0cae60, 0x7a)
MAC_ADDRESS(0x0f287c, 0xac)
DC_LOC(523, 23)
void hero::hire(int iPlayer, type_point point)
{
    playerData* pPlayer = &gpGame->player[iPlayer];
    int recruitSlot;
    for (recruitSlot = 0; ; recruitSlot++) {
        if (pPlayer->recruits[recruitSlot] == id)
            break;
    }

    pPlayer->resources[GOLD] =
        pPlayer->resources[GOLD] - gHeroGoldCost;
    PlaceInMap(iPlayer, point, true);
    gpGame->replace_recruit(iPlayer, recruitSlot);
}

VA(0x004d7900, 0x11B)
DC_ADDRESS(0x0caedc, 0xbc)
MAC_ADDRESS(0x0f2928, 0x18c)
DC_LOC(549, 25)
void hero::PlaceInMap(int iPlayer, type_point point, bool reset_flags)
{
    playerData* player = &gpGame->player[iPlayer];
    gpGame->record_show_hero(this, static_cast<signed char>(iPlayer),
                             point, false);

    player->heroes[player->numHeroes] = id;
    ++player->numHeroes;
    gpGame->heroAllocInfo[id] = static_cast<signed char>(iPlayer);
    gpGame->m_heroPoolMap[id][iPlayer] = true;

    mapX = point.x;
    mapY = point.y;
    mapZ = point.z;
    playerOwner = static_cast<signed char>(iPlayer);
    facing = MAP_DIRECTION_EAST;
    if (reset_flags) {
        flags &= ~HERO_FLAG_IN_BOAT;
        flags &= ~HERO_FLAG_FLED_TO_TAVERN;
    }

    obscure_cell();

    // Retail bug: this sends the player whose turn it is, not the hero's
    // owner. Move an ally's hero out of the garrison while you visit the
    // ally's town, and the other machines show the hero as yours.
    SendMapChange(&CMCRecruitHero(id, point, giCurPlayer));
}

// Dead in retail (never called; SoD 3.1 /Od 0x56adf0, unconfirmed in Complete):
// this older reader follows member order and skips the map identifier,
// biography and locked slot counts. It ignores read failures.
OD_ADDRESS(0x56adf0, 0x54a)
void hero::loadUnversioned(TAbstractFile* infile)
{
    type_obscuring_object::load(infile);
    mana = read_short(infile);
    id = static_cast<THeroID>(read_long(infile));
    playerOwner = read_char(infile);
    infile->read(name, sizeof(name));
    hero_class = static_cast<THeroClass>(read_long(infile));
    portrait = read_uchar(infile);
    targetX = read_long(infile);
    targetY = read_long(infile);
    targetZ = read_short(infile);
    last_magic_school_level = read_short(infile);
    target_distance = read_ushort(infile);
    target_is_critical = read_char(infile) != 0;
    patrolX = read_uchar(infile);
    patrolY = read_uchar(infile);
    patrolRadius = read_char(infile);
    facing = read_uchar(infile);
    formation = read_uchar(infile);
    maxMobility = read_long(infile);
    currMobility = read_long(infile);
    experience = read_long(infile);
    Level = read_short(infile);
    TrainingGroundFlags = read_ulong(infile);
    DefenseTowerFlags = read_ulong(infile);
    GardenOfRevelationFlags = read_ulong(infile);
    MercCampFlags = read_ulong(infile);
    PowerSchoolFlags = read_ulong(infile);
    TreeOfKnowledgeFlags = read_ulong(infile);
    LibraryFlags = read_ulong(infile);
    ArenaFlags = read_ulong(infile);
    MagicSchoolFlags = read_ulong(infile);
    WarSchoolFlags = read_ulong(infile);
    UniversityFlags = read_ulong(infile);
    Shrine1Flags = read_ulong(infile);
    Shrine2Flags = read_ulong(infile);
    Shrine3Flags = read_ulong(infile);
    iLevelSeed = read_uchar(infile);
    lastWisdom = read_uchar(infile);
    heroArmy.load(infile);
    infile->read(SSLevel, sizeof(SSLevel));
    infile->read(SSOrder, sizeof(SSOrder));
    numSSs = read_long(infile);
    flags = read_ulong(infile);
    turnExperienceToRVRatio = read_float(infile);
    dWalkSpellsCast = read_char(infile);
    disguiseLevel = static_cast<TSkillMastery>(read_long(infile));
    flightLevel = static_cast<TSkillMastery>(read_long(infile));
    waterWalkLevel = static_cast<TSkillMastery>(read_long(infile));
    identifyLevel = static_cast<TSkillMastery>(read_long(infile));
    moraleBonus = read_char(infile);
    luckBonus = read_char(infile);
    IsSleeping = read_char(infile) != 0;
    bounty = read_long(infile);
    TownSpecialGrantedMask = read_bitset<MAX_TOWNS_ON_MAP>(infile);
    infile->read(equipped, sizeof(equipped));
    infile->read(backpack, sizeof(backpack));
    backpack_count = read_char(infile);
    infile->read(in_spellbook, sizeof(in_spellbook));
    infile->read(available_spells, sizeof(available_spells));
    infile->read(stats, sizeof(stats));
    aggression = read_float(infile);
    value_of_power = read_long(infile);
    value_of_duration = read_long(infile);
    value_of_knowledge = read_long(infile);
    value_of_spring = read_long(infile);
    value_of_well = read_long(infile);
}

// Version 25 added sex and a custom biography. Versions through 30
// stored only eighteen equipped artifacts. Version 32 added the counts
// of slots reserved for combination artifacts.
VA(0x004d7a20, 0x69F)
DC_ADDRESS(0x0caf98, 0x700)
MAC_ADDRESS(0x0f2ab4, 0xa04)
DC_LOC(577, 332)
int hero::load(TAbstractFile* infile, int saveVersion)
{
    if (!type_obscuring_object::load(infile))
        return -1;

    if (saveVersion >= SAVE_FORMAT_FIRST_AB) {
        m_sex = TSex(static_cast<signed char>(read_char(infile)));
        m_hasCustomBiography = read_char(infile) != 0;
        m_biography = read_string32(infile);
    }

    playerOwner = read_char(infile);
    patrolRadius = read_char(infile);
    moraleBonus = read_char(infile);
    luckBonus = read_char(infile);
    backpack_count = read_char(infile);
    disguiseLevel = static_cast<TSkillMastery>(
        static_cast<signed char>(read_char(infile)));
    flightLevel = static_cast<TSkillMastery>(
        static_cast<signed char>(read_char(infile)));
    waterWalkLevel = static_cast<TSkillMastery>(
        static_cast<signed char>(read_char(infile)));
    dWalkSpellsCast = read_char(infile);
    identifyLevel = static_cast<TSkillMastery>(
        static_cast<signed char>(read_char(infile)));
    id = static_cast<THeroID>(read_uchar(infile));
    hero_class = static_cast<THeroClass>(
        static_cast<signed char>(read_char(infile)));
    portrait = read_uchar(infile);
    patrolX = read_uchar(infile);
    patrolY = read_uchar(infile);
    facing = read_uchar(infile);
    formation = read_uchar(infile);
    iLevelSeed = read_uchar(infile);
    lastWisdom = read_uchar(infile);

    targetX = read_long(infile);
    targetY = read_long(infile);
    targetZ = read_short(infile);
    last_magic_school_level = read_short(infile);
    maxMobility = read_long(infile);
    currMobility = read_long(infile);
    experience = read_long(infile);
    numSSs = read_long(infile);
    mana = read_short(infile);
    Level = read_short(infile);
    target_distance = read_ushort(infile);

    TrainingGroundFlags = read_ulong(infile);
    DefenseTowerFlags = read_ulong(infile);
    GardenOfRevelationFlags = read_ulong(infile);
    MercCampFlags = read_ulong(infile);
    PowerSchoolFlags = read_ulong(infile);
    TreeOfKnowledgeFlags = read_ulong(infile);
    LibraryFlags = read_ulong(infile);
    ArenaFlags = read_ulong(infile);
    MagicSchoolFlags = read_ulong(infile);
    WarSchoolFlags = read_ulong(infile);
    UniversityFlags = read_ulong(infile);
    Shrine1Flags = read_ulong(infile);
    Shrine2Flags = read_ulong(infile);
    Shrine3Flags = read_ulong(infile);
    flags = read_ulong(infile);

    heroArmy.load(infile);

    infile->read(name, sizeof(name));
    infile->read(SSLevel, sizeof(SSLevel));
    infile->read(SSOrder, sizeof(SSOrder));
    infile->read(stats, sizeof(stats));
    infile->read(in_spellbook, sizeof(in_spellbook));
    infile->read(available_spells, sizeof(available_spells));

    if (saveVersion <= SAVE_FORMAT_LAST_AB) {
        infile->read(equipped, kNumRoEArtifactSlots * sizeof(type_artifact));
        equipped[eArtifactSlotMisc5] = type_artifact();
    } else {
        infile->read(equipped, sizeof(equipped));
    }
    infile->read(backpack, sizeof(backpack));
    if (saveVersion >= SAVE_FORMAT_LOCKED_SLOTS)
        infile->read(m_lockedSlotCounts, sizeof(m_lockedSlotCounts));

    IsSleeping = read_char(infile) != 0;

    TownSpecialGrantedMask = read_bitset<MAX_TOWNS_ON_MAP>(infile);
    return 0;
}

// Use a single byte for the hero ID, class, sex and spell mastery levels.
// Only the common map-object record reports a write failure.
VA(0x004d80c0, 0x526)
DC_ADDRESS(0x0cb698, 0x720)
MAC_ADDRESS(0x0f34b8, 0x974)
OD_ADDRESS(0x56bbd0, 0x50f)
DC_LOC(914, 288)
int hero::save(TAbstractFile* outfile)
{
    if (!type_obscuring_object::save(outfile))
        return -1;

    write_char(outfile, m_sex);
    write_char(outfile, m_hasCustomBiography);

    write_string32(outfile, m_biography);

    write_char(outfile, playerOwner);
    write_char(outfile, patrolRadius);
    write_char(outfile, moraleBonus);
    write_char(outfile, luckBonus);
    write_char(outfile, backpack_count);
    write_char(outfile, disguiseLevel);
    write_char(outfile, flightLevel);
    write_char(outfile, waterWalkLevel);
    write_char(outfile, dWalkSpellsCast);
    write_char(outfile, identifyLevel);
    write_char(outfile, id);
    write_char(outfile, hero_class);
    write_uchar(outfile, portrait);
    write_uchar(outfile, patrolX);
    write_uchar(outfile, patrolY);
    write_uchar(outfile, facing);
    write_uchar(outfile, formation);
    write_uchar(outfile, iLevelSeed);
    write_uchar(outfile, lastWisdom);

    write_long(outfile, targetX);
    write_long(outfile, targetY);
    write_short(outfile, targetZ);
    write_short(outfile, last_magic_school_level);
    write_long(outfile, maxMobility);
    write_long(outfile, currMobility);
    write_long(outfile, experience);
    write_long(outfile, numSSs);
    write_short(outfile, mana);
    write_short(outfile, Level);
    write_ushort(outfile, target_distance);

    write_ulong(outfile, TrainingGroundFlags);
    write_ulong(outfile, DefenseTowerFlags);
    write_ulong(outfile, GardenOfRevelationFlags);
    write_ulong(outfile, MercCampFlags);
    write_ulong(outfile, PowerSchoolFlags);
    write_ulong(outfile, TreeOfKnowledgeFlags);
    write_ulong(outfile, LibraryFlags);
    write_ulong(outfile, ArenaFlags);
    write_ulong(outfile, MagicSchoolFlags);
    write_ulong(outfile, WarSchoolFlags);
    write_ulong(outfile, UniversityFlags);
    write_ulong(outfile, Shrine1Flags);
    write_ulong(outfile, Shrine2Flags);
    write_ulong(outfile, Shrine3Flags);
    write_ulong(outfile, flags);

    heroArmy.save(outfile);

    outfile->write(name, sizeof(name));
    outfile->write(SSLevel, sizeof(SSLevel));
    outfile->write(SSOrder, sizeof(SSOrder));
    outfile->write(stats, sizeof(stats));
    outfile->write(in_spellbook, sizeof(in_spellbook));
    outfile->write(available_spells, sizeof(available_spells));
    outfile->write(equipped, sizeof(equipped));
    outfile->write(backpack, sizeof(backpack));
    outfile->write(m_lockedSlotCounts, sizeof(m_lockedSlotCounts));

    write_char(outfile, IsSleeping);

    write_bitset(outfile, TownSpecialGrantedMask);
    return 0;
}

VA(0x004d85f0, 0x12E)
DC_ADDRESS(0x0cbdb8, 0xc8)
MAC_ADDRESS(0x0f3e2c, 0x1b8)
OD_ADDRESS(0x56c230, 0x16a)
DC_LOC(1208, 19)
hero::hero()
{
    id = eHeroNone;
    playerOwner = NO_PLAYER;
    mapX = 0;
    mapY = 0;
    hero_class = eClassKnight;
    portrait = 0;
    name[0] = 0;

    std::fill_n(equipped, sizeof(equipped) / sizeof(equipped[0]), eArtifactNone);
    std::fill_n(m_lockedSlotCounts, sizeof(m_lockedSlotCounts), 0);
    std::fill_n(backpack, sizeof(backpack) / sizeof(backpack[0]), eArtifactNone);
    TownSpecialGrantedMask.reset();

    heroWin = NULL;
    giHeroScreenSrcIndex = THeroScreenWindow::HERO_SCREEN_NO_ARMY_SLOT;
    IsSleeping = 0;
}

// Evidence: SoD 3.1 /Od 0x56c44d and 0x56c469 call fill_n with bool
// values. Passing the bare spell arrays changes the primary skill loop.
VA(0x004d8720, 0x410)
DC_ADDRESS(0x0cbe80, 0x23a)
MAC_ADDRESS(0x0f3fe4, 0x568)
DC_LOC(1233, 65)
void hero::initialize(short index)
{
    short i;
    const THeroTraits& traits = akHeroTraits[index];
    // Dead in retail (never read; SoD 3.1 /Od 0x56c400, unconfirmed in Complete):
    // Later lookups use the class stored on the hero.
    const THeroClassTraits& classTraits = akHeroClassTraits[traits.m_class];

    type_obscuring_object::initialize();
    std::fill_n(&in_spellbook[0], sizeof(in_spellbook), false);
    std::fill_n(&available_spells[0], sizeof(available_spells), false);

    std::fill_n(&equipped[0], sizeof(equipped) / sizeof(equipped[0]), eArtifactNone);

    std::fill_n(&m_lockedSlotCounts[0], sizeof(m_lockedSlotCounts), 0);
    std::fill_n(&backpack[0], sizeof(backpack) / sizeof(backpack[0]), eArtifactNone);
    backpack_count = 0;
    std::fill_n(&SSLevel[0], sizeof(SSLevel), 0);
    std::fill_n(&SSOrder[0], sizeof(SSOrder), 0);

    patrolY = kPatrolNone;
    patrolX = kPatrolNone;
    id = static_cast<THeroID>(index);
    portrait = static_cast<unsigned char>(index);
    m_sex = traits.m_sex;
    TownSpecialGrantedMask.reset();
    playerOwner = NO_PLAYER;
    facing = MAP_DIRECTION_EAST;

    strncpy(name, akHeroTraits[index].m_name, sizeof(name));
    name[sizeof(name) - 1] = 0;
    hero_class = akHeroTraits[index].m_class;
    numSSs = 0;
    for (i = 0; i < kNumPrimarySkills; ++i) {
        SetPrimarySkill(i, akHeroClassTraits[hero_class].m_initialPrimarySkill[i]);
    }

    if (akHeroTraits[index].m_1stSkill != eSecSkillNone)
        GiveSS(akHeroTraits[index].m_1stSkill,
               akHeroTraits[index].m_1stSkillLevel);
    if (akHeroTraits[index].m_2ndSkill != eSecSkillNone)
        GiveSS(akHeroTraits[index].m_2ndSkill,
               akHeroTraits[index].m_2ndSkillLevel);
    if (akHeroTraits[index].m_startsWithSpellbook)
        equipped[eArtifactSlotSpellbook].type = eArtifactSpellbook;
    if (akHeroTraits[index].m_startingSpell != eSpellNone)
        AddSpell(akHeroTraits[index].m_startingSpell);

    aggression = akHeroClassTraits[hero_class].m_aggression * Random(75, 100)
                 / Random(100, 125);

    equipped[eArtifactSlotWarMachine4].type = eArtifactCatapult;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++)
        heroArmy.armies[i] = eCreatureNone;
    targetY = NO_HERO_TARGET;
    targetX = NO_HERO_TARGET;
    Level = 1;

    mana = static_cast<short>(GetMaxMana());

    maxMobility = 0;
    currMobility = 0;
    flightLevel = eMasteryInvalid;
    waterWalkLevel = eMasteryInvalid;
    disguiseLevel = eMasteryInvalid;
    dWalkSpellsCast = 0;
    identifyLevel = eMasteryInvalid;
    m_hasCustomBiography = false;
    m_biography = "";
    IsSleeping = 0;
    formation = PlacementFormation;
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

// Apply the scenario's overrides to an initialized hero.
//
// Evidence: Dreamcast calls this initialize_hero.
VA(0x004d8b30, 0x434)
DC_ADDRESS(0x0b6c84, 0x57e)
MAC_ADDRESS(0x0f454c, 0x528)
DC_LOC(9912, 143)  // game.cpp
void hero::initialize(const HeroExtra* setup)
{
    long i;
    m_mapIdentifier = setup->m_mapIdentifier;
    mapX = setup->location.x;
    mapY = setup->location.y;
    mapZ = setup->location.z;
    playerOwner = setup->Owner;
    id = setup->id;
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
        for (int skill = 0; skill < kNumPrimarySkills; skill++)
            SetPrimarySkill(skill, setup->m_primarySkills[skill]);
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
                heroArmy.armies[i] = setup->armies[i];
            else
                heroArmy.armies[i] = eCreatureNone;
        }
    }

    if (setup->m_customSpells) {
        std::fill_n(in_spellbook, sizeof(in_spellbook), false);
        std::fill_n(available_spells, sizeof(available_spells), false);
        for (int spell = 0; spell < kNumSpells; spell++) {
            if (setup->m_spells[spell])
                AddSpell(spell);
        }
    }

    if (setup->bCustomArtifacts) {
        int slot;
        for (slot = 0; slot < kNumArtifactSlots; slot++) {
            if (equipped[slot].type != eArtifactNone)
                remove_artifact(TArtifactSlot(slot));
        }
        for (slot = 0; slot < kNumArtifactSlots; slot++) {
            if (setup->artifacts[slot].type != eArtifactNone)
                equip_artifact(setup->artifacts[slot], TArtifactSlot(slot));
        }
        std::fill_n(backpack, sizeof(backpack) / sizeof(backpack[0]), eArtifactNone);
        for (i = 0; i < sizeof(setup->backpack) / sizeof(setup->backpack[0]); i++) {
            if (setup->backpack[i].type != eArtifactNone)
                add_to_backpack(setup->backpack[i]);
        }
    }

    if (setup->m_sex != MAP_HERO_DEFAULT_SEX)
        m_sex = TSex(setup->m_sex);

    if (setup->m_hasCustomBiography) {
        m_hasCustomBiography = true;
        m_biography = setup->m_biography;
    }

    if (setup->m_customExperience) {
        experience = 0;
        int amount = setup->Experience;
        // The one campaign that starts its hero at a level derived from
        // another scenario's hero.
        if (gbInCampaign
            && gpGame->sCampaign.getCurrentCampaign() == CAMPAIGN_BLOOD
            && gpGame->sCampaign.get_scenario_id() == GAME_SCENARIO_3) {
            amount = GetExperience(gpGame->GetHero(eHeroMutare)->Level
                                   + t_campaign_state::MUTARE_START_LEVEL_BONUS);
        }
        GiveExperience(amount, CHECK_LEVEL_NOW, false);
        CheckLevel();
    }

    mana = static_cast<short>(GetMaxMana());
    maxMobility = currMobility = GetMobility();
}

// Gem appears as a sorceress in her campaign.
VA(0x004d8f70, 0x3E)
MAC_ADDRESS(0x0f4a74, 0x84)
OD_ADDRESS(0x56d010, 0x63)
const char* hero::get_class_name() const
{
    if (id == eHeroGem && gbInCampaign &&
        gpGame->sCampaign.getCurrentCampaign() == CAMPAIGN_GEM)
        return (*GameText)[GENERAL_TEXT_SORCERESS_CLASS_NAME];
    return akHeroClassTraits[hero_class].m_name;
}

// A custom biography takes precedence. Built-in campaigns recognize
// General Kendal by portrait. A renamed hero displays the new name.
VA(0x004d8fb0, 0xA0)
MAC_ADDRESS(0x0f4af8, 0xc8)
const char* hero::get_biography() const
{
    if (m_hasCustomBiography)
        return m_biography.c_str();

    if (gbInCampaign) {
        int campaign = gpGame->sCampaign.getCurrentCampaign();
        if (campaign != CAMPAIGN_CUSTOM &&
            gpHVHero->portrait == GENERAL_KENDAL_PORTRAIT)
            return gHeroBio[GENERAL_KENDAL_PORTRAIT];
    }

    if (strcmp(name, akHeroTraits[id].m_name) == 0)
        return gHeroBio[id];
    return name;
}

VA(0x004d9050, 0x20)
DC_ADDRESS(0x0cc0bc, 0x26)
MAC_ADDRESS(0x0f4bc0, 0x5c)
OD_ADDRESS(0x56d170, 0x40)
DC_LOC(1303, 3)
bool hero::belongs_to_human() const
{
    if (playerOwner < 0)
        return false;
    return gpGame->IsHuman(playerOwner) != 0;
}

// Retail bug: countWarMachines skips every equipped slot when true.
// The Thieves' Guild and the altar's All Artifacts button therefore
// count only the contents of the backpack.
VA(0x004d9070, 0x45)
DC_ADDRESS(0x0cc0e4, 0x52)
MAC_ADDRESS(0x0f4c1c, 0x68)
OD_ADDRESS(0x56d1c0, 0x83)
DC_LOC(1314, 20)
long hero::get_equipped_artifacts(bool countWarMachines) const
{
    long count = 0;
    for (int slot = 0; slot < kNumArtifactSlots; slot++) {
        int artifactId = equipped[slot].type;
        if (artifactId != eArtifactNone && artifactId != eArtifactSpellbook
            && !countWarMachines && artifactId != eArtifactCatapult
            && artifactId != eArtifactBallista && artifactId != eArtifactAmmoCart
            && artifactId != eArtifactFirstAidTent)
            count++;
    }
    return count;
}

VA(0x004d90c0, 0x4A)
DC_ADDRESS(0x0cc138, 0x78)
MAC_ADDRESS(0x0f4c84, 0x6c)
OD_ADDRESS(0x56d270, 0x88)
DC_LOC(1338, 20)
long hero::get_number_in_backpack(bool countWarMachines) const
{
    int slot;
    long count = 0;
    if (countWarMachines)
        return backpack_count;
    for (slot = 0; slot < HERO_BACKPACK_CAPACITY; slot++) {
        int artifactId = backpack[slot].type;
        if (artifactId == eArtifactNone)
            continue;
        if (artifactId != eArtifactCatapult && artifactId != eArtifactBallista
            && artifactId != eArtifactAmmoCart && artifactId != eArtifactFirstAidTent)
            count++;
    }
    return count;
}

// Dead in retail (redundant; SoD 3.1 /Od 0x56d320, unconfirmed in Complete):
// the east/west arm, identical to the default.
VA(0x004d9110, 0x4C)
DC_ADDRESS(0x0cc1b0, 0x38)
MAC_ADDRESS(0x0f4cf0, 0x50)
OD_ADDRESS(0x56d320, 0x73)
DC_LOC(1362, 23)
hero_seqid hero::GetStandSequence()
{
    switch (facing) {
    case MAP_DIRECTION_NORTH:
        return hs_stand_n;
    case MAP_DIRECTION_NORTHEAST:
    case MAP_DIRECTION_NORTHWEST:
        return hs_stand_ne;
    case MAP_DIRECTION_EAST:
    case MAP_DIRECTION_WEST:
        return hs_stand_e;
    case MAP_DIRECTION_SOUTHEAST:
    case MAP_DIRECTION_SOUTHWEST:
        return hs_stand_se;
    case MAP_DIRECTION_SOUTH:
        return hs_stand_s;
    }
    return hs_stand_e;
}

// Dead in retail (redundant; SoD 3.1 /Od 0x56d3b0, unconfirmed in Complete):
// the east/west arm, identical to the default.
VA(0x004d9160, 0x4C)
DC_ADDRESS(0x0cc1e8, 0x38)
MAC_ADDRESS(0x0f4d40, 0x54)
OD_ADDRESS(0x56d3b0, 0x72)
DC_LOC(1389, 23)
hero_seqid boat::GetStandSequence()
{
    switch (facing) {
    case MAP_DIRECTION_NORTH:
        return hs_stand_n;
    case MAP_DIRECTION_NORTHEAST:
    case MAP_DIRECTION_NORTHWEST:
        return hs_stand_ne;
    case MAP_DIRECTION_EAST:
    case MAP_DIRECTION_WEST:
        return hs_stand_e;
    case MAP_DIRECTION_SOUTHEAST:
    case MAP_DIRECTION_SOUTHWEST:
        return hs_stand_se;
    case MAP_DIRECTION_SOUTH:
        return hs_stand_s;
    }
    return hs_stand_e;
}

// Evidence: SoD 3.1 /Od 0x56d440 and 0x56d4e0 support TArtifact
// arguments and bool returns for both queries. Dreamcast used int.
VA(0x004d91b0, 0x3F)
DC_ADDRESS(0x0cc220, 0x4a)
MAC_ADDRESS(0x0f4d94, 0x68)
OD_ADDRESS(0x56d440, 0x77)
DC_LOC(1422, 20)
bool hero::HasArtifact(TArtifact whichArtifact) const
{
    for (int slot = 0; slot < kNumArtifactSlots; slot++) {
        if (equipped[slot].type == whichArtifact)
            return true;
    }
    for (int backpackSlot = 0; backpackSlot < HERO_BACKPACK_CAPACITY; backpackSlot++) {
        if (backpack[backpackSlot].type == whichArtifact)
            return true;
    }
    return false;
}

// A combination grants the effects of each of its components.
//
// Evidence: Dreamcast records two nested scopes for the early return.
// Removing the inner braces changes expansion in GetLuck.
VA(0x004d91f0, 0x70)
DC_ADDRESS(0x0cc26c, 0x3c)
MAC_ADDRESS(0x0f4dfc, 0xc4)
DC_LOC(1446, 16)
bool hero::IsWieldingArtifact(TArtifact whichArtifact) const
{
    if (whichArtifact == eArtifactSpellbook) {
        return equipped[eArtifactSlotSpellbook].type == whichArtifact;
    } else {
        for (int slot = 0; slot < kNumArtifactSlots; slot++) {
            if (equipped[slot].type == whichArtifact) {
                return true;
            }
        }
    }
    return akArtifactTraits[whichArtifact].m_targetCombo != NO_ARTIFACT_COMBINATION
        && IsWieldingArtifact(g_combinationArtifacts[
               akArtifactTraits[whichArtifact].m_targetCombo].m_artifactId);
}

// The caller must pass a siege weapon. Catapults cannot be destroyed.
VA(0x004d9260, 0x68)
DC_ADDRESS(0x0cc2a8, 0x56)
MAC_ADDRESS(0x0f4ec0, 0x8c)
OD_ADDRESS(0x56d5d0, 0x9c)
DC_LOC(1466, 32)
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
    for (int slot = 0; slot < kNumArtifactSlots; slot++) {
        if (equipped[slot].type == artifact) {
            remove_artifact(TArtifactSlot(slot));
            return;
        }
    }
}

VA(0x004d92d0, 0x59)
DC_ADDRESS(0x0cc300, 0x48)
MAC_ADDRESS(0x0f4f4c, 0xa0)
OD_ADDRESS(0x56d6a0, 0x64)
DC_LOC(1504, 6)
void hero::UseSpell(int cost)
{
    mana = max(mana - cost, 0);
    if (gpAdvManager->status == baseManager::STATUS_ACTIVE &&
        gpCurPlayer->IsLocalHuman())
        gpAdvManager->advWindow->UpdateHeroLocator(CURRENT_HERO_LOCATOR);
}

VA(0x004d9330, 0x1A)
DC_ADDRESS(0x0cc348, 0x18)
MAC_ADDRESS(0x0f4fec, 0x1c)
OD_ADDRESS(0x56d720, 0x2f)
DC_LOC(1515, 6)
void hero::AddSpell(int whichSpell)
{
    in_spellbook[whichSpell] = true;
    available_spells[whichSpell] = true;
}

DC_ADDRESS(0x0cc360, 0x2c)
MAC_ADDRESS(0x0f5008, 0xb4)
DC_LOC(1527, 9)
std::bitset<kNumSpells> mark_spells(TSpellSchool school)
{
    std::bitset<kNumSpells> granted;
    for (int spell = 0; spell < kNumSpells; spell++) {
        if ((akSpellTraits[spell].m_school & school) != 0)
            granted[spell] = true;
    }
    return granted;
}

// Only Titan's Thunder grants its own bolt, even if a tome or the
// Spellbinder's Hat would otherwise include it.
VA(0x004d9350, 0x272)
MAC_ADDRESS(0x0f50bc, 0x214)
OD_ADDRESS(0x56d800, 0x20d)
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
            if (akSpellTraits[spell].m_level == g_spellbindersHatSpellLevel)
                result[spell] = true;
        }
        break;
    }
    case eArtifactArmageddonsBlade:
        result[eSpellFirestorm] = true;
        break;
    case eArtifactSeaCaptainsHat:
        result[eSpellSummonBoat] = true;
        result[eSpellSkuttleBoat] = true;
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
DC_LOC(1542, 48)
void hero::update_spell_list()
{
    std::copy(in_spellbook, in_spellbook + kNumSpells, available_spells);

    for (int slot = 0; slot < kNumArtifactSlots; ++slot) {
        type_artifact current = equipped[slot];
        if (current.type == eArtifactNone)
            continue;
        if (current.type == eArtifactSpellScroll) {
            available_spells[current.spell] = true;
        } else {
            if (akArtifactTraits[current.type].m_givesSpells) {
                std::bitset<kNumSpells> granted = markArtifactSpells(current.type);
                std::transform(available_spells,
                               available_spells + kNumSpells,
                               begin(granted),
                               available_spells, std::logical_or<bool>());
            }
            int comboType = akArtifactTraits[current.type].m_comboType;
            if (comboType != NO_ARTIFACT_COMBINATION) {
                const std::bitset<kNumArtifacts>& components =
                    g_combinationArtifacts[comboType].m_components;
                for (int component = 0; component < kNumArtifacts; component++) {
                    if (components[component] &&
                        akArtifactTraits[component].m_givesSpells) {
                        std::bitset<kNumSpells> granted = markArtifactSpells(component);
                        std::transform(available_spells,
                                       available_spells + kNumSpells,
                                       begin(granted),
                                       available_spells,
                                       std::logical_or<bool>());
                    }
                }
            }
        }
    }
}

DC_ADDRESS(0x0cc49c, 0x44)
MAC_ADDRESS(0x0f5568, 0xb4)
DC_LOC(1594, 10)
void THeroScreenWindow::HeroMessageUpdate(char* cText)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = STATUS_BAR_ID;
    msg.extra = reinterpret_cast<int>(cText);
    BroadcastMessage(msg);
    DrawWindow(true, STATUS_BAR_BORDER_ID, STATUS_BAR_ID);
}

DC_ADDRESS(0x0cc4e0, 0x60)
MAC_ADDRESS(0x0f561c, 0x9c)
DC_LOC(1606, 24)
void hero::HeroScreenUpdate()
{
    // Dead in retail (never read; SoD 3.1 /Od 0x56dd70, unconfirmed in Complete):
    // the status changes below use the overload taking separate arguments.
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
    heroWin->DrawWindow(true);
}

// Each army slot has a portrait, a count and a selection highlight.
VA(0x004d97f0, 0x1A0)
DC_ADDRESS(0x0cc540, 0x1c8)
MAC_ADDRESS(0x0f56b8, 0x240)
DC_LOC(1632, 74)
void hero::UpdateArmies()
{
    int slot;
    message msg;
    msg.id = MESSAGE_WIDGET;

    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (heroArmy.armies[slot] == eCreatureNone) {
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.codeY = slot + THeroScreenWindow::ARMY_PORTRAIT_FIRST_ID;
            msg.extra = widget::WIDGET_DRAWN;
            heroWin->BroadcastMessage(msg);
            msg.codeY = slot + THeroScreenWindow::ARMY_COUNT_FIRST_ID;
            heroWin->BroadcastMessage(msg);
            if (divideStatus)
                msg.codeX = widget::WIDGET_SET_STATUS;
            msg.codeY = slot + THeroScreenWindow::ARMY_SLOT_0_ID;
            heroWin->BroadcastMessage(msg);
        } else {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            msg.codeY = slot + THeroScreenWindow::ARMY_PORTRAIT_FIRST_ID;
            msg.extra = heroArmy.armies[slot] + CREATURE_PORTRAIT_FIRST_FRAME;
            heroWin->BroadcastMessage(msg);
            msg.codeX = widget::WIDGET_SET_STATUS;
            msg.extra = widget::WIDGET_DRAWN;
            heroWin->BroadcastMessage(msg);

            sprintf(gText, "%d", heroArmy.numTroops[slot]);
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = slot + THeroScreenWindow::ARMY_COUNT_FIRST_ID;
            msg.extra = reinterpret_cast<int>(gText);
            heroWin->BroadcastMessage(msg);
            msg.codeX = widget::WIDGET_SET_STATUS;
            msg.extra = widget::WIDGET_DRAWN;
            heroWin->BroadcastMessage(msg);

            int widgetId = slot + THeroScreenWindow::ARMY_SLOT_0_ID;
            if (giHeroScreenSrcIndex == slot) {
                if (divideStatus)
                    heroWin->WidgetClearStatus(widgetId,
                                                          widget::WIDGET_DRAWN);
                else
                    heroWin->WidgetSetStatus(widgetId,
                                                        widget::WIDGET_DRAWN);
            } else if (divideStatus && giHeroScreenSrcIndex >= 0 &&
                       heroArmy.armies[slot] == heroArmy.armies[giHeroScreenSrcIndex]) {
                heroWin->WidgetSetStatus(widgetId,
                                                    widget::WIDGET_DRAWN);
            } else {
                heroWin->WidgetClearStatus(widgetId,
                                                      widget::WIDGET_DRAWN);
            }
        }
    }
}

VA(0x004d9990, 0x65)
DC_ADDRESS(0x0cc708, 0x54)
MAC_ADDRESS(0x0f58f8, 0xd0)
OD_ADDRESS(0x56e0b0, 0x64)
DC_LOC(1709, 5)
void hero::ViewStat(int whichStat, int isQuickView)
{
    NormalDialog(gStatDesc[whichStat],
                 isQuickView ? NORMAL_DIALOG_POPUP
                             : NORMAL_DIALOG_DEFAULT,
                 DIALOG_CENTER, HERO_SCREEN_DIALOG_Y,
                 whichStat + RES_PRIMARY_SKILL_ATTACK,
                 static_cast<unsigned short>(GetPrimarySkill(whichStat))
                     | PRIMARY_STAT_RESOURCE_QUANTITY);
}

VA(0x004d9a00, 0x128)
DC_ADDRESS(0x0cc75c, 0xa2)
MAC_ADDRESS(0x0f59c8, 0x124)
OD_ADDRESS(0x56e130, 0xff)
DC_LOC(1717, 9)
void hero::ViewArtifact(const type_artifact& artifact, int isQuickView)
{
    if (artifact.type == eArtifactSpellScroll)
        NormalDialog(artifact.get_description().c_str(),
                     isQuickView ? NORMAL_DIALOG_POPUP
                                 : NORMAL_DIALOG_DEFAULT,
                     DIALOG_CENTER, HERO_SCREEN_DIALOG_Y, RES_SPELL, artifact.spell);
    else
        NormalDialog(artifact.get_description().c_str(),
                     isQuickView ? NORMAL_DIALOG_POPUP
                                 : NORMAL_DIALOG_DEFAULT,
                     DIALOG_CENTER, HERO_SCREEN_DIALOG_Y);
}

VA(0x004d9b30, 0x18D)
MAC_ADDRESS(0x0f5aec, 0x104)
int hero::showDisassembleArtifactDialog(TArtifact artifact)
{
    std::string text =
        type_artifact(artifact)
            .get_description();
    text += "\n\n";
    text += (*GameText)[GENERAL_TEXT_COMBINATION_ARTIFACT_DISASSEMBLY_PROMPT];
    NormalDialog(text.c_str(), NORMAL_DIALOG_YESNO, DIALOG_CENTER, HERO_SCREEN_DIALOG_Y);
    return gpWindowManager->dialogReturn;
}

// Describe the selected component, but show the assembled artifact's
// name and icon in the question.
VA(0x004d9cc0, 0x200)
MAC_ADDRESS(0x0f5bf0, 0x14c)
OD_ADDRESS(0x56e360, 0x116)
int hero::showAssembleArtifactDialog(TArtifact artifact)
{
    TArtifact assembled =
        g_combinationArtifacts[akArtifactTraits[artifact].m_targetCombo]
            .m_artifactId;
    std::string text =
        type_artifact(artifact)
            .get_description();
    text += "\n\n";
    text += format_string((*GameText)[GENERAL_TEXT_COMBINATION_ARTIFACT_ASSEMBLY_PROMPT_FORMAT],
                          akArtifactTraits[assembled].m_name);
    NormalDialog(text.c_str(), NORMAL_DIALOG_YESNO, DIALOG_CENTER, HERO_SCREEN_DIALOG_Y,
                 RES_ARTIFACT, assembled);
    return gpWindowManager->dialogReturn;
}

// Release the town's garrison before broadcasting a hero's death.
VA(0x004d9ec0, 0x4D3)
DC_ADDRESS(0x0cc800, 0x380)
MAC_ADDRESS(0x0f5d3c, 0x554)
DC_LOC(1732, 95)
void hero::Deallocate(bool bGameLoaded, bool remote_move)
{
    int i;
    int townId;
    bool wasTownGarrison = false;
    townId = gpGame->GetTownId(mapX, mapY, mapZ);
    if (townId >= 0) {
        town* visited = gpGame->GetTown(townId);
        if (visited->garrisonHero == id) {
            visited->garrisonHero = eHeroNone;
            wasTownGarrison = true;
        }
    }

    if (bGameLoaded && !remote_move) {
        SendMapChange(&CMCDeadHero(id, get_location()));
        gpGame->record_hide_hero(this, NO_PLAYER, wasTownGarrison);
    }

    int oldOwner = playerOwner;
    playerData* player = &gpGame->player[playerOwner];
    if (bGameLoaded)
        gpAdvManager->MobilizeCurrHero();
    if (bGameLoaded)
        gpAdvManager->HideRoute(0, 0, 0);

    // Retail bug: the turn replay does not know about the lost boat. Until
    // the hero disappears, it shows the hero standing on the water.
    if (flags & HERO_FLAG_IN_BOAT) {
        gpGame->GetHeroBoat(id, true)->allocated = 0;
        flags &= ~HERO_FLAG_IN_BOAT;
    }

    type_obscuring_object::restore_cell();

    if (!gbSurrenderWin) {
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++)
            heroArmy.Dismiss(i);
    }

    int pos = player->FindHero(id);
    if (pos >= 0) {
        for (i = pos; i < player->numHeroes - 1; i++)
            player->heroes[i] = player->heroes[i + 1];
        player->heroes[player->numHeroes - 1] = eHeroNone;
        player->numHeroes--;
    }
    if (player->currHero == id) {
        player->currHero = eHeroNone;
        if (giCurPlayer == playerOwner)
            gpAdvManager->cursorVisible = false;
        if (oldOwner == giCurPlayer)
            gpAdvManager->bCurHeroMobile = false;
    }
    gpAdvManager->advWindow->UpdateHeroLocators(0);
    gpGame->heroAllocInfo[id] = HERO_AVAILABILITY_FREE;

    if (gbRetreatWin || gbSurrenderWin) {
        int slot = Random(0, playerData::TAVERN_RECRUIT_COUNT - 1);
        THeroID other = gpGame->player[playerOwner].recruits[slot];
        if (other != eHeroNone
            && (gpGame->heroPool[other].flags & HERO_FLAG_FLED_TO_TAVERN)) {
            slot = 1 - slot;
            other = gpGame->player[playerOwner].recruits[slot];
        }
        if (other != eHeroNone
            && gpGame->heroAllocInfo[other] == HERO_AVAILABILITY_RESERVED)
            gpGame->heroAllocInfo[other] = HERO_AVAILABILITY_FREE;
        gpGame->player[playerOwner].recruits[slot] = id;
        gpGame->heroAllocInfo[id] = HERO_AVAILABILITY_RESERVED;
        flags |= HERO_FLAG_FLED_TO_TAVERN;
    }

    if (gbInCampaign) {
        t_campaign_state* campaign = &gpGame->sCampaign;
        // Dragon's Blood identifies Ordwald by portrait and Playing
        // with Fire identifies Lord Haart by hero ID.
        const int ordwaldPortrait = 0x9e;
        switch (campaign->getCurrentCampaign()) {
        case CAMPAIGN_BLOOD:
            if (portrait == ordwaldPortrait)
                gpGame->heroAllocInfo[id] = HERO_AVAILABILITY_RESERVED;
            break;
        case CAMPAIGN_FIRE:
            if (id == eHeroLordHaartLich)
                gpGame->heroAllocInfo[id] = HERO_AVAILABILITY_RESERVED;
            break;
        }
    }

    playerOwner = NO_PLAYER;
    targetY = NO_HERO_TARGET;
    targetX = NO_HERO_TARGET;
    if (!(flags & HERO_FLAG_FLED_TO_TAVERN)) {
        mana = static_cast<short>(GetMaxMana());
        maxMobility = currMobility = GetMobility();
    }

    if (!gbSurrenderWin)
        gpGame->SetRandomHeroArmies(id, false, true);
}

VA(0x004da3a0, 0x76)
DC_ADDRESS(0x0ccb80, 0xe8)
MAC_ADDRESS(0x0f6290, 0xb8)
OD_ADDRESS(0x56eaf0, 0x8d)
DC_LOC(1836, 17)
int hero::GetExperience(int iLevel)
{
    int i;
    if (iLevel <= 12)
        return gMinExpForLevel[iLevel - 1];
    int increment = static_cast<int>(
        (gMinExpForLevel[11] - gMinExpForLevel[10]) * 1.2);
    int total = gMinExpForLevel[11] + increment;
    for (i = 13; i < iLevel; i++) {
        increment *= 1.2;
        total += increment;
    }
    return total;
}

VA(0x004da420, 0xE4)
DC_ADDRESS(0x0ccc68, 0x22)
MAC_ADDRESS(0x0f6348, 0x48)
OD_ADDRESS(0x56eba0, 0x31)
DC_LOC(1857, 2)
int hero::GetExperienceIncrement(int level)
{
    return GetExperience(level + 1) - GetExperience(level);
}

// Past level twelve, each experience increment grows by a fifth.
// Round down after each step, as in GetExperience.
DC_ADDRESS(0x0ccc8c, 0x110)
MAC_ADDRESS(0x0f6390, 0xd0)
DC_LOC(1862, 20)
int hero::GetLevel(int iExperience)
{
    int heroLevel;
    int total;
    int increment;
    for (heroLevel = 1; heroLevel <= 12; heroLevel++) {
        if (iExperience < gMinExpForLevel[heroLevel - 1])
            return heroLevel - 1;
    }
    increment = static_cast<int>(
        (gMinExpForLevel[11] - gMinExpForLevel[10]) * 1.2);
    total = gMinExpForLevel[11] + increment;
    heroLevel = 13;
    while (iExperience >= total) {
        increment = static_cast<int>(increment * 1.2);
        total += increment;
        heroLevel++;
    }
    return heroLevel - 1;
}

VA(0x004da510, 0x1F1)
DC_ADDRESS(0x0ccd9c, 0x1ca)
MAC_ADDRESS(0x0f6460, 0x220)
OD_ADDRESS(0x56ecc0, 0x3af)
DC_LOC(1886, 113)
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
OD_ADDRESS(0x56f160, 0x1b)
DC_LOC(2001, 4)
void hero::ApplyBattleLossTemps()
{
    ApplyBattleWinTemps();
}

static TSecondarySkill get_skill_award(const hero* current_hero,
                                TSkillMastery min_level,
                                TSkillMastery max_level,
                                TSecondarySkill excluded);

// The campaign uses Solmyr's hero slot for Yog.
MAC_ADDRESS(0x0f66a0, 0x50)
static bool isLevelUpCampaignOverride(const hero* currentHero)
{
    if (!gbInCampaign)
        return false;
    if (gpGame->sCampaign.getCurrentCampaign() != CAMPAIGN_YOG)
        return false;
    return currentHero->id == eHeroSolmyr;
}

// Seed each level separately. The first magic school offer resets the
// interval before the second skill is selected.
VA(0x004da720, 0x5DD)
DC_ADDRESS(0x0cd17c, 0x510)
MAC_ADDRESS(0x0f6ac0, 0x664)
DC_LOC(2147, 188)
void hero::CheckLevel()
{
    char cTemp[200];
    int new_level = GetLevel(experience);
    if (new_level == Level)
        return;
    // Dead in retail (never read; SoD 3.1 /Od 0x56f1ec, unconfirmed in Complete):
    // the loop uses the new level directly.
    int levelsGained = new_level - Level;
    int i;
    TSecondarySkill iSSSkillChoice[LEVEL_UP_SKILL_CHOICES];
    while (Level < new_level) {
        Level++;
        sprintf(gText,
                (*GameText)[GENERAL_TEXT_LEVEL_UP_TITLE_FORMAT],
                name);
        SRand(iLevelSeed * 156823 + static_cast<unsigned>(Level) * 214013
              + 154079);

        int roll = SRandom(1, 100);
        int stat = 0;
        const char* chances;
        if (Level <= LEVEL_UP_LOW_LEVEL_LAST)
            chances = akHeroClassTraits[hero_class].m_gainPrimarySkillChance;
        else
            chances = akHeroClassTraits[hero_class].m_gainPrimarySkillChance10P;
        if (isLevelUpCampaignOverride(this)) {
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
        sprintf(cTemp, "\n%s +1", gStatNames[stat]);
        strcat(gText, cTemp);

        iSSSkillChoice[0] = get_skill_award(this, eMasteryBasic, eMasteryExpert,
                                    eSecSkillNone);
        if (iSSSkillChoice[0] == eSecSkillNone)
            iSSSkillChoice[0] = get_skill_award(this, eMasteryNone,
                                        eMasteryExpert, eSecSkillNone);
        if (iSSSkillChoice[0] == eSecSkillSchoolOfFireMagic ||
            iSSSkillChoice[0] == eSecSkillSchoolOfAirMagic ||
            iSSSkillChoice[0] == eSecSkillSchoolOfWaterMagic ||
            iSSSkillChoice[0] == eSecSkillSchoolOfEarthMagic)
            last_magic_school_level = Level;

        iSSSkillChoice[1] = get_skill_award(this, eMasteryNone, eMasteryBasic,
                                    iSSSkillChoice[0]);
        if (iSSSkillChoice[1] == eSecSkillNone)
            iSSSkillChoice[1] = get_skill_award(this, eMasteryNone,
                                        eMasteryExpert, iSSSkillChoice[0]);

        for (i = 0; i < LEVEL_UP_SKILL_CHOICES; i++) {
            if (iSSSkillChoice[i] == eSecSkillWisdom)
                lastWisdom = static_cast<unsigned char>(Level);
            if (iSSSkillChoice[i] == eSecSkillSchoolOfFireMagic ||
                iSSSkillChoice[i] == eSecSkillSchoolOfAirMagic ||
                iSSSkillChoice[i] == eSecSkillSchoolOfWaterMagic ||
                iSSSkillChoice[i] == eSecSkillSchoolOfEarthMagic)
                last_magic_school_level = Level;
        }

        if (!gbInNewGameSetup && playerOwner >= 0 &&
            gpGame->IsLocalHuman(playerOwner)) {
            launch_sample("nwherolv.82m");
            // Dead in retail (never read; SoD 3.1 /Od 0x56f55c, unconfirmed in Complete):
            // only the checks setting giDialogTimeout affect the dialog.
            int timeout = 0;
            if (gbRemoteOn && !gpCurPlayer->IsLocalHuman())
                timeout = DIALOG_TIMEOUT_MS;

            // Show the next mastery. The current level is already the
            // zero-based frame within the offered skill's group.
            if (iSSSkillChoice[0] == eSecSkillNone) {
                TLevelUpWindow level_up_window(this, stat);
                if (gpGame->IsMultiplayer() &&
                    g_turnDuration.IsExpired())
                    giDialogTimeout = DIALOG_TIMEOUT_MS;
                level_up_window.DoModal(false);
            } else if (iSSSkillChoice[1] == eSecSkillNone) {
                TLevelUpWindow level_up_window(
                    this, stat,
                    (iSSSkillChoice[0] + 1) * kNumMasteries
                        + SSLevel[iSSSkillChoice[0]]);
                if (gpGame->IsMultiplayer() &&
                    g_turnDuration.IsExpired())
                    giDialogTimeout = DIALOG_TIMEOUT_MS;
                level_up_window.DoModal(false);
                GiveSS(iSSSkillChoice[0], 1);
            } else {
                sprintf(cTemp,
                        (*GameText)[GENERAL_TEXT_LEVEL_UP_CHOICE_FORMAT],
                        gSecondarySkillLevels[SSLevel[iSSSkillChoice[0]]],
                        akSSkillTraits[iSSSkillChoice[0]].m_name,
                        gSecondarySkillLevels[SSLevel[iSSSkillChoice[1]]],
                        akSSkillTraits[iSSSkillChoice[1]].m_name);
                strcat(gText, cTemp);
                {
                    TLevelUpWindow level_up_window(
                        this, stat,
                        (iSSSkillChoice[0] + 1) * kNumMasteries
                            + SSLevel[iSSSkillChoice[0]],
                        (iSSSkillChoice[1] + 1) * kNumMasteries
                            + SSLevel[iSSSkillChoice[1]]);
                    if (gpGame->IsMultiplayer() &&
                        g_turnDuration.IsExpired())
                        giDialogTimeout = DIALOG_TIMEOUT_MS;
                    level_up_window.DoModal(false);
                }
                if (gpWindowManager->dialogReturn ==
                    DIALOG_RETURN_TIMEOUT) {
                    GiveSS(AI_choose_secondary_skill(
                               this, iSSSkillChoice[0], iSSSkillChoice[1],
                               !gbInNewGameSetup && playerOwner >= 0), 1);
                } else if (gpWindowManager->dialogReturn ==
                           TLevelUpWindow::SKILLICON_1_ID) {
                    GiveSS(iSSSkillChoice[0], 1);
                } else if (gpWindowManager->dialogReturn ==
                           TLevelUpWindow::SKILLICON_2_ID) {
                    GiveSS(iSSSkillChoice[1], 1);
                }
            }
        } else if (iSSSkillChoice[0] != eSecSkillNone) {
            if (iSSSkillChoice[1] != eSecSkillNone)
                GiveSS(AI_choose_secondary_skill(
                           this, iSSSkillChoice[0], iSSSkillChoice[1],
                           !gbInNewGameSetup && playerOwner >= 0), 1);
            else
                GiveSS(iSSSkillChoice[0], 1);
        }
    }
    Level = new_level;
}

// Offer Wisdom or a school of magic when due. For the general draw,
// an existing skill can still improve even if the scenario forbids
// learning it. Elementalists use the longer gaps between offers, just
// like the Might classes.
VA(0x004dad00, 0x283)
DC_ADDRESS(0x0ccf78, 0x204)
MAC_ADDRESS(0x0f66f0, 0x3d0)
DC_LOC(2014, 126)
static TSecondarySkill get_skill_award(const hero* current_hero,
                                      TSkillMastery min_level, TSkillMastery max_level,
                                      TSecondarySkill excluded)
{
    DATA(0x00679cbc) static TSecondarySkill schools[kNumSpellSchools] = {
        eSecSkillSchoolOfFireMagic, eSecSkillSchoolOfAirMagic,
        eSecSkillSchoolOfWaterMagic, eSecSkillSchoolOfEarthMagic
    };
    int skill;
    int total;
    const THeroClassTraits& classTraits =
        akHeroClassTraits[current_hero->hero_class];
    const bool* skillDisabled = gpGame->m_ssDisabled;
    if (isLevelUpCampaignOverride(current_hero))
        skillDisabled = g_campaignDisabledSkills;

    if (current_hero->numSSs >= kNumSecSkillsPerHero)
        min_level = eMasteryBasic;
    if (min_level >= max_level)
        return eSecSkillNone;

    int wisdomGap = 3;
    long levels_between_schools = 3;
    if (current_hero->hero_class == eClassCleric ||
        current_hero->hero_class == eClassDruid ||
        current_hero->hero_class == eClassWizard ||
        current_hero->hero_class == eClassHeretic ||
        current_hero->hero_class == eClassNecromancer ||
        current_hero->hero_class == eClassWarlock ||
        current_hero->hero_class == eClassBattleMage ||
        current_hero->hero_class == eClassWitch) {
        wisdomGap = 3;
        levels_between_schools = 3;
    } else {
        wisdomGap = 6;
        levels_between_schools = 4;
    }

    if (current_hero->lastWisdom + wisdomGap <= current_hero->Level) {
        const TSkillMastery wisdom = current_hero->get_secondary_skill(eSecSkillWisdom);
        if (wisdom < max_level && wisdom >= min_level
            && excluded != eSecSkillWisdom && !skillDisabled[eSecSkillWisdom])
            return eSecSkillWisdom;
    }
    int i;
    int chance;
    if (current_hero->last_magic_school_level + levels_between_schools <=
            current_hero->Level &&
        excluded != eSecSkillSchoolOfFireMagic &&
        excluded != eSecSkillSchoolOfAirMagic &&
        excluded != eSecSkillSchoolOfWaterMagic &&
        excluded != eSecSkillSchoolOfEarthMagic) {
        total = 0;
        for (i = 0; i < kNumSpellSchools; i++) {
            skill = schools[i];
            if (current_hero->SSLevel[skill] >= max_level ||
                current_hero->SSLevel[skill] < min_level ||
                skillDisabled[skill])
                continue;
            if (current_hero->SSLevel[skill] > eMasteryNone)
                total++;
            else
                total += classTraits.m_gainSecondarySkillChance[skill];
        }
        if (total > 0) {
            total = Random(1, total);
            for (i = 0; i < kNumSpellSchools; i++) {
                skill = schools[i];
                if (current_hero->SSLevel[skill] >= max_level ||
                    current_hero->SSLevel[skill] < min_level ||
                    skillDisabled[skill])
                    continue;
                if (current_hero->SSLevel[skill] > eMasteryNone)
                    total--;
                else
                    total -= classTraits.m_gainSecondarySkillChance[skill];
                if (total <= 0)
                    return TSecondarySkill(skill);
            }
        }
    }

    total = 0;
    for (skill = 0; skill < kNumSecSkills; skill++) {
        if (current_hero->SSLevel[skill] >= max_level ||
            current_hero->SSLevel[skill] < min_level)
            continue;
        if (skill == excluded)
            continue;
        chance = !skillDisabled[skill]
            ? classTraits.m_gainSecondarySkillChance[skill] : 0;
        if (chance == 0 && current_hero->SSLevel[skill] > eMasteryNone)
            chance = 1;
        total += chance;
    }
    if (total == 0)
        return eSecSkillNone;

    total = Random(1, total);
    for (skill = 0; skill < kNumSecSkills; skill++) {
        if (current_hero->SSLevel[skill] >= max_level ||
            current_hero->SSLevel[skill] < min_level)
            continue;
        if (skill == excluded)
            continue;
        chance = !skillDisabled[skill]
            ? classTraits.m_gainSecondarySkillChance[skill] : 0;
        if (chance == 0 && current_hero->SSLevel[skill] > eMasteryNone)
            chance = 1;
        total -= chance;
        if (total <= 0)
            return TSecondarySkill(skill);
    }
    return eSecSkillNone;
}

DC_ADDRESS(0x0cd68c, 0x5c)
MAC_ADDRESS(0x0f7124, 0xc8)
DC_LOC(2340, 23)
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
        heroWin->BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
    }
    heroWin->BroadcastMessage(msg);
}

VA(0x004daf90, 0x23A)
DC_ADDRESS(0x0cd6e8, 0x58)
MAC_ADDRESS(0x0f71ec, 0x124)
DC_LOC(2365, 16)
void THeroScreenWindow::update_slot(TArtifactSlot slot)
{
    TArtifact artifact = gpHVHero->get_artifact(slot).type;
    if (artifact == eArtifactNone) {
        int slotType = akArtifactSlotTraits[slot].m_type;
        unsigned int remaining = gpHVHero->getLockedSlotCount(slotType);
        if (remaining > 0) {
            const std::bitset<kNumArtifactSlots>& slots =
                aArtifactSlotMasks[slotType];
            int i = ARTIFACT_SLOT_COUNT;
            for (;;) {
                --i;
                if (!slots[i])
                    continue;
                if (i == slot) {
                    artifact = TArtifact(ARTIFACT_LOCKED_FRAME);
                    break;
                }
                if (gpHVHero->get_artifact(TArtifactSlot(i)).type == eArtifactNone
                    && --remaining == 0)
                    break;
            }
        }
    }

    if (holding_artifact.type != eArtifactNone
        && gpHVHero->canReplaceArtifactInSlot(
               holding_artifact.type, slot)) {
        update_artifact_slot(slot + ARTIFACT_UNDERLAY_FIRST_ID, artifact);
        update_artifact_slot(slot + ARTIFACT_SLOT_0_ID,
                             TArtifact(ARTIFACT_HIGHLIGHT_FRAME));
    } else {
        update_artifact_slot(slot + ARTIFACT_UNDERLAY_FIRST_ID, eArtifactNone);
        update_artifact_slot(slot + ARTIFACT_SLOT_0_ID, artifact);
    }
}

VA(0x004db1d0, 0x17)
DC_ADDRESS(0x0cd740, 0x2a)
MAC_ADDRESS(0x0f7310, 0x50)
OD_ADDRESS(0x570340, 0x39)
DC_LOC(2383, 6)
void THeroScreenWindow::update_all_slots()
{
    for (long slot = ARTIFACT_SLOT_FIRST;
         slot < ARTIFACT_SLOT_COUNT; slot++)
        update_slot(TArtifactSlot(slot));
}

DC_ADDRESS(0x0cd76c, 0x22)
MAC_ADDRESS(0x0f7360, 0x38)
DC_LOC(2393, 4)
void UpdateBackpackItem(int i)
{
    update_artifact_slot(i + THeroScreenWindow::BACKPACK_SLOT_0_ID,
                       gpHVHero->get_backpack(i).type);
}

VA(0x004db1f0, 0x160)
DC_ADDRESS(0x0cd790, 0xdc)
MAC_ADDRESS(0x0f7398, 0x13c)
DC_LOC(2399, 28)
void UpdateBackpack()
{
    int i;
    message msg;
    msg.id = MESSAGE_WIDGET;

    for (i = 0; i < THeroScreenWindow::VISIBLE_BACKPACK_SLOTS; i++)
        UpdateBackpackItem(i);

    msg.codeX = gpHVHero->get_last_backpack_index() + 1
                    > THeroScreenWindow::VISIBLE_BACKPACK_SLOTS
        ? widget::WIDGET_CLEAR_STATUS : widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_DIMMED_NODRAW;
    msg.codeY = THeroScreenWindow::BACKPACK_SCROLL_LEFT_ID;
    heroWin->BroadcastMessage(msg);
    msg.codeY = THeroScreenWindow::BACKPACK_SCROLL_RIGHT_ID;
    heroWin->BroadcastMessage(msg);

    msg.codeX = gpHVHero->get_last_backpack_index() + 1
                    > THeroScreenWindow::VISIBLE_BACKPACK_SLOTS
        ? widget::WIDGET_SET_STATUS : widget::WIDGET_CLEAR_STATUS;
    msg.extra = widget::WIDGET_ACTIVE;
    msg.codeY = THeroScreenWindow::BACKPACK_SCROLL_LEFT_ID;
    heroWin->BroadcastMessage(msg);
    msg.codeY = THeroScreenWindow::BACKPACK_SCROLL_RIGHT_ID;
    heroWin->BroadcastMessage(msg);
}

VA(0x004db350, 0x86)
DC_ADDRESS(0x0cd86c, 0x4c)
MAC_ADDRESS(0x0f74d4, 0x7c)
OD_ADDRESS(0x5704f0, 0x74)
DC_LOC(2432, 13)
void type_artifact::get_rollover_text(char* buffer) const
{
    if (type == eArtifactNone)
        strcpy(buffer, cHeroScreen[HERO_TEXT_EMPTY_SLOT]);
    else if (type == eArtifactSpellbook)
        strcpy(buffer, cHeroScreen[HERO_TEXT_SPELLBOOK]);
    else
        sprintf(buffer, cHeroScreen[HERO_TEXT_ARTIFACT_FORMAT],
                akArtifactTraits[type].m_name);
}

// Scroll descriptions use brackets to mark where the spell name goes.
VA(0x004db3e0, 0x277)
DC_ADDRESS(0x0cd8b8, 0x10a)
MAC_ADDRESS(0x0f7550, 0x15c)
OD_ADDRESS(0x570590, 0x15a)
DC_LOC(2450, 19)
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
DC_LOC(2477, 244)
void THeroScreenWindow::UpdateHeroScreenStatusBar(message& msg)
{
    int slot;
    int skillIndex;
    if (holding_artifact.type != eArtifactNone)
        return;

    switch (msg.codeY) {
    case PRIMARY_SKILL_0_ID:
    case PRIMARY_SKILL_1_ID:
    case PRIMARY_SKILL_2_ID:
    case PRIMARY_SKILL_3_ID:
        sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
                gStatNames[msg.codeY - PRIMARY_SKILL_0_ID]);
        break;

    case PORTRAIT_ID:
        sprintf(gText,
                (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                gpHVHero->name, gpHVHero->get_class_name());
        break;

    case MORALE_ID:
        if (gpHVHero->GetMorale(NULL, false, true) > 0)
            strcpy(gText, cHeroScreen[HERO_TEXT_GOOD_MORALE]);
        else if (gpHVHero->GetMorale(NULL, false, true) == 0)
            strcpy(gText, cHeroScreen[HERO_TEXT_NEUTRAL_MORALE]);
        else
            strcpy(gText, cHeroScreen[HERO_TEXT_BAD_MORALE]);
        break;

    case LUCK_ID:
        if (gpHVHero->GetLuck(NULL, false, true) > 0)
            strcpy(gText, cHeroScreen[HERO_TEXT_GOOD_LUCK]);
        else if (gpHVHero->GetLuck(NULL, false, true) == 0)
            strcpy(gText, cHeroScreen[HERO_TEXT_NEUTRAL_LUCK]);
        else
            strcpy(gText, cHeroScreen[HERO_TEXT_BAD_LUCK]);
        break;

    case SPECIALTY_LABEL_ID:
    case SPECIALTY_ICON_ID:
    case SPECIALTY_TEXT_ID:
        strcpy(gText, cHeroScreen[HERO_TEXT_SPECIALTY]);
        break;

    case EXPERIENCE_LABEL_ID:
    case EXPERIENCE_TEXT_ID:
    case EXPERIENCE_ICON_ID:
        strcpy(gText, cHeroScreen[HERO_TEXT_EXPERIENCE]);
        break;

    case MANA_LABEL_ID:
    case MANA_TEXT_ID:
    case MANA_ICON_ID:
        strcpy(gText, cHeroScreen[HERO_TEXT_MANA]);
        break;

    case FORMATION_LOOSE_ID:
        strcpy(gText, cHeroScreen[HERO_TEXT_LOOSE_FORMATION]);
        break;

    case FORMATION_TIGHT_ID:
        strcpy(gText, cHeroScreen[HERO_TEXT_TIGHT_FORMATION]);
        break;

    case TACTICS_ID:
        if (gpHVHero->formation & hero::PlacementFormation)
            strcpy(gText, cHeroScreen[HERO_TEXT_TACTICS_WHEN_ACTIVE]);
        else
            strcpy(gText, cHeroScreen[HERO_TEXT_TACTICS_WHEN_INACTIVE]);
        break;

    case SPLIT_ID:
        sprintf(gText, cHeroScreen[HERO_TEXT_SPLIT_FORMAT],
                (*GameText)[GENERAL_TEXT_GENERIC_CREATURE_PLURAL]);
        break;

    case QUEST_LOG_ID:
        strcpy(gText, cHeroScreen[HERO_TEXT_QUEST_LOG]);
        break;

    case ARMY_SLOT_0_ID:
    case ARMY_SLOT_1_ID:
    case ARMY_SLOT_2_ID:
    case ARMY_SLOT_3_ID:
    case ARMY_SLOT_4_ID:
    case ARMY_SLOT_5_ID:
    case ARMY_SLOT_6_ID:
        slot = msg.codeY - ARMY_SLOT_0_ID;
        if (giHeroScreenSrcIndex == HERO_SCREEN_NO_ARMY_SLOT) {
            if (gpHVHero->heroArmy.armies[slot] != eCreatureNone)
                sprintf(gText, cHeroScreen[HERO_TEXT_CREATURE_FORMAT],
                        GetArmyName(gpHVHero->heroArmy.armies[slot],
                                    CREATURE_NAME_SINGULAR));
            else
                strcpy(gText, cHeroScreen[HERO_TEXT_EMPTY_SLOT]);
        } else if (giHeroScreenSrcIndex == slot) {
            sprintf(gText, cHeroScreen[HERO_TEXT_CREATURE_FORMAT],
                    GetArmyName(gpHVHero->heroArmy.armies[slot],
                                CREATURE_NAME_SINGULAR));
        } else if (castleOpen != 0) {
            if (gpHVHero->heroArmy.armies[slot] != eCreatureNone)
                sprintf(gText, cHeroScreen[HERO_TEXT_CREATURE_FORMAT],
                        GetArmyName(gpHVHero->heroArmy.armies[slot],
                                    CREATURE_NAME_SINGULAR));
            else
                strcpy(gText, cHeroScreen[HERO_TEXT_EMPTY_SLOT]);
        } else if (gpHVHero->heroArmy.armies[slot] == eCreatureNone) {
            if (divideStatus)
                sprintf(gText, cHeroScreen[HERO_TEXT_SPLIT_FORMAT],
                        GetArmyName(gpHVHero->heroArmy.armies[
                                        giHeroScreenSrcIndex]));
            else
                sprintf(gText, cHeroScreen[HERO_TEXT_MOVE_STACK_FORMAT],
                        GetArmyName(gpHVHero->heroArmy.armies[
                                        giHeroScreenSrcIndex]));
        } else if (gpHVHero->heroArmy.armies[slot]
                   == gpHVHero->heroArmy.armies[giHeroScreenSrcIndex]) {
            sprintf(gText, cHeroScreen[HERO_TEXT_MERGE_STACKS_FORMAT],
                    GetArmyName(gpHVHero->heroArmy.armies[slot]));
        } else {
            sprintf(gText, cHeroScreen[HERO_TEXT_SWAP_STACKS_FORMAT],
                    GetArmyName(gpHVHero->heroArmy.armies[
                                    giHeroScreenSrcIndex],
                                CREATURE_NAME_SINGULAR),
                    GetArmyName(gpHVHero->heroArmy.armies[slot],
                                CREATURE_NAME_SINGULAR));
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
    case ARTIFACT_SLOT_18_ID: {
        int artifactSlot = msg.codeY - ARTIFACT_SLOT_0_ID;
        gpHVHero->get_artifact(TArtifactSlot(artifactSlot))
            .get_rollover_text(gText);
        break;
    }

    case BACKPACK_SLOT_0_ID: case BACKPACK_SLOT_1_ID:
    case BACKPACK_SLOT_2_ID: case BACKPACK_SLOT_3_ID:
    case BACKPACK_SLOT_4_ID: {
        int backpackSlot = msg.codeY - BACKPACK_SLOT_0_ID;
        gpHVHero->get_backpack(backpackSlot).get_rollover_text(gText);
        break;
    }

    case DISMISS_ID:
        sprintf(gText, cHeroScreen[HERO_TEXT_DISMISS_FORMAT],
                gpHVHero->name, gpHVHero->get_class_name());
        break;

    case EXIT_ID:
        strcpy(gText, cHeroScreen[HERO_TEXT_EXIT]);
        break;

    default:
        if (msg.codeY >= SKILL_ICON_FIRST_ID
            && msg.codeY <= SKILL_ICON_LAST_ID) {
            skillIndex = msg.codeY - SKILL_ICON_FIRST_ID;
            goto showSkill;
        }
        if (msg.codeY >= SKILL_NAME_FIRST_ID
            && msg.codeY <= SKILL_NAME_LAST_ID) {
            skillIndex = msg.codeY - SKILL_NAME_FIRST_ID;
            goto showSkill;
        }
        if (msg.codeY >= SKILL_LEVEL_FIRST_ID
            && msg.codeY <= SKILL_LEVEL_LAST_ID) {
            skillIndex = msg.codeY - SKILL_LEVEL_FIRST_ID;
        showSkill:
            if (skillIndex < gpHVHero->numSSs) {
                int skill = gpHVHero->GetNthSS(skillIndex);
                sprintf(gText, cHeroScreen[HERO_TEXT_SECONDARY_SKILL_FORMAT],
                        gSecondarySkillLevels[
                            gpHVHero->SSLevel[skill] - 1],
                        akSSkillTraits[skill].m_name);
                break;
            }
        }
        gText[0] = 0;
        break;
    }

    HeroMessageUpdate(gText);
}

// Right-click inspects the equipped item. Left-click picks it up,
// swaps it or opens the spellbook.
DC_ADDRESS(0x0cdf30, 0x20e)
MAC_ADDRESS(0x0f7e64, 0x42c)
DC_LOC(2726, 65)
static void handle_artifact_click(long code, unsigned char right_mouse)
{
    long slot = code - THeroScreenWindow::ARTIFACT_SLOT_0_ID;
    type_artifact old_artifact = gpHVHero->get_artifact(TArtifactSlot(slot));

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type != eArtifactNone) {
            if (right_mouse) {
                if (gpGame->iGameType >= GAME_TYPE_SOD) {
                    int comboType =
                        akArtifactTraits[old_artifact.type].m_comboType;
                    int targetCombo =
                        akArtifactTraits[old_artifact.type].m_targetCombo;
                    if (comboType != NO_ARTIFACT_COMBINATION) {
                        if (gpHVHero->showDisassembleArtifactDialog(
                                old_artifact.type)
                            == DIALOG_RETURN_ACCEPT) {
                            gpHVHero->disassembleCombinationArtifact(slot);
                            gpHVHero->UpdateStats();
                            heroWin->update_all_slots();
                            heroWin->DrawWindow(true);
                        }
                    } else if (targetCombo != NO_ARTIFACT_COMBINATION
                               && gpHVHero->hasCombinationArtifactComponents(targetCombo)) {
                        if (gpHVHero->showAssembleArtifactDialog(
                                old_artifact.type)
                            == DIALOG_RETURN_ACCEPT) {
                            gpHVHero->assembleCombinationArtifact(targetCombo,
                                                           slot);
                            gpHVHero->UpdateStats();
                            heroWin->update_all_slots();
                            heroWin->DrawWindow(true);
                        }
                    } else {
                        gpHVHero->ViewArtifact(old_artifact, right_mouse);
                    }
                } else {
                    gpHVHero->ViewArtifact(old_artifact, right_mouse);
                }
            } else if (slot == eArtifactSlotSpellbook) {
                TSpellbookWindow spell_book_window(
                    *gpHVHero, NULL, TSpellbookWindow::eContextNeither,
                    gpHVHero->get_location_special_terrain());
                spell_book_window.DoModal(false);
            } else if (slot == eArtifactSlotWarMachine4) {
                NormalDialog((*GameText)[GENERAL_TEXT_CATAPULT_MUST_BE_EQUIPPED],
                             NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                             RES_ARTIFACT, eArtifactCatapult);
            } else if (gpCurPlayer->IsLocalHuman()) {
                holding_artifact = old_artifact;
                gpHVHero->remove_artifact(TArtifactSlot(slot));
                gpHVHero->UpdateStats();
                heroWin->update_all_slots();
                heroWin->DrawWindow(true);
                gpMouseManager->SetPointer(
                    holding_artifact.type,
                    mouseManager::ARTIFACT_SET);
            }
        }
    } else if (!right_mouse && gpHVHero->canReplaceArtifactInSlot(
                holding_artifact.type, slot)) {
        if (old_artifact.type == eArtifactNone) {
            gpHVHero->equip_artifact(
                holding_artifact, TArtifactSlot(slot));
            if (gpGame->iGameType >= GAME_TYPE_SOD)
                gpHVHero->offerCombinationArtifactAssembly(slot);
            gpHVHero->UpdateStats();
            holding_artifact.type = eArtifactNone;
            heroWin->update_all_slots();
            heroWin->DrawWindow(true);
            gpMouseManager->SetPointer(
                mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
        } else {
            gpHVHero->remove_artifact(TArtifactSlot(slot));
            gpHVHero->equip_artifact(
                holding_artifact, TArtifactSlot(slot));
            if (gpGame->iGameType >= GAME_TYPE_SOD)
                gpHVHero->offerCombinationArtifactAssembly(slot);
            gpHVHero->UpdateStats();
            holding_artifact = old_artifact;
            heroWin->update_all_slots();
            heroWin->DrawWindow(true);
            gpMouseManager->SetPointer(
                holding_artifact.type,
                mouseManager::ARTIFACT_SET);
        }
    }
}

VA(0x004dbd90, 0x1E)
DC_ADDRESS(0x0ce140, 0x28)
MAC_ADDRESS(0x0f8290, 0x38)
OD_ADDRESS(0x571080, 0x44)
DC_LOC(2796, 6)
long hero::get_last_backpack_index() const
{
    for (long slot = HERO_BACKPACK_CAPACITY; slot--; ) {
        if (backpack[slot].type != eArtifactNone)
            return slot;
    }
    return -1;
}

// The hero screen shows backpack entries 0 to 4, and its arrows call
// these. Scrolling rotates entries 0 through the last filled one by a
// single place; empty entries in between move too.
//
//     backpack        A  B  C  D  E  F  .  .     last filled = 5
//     rotate left     F  A  B  C  D  E  .  .
//     rotate right    B  C  D  E  F  A  .  .
VA(0x004dbdb0, 0x57)
DC_ADDRESS(0x0ce168, 0x62)
MAC_ADDRESS(0x0f82c8, 0x94)
OD_ADDRESS(0x5710e0, 0x8e)
DC_LOC(2809, 16)
void hero::rotate_backpack_left()
{
    long last = get_last_backpack_index();
    if (last < 0)
        return;
    type_artifact temp = backpack[last];
    while (last > 0) {
        backpack[last] = backpack[last - 1];
        last--;
    }
    backpack[0] = temp;
}

VA(0x004dbe10, 0x68)
DC_ADDRESS(0x0ce1cc, 0x94)
MAC_ADDRESS(0x0f835c, 0x90)
OD_ADDRESS(0x5711a0, 0x99)
DC_LOC(2830, 14)
void hero::rotate_backpack_right()
{
    long last = get_last_backpack_index();
    if (last <= 0)
        return;
    type_artifact temp = backpack[0];
    for (long slot = 0; slot < last; slot++)
        backpack[slot] = backpack[slot + 1];
    backpack[last] = temp;
}

// The pieces must be equipped. Backpack items do not count.
VA(0x004dbe80, 0xA4)
MAC_ADDRESS(0x0f83ec, 0xc8)
OD_ADDRESS(0x571260, 0x84)
bool hero::hasCombinationArtifactComponents(int combination)
{
    std::bitset<kNumArtifacts> missingComponents =
        g_combinationArtifacts[combination].m_components;
    for (int slot = 0; slot < kNumArtifactSlots; slot++) {
        if (equipped[slot].type != eArtifactNone)
            missingComponents[equipped[slot].type] = false;
    }
    return missingComponents.none();
}

VA(0x004dbf30, 0x133)
MAC_ADDRESS(0x0f84b4, 0x184)
bool hero::assembleCombinationArtifact(int combination, long slot)
{
    std::bitset<kNumArtifacts> components =
        g_combinationArtifacts[combination].m_components;
    if (slot != -1) {
        components[equipped[slot].type] = false;
        remove_artifact(TArtifactSlot(slot));
    }

    int i = kNumArtifactSlots;
    while (components.any()) {
        i--;
        if (equipped[i].type != eArtifactNone
            && components[equipped[i].type]) {
            components[equipped[i].type] = false;
            remove_artifact(TArtifactSlot(i));
        }
    }

    return equip_artifact(
        g_combinationArtifacts[combination].m_artifactId,
        eArtifactSlotAny);
}

VA(0x004dc070, 0x87)
MAC_ADDRESS(0x0f8638, 0xb4)
OD_ADDRESS(0x571490, 0x9c)
void hero::disassembleCombinationArtifact(long slot)
{
    int combination =
        akArtifactTraits[equipped[slot].type].m_comboType;
    remove_artifact(TArtifactSlot(slot));

    const std::bitset<kNumArtifacts>& components =
        g_combinationArtifacts[combination].m_components;
    for (int artifactId = 0; artifactId < kNumArtifacts; artifactId++) {
        if (components[artifactId]) {
            type_artifact artifact(static_cast<TArtifact>(artifactId) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */);
            equip_artifact(artifact, eArtifactSlotAny);
        }
    }
}

// Offer a given combination only once per player.
VA(0x004dc100, 0x217)
MAC_ADDRESS(0x0f86ec, 0x1e0)
OD_ADDRESS(0x571560, 0x1be)
void hero::offerCombinationArtifactAssembly(long slot)
{
    playerData& player = gpGame->player[playerOwner];
    int combo = akArtifactTraits[equipped[slot].type].m_comboType;

    if (combo != NO_ARTIFACT_COMBINATION) {
        player.m_offeredCombinations[combo] = true;
    } else {
        combo = akArtifactTraits[equipped[slot].type].m_targetCombo;
        if (combo != NO_ARTIFACT_COMBINATION
            && !player.m_offeredCombinations[combo]
            && hasCombinationArtifactComponents(combo)) {
            player.m_offeredCombinations[combo] = true;

            TArtifact assembled = g_combinationArtifacts[combo].m_artifactId;
            std::string prompt = format_string((*GameText)[GENERAL_TEXT_COMBINATION_ARTIFACT_ASSEMBLY_PROMPT_FORMAT],
                                               akArtifactTraits[assembled].m_name);
            NormalDialog(prompt.c_str(), NORMAL_DIALOG_YESNO, DIALOG_CENTER, DIALOG_CENTER,
                         RES_ARTIFACT, assembled);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                assembleCombinationArtifact(combo, slot);
        }
    }
}

// Account for known sources of morale and show the remaining difference
// as other modifiers.
VA(0x004dc320, 0x793)
DC_ADDRESS(0x0ce260, 0x3e8)
MAC_ADDRESS(0x0f88cc, 0x5dc)
OD_ADDRESS(0x571790, 0x586)
DC_LOC(2849, 165)
std::string hero::get_morale_description() const
{
    int tracked_bonus = 0;
    std::string result;

    if (flags & HERO_FLAG_CHEAT_MORALE) {
        result = (*GameText)[GENERAL_TEXT_CHEAT_MAXIMUM];
        tracked_bonus += g_moraleLuckCheatBonus;
    }

    if (this->IsWieldingArtifact(eArtifactPendantOfCourage)) {
        result += cMoraleInfo[26];
        tracked_bonus += 3;
    }
    if (this->IsWieldingArtifact(eArtifactStillEyeOfTheDragon)) {
        result += cMoraleInfo[4];
        tracked_bonus++;
    }
    if (this->IsWieldingArtifact(eArtifactBadgeOfCourage)) {
        result += cMoraleInfo[5];
        tracked_bonus++;
    }
    if (this->IsWieldingArtifact(eArtifactCrestOfValor)) {
        result += cMoraleInfo[6];
        tracked_bonus++;
    }
    if (this->IsWieldingArtifact(eArtifactGlyphOfGallantry)) {
        result += cMoraleInfo[7];
        tracked_bonus++;
    }

    if (flags & HERO_FLAG_IDOL_MORALE) {
        result += cMoraleInfo[8];
        tracked_bonus++;
    }
    if (flags & HERO_FLAG_VISITED_BUOY) {
        result += cMoraleInfo[9];
        tracked_bonus++;
    }
    if (flags & HERO_FLAG_VISITED_OASIS) {
        result += cMoraleInfo[10];
        tracked_bonus++;
    }
    if (flags & HERO_FLAG_VISITED_TEMPLE) {
        result += cMoraleInfo[11];
        tracked_bonus++;
    }
    if (flags & HERO_FLAG_TEMPLE_SUNDAY) {
        result += cMoraleInfo[12];
        tracked_bonus += 2;
    }
    if (flags & HERO_FLAG_EMPTY_SEPULCHER) {
        result += cMoraleInfo[13];
        tracked_bonus--;
    }
    if (flags & HERO_FLAG_EMPTY_SHIPWRECK) {
        result += cMoraleInfo[14];
        tracked_bonus--;
    }
    if (flags & HERO_FLAG_VISITED_WATERING_HOLE) {
        result += cMoraleInfo[15];
        tracked_bonus++;
    }
    if (flags & HERO_FLAG_EMPTY_DERELICT_SHIP) {
        result += cMoraleInfo[16];
        tracked_bonus--;
    }
    if (flags & HERO_FLAG_VISITED_RALLY_FLAG) {
        result += cMoraleInfo[17];
        tracked_bonus++;
    }
    if (flags & HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH) {
        result += cMoraleInfo[18];
        tracked_bonus++;
    }
    if (flags & HERO_FLAG_VISITED_WARRIOR_TOMB) {
        result += cMoraleInfo[19];
        tracked_bonus -= 3;
    }

    if (SSLevel[eSecSkillLeadership] == eMasteryBasic) {
        result += cMoraleInfo[20];
        tracked_bonus++;
    }
    if (SSLevel[eSecSkillLeadership] == eMasteryAdvanced) {
        result += cMoraleInfo[21];
        tracked_bonus += 2;
    }
    if (SSLevel[eSecSkillLeadership] == eMasteryExpert) {
        result += cMoraleInfo[22];
        tracked_bonus += 3;
    }

    if (playerOwner >= 0) {
        playerData& player = gpGame->player[playerOwner];
        town* ownedTown;
        for (int i = 0; i < player.numTowns; i++) {
            ownedTown = gpGame->GetTown(player.towns[i]);
            if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true)
                && ownedTown->townType == eTownCastle) {
                // Use a line feed here even on classic Mac OS.
                result += format_string(
                    "\x0A%s +2",
                    GetBuildingName(eTownCastle, HOLY_GRAIL_ID));
                tracked_bonus += 2;
                break;
            }
        }
    }

    int effectiveMorale = this->GetMorale(NULL, false, false);
    if (effectiveMorale - tracked_bonus < 0)
        result += format_string(cMoraleInfo[24], abs(effectiveMorale - tracked_bonus));
    else if (effectiveMorale - tracked_bonus > 0)
        result += format_string(cMoraleInfo[25], abs(effectiveMorale - tracked_bonus));

    return result;
}

VA(0x004dcac0, 0x7E0)
DC_ADDRESS(0x0ce648, 0x3f2)
MAC_ADDRESS(0x0f8ea8, 0x5d4)
DC_LOC(3021, 152)
std::string hero::get_luck_description() const
{
    int tracked_bonus = 0;
    std::string result;

    if (flags & HERO_FLAG_CHEAT_LUCK) {
        result = (*GameText)[GENERAL_TEXT_CHEAT_MAXIMUM];
        tracked_bonus += g_moraleLuckCheatBonus;
    }

    if (this->IsWieldingArtifact(eArtifactPendantOfCourage)) {
        result += cLuckInfo[21];
        tracked_bonus += 3;
    }
    if (this->IsWieldingArtifact(eArtifactStillEyeOfTheDragon)) {
        result += cLuckInfo[4];
        tracked_bonus++;
    }
    if (this->IsWieldingArtifact(eArtifactCloverOfFortune)) {
        result += cLuckInfo[5];
        tracked_bonus++;
    }
    if (this->IsWieldingArtifact(eArtifactCardsOfProphecy)) {
        result += cLuckInfo[6];
        tracked_bonus++;
    }
    if (this->IsWieldingArtifact(eArtifactLadybirdOfLuck)) {
        result += cLuckInfo[7];
        tracked_bonus++;
    }

    if (flags & HERO_FLAG_VISITED_CLOVER_FIELD) {
        result += cLuckInfo[8];
        tracked_bonus += 2;
    }
    if (flags & HERO_FLAG_IDOL_LUCK) {
        result += cLuckInfo[9];
        tracked_bonus++;
    }
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_MINUS_1) {
        result += format_string(cLuckInfo[10], "-1");
        tracked_bonus--;
    }
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_PLUS_1) {
        result += format_string(cLuckInfo[10], "+1");
        tracked_bonus++;
    }
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_PLUS_2) {
        result += format_string(cLuckInfo[10], "+2");
        tracked_bonus += 2;
    }
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_PLUS_3) {
        result += format_string(cLuckInfo[10], "+3");
        tracked_bonus += 3;
    }
    if (flags & HERO_FLAG_EMPTY_PYRAMID) {
        result += cLuckInfo[11];
        tracked_bonus -= 2;
    }
    if (flags & HERO_FLAG_VISITED_FAERIE_RING) {
        result += cLuckInfo[12];
        tracked_bonus++;
    }
    if (flags & HERO_FLAG_VISITED_MERMAID) {
        result += cLuckInfo[13];
        tracked_bonus++;
    }
    if (flags & HERO_FLAG_VISITED_RALLY_FLAG) {
        result += cLuckInfo[14];
        tracked_bonus++;
    }

    if (SSLevel[eSecSkillLuck] == eMasteryBasic) {
        result += cLuckInfo[15];
        tracked_bonus++;
    }
    if (SSLevel[eSecSkillLuck] == eMasteryAdvanced) {
        result += cLuckInfo[16];
        tracked_bonus += 2;
    }
    if (SSLevel[eSecSkillLuck] == eMasteryExpert) {
        result += cLuckInfo[17];
        tracked_bonus += 3;
    }

    if (playerOwner >= 0) {
        playerData& player = gpGame->player[playerOwner];
        town* ownedTown;
        for (int i = 0; i < player.numTowns; i++) {
            ownedTown = gpGame->GetTown(player.towns[i]);
            if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true)
                && ownedTown->townType == eTownRampart) {
                result += format_string(
                    "\x0A%s +2",
                    GetBuildingName(eTownRampart, HOLY_GRAIL_ID));
                tracked_bonus += 2;
                break;
            }
        }
    }

    int effectiveLuck = this->GetLuck(NULL, false, false);
    if (effectiveLuck - tracked_bonus < 0)
        result += format_string(cLuckInfo[19], abs(effectiveLuck - tracked_bonus));
    else if (effectiveLuck - tracked_bonus > 0)
        result += format_string(cLuckInfo[20], abs(effectiveLuck - tracked_bonus));

    return result;
}

DC_ADDRESS(0x0cea3c, 0x1a4)
MAC_ADDRESS(0x0f947c, 0x208)
DC_LOC(3181, 46)
static void handle_backpack_click(long code, unsigned char right_mouse)
{
    long index = code - THeroScreenWindow::BACKPACK_SLOT_0_ID;
    type_artifact old_artifact = gpHVHero->get_backpack(index);

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type == eArtifactNone)
            return;

        if (right_mouse) {
            gpHVHero->ViewArtifact(old_artifact, right_mouse);
            return;
        }

        if (gpCurPlayer->IsLocalHuman()) {
            holding_artifact = old_artifact;
            gpHVHero->remove_backpack_artifact(static_cast<short>(index));
            UpdateBackpack();
            heroWin->update_all_slots();
            heroWin->DrawWindow(true);
            gpMouseManager->SetPointer(
                holding_artifact.type,
                mouseManager::ARTIFACT_SET);
        }
    } else if (!right_mouse) {
        if (!gpHVHero->add_to_backpack(
                holding_artifact, index)) {
            std::string msg = gpHVHero->get_backpack_error(
                holding_artifact.type);
            NormalDialog(msg.c_str(), NORMAL_DIALOG_DEFAULT);
            return;
        }
        UpdateBackpack();
        holding_artifact.type = eArtifactNone;
        heroWin->update_all_slots();
        heroWin->DrawWindow(true);
        gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                                   mouseManager::DEFAULT_SET);
    }
}

VA(0x004dd2a0, 0x2C)
DC_ADDRESS(0x0cebe0, 0x3c)
MAC_ADDRESS(0x0f9684, 0x2c)
OD_ADDRESS(0x572670, 0x43)
DC_LOC(3229, 5)
int THeroScreenWindow::ExitDialog(message& msg)
{
    gpWindowManager->dialogReturn = DIALOG_RETURN_OK;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = widget::WIDGET_END_DIALOG;
    msg.codeX = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

// Shift changes the available army actions, so both press and release
// force a new hover message. Only a confirmed dismissal exits here.
//
// Evidence: SoD 3.1 /Od 0x5726d0 keeps exitFlag separate from the base
// handler's result and reads the specialty table directly. The early
// return for an unchanged hover keeps the help dialogs separate. A
// ternary for the army view test changes the short-circuit branches.
VA(0x004dd2d0, 0x143E)
DC_ADDRESS(0x0cf54c, 0xc38)
MAC_ADDRESS(0x0f96b0, 0xf40)
DC_LOC(3486, 473)
int THeroScreenWindow::WindowHandler(message& msg)
{
    int exitFlag = 0;
    long slot;
    TCreatureType slotCreature;
    bool rightMouse;
    int skillIndex;
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    playerData* localPlayer = gpGame->GetLocalPlayer();
    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT)
        rightMouse = true;
    else
        rightMouse = false;

    if (msg.id == MESSAGE_MOUSE_MOVE) {
        gpWindowManager->ConvertToHover(msg);
        if (gpWindowManager->lastHover == msg.codeY)
            return MESSAGE_DISPATCH_CONSUME;
        gpWindowManager->lastHover = msg.codeY;
        UpdateHeroScreenStatusBar(msg);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.id == MESSAGE_KEY_UP) {
        switch (msg.codeX) {
        case KEYCODE_LEFT_SHIFT:
        case KEYCODE_RIGHT_SHIFT:
            gpWindowManager->lastHover = NO_WIDGET_ID;
            gpInputManager->ForceMouseMove();
        }
    }
    if (msg.id == MESSAGE_KEY_DOWN) {
        switch (msg.codeX) {
        case KEYCODE_LEFT_SHIFT:
        case KEYCODE_RIGHT_SHIFT:
            gpWindowManager->lastHover = NO_WIDGET_ID;
            gpInputManager->ForceMouseMove();
        }
    }

    if (msg.id == MESSAGE_WIDGET) {
        gpWindowManager->lastHover = NO_WIDGET_ID;

        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            if (!rightMouse) {
                switch (msg.codeY) {
                case DISMISS_ID:
                    NormalDialog((*GameText)[GENERAL_TEXT_DISMISS_HERO_PROMPT],
                                 NORMAL_DIALOG_YESNO);
                    if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                        exitFlag = 1;
                    break;
                case BACKPACK_SCROLL_LEFT_ID:
                    gpHVHero->rotate_backpack_left();
                    UpdateBackpack();
                    DrawWindow(true);
                    break;
                case BACKPACK_SCROLL_RIGHT_ID:
                    gpHVHero->rotate_backpack_right();
                    UpdateBackpack();
                    DrawWindow(true);
                    break;
                case SPLIT_ID:
                    divideStatus = 1;
                    gpHVHero->UpdateArmies();
                    DrawWindow(true);
                    break;
                case FORMATION_LOOSE_ID:
                    gpHVHero->formation &= ~hero::GroupedFormation;
                    SetupHeroView();
                    DrawWindow(true);
                    break;
                case FORMATION_TIGHT_ID:
                    gpHVHero->formation |= hero::GroupedFormation;
                    SetupHeroView();
                    DrawWindow(true);
                    break;
                case TACTICS_ID:
                    gpHVHero->formation ^= hero::PlacementFormation;
                    SetupHeroView();
                    DrawWindow(true);
                    break;
                case QUEST_LOG_ID:
                    DoQuestLog(gpHVHero->playerOwner);
                    break;
                }
            }
            break;

        case widget::WIDGET_SELECT:
        case widget::WIDGET_RIGHT_SELECT:
            switch (msg.codeY) {
            case PRIMARY_SKILL_0_ID:
            case PRIMARY_SKILL_1_ID:
            case PRIMARY_SKILL_2_ID:
            case PRIMARY_SKILL_3_ID:
                if (holding_artifact.type == eArtifactNone)
                    gpHVHero->ViewStat(msg.codeY - PRIMARY_SKILL_0_ID,
                                            rightMouse);
                break;

            case PORTRAIT_ID:
                if (holding_artifact.type == eArtifactNone)
                    NormalDialog(gpHVHero->get_biography(),
                                 rightMouse ? NORMAL_DIALOG_POPUP
                                            : NORMAL_DIALOG_DEFAULT);
                break;

            case MORALE_ID:
                if (holding_artifact.type == eArtifactNone)
                    gpGame->ShowMoraleInfo(gpHVHero,
                                           rightMouse ? NORMAL_DIALOG_POPUP
                                                      : NORMAL_DIALOG_DEFAULT);
                break;

            case LUCK_ID:
                if (holding_artifact.type == eArtifactNone)
                    gpGame->ShowLuckInfo(gpHVHero,
                                         rightMouse ? NORMAL_DIALOG_POPUP
                                                    : NORMAL_DIALOG_DEFAULT);
                break;

            case SPECIALTY_LABEL_ID:
            case SPECIALTY_ICON_ID:
            case SPECIALTY_TEXT_ID:
                if (holding_artifact.type == eArtifactNone) {
                    strcpy(gText,
                           akHeroSpecificAbilities[gpHVHero->id].m_longText);
                    NormalDialog(gText,
                                 rightMouse ? NORMAL_DIALOG_POPUP
                                            : NORMAL_DIALOG_DEFAULT);
                }
                break;

            case MANA_LABEL_ID:
            case MANA_TEXT_ID:
            case MANA_ICON_ID:
                if (holding_artifact.type == eArtifactNone) {
                    sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_SPELL_POINTS_DETAILS_FORMAT],
                            gpHVHero->name, gpHVHero->mana,
                            gpHVHero->GetMaxMana());
                    NormalDialog(gText,
                                 rightMouse ? NORMAL_DIALOG_POPUP
                                            : NORMAL_DIALOG_DEFAULT);
                }
                break;

            case EXPERIENCE_LABEL_ID:
            case EXPERIENCE_TEXT_ID:
            case EXPERIENCE_ICON_ID:
                if (holding_artifact.type == eArtifactNone) {
                    int level = gpHVHero->Level;
                    int nextLevelExperience = hero::GetExperience(level + 1);
                    sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_EXPERIENCE_DETAILS_FORMAT],
                            level, nextLevelExperience, gpHVHero->experience);
                    NormalDialog(gText,
                                 rightMouse ? NORMAL_DIALOG_POPUP
                                            : NORMAL_DIALOG_DEFAULT);
                }
                break;

            case ARMY_SLOT_0_ID:
            case ARMY_SLOT_1_ID:
            case ARMY_SLOT_2_ID:
            case ARMY_SLOT_3_ID:
            case ARMY_SLOT_4_ID:
            case ARMY_SLOT_5_ID:
            case ARMY_SLOT_6_ID:
                slot = msg.codeY - ARMY_SLOT_0_ID;
                if (!rightMouse
                    && giHeroScreenSrcIndex == HERO_SCREEN_NO_ARMY_SLOT) {
                    if (gpHVHero->heroArmy.armies[slot] != eCreatureNone) {
                        giHeroScreenSrcIndex = slot;
                        gpHVHero->HeroScreenUpdate();
                    }
                } else if ((rightMouse
                            && gpHVHero->heroArmy.armies[slot]
                                   != eCreatureNone)
                           || (!rightMouse
                               && giHeroScreenSrcIndex
                                      == msg.codeY - ARMY_SLOT_0_ID)) {
                    divideStatus = 0;
                    gpGame->ViewArmy(gpHVHero->heroArmy, slot, gpHVHero,
                                     NULL, VIEW_ARMY_X, VIEW_ARMY_Y,
                                     !castleOpen
                                         && gpHVHero->heroArmy.GetNumArmies() > 1,
                                     rightMouse);
                    if (!rightMouse)
                        giHeroScreenSrcIndex = HERO_SCREEN_NO_ARMY_SLOT;
                    SetupHeroView();
                    DrawWindow(true);
                } else if (!rightMouse && castleOpen) {
                    if (gpHVHero->heroArmy.armies[slot] != eCreatureNone) {
                        giHeroScreenSrcIndex = slot;
                        gpHVHero->HeroScreenUpdate();
                    }
                } else if (!rightMouse) {
                    // Dead in retail (never read; SoD 3.1 /Od 0x572e64, unconfirmed in Complete):
                    // both tests below fetch the creature type again.
                    slotCreature = gpHVHero->heroArmy.armies[slot];
                    if ((divideStatus
                         || (msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS))
                        && (gpHVHero->heroArmy.armies[slot] == eCreatureNone
                            || gpHVHero->heroArmy.armies[slot]
                                   == gpHVHero->heroArmy
                                          .armies[giHeroScreenSrcIndex])) {
                        divideStatus = 0;
                        gpHVHero->heroArmy.SplitArmy(
                            giHeroScreenSrcIndex, &gpHVHero->heroArmy, slot,
                            false, false);
                    } else if (gpHVHero->heroArmy.armies[slot]
                               == gpHVHero->heroArmy
                                      .armies[giHeroScreenSrcIndex]) {
                        gpHVHero->heroArmy.numTroops[slot] +=
                            gpHVHero->heroArmy.numTroops[giHeroScreenSrcIndex];
                        gpHVHero->heroArmy.numTroops[giHeroScreenSrcIndex] = 0;
                        gpHVHero->heroArmy.armies[giHeroScreenSrcIndex] =
                            eCreatureNone;
                    } else {
                        gpHVHero->heroArmy.Swap(slot, &gpHVHero->heroArmy,
                                                 giHeroScreenSrcIndex);
                    }
                    giHeroScreenSrcIndex = HERO_SCREEN_NO_ARMY_SLOT;
                    gpHVHero->HeroScreenUpdate();
                }
                if (!rightMouse) {
                    gpWindowManager->lastHover = NO_WIDGET_ID;
                    UpdateHeroScreenStatusBar(msg);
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
                    TQuickHeroWindow infowin(
                        gpGame->GetHero(localPlayer->heroes[
                            m_topHeroIndex + msg.codeY - HERO_LOCATOR_0_ID]),
                        TQuickHeroWindow::ViewAll);
                    infowin.x = 0x1a4;
                    infowin.y = 0x172;
                    infowin.QuickWindowWait();
                } else if (giHeroScreenSrcIndex == HERO_SCREEN_NO_ARMY_SLOT
                           && holding_artifact.type == eArtifactNone) {
                    g_selectedHeroIndex =
                        m_topHeroIndex + msg.codeY - HERO_LOCATOR_0_ID;
                    gpHVHero =
                        gpGame->GetHero(localPlayer->heroes[g_selectedHeroIndex]);
                    SetupHeroView();
                    DrawWindow(true);
                }
                break;

            case QUEST_LOG_ID:
                if (rightMouse)
                    NormalDialog(
                        gAdventureWindowHelp[TAdventureMapWindow::HELP_QUEST_LOG].RightClick,
                        NORMAL_DIALOG_POPUP);
                break;
            case DISMISS_ID:
                if (rightMouse)
                    NormalDialog(cHeroScreen[HERO_TEXT_DISMISS_HELP],
                                 NORMAL_DIALOG_POPUP);
                break;
            case FORMATION_LOOSE_ID:
                if (rightMouse)
                    NormalDialog(cHeroScreen[HERO_TEXT_LOOSE_FORMATION_HELP],
                                 NORMAL_DIALOG_POPUP);
                break;
            case FORMATION_TIGHT_ID:
                if (rightMouse)
                    NormalDialog(cHeroScreen[HERO_TEXT_TIGHT_FORMATION_HELP],
                                 NORMAL_DIALOG_POPUP);
                break;
            case TACTICS_ID:
                if (rightMouse)
                    NormalDialog(cHeroScreen[HERO_TEXT_TACTICS_HELP],
                                 NORMAL_DIALOG_POPUP);
                break;
            case SPLIT_ID:
                if (rightMouse)
                    NormalDialog(cHeroScreen[HERO_TEXT_SPLIT_HELP],
                                 NORMAL_DIALOG_POPUP);
                break;

            default:
                if (holding_artifact.type == eArtifactNone) {
                    if (msg.codeY >= THeroScreenWindow::SKILL_ICON_FIRST_ID
                        && msg.codeY <= THeroScreenWindow::SKILL_ICON_LAST_ID) {
                        skillIndex = msg.codeY - THeroScreenWindow::SKILL_ICON_FIRST_ID;
                        goto showSkill;
                    }
                    if (msg.codeY >= THeroScreenWindow::SKILL_NAME_FIRST_ID
                        && msg.codeY <= THeroScreenWindow::SKILL_NAME_LAST_ID) {
                        skillIndex = msg.codeY - THeroScreenWindow::SKILL_NAME_FIRST_ID;
                        goto showSkill;
                    }
                    if (msg.codeY >= THeroScreenWindow::SKILL_LEVEL_FIRST_ID
                        && msg.codeY <= THeroScreenWindow::SKILL_LEVEL_LAST_ID) {
                        skillIndex = msg.codeY - THeroScreenWindow::SKILL_LEVEL_FIRST_ID;
                    showSkill:
                        if (skillIndex < gpHVHero->numSSs) {
                            int skill = gpHVHero->GetNthSS(skillIndex);
                            strcpy(gText,
                                   akSSkillTraits[skill]
                                       .m_levelDescriptions[gpHVHero->SSLevel[skill] - 1]);
                            NormalDialog(gText,
                                         rightMouse ? NORMAL_DIALOG_POPUP
                                                    : NORMAL_DIALOG_DEFAULT,
                                         DIALOG_CENTER, DIALOG_CENTER, RES_SECONDARY_SKILL,
                                         (skill + 1) * kNumMasteries
                                             + gpHVHero->SSLevel[skill] - 1);
                        }
                    }
                }
                break;
            }
            break;
        }
    }

    if (exitFlag) {
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// All eight secondary skills fit on the hero screen.
//
// The equipment icons use the exchange screen's layout for the left
// hero (drawn in swapmgr.cpp), 270 pixels farther right and 158 up.
// The backpack row shows entries 0 to 4:
//
//     314  338    384    430    476    522    567
//     +--+ +----+ +----+ +----+ +----+ +----+ +--+
//     |< | | 0  | | 1  | | 2  | | 3  | | 4  | |> |  y 357
//     +--+ +----+ +----+ +----+ +----+ +----+ +--+
//
// Icons are 44 x 44. The 22 x 46 arrows start one pixel higher and are
// active only when something is stored past the fifth entry.
VA(0x004de710, 0x2C52)
DC_ADDRESS(0x0d0184, 0x2a64)
MAC_ADDRESS(0x0fa5f0, 0x78b4)
OD_ADDRESS(0x573fd0, 0x4872)
DC_LOC(3964, 223)
THeroScreenWindow::THeroScreenWindow()
    : CAdvPopup(0x40, 7, 0x2a0, 0x24a,
                SAVEBACK | DROP_SHADOW)
{
    m_topHeroIndex = 0;
    Widgets.reserve(121);
    // Retail bug: reserve leaves the vector empty, so this reads before the first widget.
    m_field64 = Widgets.back();

    const char* backgroundName =
        gpGame->iGameType >= GAME_TYPE_SOD ? "heroscr4.pcx" : "heroscr3.pcx";
    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, 0, backgroundName, widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(
        82, 30, 220, 40, NULL, "bigfont.fnt",
        font::HEADING, HERO_NAME_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        82, 57, 220, 30, NULL, "medfont.fnt",
        font::PRIMARY, HERO_LEVEL_CLASS_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new bitmapBorder(
        19, 19, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT,
        PORTRAIT_ID, NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(
        20, 91, 66, 18, NULL, "smalfont.fnt",
        font::HEADING, 0x67, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        90, 91, 66, 18, NULL, "smalfont.fnt",
        font::HEADING, 0x68, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        160, 91, 66, 18, NULL, "smalfont.fnt",
        font::HEADING, 0x69, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        230, 91, 66, 18, NULL, "smalfont.fnt",
        font::HEADING, 0x6a, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        68, 184, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SPECIALTY_LABEL_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        68, 232, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, EXPERIENCE_LABEL_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        211, 232, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, MANA_LABEL_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        371, 431, 66, 40, NULL, "smalfont.fnt",
        font::PRIMARY, 0x6e, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        511, 431, 66, 40, NULL, "smalfont.fnt",
        font::PRIMARY, 0x6f, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        31, 158, 44, 18, NULL, "smalfont.fnt",
        font::PRIMARY, PRIMARY_VALUE_FIRST_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        101, 158, 44, 18, NULL, "smalfont.fnt",
        font::PRIMARY, PRIMARY_VALUE_FIRST_ID + 1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        171, 158, 44, 18, NULL, "smalfont.fnt",
        font::PRIMARY, PRIMARY_VALUE_FIRST_ID + 2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        241, 158, 44, 18, NULL, "smalfont.fnt",
        font::PRIMARY, PRIMARY_VALUE_FIRST_ID + 3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new iconWidget(
        15, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_PORTRAIT_FIRST_ID,
        "twcrport.def"));
    Widgets.push_back(new iconWidget(
        81, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_PORTRAIT_FIRST_ID + 1,
        "twcrport.def"));
    Widgets.push_back(new iconWidget(
        147, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_PORTRAIT_FIRST_ID + 2,
        "twcrport.def"));
    Widgets.push_back(new iconWidget(
        213, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_PORTRAIT_FIRST_ID + 3,
        "twcrport.def"));
    Widgets.push_back(new iconWidget(
        279, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_PORTRAIT_FIRST_ID + 4,
        "twcrport.def"));
    Widgets.push_back(new iconWidget(
        345, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_PORTRAIT_FIRST_ID + 5,
        "twcrport.def"));
    Widgets.push_back(new iconWidget(
        411, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_PORTRAIT_FIRST_ID + 6,
        "twcrport.def"));
    Widgets.push_back(new textWidget(
        15, 534, STACK_ICON_WIDTH, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, ARMY_COUNT_FIRST_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        81, 534, STACK_ICON_WIDTH, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, ARMY_COUNT_FIRST_ID + 1, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        147, 534, STACK_ICON_WIDTH, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, ARMY_COUNT_FIRST_ID + 2, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        213, 534, STACK_ICON_WIDTH, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, ARMY_COUNT_FIRST_ID + 3, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        279, 534, STACK_ICON_WIDTH, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, ARMY_COUNT_FIRST_ID + 4, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        345, 534, STACK_ICON_WIDTH, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, ARMY_COUNT_FIRST_ID + 5, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        411, 534, STACK_ICON_WIDTH, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, ARMY_COUNT_FIRST_ID + 6, font::RIGHT_JUSTIFIED));

    // The large sheet swaps the Knowledge and spell point icons.
    //
    //   frame         0       1        2      3          4           5
    //   PSkil32.def   Attack  Defense  Power  Knowledge  Experience  Mana
    //   PSkil42.def   Attack  Defense  Power  Mana       Experience  Knowledge
    const int primarySize = PRIMARY_SKILL_ICON_SIZE;
    Widgets.push_back(new iconWidget(
        32, 111, primarySize, primarySize, PRIMARY_SKILL_0_ID, "pskil42.def", ePriSkillAttack));
    Widgets.push_back(new iconWidget(
        102, 111, primarySize, primarySize, PRIMARY_SKILL_1_ID, "pskil42.def", ePriSkillDefense));
    Widgets.push_back(new iconWidget(
        172, 111, primarySize, primarySize, PRIMARY_SKILL_2_ID, "pskil42.def", ePriSkillPower));
    Widgets.push_back(new iconWidget(
        242, 111, primarySize, primarySize, PRIMARY_SKILL_3_ID, "pskil42.def", 5));
    Widgets.push_back(new iconWidget(
        15, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_SLOT_0_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        81, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_SLOT_1_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        147, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_SLOT_2_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        213, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_SLOT_3_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        279, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_SLOT_4_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        345, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_SLOT_5_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        411, 485, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ARMY_SLOT_6_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));

    const int skillSize = SECONDARY_SKILL_ICON_SIZE;
    Widgets.push_back(new iconWidget(
        18, 276, skillSize, skillSize, SKILL_ICON_FIRST_ID, "secskill.def"));
    Widgets.push_back(new iconWidget(
        161, 276, skillSize, skillSize, SKILL_ICON_FIRST_ID + 1, "secskill.def"));
    Widgets.push_back(new iconWidget(
        18, 324, skillSize, skillSize, SKILL_ICON_FIRST_ID + 2, "secskill.def"));
    Widgets.push_back(new iconWidget(
        161, 324, skillSize, skillSize, SKILL_ICON_FIRST_ID + 3, "secskill.def"));
    Widgets.push_back(new iconWidget(
        18, 372, skillSize, skillSize, SKILL_ICON_FIRST_ID + 4, "secskill.def"));
    Widgets.push_back(new iconWidget(
        161, 372, skillSize, skillSize, SKILL_ICON_FIRST_ID + 5, "secskill.def"));
    Widgets.push_back(new iconWidget(
        18, 420, skillSize, skillSize, SKILL_ICON_FIRST_ID + 6, "secskill.def"));
    Widgets.push_back(new iconWidget(
        161, 420, skillSize, skillSize, SKILL_ICON_LAST_ID, "secskill.def"));
    Widgets.push_back(new textWidget(
        68, 300, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_NAME_FIRST_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        211, 300, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_NAME_FIRST_ID + 1, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        68, 347, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_NAME_FIRST_ID + 2, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        211, 347, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_NAME_FIRST_ID + 3, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        68, 395, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_NAME_FIRST_ID + 4, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        211, 395, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_NAME_FIRST_ID + 5, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        68, 443, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_NAME_FIRST_ID + 6, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        211, 443, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_NAME_LAST_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        68, 280, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_LEVEL_FIRST_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        211, 280, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_LEVEL_FIRST_ID + 1, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        68, 328, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_LEVEL_FIRST_ID + 2, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        211, 328, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_LEVEL_FIRST_ID + 3, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        68, 376, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_LEVEL_FIRST_ID + 4, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        211, 376, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_LEVEL_FIRST_ID + 5, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        68, 424, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_LEVEL_FIRST_ID + 6, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        211, 424, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SKILL_LEVEL_LAST_ID, font::LEFT_JUSTIFIED));

    const int artSize = ARTIFACT_ICON_SIZE;
    Widgets.push_back(new iconWidget(
        444, 22, artSize, artSize, ARTIFACT_UNDERLAY_FIRST_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        503, 234, artSize, artSize, ARTIFACT_UNDERLAY_FIRST_ID + 1, "artifact.def"));
    Widgets.push_back(new iconWidget(
        444, 72, artSize, artSize, ARTIFACT_UNDERLAY_FIRST_ID + 2, "artifact.def"));
    Widgets.push_back(new iconWidget(
        318, 61, artSize, artSize, ARTIFACT_UNDERLAY_FIRST_ID + 3, "artifact.def"));
    Widgets.push_back(new iconWidget(
        497, 176, artSize, artSize, ARTIFACT_UNDERLAY_FIRST_ID + 4, "artifact.def"));
    Widgets.push_back(new iconWidget(
        444, 123, artSize, artSize, ARTIFACT_UNDERLAY_FIRST_ID + 5, "artifact.def"));
    Widgets.push_back(new iconWidget(
        366, 61, artSize, artSize, ARTIFACT_UNDERLAY_FIRST_ID + 6, "artifact.def"));
    Widgets.push_back(new iconWidget(
        545, 176, artSize, artSize, ARTIFACT_UNDERLAY_FIRST_ID + 7, "artifact.def"));
    Widgets.push_back(new iconWidget(
        450, 287, artSize, artSize, ARTIFACT_UNDERLAY_FIRST_ID + 8, "artifact.def"));
    Widgets.push_back(new iconWidget(
        318, 135, artSize, artSize, ARTIFACT_UNDERLAY_FIRST_ID + 9, "artifact.def"));
    Widgets.push_back(new iconWidget(
        334, 185, artSize, artSize,
        ARTIFACT_UNDERLAY_FIRST_ID + 10, "artifact.def"));
    Widgets.push_back(new iconWidget(
        350, 236, artSize, artSize,
        ARTIFACT_UNDERLAY_FIRST_ID + 11, "artifact.def"));
    Widgets.push_back(new iconWidget(
        366, 287, artSize, artSize,
        ARTIFACT_UNDERLAY_FIRST_ID + 12, "artifact.def"));
    Widgets.push_back(new iconWidget(
        499, 22, artSize, artSize, ARTIFACT_UNDERLAY_FIRST_ID + 13, "artifact.def"));
    Widgets.push_back(new iconWidget(
        545, 22, artSize, artSize, ARTIFACT_UNDERLAY_FIRST_ID + 14, "artifact.def"));
    Widgets.push_back(new iconWidget(
        545, 68, artSize, artSize, ARTIFACT_UNDERLAY_FIRST_ID + 15, "artifact.def"));
    Widgets.push_back(new iconWidget(
        545, 114, artSize, artSize,
        ARTIFACT_UNDERLAY_FIRST_ID + 16, "artifact.def"));
    Widgets.push_back(new iconWidget(
        545, 303, artSize, artSize,
        ARTIFACT_UNDERLAY_FIRST_ID + 17, "artifact.def"));
    if (gpGame->iGameType >= GAME_TYPE_SOD)
        Widgets.push_back(new iconWidget(
            316, 287, artSize, artSize,
            ARTIFACT_UNDERLAY_FIRST_ID + 18, "artifact.def"));
    Widgets.push_back(new iconWidget(
        444, 22, artSize, artSize, ARTIFACT_SLOT_0_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        503, 234, artSize, artSize, ARTIFACT_SLOT_1_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        444, 72, artSize, artSize, ARTIFACT_SLOT_2_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        318, 61, artSize, artSize, ARTIFACT_SLOT_3_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        497, 176, artSize, artSize, ARTIFACT_SLOT_4_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        444, 123, artSize, artSize, ARTIFACT_SLOT_5_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        366, 61, artSize, artSize, ARTIFACT_SLOT_6_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        545, 176, artSize, artSize, ARTIFACT_SLOT_7_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        450, 287, artSize, artSize, ARTIFACT_SLOT_8_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        318, 135, artSize, artSize, ARTIFACT_SLOT_9_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        334, 185, artSize, artSize, ARTIFACT_SLOT_10_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        350, 236, artSize, artSize, ARTIFACT_SLOT_11_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        366, 287, artSize, artSize, ARTIFACT_SLOT_12_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        499, 22, artSize, artSize, ARTIFACT_SLOT_13_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        545, 22, artSize, artSize, ARTIFACT_SLOT_14_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        545, 68, artSize, artSize, ARTIFACT_SLOT_15_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        545, 114, artSize, artSize, ARTIFACT_SLOT_16_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        545, 303, artSize, artSize, ARTIFACT_SLOT_17_ID, "artifact.def"));
    if (gpGame->iGameType >= GAME_TYPE_SOD)
        Widgets.push_back(new iconWidget(
            316, 287, artSize, artSize, ARTIFACT_SLOT_18_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        338, 357, artSize, artSize, BACKPACK_SLOT_0_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        384, 357, artSize, artSize, BACKPACK_SLOT_1_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        430, 357, artSize, artSize, BACKPACK_SLOT_2_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        476, 357, artSize, artSize, BACKPACK_SLOT_3_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        522, 357, artSize, artSize, BACKPACK_SLOT_4_ID, "artifact.def"));
    // The morale and luck sprites are 42 by 38. Their hit areas use
    // the same 44-pixel squares as the specialty icon.
    Widgets.push_back(new iconWidget(
        182, 184, 44, 44, MORALE_ID, "imrlb.def"));
    Widgets.push_back(new iconWidget(
        240, 184, 44, 44, LUCK_ID, "ilckb.def"));
    Widgets.push_back(new iconWidget(
        18, 180, 44, 44, SPECIALTY_ICON_ID, "un44.def"));
    Widgets.push_back(new iconWidget(
        19, 229, primarySize, primarySize, EXPERIENCE_ICON_ID,
        "pskil42.def", PRIMARY_ICON_EXPERIENCE));
    Widgets.push_back(new iconWidget(
        162, 229, primarySize, primarySize, MANA_ICON_ID, "pskil42.def", 3));
    Widgets.push_back(new iconWidget(
        605, 7, PLAYER_CREST_WIDTH, PLAYER_CREST_HEIGHT, OWNER_CREST_ID, "crest58.def"));

    const int locatorWidth = SMALL_HERO_PORTRAIT_WIDTH;
    const int locatorHeight = SMALL_HERO_PORTRAIT_HEIGHT;
    Widgets.push_back(new bitmapBorder(
        611, 87, locatorWidth, locatorHeight,
        HERO_LOCATOR_0_ID, NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        611, 141, locatorWidth, locatorHeight,
        HERO_LOCATOR_1_ID, NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        611, 195, locatorWidth, locatorHeight,
        HERO_LOCATOR_2_ID, NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        611, 249, locatorWidth, locatorHeight,
        HERO_LOCATOR_3_ID, NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        611, 303, locatorWidth, locatorHeight,
        HERO_LOCATOR_4_ID, NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        611, 357, locatorWidth, locatorHeight,
        HERO_LOCATOR_5_ID, NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        611, 411, locatorWidth, locatorHeight,
        HERO_LOCATOR_6_ID, NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        611, 465, locatorWidth, locatorHeight,
        HERO_LOCATOR_7_ID, NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        611, 87, locatorWidth, locatorHeight, ACTIVE_HERO_BORDER_ID,
        "hpsyyy.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        8, 559, 656, 19, STATUS_BAR_BORDER_ID, "HeroBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(
        8, 559, 656, 19, NULL, "smalfont.fnt",
        font::PRIMARY, STATUS_BAR_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        68, 204, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, SPECIALTY_TEXT_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        68, 252, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, EXPERIENCE_TEXT_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        211, 252, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, MANA_TEXT_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new button(
        539, 519, 54, 32, SPLIT_ID, "hsbtns9.def"));
    Widgets.push_back(new button(
        315, 430, 52, 36, QUEST_LOG_ID, "hsbtns4.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_Q));
    Widgets.push_back(new button(
        454, 430, 52, 36, DISMISS_ID, "hsbtns2.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_D));
    button* exitButton = new button(
        610, 516, 52, 36, EXIT_ID, "hsbtns.def",
        button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ENTER);
    exitButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(exitButton);
    Widgets.push_back(new button(
        314, 356, BACKPACK_ARROW_WIDTH, BACKPACK_ARROW_HEIGHT,
        BACKPACK_SCROLL_LEFT_ID, "hsbtns3.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_LEFT));
    Widgets.push_back(new button(
        567, 356, BACKPACK_ARROW_WIDTH, BACKPACK_ARROW_HEIGHT,
        BACKPACK_SCROLL_RIGHT_ID, "hsbtns5.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_RIGHT));
    Widgets.push_back(new button(
        481, 483, 54, 32, FORMATION_LOOSE_ID, "hsbtns6.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_L));
    Widgets.push_back(new button(
        481, 519, 54, 32, FORMATION_TIGHT_ID, "hsbtns7.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_T));
    Widgets.push_back(new button(
        539, 483, 54, 32, TACTICS_ID, "hsbtns8.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_B));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

VA_COMPGEN(0x004e1520, 0x21, SCALAR_DELETING_DTOR, THeroScreenWindow)

VA(0x004e1550, 0xA2)
DC_ADDRESS(0x0d2be8, 0x98)
MAC_ADDRESS(0x101ea4, 0xfc)
DC_LOC(4191, 15)
THeroScreenWindow::~THeroScreenWindow()
{
    if (holding_artifact.type != eArtifactNone) {
        gpHVHero->GiveArtifact(holding_artifact, false, false);
        holding_artifact.type = eArtifactNone;
        gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                                   mouseManager::DEFAULT_SET);
    }

    giHeroScreenSrcIndex = HERO_SCREEN_NO_ARMY_SLOT;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x004e1600, 0xCB)
DC_ADDRESS(0x0d2c80, 0xa2)
MAC_ADDRESS(0x101fa0, 0x110)
DC_LOC(4208, 21)
void THeroScreenWindow::UpdateHeroLocator(int iWhich)
{
    playerData* localPlayer = gpGame->GetLocalPlayer();
    if (iWhich >= localPlayer->numHeroes) {
        WidgetClearStatus(iWhich + HERO_LOCATOR_0_ID, widget::WIDGET_ACTIVE);
        return;
    }

    THeroID heroId = localPlayer->heroes[m_topHeroIndex + iWhich];
    hero* displayedHero = gpGame->GetHero(heroId);
    int portrait = displayedHero->portrait;
    const char* portraitName = akHeroTraits[portrait].m_small_portrait_name;
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_IMAGE,
                     iWhich + HERO_LOCATOR_0_ID, reinterpret_cast<int>(portraitName));

    if (m_topHeroIndex + iWhich == g_selectedHeroIndex) {
        WidgetSetStatus(ACTIVE_HERO_BORDER_ID,
                        widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_Y,
                         ACTIVE_HERO_BORDER_ID, 87 + 54 * iWhich);
    }
}

DC_ADDRESS(0x0d2d24, 0x32)
MAC_ADDRESS(0x1020b0, 0x5c)
DC_LOC(4231, 5)
void THeroScreenWindow::UpdateHeroLocators()
{
    WidgetClearStatus(ACTIVE_HERO_BORDER_ID,
                      widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    for (int locator = 0; locator < playerData::HERO_SLOT_COUNT; locator++)
        UpdateHeroLocator(locator);
}

VA(0x004e16d0, 0x130)
DC_ADDRESS(0x0d2d58, 0x128)
MAC_ADDRESS(0x10210c, 0x224)
DC_LOC(4240, 28)
void hero::UpdateStats()
{
    int i;
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.extra = reinterpret_cast<int>(gText);

    // Retail bug: the spell points text is not redrawn here. Put on or take
    // off an artifact that gives Knowledge, and the hero screen keeps
    // showing the old maximum.
    for (i = 0; i < kNumPrimarySkills; i++) {
        sprintf(gText, "%d", gpHVHero->GetPrimarySkill(i));
        msg.codeY = i + THeroScreenWindow::PRIMARY_VALUE_FIRST_ID;
        heroWin->BroadcastMessage(msg);
    }

    int luckFrame = limit(-MORALE_LUCK_LIMIT, GetLuck(NULL, false, true),
                            MORALE_LUCK_LIMIT);
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = THeroScreenWindow::LUCK_ID;
    msg.extra = luckFrame + MORALE_LUCK_NEUTRAL_FRAME;
    heroWin->BroadcastMessage(msg);

    int moraleFrame = limit(-MORALE_LUCK_LIMIT, GetMorale(NULL, false, true),
                            MORALE_LUCK_LIMIT);
    msg.codeY = THeroScreenWindow::MORALE_ID;
    msg.extra = moraleFrame + MORALE_LUCK_NEUTRAL_FRAME;
    heroWin->BroadcastMessage(msg);
}

VA(0x004e1800, 0x24F)
DC_ADDRESS(0x0d2e80, 0x230)
MAC_ADDRESS(0x102330, 0x27c)
DC_LOC(4273, 72)
int HeroView(int iHeroID, int bNoDismiss, int bAlreadyFaded, bool bQuickView)
{
    gbNoDismiss = bNoDismiss;
    iOrigHeroViewID = iHeroID;
    holding_artifact.type = eArtifactNone;
    divideStatus = 0;
    gpAdvManager->TrimLoopingSounds(advManager::DEFAULT_SOUND_CACHE_LIMIT);

    gpHVHero = gpGame->GetHero(iHeroID);

    heroWin = new THeroScreenWindow();
    if (!heroWin)
        MemError();
    SetWinText(heroWin, WIN_TEXT_HERO);

    if (gpCurPlayer->IsLocalHuman()
        && gpCurPlayer->currHero == gpHVHero->id) {
        NewmapCell* cell = gpAdvManager->GetCell(gpHVHero->get_location());
        if (cell->type != HERO || !cell->is_trigger)
            gpAdvManager->DemobilizeCurrHero(false, false);
    }

    playerData* localPlayer = gpGame->GetLocalPlayer();
    g_selectedHeroIndex = localPlayer->FindHero(gpHVHero->id);
    heroWin->SetupHeroView();

    if (bQuickView) {
        gpWindowManager->DoQuickView(heroWin);
    } else {
        heroWin->DoModal(false);
        // Retail bug: only the search is renewed, not the arrows on the map.
        // After a change of artifacts they show the old route and colors. The
        // spells Fly and Water Walk leave them unchanged too.
        gpAdvManager->Reseed();
    }
    delete heroWin;

    if (gpWindowManager->dialogReturn == THeroScreenWindow::DISMISS_ID) {
        gpHVHero->Deallocate(true, false);
        if (!bAlreadyFaded) {
            gpAdvManager->FizzleCenter(advManager::FIZZLE_SOUND_KILL_FADE);
            gpAdvManager->UpdateRadar(true, true, false, false, false);
            gpAdvManager->advWindow->UpdateHeroLocators();
        }
        return 1;
    }
    // Retail bug: only the maximum follows a change of artifacts, not the
    // points left. The Admiral's Hat scales the points by this maximum, so
    // whoever takes off Boots of Speed before boarding and puts them on
    // again before landing gains points every time.
    gpHVHero->maxMobility =
        gpHVHero->GetMobility();
    gpHVHero = NULL;
    return 0;
}

VA(0x004e1a50, 0x7BB)
DC_ADDRESS(0x0d30b0, 0x630)
MAC_ADDRESS(0x1025ac, 0x918)
DC_LOC(4349, 238)
void THeroScreenWindow::SetupHeroView()
{
    int noDismiss = gbNoDismiss;
    if (gpHVHero->obscures_town())
        noDismiss = 1;
    if (gpGame->sMapHeader.m_lossCondition.CheckForDefeatedHeroLoss(gpHVHero))
        noDismiss = 1;

    playerData* thisPlayer = gpGame->GetLocalPlayer();
    int i;
    int skill;
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    BroadcastMessage(msg);

    strcpy(gText, gpHVHero->name);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = HERO_NAME_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    sprintf(gText,
            (*GameText)[GENERAL_TEXT_HERO_LEVEL_CLASS_FORMAT],
            gpHVHero->Level, gpHVHero->get_class_name());
    msg.codeY = HERO_LEVEL_CLASS_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    if (castleOpen) {
        WidgetClearStatus(ACTIVE_HERO_BORDER_ID, widget::WIDGET_DRAWN);
    } else {
        UpdateHeroLocators();
    }

    msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.extra = widget::WIDGET_DRAWN;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        msg.codeY = i + ARMY_SLOT_0_ID;
        BroadcastMessage(msg);
    }

    if (noDismiss || castleOpen ||
        (!thisPlayer->numTowns && thisPlayer->numHeroes == 1)) {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, DISMISS_ID,
                         widget::WIDGET_DIMMED_NODRAW);
    } else {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, DISMISS_ID,
                         widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, DISMISS_ID,
                         widget::WIDGET_DIMMED_NODRAW);
    }

    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_IMAGE, PORTRAIT_ID,
                     reinterpret_cast<int>(
                         akHeroTraits[gpHVHero->portrait].m_large_portrait_name));

    gpHVHero->UpdateStats();

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = SPECIALTY_ICON_ID;
    msg.extra = gpHVHero->id;
    BroadcastMessage(msg);

    sprintf(gText, akHeroSpecificAbilities[gpHVHero->id].m_shortText);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = SPECIALTY_TEXT_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    sprintf(gText, "%d", gpHVHero->experience);
    msg.codeY = EXPERIENCE_TEXT_ID;
    BroadcastMessage(msg);

    if (gpHVHero->formation & hero::GroupedFormation) {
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

    if (gpHVHero->HasSecondarySkill(eSecSkillBattleTactics)) {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, TACTICS_ID,
                         widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, TACTICS_ID,
                         widget::WIDGET_DIMMED_NODRAW);
        if (gpHVHero->formation & hero::PlacementFormation)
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

    sprintf(gText, "%d/%d", gpHVHero->mana,
            gpHVHero->GetMaxMana());
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MANA_TEXT_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = OWNER_CREST_ID;
    // The neutral crest follows the player colors.
    msg.extra = gpHVHero->playerOwner == NO_PLAYER
        ? kNumPlayers : gpHVHero->playerOwner;
    BroadcastMessage(msg);

    gpHVHero->UpdateArmies();

    for (i = 0; i < kNumSecSkillsPerHero; i++) {
        if (i < gpHVHero->numSSs) {
            skill = gpHVHero->GetNthSS(i);

            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            msg.codeY = i + SKILL_ICON_FIRST_ID;
            msg.extra = (skill + 1) * kNumMasteries
                + gpHVHero->SSLevel[skill] - 1;
            BroadcastMessage(msg);

            strcpy(gText, akSSkillTraits[skill].m_name);
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = i + SKILL_NAME_FIRST_ID;
            msg.extra = reinterpret_cast<int>(gText);
            BroadcastMessage(msg);

            strcpy(gText,
                   gSecondarySkillLevels[
                       gpHVHero->SSLevel[skill] - 1]);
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

    if (!gpCurPlayer->IsLocalHuman()) {
        GetWidget(ARMY_SLOT_0_ID)->enable(false);
        GetWidget(ARMY_SLOT_1_ID)->enable(false);
        GetWidget(ARMY_SLOT_2_ID)->enable(false);
        GetWidget(ARMY_SLOT_3_ID)->enable(false);
        GetWidget(ARMY_SLOT_4_ID)->enable(false);
        GetWidget(ARMY_SLOT_5_ID)->enable(false);
        GetWidget(ARMY_SLOT_6_ID)->enable(false);
        GetWidget(SPLIT_ID)->enable(false);
        GetWidget(DISMISS_ID)->enable(false);
        GetWidget(FORMATION_LOOSE_ID)->enable(false);
        GetWidget(FORMATION_TIGHT_ID)->enable(false);
        GetWidget(TACTICS_ID)->enable(false);
        GetWidget(EXIT_ID)->enable(true);
    }
}

VA(0x004e2210, 0x3F)
DC_ADDRESS(0x0d36e0, 0x50)
OD_ADDRESS(0x57ac00, 0x5d)
DC_LOC(4589, 8)
void hero::SetSS(int iWhichSS, int iLevelToSet)
{
    if (iLevelToSet == eMasteryNone) {
        TakeSS(iWhichSS, kNumMasteries);
        return;
    }
    if (SSLevel[iWhichSS] == eMasteryNone) {
        GiveSS(iWhichSS, iLevelToSet);
        return;
    }
    SSLevel[iWhichSS] = iLevelToSet;
}

VA(0x004e2250, 0x76)
DC_ADDRESS(0x0d3730, 0x8e)
OD_ADDRESS(0x57ac80, 0x10c)
DC_LOC(4600, 23)
int hero::TakeSS(int iWhichSS, int iNumLevelsToTake)
{
    int oldLevel = SSLevel[iWhichSS];
    if (SSLevel[iWhichSS] > eMasteryNone) {
        SSLevel[iWhichSS] -= iNumLevelsToTake;
        if (SSLevel[iWhichSS] < eMasteryNone)
            SSLevel[iWhichSS] = eMasteryNone;
        if (SSLevel[iWhichSS] == eMasteryNone) {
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
OD_ADDRESS(0x57add0, 0xca)
DC_LOC(4627, 23)
int hero::GiveSS(int iWhichSS, int iNumLevelsToGive)
{
    assert(iWhichSS >= 0
        && iWhichSS < sizeof(SSLevel) / sizeof(SSLevel[0]));
    int oldLevel = SSLevel[iWhichSS];
    if (SSLevel[iWhichSS] > eMasteryNone) {
        SSLevel[iWhichSS] += iNumLevelsToGive;
    } else {
        if (numSSs < kNumSecSkillsPerHero) {
            SSLevel[iWhichSS] = iNumLevelsToGive;
            SSOrder[iWhichSS] = numSSs + 1;
            numSSs++;
        }
    }
    if (SSLevel[iWhichSS] > eMasteryExpert)
        SSLevel[iWhichSS] = eMasteryExpert;
    return SSLevel[iWhichSS] - oldLevel;
}

VA(0x004e2340, 0x2A)
DC_ADDRESS(0x0d3830, 0x44)
MAC_ADDRESS(0x102f5c, 0x4c)
OD_ADDRESS(0x57aed0, 0x64)
DC_LOC(4653, 11)
int hero::CreatureTypeCount(int creatureType)
{
    int slot;
    int count = 0;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
        if (heroArmy.armies[slot] == creatureType && heroArmy.numTroops[slot] > 0)
            count++;
    }
    return count;
}

// Dead in retail (never read; SoD 3.1 /Od 0x57af50, unconfirmed in Complete):
// A second integer is cleared before the loop.
VA(0x004e2370, 0x26)
DC_ADDRESS(0x0d3874, 0x3a)
MAC_ADDRESS(0x102fa8, 0x38)
OD_ADDRESS(0x57af50, 0x58)
DC_LOC(4667, 7)
void hero::UpgradeCreatures(int sourceCreatureType, int destCreatureType)
{
    int slot;
    int unused = 0;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
        if (heroArmy.armies[slot] == sourceCreatureType)
            heroArmy.armies[slot] = static_cast<TCreatureType>(destCreatureType);
    }
}

VA(0x004e23a0, 0x27)
DC_ADDRESS(0x0d38b0, 0x28)
MAC_ADDRESS(0x102fe0, 0x38)
OD_ADDRESS(0x57afc0, 0x4f)
DC_LOC(4677, 9)
int hero::GetNthSS(int iWhich)
{
    for (int skill = 0; skill < kNumSecSkills; skill++) {
        if (SSOrder[skill] == iWhich + 1)
            return skill;
    }
    return -1;
}

DC_ADDRESS(0x0d38d8, 0x12)
MAC_ADDRESS(0x103018, 0x20)
DC_LOC(4689, 2)
bool hero::HasSecondarySkill(int iWhich)
{
    return SSOrder[iWhich] > 0;
}

VA(0x004e23d0, 0x176)
DC_ADDRESS(0x0d38ec, 0xea)
MAC_ADDRESS(0x103038, 0x198)
DC_LOC(4828, 48)
void hero::TransferArtifacts(hero* src)
{
    if (!src)
        return;
    int slot;
    type_artifact artifact;
    for (slot = 0; slot < kNumArtifactSlots; slot++) {
        artifact = src->equipped[slot];
        if (artifact.type == eArtifactNone || artifact.type == eArtifactHolyGrail
            || artifact.type == eArtifactSpellbook)
            continue;
        if (artifact.type == eArtifactCatapult || artifact.type == eArtifactBallista
            || artifact.type == eArtifactAmmoCart || artifact.type == eArtifactFirstAidTent)
            continue;
        if (!add_to_backpack(artifact))
            return;
        src->remove_artifact(TArtifactSlot(slot));
    }
    for (int index = HERO_BACKPACK_CAPACITY - 1; index >= 0; index--) {
        artifact = src->backpack[index];
        if (artifact.type == eArtifactNone || artifact.type == eArtifactHolyGrail
            || artifact.type == eArtifactSpellbook)
            continue;
        if (artifact.type == eArtifactCatapult || artifact.type == eArtifactBallista
            || artifact.type == eArtifactAmmoCart || artifact.type == eArtifactFirstAidTent)
            continue;
        if (!add_to_backpack(artifact))
            return;
        src->remove_backpack_artifact(index);
    }
}

// Test a specific slot, or all slots for eArtifactSlotAny. For a combination,
// reserve one position for each component except the first one that shares
// the assembled artifact's slot class.
VA(0x004e2550, 0x2EC)
MAC_ADDRESS(0x1031d0, 0x308)
bool hero::can_equip_artifact(TArtifact artifact, TArtifactSlot slot) const
{
    // SoD 3.1 (replaced in Complete): All game types could use the nineteenth
    // slot. English SoD 3.2 introduced the version check.
    if (gpGame->iGameType < GAME_TYPE_SOD && slot == eArtifactSlotMisc5)
        return false;

    unsigned long remaining = 1;
    if (slot == eArtifactSlotAny) {
        slot = const_first_artifact_slot;
        remaining = kNumArtifactSlots;
    }

    do {
        if (equipped[slot].type == eArtifactNone
            && artifactAllowedInSlot(artifact, slot)) {
            int slotClass = akArtifactSlotTraits[slot].m_type;
            unsigned int locked = m_lockedSlotCounts[slotClass];
            if (locked > 0) {
                std::bitset<kNumArtifactSlots> classSlots = aArtifactSlotMasks[slotClass];
                size_t capacity = classSlots.count();
                if (locked >= capacity)
                    continue;
                int occupied = 0;
                for (int i = 0; i < kNumArtifactSlots; i++) {
                    if (classSlots[i] && equipped[i].type != eArtifactNone)
                        occupied++;
                }
                if (locked >= capacity - occupied)
                    continue;
            }

            int combination = akArtifactTraits[artifact].m_comboType;
            if (combination == NO_ARTIFACT_COMBINATION)
                return true;

            // Try the locks on a copy. Each lock uses one place in its
            // class, regardless of which physical slot held the component.
            //
            //   Misc slots     9 10 11 12 18
            //   Equipped       X  .  .  X  .     2 in use
            //   Locks                            2 reserved
            //   Room left                        5 - 2 - 2 = 1
            int counts[kNumArtifactSlotClasses];
            std::copy(m_lockedSlotCounts,
                      m_lockedSlotCounts + kNumArtifactSlotClasses, counts);
            bool slotFits = true;
            const std::bitset<kNumArtifacts>& components =
                g_combinationArtifacts[combination].m_components;
            bool keptSlot = false;
            for (int component = 0; component < kNumArtifacts; component++) {
                if (!components[component])
                    continue;
                slotClass = akArtifactTraits[component].m_allowableSlotMask;
                if (slotClass == akArtifactTraits[artifact].m_allowableSlotMask
                    && !keptSlot) {
                    keptSlot = true;
                    continue;
                }
                locked = counts[slotClass];
                std::bitset<kNumArtifactSlots> classSlots = aArtifactSlotMasks[slotClass];
                size_t capacity = classSlots.count();
                if (locked >= capacity) {
                    slotFits = false;
                    break;
                }
                int occupied =
                    akArtifactTraits[artifact].m_allowableSlotMask == slotClass;
                for (int i = 0; i < kNumArtifactSlots; i++) {
                    if (classSlots[i] && equipped[i].type != eArtifactNone)
                        occupied++;
                }
                if (locked >= capacity - occupied) {
                    slotFits = false;
                    break;
                }
                counts[slotClass]++;
            }
            if (slotFits)
                return true;
        }
    } while (slot = TArtifactSlot(slot + 1), --remaining > 0);
    return false;
}

// Temporarily free an occupied slot for the test. Restore its artifact
// even if the test throws.
VA(0x004e2840, 0x1B5)
MAC_ADDRESS(0x1034d8, 0x124)
OD_ADDRESS(0x57b630, 0xf5)
bool hero::canReplaceArtifactInSlot(long artifact, long slot)
{
    if (!artifactAllowedInSlot(TArtifact(artifact), TArtifactSlot(slot)))
        return false;

    if (equipped[slot].type == eArtifactNone)
        return can_equip_artifact(TArtifact(artifact), TArtifactSlot(slot));

    type_artifact displaced = equipped[slot];
    remove_artifact(TArtifactSlot(slot));
    bool accepted;
    try {
        accepted = can_equip_artifact(TArtifact(artifact), TArtifactSlot(slot));
    } catch (...) {
        equip_artifact(displaced, TArtifactSlot(slot));
        throw;
    }
    equip_artifact(displaced, TArtifactSlot(slot));
    return accepted;
}

// Evidence: Dreamcast uses a long slot. The Windows signature with TArtifactSlot
// fits the only bucket available at SoD 0x57b770.
VA(0x004e2a00, 0x1C7)
DC_ADDRESS(0x0d39d8, 0xf6)
MAC_ADDRESS(0x1035fc, 0x258)
DC_LOC(4883, 30)
bool hero::equip_artifact(const type_artifact& artifact, TArtifactSlot slot)
{
    if (slot == eArtifactSlotAny) {
        for (slot = const_first_artifact_slot; true;
             slot = TArtifactSlot(slot + 1)) {
            if (slot >= kNumArtifactSlots)
                return false;
            if (can_equip_artifact(artifact.type, slot))
                break;
        }
    } else if (!can_equip_artifact(artifact.type, slot)) {
        return false;
    }

    equipped[slot] = artifact;

    if (artifact.type == eArtifactTitansThunder
        && equipped[eArtifactSlotSpellbook].type == eArtifactNone)
        equip_artifact(eArtifactSpellbook, eArtifactSlotSpellbook);

    bool updateSpells = false;
    int combinationIndex =
        akArtifactTraits[artifact.type].m_comboType;
    if (combinationIndex != NO_ARTIFACT_COMBINATION) {
        const std::bitset<kNumArtifacts>& components =
            g_combinationArtifacts[combinationIndex].m_components;
        bool keptSlot = false;
        for (int component = 0; component < kNumArtifacts; component++) {
            if (!components[component])
                continue;
            for (int skill = 0; skill < kNumPrimarySkills; skill++)
                AdjustPrimarySkill(skill,
                    g_artifactPrimarySkillBonuses[component][skill]);
            updateSpells = updateSpells
                || akArtifactTraits[component].m_givesSpells;
            int componentClass =
                akArtifactTraits[component].m_allowableSlotMask;
            if (componentClass
                    == akArtifactTraits[artifact.type].m_allowableSlotMask
                && !keptSlot) {
                keptSlot = true;
                continue;
            }
            m_lockedSlotCounts[componentClass]++;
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

// Removing a combination also cancels its components' bonuses and
// releases the slots they locked.
VA(0x004e2bd0, 0x174)
DC_ADDRESS(0x0d3ad0, 0xa2)
MAC_ADDRESS(0x103854, 0x200)
DC_LOC(4919, 19)
void hero::remove_artifact(TArtifactSlot slot)
{
    type_artifact artifact = equipped[slot];
    if (artifact.type == eArtifactNone)
        return;

    bool updateSpells = false;
    int combinationIndex =
        akArtifactTraits[artifact.type].m_comboType;
    if (combinationIndex != NO_ARTIFACT_COMBINATION) {
        const std::bitset<kNumArtifacts>& components =
            g_combinationArtifacts[combinationIndex].m_components;
        bool keptSlot = false;
        for (int component = 0; component < kNumArtifacts; component++) {
            if (!components[component])
                continue;
            for (int skill = 0; skill < kNumPrimarySkills; skill++)
                AdjustPrimarySkill(skill,
                    -g_artifactPrimarySkillBonuses[component][skill]);
            updateSpells = updateSpells
                || akArtifactTraits[component].m_givesSpells;
            int componentClass =
                akArtifactTraits[component].m_allowableSlotMask;
            if (componentClass
                    == akArtifactTraits[artifact.type].m_allowableSlotMask
                && !keptSlot) {
                keptSlot = true;
                continue;
            }
            m_lockedSlotCounts[componentClass]--;
        }
    }

    equipped[slot] = eArtifactNone;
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
OD_ADDRESS(0x57bd00, 0x9a)
DC_LOC(4943, 14)
void hero::remove_backpack_artifact(short slot)
{
    if (backpack[slot].type == eArtifactNone)
        return;
    long last = get_last_backpack_index();
    while (slot < last) {
        backpack[slot] = backpack[slot + 1];
        slot++;
    }
    backpack[slot].type = eArtifactNone;
    backpack_count--;
}

// Dead in retail (never read; SoD 3.1 /Od 0x57bdc0, unconfirmed in Complete):
// The loop immediately overwrites the initial value of slot.
VA(0x004e2dd0, 0xFC)
DC_ADDRESS(0x0d3bec, 0x78)
MAC_ADDRESS(0x103b04, 0xd4)
OD_ADDRESS(0x57bdc0, 0xbb)
DC_LOC(4960, 28)
bool hero::remove_artifact(TArtifact artifact)
{
    if (artifact == eArtifactSpellScroll) {
        return false;
    }
    short slot = 0;
    long last = get_last_backpack_index();
    for (slot = 0; slot <= last; slot++) {
        if (backpack[slot].type == artifact) {
            remove_backpack_artifact(slot);
            return true;
        }
    }
    for (slot = 0; slot < kNumArtifactSlots; slot++) {
        if (equipped[slot].type == artifact) {
            remove_artifact(TArtifactSlot(slot));
            return true;
        }
    }
    return false;
}

VA(0x004e2ed0, 0xB2)
DC_ADDRESS(0x0d3c64, 0x98)
MAC_ADDRESS(0x103bd8, 0x9c)
OD_ADDRESS(0x57beb0, 0x8e)
DC_LOC(4994, 5)
std::string hero::get_backpack_error(TArtifact artifact) const
{
    if (backpack_count >= HERO_BACKPACK_CAPACITY) {
        return std::string((*GameText)[GENERAL_TEXT_BACKPACK_FULL]);
    }
    return format_string((*GameText)[GENERAL_TEXT_BACKPACK_ARTIFACT_FORMAT],
                         akArtifactTraits[artifact].m_name);
}

VA(0x004e2f90, 0xD1)
DC_ADDRESS(0x0d3cfc, 0xe8)
MAC_ADDRESS(0x103c74, 0x134)
OD_ADDRESS(0x57bf70, 0x10d)
DC_LOC(5005, 33)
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
            if (backpack[slot].type == eArtifactNone)
                break;
        }
    }
    if (backpack[slot].type != eArtifactNone) {
        long last = get_last_backpack_index();
        while (last >= slot) {
            backpack[last + 1] = backpack[last];
            last--;
        }
    }
    backpack[slot] = artifact;
    backpack_count++;
    return true;
}

// Mark the combination as offered even when assembly is disabled.
// A computer player assembles it without a prompt when assembly is allowed.
//
// Evidence: Mac 0x103e44 and 0x103f74 index the player array and read isHuman
// directly. SoD 3.1 /Od 0x57c0c0 keeps the prompt alive through the reply.
VA(0x004e3070, 0x339)
DC_ADDRESS(0x0d3de4, 0x5c)
MAC_ADDRESS(0x103da8, 0x2f0)
DC_LOC(5044, 13)
bool hero::GiveArtifact(const type_artifact& artifact,
                        bool allowAssembly, bool bCheckEnd)
{
    bool placed = false;
    if (equip_artifact(artifact, eArtifactSlotAny)) {
        placed = true;
        // SoD 3.1 (replaced in Complete): All game types checked for a
        // combination here. English SoD 3.2 introduced the version check.
        if (gpGame->iGameType >= GAME_TYPE_SOD) {
            int targetCombo =
                akArtifactTraits[artifact.type].m_targetCombo;
            if (targetCombo != NO_ARTIFACT_COMBINATION
                && playerOwner >= 0 && playerOwner < kNumPlayers
                && hasCombinationArtifactComponents(targetCombo)) {
                playerData& player = gpGame->player[playerOwner];
                if (allowAssembly) {
                    if (playerOwner == gpGame->GetLocalPlayerGamePos() &&
                        !player.m_offeredCombinations[targetCombo]) {
                        int assembled =
                            g_combinationArtifacts[targetCombo].m_artifactId;
                        std::string prompt = format_string(
                            (*GameText)[GENERAL_TEXT_COMBINATION_ARTIFACT_ASSEMBLY_PROMPT_FORMAT],
                            akArtifactTraits[assembled].m_name);
                        NormalDialog(prompt.c_str(), NORMAL_DIALOG_YESNO,
                                     DIALOG_CENTER, DIALOG_CENTER,
                                     RES_ARTIFACT, assembled);
                        if (gpWindowManager->dialogReturn ==
                            DIALOG_RETURN_ACCEPT)
                            assembleCombinationArtifact(targetCombo, -1);
                    } else if (!player.isHuman) {
                        assembleCombinationArtifact(targetCombo, -1);
                    }
                }
                player.m_offeredCombinations[targetCombo] = true;
            }
        }
    } else {
        placed = add_to_backpack(artifact);
    }
    if (!placed)
        return false;

    if (akArtifactTraits[artifact.type].m_comboType != NO_ARTIFACT_COMBINATION
        && playerOwner >= 0 && playerOwner < kNumPlayers)
        gpGame->player[playerOwner].m_offeredCombinations[
            akArtifactTraits[artifact.type].m_comboType] = true;

    if (bCheckEnd
        && gpGame->sMapHeader.m_victoryCondition.CheckForArtifactWin()) {
        CheckEndGame(END_GAME_FORCE_NONE);
    }
    return true;
}

// Dead in retail (never called; SoD 3.1 /Od 0x57c430, unconfirmed in Complete):
// Award 1,000 gold if no artifact in the first three classes remains.
DC_ADDRESS(0x0d3e40, 0x46)
OD_ADDRESS(0x57c430, 0x57)
DC_LOC(5064, 12)
int hero::GiveRandomArtifact()
{
    type_artifact artifact(eArtifactNone);
    artifact.type = gpGame->GetRandomArtifactId(
        ArtifactClassTreasure | ArtifactClassMinor | ArtifactClassMajor);
    if (artifact.type == eArtifactNone)
        GiveResource(GOLD, 1000);
    else
        GiveArtifact(artifact);
    return artifact.type;
}

VA(0x004e33b0, 0x24A)
DC_ADDRESS(0x0d3e88, 0x130)
MAC_ADDRESS(0x104098, 0x18c)
OD_ADDRESS(0x57c4a0, 0x176)
DC_LOC(5085, 43)
int hero::GiveExperience(int howMuch, int bCheckLevel,
                         bool show_cap_window)
{
    int origLev = Level;
    if (gpGame->sMapHeader.m_maxHeroLevel > MAP_NO_HERO_LEVEL_LIMIT) {
        int cap = GetExperience(gpGame->sMapHeader.m_maxHeroLevel);
        if (experience + howMuch > cap) {
            if (experience < cap) {
                experience = cap;
                if (bCheckLevel)
                    CheckLevel();
            }
            if (experience > cap)
                experience = cap;
            if (show_cap_window
                && gpGame->IsLocalHuman(playerOwner)) {
                std::string message =
                    format_string((*GameText)[GENERAL_TEXT_HERO_EXPERIENCE_LIMIT_FORMAT], name);
                NormalDialog(message.c_str(), NORMAL_DIALOG_DEFAULT,
                             DIALOG_CENTER, DIALOG_CENTER, RES_EXPERIENCE, 0);
            }
            return 0;
        }
    }

    experience += howMuch;
    int newLevel = GetLevel(experience);
    if (bCheckLevel)
        CheckLevel();
    return newLevel - origLev;
}

// Dreamcast records an empty scope after the final IsHuman test.
// SoD 3.1 /Od 0x57c785 calls IsHuman immediately before the epilogue.
VA(0x004e3600, 0xB2)
DC_ADDRESS(0x0d3fb8, 0xb8)
MAC_ADDRESS(0x104224, 0x128)
OD_ADDRESS(0x57c680, 0x113)
DC_LOC(5136, 17)
void hero::GiveResource(int whichRes, int howMuch)
{
    if (whichRes >= 0 && whichRes <= NUM_RESOURCES - 1) {
        gpGame->player[playerOwner].resources[whichRes] += howMuch;
        if (gpGame->player[playerOwner].resources[whichRes] < 0)
            gpGame->player[playerOwner].resources[whichRes] = 0;
    }

    if (&gpGame->player[playerOwner] == gpCurPlayer
        && gpAdvManager->status == baseManager::STATUS_ACTIVE)
        gpAdvManager->advWindow->UpdateResourceDisplay(true, true);

    if (gpGame->IsHuman(playerOwner)) {
    }
}

VA(0x004e36c0, 0x2E8)
DC_ADDRESS(0x0d4070, 0x18c)
MAC_ADDRESS(0x10434c, 0x300)
OD_ADDRESS(0x57c7e0, 0x25a)
DC_LOC(5165, 77)
int hero::GetLuck(const hero* otherHero, bool on_cursed_ground,
                  bool apply_limits) const
{
    DATA(0x0063e998) static const int luck_bonus[kNumMasteries + 1] = { 0, 1, 2, 3 };
    if (!(flags & HERO_FLAG_CHEAT_LUCK)) {
        if (on_cursed_ground)
            return 0;
        if (IsWieldingArtifact(eArtifactHourglassOfTheEvilHour) ||
            (otherHero &&
             otherHero->IsWieldingArtifact(
                 eArtifactHourglassOfTheEvilHour)))
            return 0;
    }

    int luck = luck_bonus[SSLevel[eSecSkillLuck]];
    if (SSLevel[eSecSkillLuck] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillLuck)
            luck = static_cast<long>(luck * (Level * 0.05f + 1.0f));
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
        playerData& player = gpGame->player[playerOwner];
        for (int i = 0; i < player.numTowns; i++) {
            town* ownedTown = gpGame->GetTown(player.towns[i]);
            if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true) &&
                ownedTown->townType == eTownRampart) {
                luck += 2;
                break;
            }
        }
    }

    luck += luckBonus;
    if (flags & HERO_FLAG_CHEAT_LUCK)
        luck += g_moraleLuckCheatBonus;
    return apply_limits
        ? limit(-MORALE_LUCK_LIMIT, luck, MORALE_LUCK_LIMIT) : luck;
}

VA(0x004e39b0, 0x2A9)
DC_ADDRESS(0x0d41fc, 0x194)
MAC_ADDRESS(0x10464c, 0x2b8)
OD_ADDRESS(0x57cad0, 0x212)
DC_LOC(5254, 69)
int hero::GetMorale(const hero* otherHero, bool on_cursed_ground,
                    bool apply_limits) const
{
    DATA(0x0063e9a8) static const int leadership_bonus[kNumMasteries + 1] = { 0, 1, 2, 3 };
    int morale;

    if (on_cursed_ground)
        return 0;

    morale = leadership_bonus[SSLevel[eSecSkillLeadership]];
    if (SSLevel[eSecSkillLeadership] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillLeadership)
            morale = static_cast<long>(morale * (Level * 0.05f + 1.0f));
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
        playerData& player = gpGame->player[playerOwner];
        for (int i = 0; i < player.numTowns; i++) {
            town* ownedTown = gpGame->GetTown(player.towns[i]);
            if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true) &&
                ownedTown->townType == eTownCastle) {
                morale += 2;
                break;
            }
        }
    }

    morale += moraleBonus;
    if (flags & HERO_FLAG_CHEAT_MORALE)
        morale += g_moraleLuckCheatBonus;
    return apply_limits
        ? limit(-MORALE_LUCK_LIMIT, morale, MORALE_LUCK_LIMIT) : morale;
}

VA(0x004e3c60, 0x70)
MAC_ADDRESS(0x104904, 0x84)
TCreatureType hero::getNecromancyCreature()
{
    if (IsWieldingArtifact(eArtifactCloakOfTheUndeadKing)) {
        if (SSLevel[eSecSkillNecromancy] >= eMasteryExpert)
            return eCreatureLich;
        if (SSLevel[eSecSkillNecromancy] >= eMasteryAdvanced)
            return eCreatureWight;
        if (SSLevel[eSecSkillNecromancy] >= eMasteryBasic)
            return eCreatureZombie;
    }
    return eCreatureSkeleton;
}

VA(0x004e3cd0, 0x268)
DC_ADDRESS(0x0d4390, 0x112)
MAC_ADDRESS(0x104988, 0x280)
DC_LOC(5332, 46)
float hero::GetNecromancyFactor(bool apply_limit) const
{
    DATA(0x0063e9b8) static const float SSNecromancyFactor[kNumMasteries + 1] =
        { 0.0f, 0.1f, 0.2f, 0.3f };
    float factor = SSNecromancyFactor[SSLevel[eSecSkillNecromancy]];
    if (SSLevel[eSecSkillNecromancy] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillNecromancy)
            factor = (Level * 0.05f + 1.0f) * factor;

        if (IsWieldingArtifact(eArtifactAmuletOfTheUndertaker))
            factor += 0.05f;
        if (IsWieldingArtifact(eArtifactVampiresCowl))
            factor += 0.1f;
        if (IsWieldingArtifact(eArtifactDeadMansBoots))
            factor += 0.15f;

        if (playerOwner >= 0) {
            int i;
            playerData& player = gpGame->player[playerOwner];
            for (i = 0; i < player.numTowns; i++) {
                town* ownedTown = gpGame->GetTown(player.towns[i]);
                if (ownedTown->townType != eTownNecropolis)
                    continue;
                if (ownedTown->HasBuilding(const_necromancy_amplifier, true))
                    factor += 0.1f;
                if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true))
                    factor += 0.2f;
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
OD_ADDRESS(0x57d060, 0xe6)
DC_LOC(5387, 28)
int hero::GetMysticismBonus() const
{
    DATA(0x0063e9c8) static const int mysticism_bonus[kNumMasteries + 1] = { 1, 2, 3, 4 };
    int bonus = mysticism_bonus[SSLevel[eSecSkillMysticism]];
    if (SSLevel[eSecSkillMysticism] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillMysticism) {
            bonus = bonus * (Level * 0.05f + 1.0f);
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

// Retail bug: nothing applies this radius when it grows. A hero who is
// hired, learns Scouting or puts on a Speculum uncovers nothing until the
// next step, or until the next day if any town has a Cover of Darkness.
VA(0x004e4070, 0xEF)
DC_ADDRESS(0x0d4560, 0x78)
MAC_ADDRESS(0x104d40, 0x11c)
DC_LOC(5424, 22)
int hero::GetVisibility() const
{
    DATA(0x0063e9d8) static const int SSScoutingRange[kNumMasteries + 1] = { 5, 6, 7, 8 };
    int visibility = SSScoutingRange[SSLevel[eSecSkillScouting]];
    if (SSLevel[eSecSkillScouting] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillScouting)
            visibility = visibility * (Level * 0.05f + 1.0f);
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
OD_ADDRESS(0x57d280, 0xe3)
DC_LOC(5455, 25)
float hero::GetArcheryFactor() const
{
    DATA(0x0063e9e8) static const float SSArcheryMod[kNumMasteries + 1] =
        { 0.0f, 0.1f, 0.25f, 0.5f };
    float factor = SSArcheryMod[SSLevel[eSecSkillArchery]];
    if (SSLevel[eSecSkillArchery] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillArchery) {
            factor = (Level * 0.05f + 1.0f) * factor;
        }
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
DC_LOC(5489, 16)
float hero::GetOffenseFactor() const
{
    DATA(0x0063e9f8) static const float offense_factor[kNumMasteries + 1] =
        { 0.0f, 0.1f, 0.2f, 0.3f };
    float factor = offense_factor[SSLevel[eSecSkillOffense]];
    if (SSLevel[eSecSkillOffense] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillOffense)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return factor;
}

VA(0x004e4310, 0x7D)
DC_ADDRESS(0x0d46a8, 0x4e)
MAC_ADDRESS(0x105000, 0xa8)
DC_LOC(5514, 19)
float hero::GetDefenseFactor() const
{
    DATA(0x0063ea08) static const float defense_factor[kNumMasteries + 1] =
        { 0.0f, 0.05f, 0.1f, 0.15f };
    float factor = defense_factor[SSLevel[eSecSkillDefense]];
    if (SSLevel[eSecSkillDefense] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillDefense)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    if (factor > 1.0f)
        factor = 1.0f;
    return 1.0f - factor;
}

VA(0x004e4390, 0x89)
DC_ADDRESS(0x0d46f8, 0x6e)
MAC_ADDRESS(0x1050a8, 0xf8)
DC_LOC(5542, 19)
int hero::GetEstatesBonus() const
{
    DATA(0x0063ea18) static const int estates_bonus[kNumMasteries + 1] = { 0, 125, 250, 500 };
    int bonus = estates_bonus[SSLevel[eSecSkillEstates]];
    if (SSLevel[eSecSkillEstates] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillEstates) {
            bonus = bonus * (Level * 0.05f + 1.0f);
        }
    }
    if (akHeroSpecificAbilities[id].m_type == eHeroAbilityResource
        && akHeroSpecificAbilities[id].m_subject == GOLD)
        bonus += 350;
    return bonus;
}

VA(0x004e4420, 0x15A)
DC_ADDRESS(0x0d4768, 0xc4)
MAC_ADDRESS(0x1051a0, 0x124)
OD_ADDRESS(0x57d610, 0xfa)
DC_LOC(5570, 28)
float hero::GetEagleEyeChance() const
{
    DATA(0x0063ea28) static const float SSEagleEyeChance[kNumMasteries + 1] =
        { 0.0f, 0.4f, 0.5f, 0.6f };
    float factor = SSEagleEyeChance[SSLevel[eSecSkillEagleEye]];
    if (SSLevel[eSecSkillEagleEye] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillEagleEye)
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
OD_ADDRESS(0x57d750, 0xfc)
DC_LOC(5607, 32)
float hero::GetSurrenderCostFactor() const
{
    DATA(0x0063ea38) static const float SSDiplomacyFactor[kNumMasteries + 1] =
        { 0.0f, 0.2f, 0.4f, 0.6f };
    const float discountPerArtifact = 0.1f;
    const float maxDiscount = 0.9f;
    float factor = SSDiplomacyFactor[SSLevel[eSecSkillDiplomacy]];
    if (SSLevel[eSecSkillDiplomacy] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillDiplomacy)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    if (IsWieldingArtifact(eArtifactStatesmansMedal))
        factor = factor + discountPerArtifact;
    if (IsWieldingArtifact(eArtifactDiplomatsRing))
        factor = factor + discountPerArtifact;
    if (IsWieldingArtifact(eArtifactAmbassadorsSash))
        factor = factor + discountPerArtifact;
    if (factor > maxDiscount)
        factor = maxDiscount;
    return 1.0f - factor;
}

VA(0x004e46e0, 0x15C)
DC_ADDRESS(0x0d48c8, 0x96)
MAC_ADDRESS(0x1053ec, 0x128)
OD_ADDRESS(0x57d890, 0xfc)
DC_LOC(5647, 28)
float hero::GetMagicResistanceFactor() const
{
    DATA(0x0063ea48) static const float resistance_factor[kNumMasteries + 1] =
        { 0.0f, 0.05f, 0.1f, 0.2f };
    float factor = resistance_factor[SSLevel[eSecSkillMagicResistance]];
    if (SSLevel[eSecSkillMagicResistance] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillMagicResistance)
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
OD_ADDRESS(0x57d9d0, 0x88)
DC_LOC(5684, 16)
float hero::GetExperienceBonusFactor() const
{
    DATA(0x0063ea58) static const float learning_factor[kNumMasteries + 1] =
        { 0.0f, 0.05f, 0.1f, 0.15f };
    float factor = learning_factor[SSLevel[eSecSkillLearning]];
    if (SSLevel[eSecSkillLearning] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillLearning)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return 1.0f + factor;
}

DC_ADDRESS(0x0d49a8, 0x48)
MAC_ADDRESS(0x1055ac, 0x98)
DC_LOC(5709, 16)
float hero::GetLogisticsFactor() const
{
    DATA(0x0063ea68) static const float logistics_factor[kNumMasteries + 1] =
        { 0.0f, 0.1f, 0.2f, 0.3f };
    float factor = logistics_factor[SSLevel[eSecSkillLogistics]];
    if (SSLevel[eSecSkillLogistics] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillLogistics)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return 1.0f + factor;
}

// Evidence: SoD 3.1 /Od 0x57db30 loads the base sea movement before the
// level, so the specialty bonus multiplies in that order.
DC_ADDRESS(0x0d49f0, 0x4e)
MAC_ADDRESS(0x105644, 0x8c)
DC_LOC(5734, 15)
long hero::GetNavigationFactor() const
{
    long movement = move_constants.m_sea[SSLevel[eSecSkillNavigation]];
    if (SSLevel[eSecSkillNavigation] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillNavigation)
            movement += move_constants.m_sea[0] * Level / 20;
    }
    return movement;
}

DC_ADDRESS(0x0d4a40, 0x48)
MAC_ADDRESS(0x1056d0, 0x98)
DC_LOC(5758, 16)
float hero::GetSorceryFactor() const
{
    DATA(0x0063ea78) static const float sorcery_factor[kNumMasteries + 1] =
        { 0.0f, 0.05f, 0.1f, 0.15f };
    float factor = sorcery_factor[SSLevel[eSecSkillSorcery]];
    if (SSLevel[eSecSkillSorcery] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillSorcery)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return 1.0f + factor;
}

VA(0x004e48b0, 0x66)
DC_ADDRESS(0x0d4a88, 0x80)
MAC_ADDRESS(0x105768, 0x98)
OD_ADDRESS(0x57dc90, 0x88)
DC_LOC(5783, 16)
float hero::GetIntelligenceFactor() const
{
    DATA(0x0063ea88) static const float intelligence_factor[kNumMasteries + 1] =
        { 0.0f, 0.25f, 0.5f, 1.0f };
    float factor = intelligence_factor[SSLevel[eSecSkillIntelligence]];
    if (SSLevel[eSecSkillIntelligence] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillIntelligence)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return 1.0f + factor;
}

VA(0x004e4920, 0x66)
DC_ADDRESS(0x0d4b08, 0x48)
MAC_ADDRESS(0x105800, 0x98)
DC_LOC(5808, 16)
float hero::GetFirstAidFactor() const
{
    DATA(0x0063ea98) static const float firstaid_factor[kNumMasteries + 1] =
        { 0.0f, 1.0f, 2.0f, 3.0f };
    float factor = firstaid_factor[SSLevel[eSecSkillFirstAid]];
    if (SSLevel[eSecSkillFirstAid] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillFirstAid)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return 1.0f + factor;
}

VA(0x004e4990, 0x3F6)
DC_ADDRESS(0x0d4b50, 0x210)
MAC_ADDRESS(0x105898, 0x348)
DC_LOC(5833, 90)
int hero::GetMobility(bool sea_movement) const
{
    if (flags & HERO_FLAG_CHEAT_MOVEMENT)
        return 1000000;

    int mobility;
    if (sea_movement) {
        mobility = GetNavigationFactor();

        if (playerOwner != NO_PLAYER)
            mobility += move_constants.m_lighthouseBonus *
                        gpGame->MineTypesOwned(playerOwner, mine::MINE_TYPE_LIGHTHOUSE);

        if (IsWieldingArtifact(eArtifactSeaCaptainsHat))
            mobility += move_constants.m_lighthouseBonus;

        // Retail bug: Castle lighthouses grant the bonus even to enemy heroes.
        for (unsigned int t = 0; t < gpGame->townPool.size(); t++) {
            if (gpGame->townPool[t].townType == eTownCastle &&
                gpGame->townPool[t].HasBuilding(LIGHTHOUSE_ID, false))
                mobility += move_constants.m_lighthouseBonus;
        }

        if (IsWieldingArtifact(eArtifactNecklaceOfOceanGuidance))
            mobility += move_constants.m_oceanGuidanceBonus;
    } else {
        int slowest = type_movement_constants::MAX_LAND_SPEED;
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
            if (heroArmy.armies[slot] != eCreatureNone) {
                TCreatureType creature = heroArmy.armies[slot];
                int speed = akCreatureTypeTraits[creature].speed;
                if (akHeroSpecificAbilities[id].m_type == eHeroAbilityCreature) {
                    TCreatureType specialty =
                        akHeroSpecificAbilities[id].m_creature;
                    if (creature == specialty
                        || (specialty != eCreatureBallista
                            && creature == gpGame->get_upgraded_creature_type(specialty)))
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
            mobility += stables_bonus;
    }

    // Retail bug: computer players 6 and 7 never get the bonus above Hard.
    if (playerOwner >= 0 && playerOwner < 6 && !gpGame->IsHuman(playerOwner) &&
        gpGame->sSetup.difficulty > GAME_DIFFICULTY_HARD) {
        mobility += 75;
        if (gpGame->player[playerOwner].personality == AI_PERSONALITY_EXPLORER)
            mobility += 50;
    }
    return mobility;
}

VA(0x004e4d90, 0x12)
DC_ADDRESS(0x0d4d60, 0x50)
MAC_ADDRESS(0x105be0, 0x38)
OD_ADDRESS(0x57e1b0, 0x31)
DC_LOC(5932, 2)
int hero::GetMobility() const
{
    return GetMobility((flags & HERO_FLAG_IN_BOAT) != 0);
}

VA(0x004e4db0, 0x10D)
DC_ADDRESS(0x0d4db0, 0x40)
MAC_ADDRESS(0x105c18, 0x94)
OD_ADDRESS(0x57e1f0, 0x90)
DC_LOC(5943, 13)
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
DC_ADDRESS(0x0d4df0, 0x5a)
MAC_ADDRESS(0x105cac, 0x1b0)
DC_LOC(5962, 9)
TAdventureObjectType hero::get_special_terrain() const
{
    type_point location = get_location();

    if (location == NO_MAP_LOCATION)
        return NOTHING;

    const NewmapCell* cell = gpGame->get_cell(location);
    return cell->get_special_terrain();
}

// Return the terrain's magical effect. get_special_terrain returns the
// adventure object type.
VA(0x004e4fa0, 0xD7)
MAC_ADDRESS(0x105e5c, 0x1b0)
OD_ADDRESS(0x57e330, 0x63)
TSpecialTerrainType hero::get_location_special_terrain() const
{
    type_point location = get_location();
    if (location == NO_MAP_LOCATION)
        return MAGIC_TERRAIN_INVALID;
    NewmapCell* cell = gpGame->get_cell(location);
    return cell->get_special_magic_terrain();
}

VA(0x004e5080, 0x7D)
DC_ADDRESS(0x0d4e4c, 0x1c)
MAC_ADDRESS(0x10600c, 0x84)
OD_ADDRESS(0x57e3b0, 0x58)
DC_LOC(5977, 2)
TSkillMastery hero::get_spell_level(SpellID spell,
                                    TSpecialTerrainType magicTerrain) const
{
    if (spell == eSpellFirestorm
        && IsWieldingArtifact(eArtifactArmageddonsBlade))
        return eMasteryExpert;
    return GetSpellSchoolLevel(akSpellTraits[spell].m_school, magicTerrain);
}

VA(0x004e5100, 0xBC)
DC_ADDRESS(0x0d4e68, 0x68)
MAC_ADDRESS(0x106090, 0xf8)
OD_ADDRESS(0x57e420, 0x142)
DC_LOC(5987, 29)
TSkillMastery hero::GetSpellSchoolLevel(TSpellSchool school_mask,
                                        TSpecialTerrainType magicTerrain) const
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
    if (school_mask & terrainSchool) {
        level = eMasteryExpert;
    } else {
        level = eMasteryNone;
        if (school_mask & eSchoolAir) {
            if (SSLevel[eSecSkillSchoolOfAirMagic] > level)
                level = TSkillMastery(SSLevel[eSecSkillSchoolOfAirMagic]);
        }
        if (school_mask & eSchoolFire) {
            if (SSLevel[eSecSkillSchoolOfFireMagic] > level)
                level = TSkillMastery(SSLevel[eSecSkillSchoolOfFireMagic]);
        }
        if (school_mask & eSchoolEarth) {
            if (SSLevel[eSecSkillSchoolOfEarthMagic] > level)
                level = TSkillMastery(SSLevel[eSecSkillSchoolOfEarthMagic]);
        }
        if (school_mask & eSchoolWater) {
            if (SSLevel[eSecSkillSchoolOfWaterMagic] > level)
                level = TSkillMastery(SSLevel[eSecSkillSchoolOfWaterMagic]);
        }
    }
    return level;
}

VA(0x004e51c0, 0x73)
DC_ADDRESS(0x0d4ed0, 0x94)
MAC_ADDRESS(0x106188, 0x94)
OD_ADDRESS(0x57e5c0, 0xd3)
DC_LOC(6025, 37)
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

VA(0x004e5240, 0xEF)
DC_ADDRESS(0x0d4f64, 0x7a)
MAC_ADDRESS(0x10621c, 0xec)
OD_ADDRESS(0x57e6d0, 0xc3)
DC_LOC(6071, 23)
int hero::GetManaCost(SpellID iWhichSpell, const armyGroup* enemy,
    TSpecialTerrainType magicTerrain) const
{
    if (iWhichSpell == eSpellTitansLightningBolt)
        return 0;
    TSkillMastery mastery = this->get_spell_level(iWhichSpell, magicTerrain);
    int cost = akSpellTraits[iWhichSpell].m_manaCost[mastery];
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

// The last three frames of each gauge cover wider intervals.
//
//   frame         23           24          25
//   movement   2300..2499   2500..2799   2800+
//   mana        111..144     145..169     170+
VA(0x004e5330, 0x43)
DC_ADDRESS(0x0d4fe0, 0x44)
MAC_ADDRESS(0x106308, 0x70)
DC_LOC(6103, 18)
int hero::GetMobilityFrame() const
{
    int frame;
    if (currMobility <= 0)
        frame = 0;
    else if (currMobility < 2300)
        frame = currMobility / 100;
    else if (currMobility < 2500)
        frame = 23;
    else if (currMobility < 2800)
        frame = 24;
    else
        frame = 25;
    return frame;
}

VA(0x004e5380, 0x3E)
DC_ADDRESS(0x0d5024, 0x3c)
MAC_ADDRESS(0x106378, 0x60)
OD_ADDRESS(0x57e8a0, 0x6f)
DC_LOC(6129, 18)
int hero::GetManaFrame() const
{
    int frame;
    if (mana < 116)
        frame = (mana + 4) / 5;
    else if (mana < 145)
        frame = 23;
    else if (mana < 170)
        frame = 24;
    else
        frame = 25;
    return frame;
}

VA(0x004e53c0, 0x1E)
DC_ADDRESS(0x0d5060, 0x12)
MAC_ADDRESS(0x1063d8, 0x28)
OD_ADDRESS(0x57e930, 0x2f)
DC_LOC(6155, 2)
bool hero::VisitedArena(const NewmapCell* cell) const
{
    return (ArenaFlags & (1 << cell->extraInfo)) != 0;
}

VA(0x004e53e0, 0x18)
DC_ADDRESS(0x0d5074, 0x2c)
MAC_ADDRESS(0x106400, 0x1c)
OD_ADDRESS(0x57e970, 0x2f)
DC_LOC(6163, 2)
void hero::SetVisitedArena(const NewmapCell* cell)
{
    ArenaFlags |= 1 << cell->extraInfo;
}

VA(0x004e5400, 0x93)
DC_ADDRESS(0x0d50a0, 0xfa)
MAC_ADDRESS(0x10641c, 0xec)
DC_LOC(6171, 3)
float hero::get_combat_value_modifier() const
{
    return static_cast<float>(
        sqrt((GetPrimarySkill(ePriSkillAttack) * 0.05 + 1.0)
             * (GetPrimarySkill(ePriSkillDefense) * 0.05 + 1.0)));
}

VA(0x004e54a0, 0xAA)
DC_ADDRESS(0x0d519c, 0xb0)
MAC_ADDRESS(0x106508, 0x10c)
DC_LOC(6180, 33)
boat* hero::find_summonable_boat() const
{
    boat* result = gpGame->GetHeroBoat(id, false);
    if (result)
        return result;

    int distance;
    int closestDistance = 0;
    for (boat* candidate = gpGame->boatPool.begin();
         candidate != gpGame->boatPool.end(); candidate++) {
        if (candidate->allocated && !candidate->occupied
            && (candidate->playerOwner == giCurPlayer
                || candidate->playerOwner == NO_PLAYER)) {
            distance = abs(candidate->mapX - mapX) + abs(candidate->mapY - mapY);
            if (result && distance > closestDistance)
                continue;
            result = candidate;
            closestDistance = distance;
        }
    }
    return result;
}

VA(0x004e5550, 0x15E)
DC_ADDRESS(0x0d524c, 0x64)
MAC_ADDRESS(0x106614, 0xd0)
OD_ADDRESS(0x57eb80, 0x81)
DC_LOC(6219, 14)
bool hero::can_summon_boat() const
{
    if (!SpellIsAvailable(eSpellSummonBoat))
        return false;

    TSkillMastery baseMastery = get_spell_level(
        eSpellSummonBoat, MAGIC_TERRAIN_INVALID);

    if (mana < GetManaCost(eSpellSummonBoat))
        return false;
    if (find_summonable_boat())
        return true;
    if (baseMastery < eMasteryAdvanced)
        return false;
    return gpGame->get_new_boat_id() != -1;
}

VA(0x004e56b0, 0x21)
DC_ADDRESS(0x0d52b0, 0x20)
MAC_ADDRESS(0x1066e4, 0x38)
OD_ADDRESS(0x57ec30, 0x3c)
DC_LOC(6241, 3)
playerData* hero::get_player() const
{
    if (playerOwner < 0)
        return NULL;
    return &gpGame->player[playerOwner];
}

VA(0x004e56e0, 0x7C)
DC_ADDRESS(0x0d52d0, 0xd0)
MAC_ADDRESS(0x10671c, 0xd0)
OD_ADDRESS(0x57ec80, 0xab)
DC_LOC(6251, 10)
bool hero::is_in_patrol_radius(type_point point) const
{
    if (patrolRadius < 0 || patrolX == kPatrolNone)
        return true;
    if (point.z != mapZ)
        return false;
    long distance = abs(point.x - patrolX) + abs(point.y - patrolY);
    return distance <= patrolRadius;
}

VA(0x004e5760, 0x1F2)
DC_ADDRESS(0x0d53a0, 0xac)
MAC_ADDRESS(0x1067ec, 0x15c)
OD_ADDRESS(0x57ed60, 0xf5)
DC_LOC(6267, 23)
long hero::modify_spell_damage(SpellID spell, int damage,
                               const class army* target_army) const
{
    float value = static_cast<float>(damage);
    int school = akSpellTraits[spell].m_school;
    if (((school & eSchoolAir) && IsWieldingArtifact(eArtifactOrbOfTheFirmament))
        || ((school & eSchoolEarth) && IsWieldingArtifact(eArtifactOrbOfSilt))
        || ((school & eSchoolFire) && IsWieldingArtifact(eArtifactOrbOfTempestuousFire))
        || ((school & eSchoolWater) && IsWieldingArtifact(eArtifactOrbOfDrivingRain))) {
        value = value * 1.5f;
    }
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
OD_ADDRESS(0x57eea0, 0x54)
DC_LOC(6296, 7)
short hero::get_primary_skill_total() const
{
    short skill;
    short total = 0;
    for (skill = 0; skill < kNumPrimarySkills; ++skill) {
        total += GetPrimarySkill(skill);
    }
    return total;
}

VA(0x004e59a0, 0xF8)
DC_ADDRESS(0x0d5488, 0x22)
MAC_ADDRESS(0x1069d0, 0x50)
OD_ADDRESS(0x57ef10, 0x34)
DC_LOC(6310, 4)
void hero::Fly(int level)
{
    flightLevel = static_cast<TSkillMastery>(level);
    UseSpell(GetManaCost(eSpellFlight));
}

VA(0x004e5aa0, 0xE0)
DC_ADDRESS(0x0d54ac, 0x5c)
MAC_ADDRESS(0x106a20, 0x9c)
OD_ADDRESS(0x57ef60, 0x8f)
DC_LOC(6319, 11)
long hero::get_combat_speed_bonus() const
{
    long bonus = 0;
    if (IsWieldingArtifact(eArtifactNecklaceOfSwiftness))
        bonus++;
    if (IsWieldingArtifact(eArtifactRingOfTheWayfarer))
        bonus++;
    if (IsWieldingArtifact(eArtifactCapeOfVelocity))
        bonus += 2;
    if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySpeed)
        bonus += 2;
    return bonus;
}

VA(0x004e5b80, 0x15C)
DC_ADDRESS(0x0d5508, 0x40)
MAC_ADDRESS(0x106abc, 0xdc)
DC_LOC(6336, 13)
long hero::get_hit_point_bonus(TCreatureType creatureType) const
{
    long bonus = 0;
    if (IsWieldingArtifact(eArtifactRingOfVitality))
        bonus++;
    if (IsWieldingArtifact(eArtifactRingOfLife))
        bonus++;
    if (IsWieldingArtifact(eArtifactVialOfLifeblood))
        bonus += 2;
    if ((akCreatureTypeTraits[creatureType].attributes & creatureAlive)
        && IsWieldingArtifact(eArtifactElixirOfLife))
        bonus += akCreatureTypeTraits[creatureType].hitPoints / 4;
    return bonus;
}

VA(0x004e5ce0, 0xE7)
DC_ADDRESS(0x0d5548, 0x70)
MAC_ADDRESS(0x106b98, 0x140)
OD_ADDRESS(0x57f120, 0xb3)
DC_LOC(6355, 13)
bool hero::can_land() const
{
    NewmapCell* cell = gpGame->get_cell(get_location());
    if ((cell->GroundSet == eTerrainWater)
        == ((flags & HERO_FLAG_IN_BOAT) == 0)) {
        return false;
    }
    if (!cell->Passable)
        return false;
    if (cell->is_trigger && akAdvObjectTypeTraits[cell->type].m_stopOnTrigger)
        return false;
    return true;
}

VA(0x004e5dd0, 0x10)
DC_ADDRESS(0x0d55b8, 0x6)
MAC_ADDRESS(0x106cd8, 0x8)
OD_ADDRESS(0x57f200, 0x21)
DC_LOC(6376, 2)
void hero::WalkOnWater(int level)
{
    waterWalkLevel = static_cast<TSkillMastery>(level);
}

VA(0x004e5de0, 0x2D)
MAC_ADDRESS(0x106ce0, 0x54)
OD_ADDRESS(0x57f230, 0x46)
TSkillMastery hero::get_identify_level() const
{
    if (identifyLevel < eMasteryExpert
        && heroArmy.get_creature_total(eCreatureRogue) != 0)
        return eMasteryExpert;
    return identifyLevel;
}

// Dead in retail (never read; SoD 3.1 /Od 0x57f290, unconfirmed in Complete):
// storage for minRange.
VA(0x004e5e10, 0x11C)
DC_ADDRESS(0x0d55c0, 0x82)
MAC_ADDRESS(0x106d34, 0x138)
OD_ADDRESS(0x57f290, 0xa8)
DC_LOC(6385, 14)
bool hero::IsInIdentifyRange(const type_point& location) const
{
    TSkillMastery identifyMastery = get_identify_level();
    int range = GetPrimarySkill(ePriSkillPower)
        * akSpellTraits[eSpellIdentify].m_mastery_bonus[identifyMastery];
    const int minRange = 3;
    if (range < minRange)
        range = minRange;

    if (mapZ == location.z) {
        if (location.DistanceSquared(type_point(mapX, mapY, mapZ)) < range * range)
            return true;
    }
    return false;
}

VA(0x004e5f30, 0xBF)
DC_ADDRESS(0x0d5644, 0xca)
MAC_ADDRESS(0x106e6c, 0x12c)
OD_ADDRESS(0x57f370, 0xe2)
DC_LOC(6406, 14)
bool hero::IsMobile() const
{
    NewmapCell* cell = gpAdvManager->GetCell(get_location());
    int cost;
    if (flags & HERO_FLAG_IN_BOAT)
        cost = MinimumTerrainCost(
            cell, currMobility, get_secondary_skill(eSecSkillPathfinding), eMasteryInvalid, eMasteryInvalid,
            heroArmy.get_creature_total(eCreatureNomad) > 0);
    else
        cost = MinimumTerrainCost(
            cell, currMobility, get_secondary_skill(eSecSkillPathfinding),
            flightLevel, waterWalkLevel,
            heroArmy.get_creature_total(eCreatureNomad) > 0);
    return currMobility >= cost;
}

VA(0x004e5ff0, 0x123)
DC_ADDRESS(0x0d5710, 0xf0)
MAC_ADDRESS(0x106f98, 0x108)
DC_LOC(6428, 56)
int hero::GetHeroSpellBonus(SpellID spell_id, int target_level, int value) const
{
    // By the target's level 0 to 6: spell_bonus is 3 - level / 2 and
    // slayer_bonus is 4 - level, never below 0.
    DATA(0x0063eaa8) static const int spell_bonus[kNumCreatureLevels] = { 3, 3, 2, 2, 1, 1, 0 };
    DATA(0x0063eac4) static const int slayer_bonus[kNumCreatureLevels] = { 4, 3, 2, 1, 0, 0, 0 };
    assert(id >= 0);
    assert(id < sizeof(akHeroSpecificAbilities)
        / sizeof(akHeroSpecificAbilities[0]));
    int bonus = 0;
    if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySpell
        && akHeroSpecificAbilities[id].m_subject == spell_id) {
        switch (spell_id) {
        case eSpellBloodLust:
        case eSpellPrecision:
        case eSpellWeakness:
        case eSpellToughSkin:
        case eSpellPrayer:
        case eSpellTailWind:
            bonus = spell_bonus[target_level];
            break;
        case eSpellSlayer:
            bonus = slayer_bonus[target_level];
            break;
        case eSpellFortune:
            bonus = 3 - value;
            break;
        case eSpellFireWall:
            bonus = value;
            break;
        case eSpellDisruptiveRay:
            bonus = 2;
            break;
        case eSpellMagicBolt:
            bonus = value >> 1;
            break;
        default:
            bonus = static_cast<int>(
                ceil(value * (Level / (target_level + 1)) * 0.03));
            break;
        }
    }
    return bonus;
}

VA(0x004e6120, 0x39E)
MAC_ADDRESS(0x1070a0, 0x3b0)
void hero::applyCreatureStatBonuses(int creatureType,
                           TCreatureTypeTraits* traits) const
{
    traits->attackSkill += GetPrimarySkill(ePriSkillAttack);
    traits->defenseSkill += GetPrimarySkill(ePriSkillDefense);

    const THeroSpecificAbility& ability = akHeroSpecificAbilities[id];

    if (IsWieldingArtifact(eArtifactVialOfDragonBlood)
        && (traits->attributes & creatureDragon)) {
        traits->attackSkill += g_vialOfDragonBloodBonus;
        traits->defenseSkill += g_vialOfDragonBloodBonus;
    }

    switch (ability.m_type) {
    case eHeroAbilityCreature:
    case eHeroAbilityCreatureUniversal: {
        TCreatureType specialty = ability.m_creature;
        if (creatureType == specialty
            || (specialty != eCreatureBallista
                && creatureType == gpGame->get_upgraded_creature_type(specialty))) {
            if (ability.m_type == eHeroAbilityCreature) {
                // A tier-3 specialist gets another 5 percent every three
                // hero levels. With base Attack 8, the bonus rounds up
                // from 0.8 to 1 at level 8 and from 1.2 to 2 at level 9.
                double scale = Level / (traits->level + 1) * 0.05;
                traits->attackSkill = static_cast<int>(
                    traits->attackSkill
                    + ceil(akCreatureTypeTraits[creatureType].attackSkill * scale));
                traits->defenseSkill = static_cast<int>(
                    traits->defenseSkill
                    + ceil(akCreatureTypeTraits[creatureType].defenseSkill * scale));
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
    }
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
    traits->hitPoints += get_hit_point_bonus(TCreatureType(creatureType));
}

// Dead in retail (never called; SoD 3.1 /Od 0x57f980, unconfirmed in Complete):
// Clear all artifacts except the spellbook and catapult.
DC_ADDRESS(0x0d5800, 0xcc)
OD_ADDRESS(0x57f980, 0xb6)
DC_LOC(6493, 30)
void hero::reset_artifacts()
{
    int slot;
    type_artifact artifact;
    for (slot = 0;
         slot < static_cast<int>(sizeof(equipped) / sizeof(equipped[0]));
         ++slot) {
        artifact = equipped[slot];
        if (artifact.type != eArtifactNone
            && artifact.type != eArtifactSpellbook
            && artifact.type != eArtifactCatapult) {
            remove_artifact(TArtifactSlot(slot));
        }
    }
    for (int i = HERO_BACKPACK_CAPACITY - 1; i >= 0; --i) {
        artifact = backpack[i];
        if (artifact.type != eArtifactNone) {
            remove_backpack_artifact(static_cast<short>(i));
        }
    }
}

VA_COMPGEN(0x004e64c0, 0x1B, BITSET_ANY, Bitset144)

VA_COMPGEN(0x004e64e0, 0x4, VECTOR_BEGIN, widget)

VA_COMPGEN(0x004e64f0, 0x4, VECTOR_END, widget)

VA_COMPGEN(0x004e6500, 0x1B2, VECTOR_PUSH_BACK, widget)

VA_COMPGEN(0x004e66f0, 0x60, BITSET_SET, Bitset70)

// CodeWarrior rejects this explicit instantiation after the inline uses above.
#ifndef __MWERKS__
template
VA(0x004e6750, 0x21)
const int& t_limit(const int& minimum, const int& value, const int& maximum);
#endif

VA_COMPGEN(0x0044d4d0, 0x37, BITSET_TEST, Bitset144)

VA_COMPGEN(0x004cfa10, 0x25, BITSET_TIDY, Bitset70)

VA_COMPGEN(0x004cefa0, 0x67, BITSET_REFERENCE_ASSIGN, Bitset70)
