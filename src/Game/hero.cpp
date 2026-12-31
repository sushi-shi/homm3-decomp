#include "era.h"
#include "era_actor.h"
#include "era_repairs.h"
#include "era_specialty.h"
#include <limits.h>
#include "era_relics.h"
#include "era_career.h"
#include "era_hero_view.h"
#include "era_editor.h"
#include "era_quest_log.h"
#include "era_training.h"
#include "era_machines.h"
#include "era_specialist.h"
#include "era_balance.h"
#include "era_curses.h"
#include "era_ten_skills.h"
#include "era_gear.h"
#include "era_levels.h"
#include "era_actions.h"
#include "era_skills.h"
#include "era_input.h"
#include "era_picker.h"
#include "era_dialog.h"
#include "era_buttons.h"
#include "era_classes.h"
#include "era_hooks.h"
#include "era_services.h"
#include "era_troop_view.h"
#include "era_sites.h"
#include "era_calendar.h"
#include "era_fate.h"
#include "terrain.h"
#include "artifact.h"
#include "textresource.h"
#include "text.h"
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
#include "artifactpicture.h"
#include "adventuremapwindow.h"
#include "army.h"
#include "armyshortcuts.h"
#include "backpackwindow.h"
#include "border.h"
#include "button.h"
#include "castle.h"
#include "creaturetype.h"
#include "cursor.h"
#include "findpath.h"
#include "difficulty.h"
#include "game.h"
#include "hdoptions.h"
#include "hdtext.h"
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
#include "charset.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "spellbookwindow.h"
#include "screengeometry.h"
#include "sskilltraits.h"
#include "textwdgt.h"
#include "town.h"
#include "widget.h"
#include "winmgr.h"
#include "messages.h"
#include "owntext.h"

type_artifact holding_artifact;
i32 stables_bonus;

// The displayed hero can change while the dialog is open.
static hero* gpHVHero = NULL;
static bool s_viewOnly;
static i32 g_selectedHeroIndex;
i32 gbNoDismiss;
THeroID iOrigHeroViewID;
THeroScreenWindow* heroWin;
i32 divideStatus;

type_movement_constants move_constants;

static type_ballistics_traits g_ballisticsTraitsTable[kNumMasteries + 1];
// HeroSpec.txt supplies the three descriptions for each specialty.
THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes] = {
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
const THeroSpecificAbility (&akHeroSpecificAbilities)[kNumHeroes] =
    g_heroSpecificAbilitiesImp;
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
static i16 gMinExpForLevel[12] = {
    0, 1000, 2000, 3200, 4600, 6200,
    8000, 10000, 12200, 14700, 17500, 20600
};
// In Yog's campaign this list replaces the scenario's disabled skills.
static bool g_campaignDisabledSkills[kNumSecSkills] = {
    false, false, false, false, false, false, false, true, true, false, false, true, true, false,
    true, true, true, true, true, false, false, false, false, false, true, true, false, false
};

// Changes to attack, defense, spell power and knowledge by artifact.
const i8 g_artifactPrimarySkillBonuses[kNumArtifactTypes][kNumPrimarySkills] = {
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

static const i32 g_spellbindersHatSpellLevel = 5;
static const i32 g_vialOfDragonBloodBonus = 5;

// Morale and luck use the same cheat bonus before applying their limits.
static const i32 g_moraleLuckCheatBonus = 500;

bool InitializeHeroSpecificAbilitiesTable()
{
    TSpreadsheetResource* text = ResourceManager::GetSpreadsheet(
        "HeroSpec.txt");
    if (text == NULL)
        return false;

    if (text->GetNumberOfRows() < kNumHeroes + 2) {
        ResourceManager::Dispose(text);
        return false;
    }

    i32 row = 0;
    row += 2;
    for (i32 i = 0; i < kNumHeroes; i++) {
        const TSpreadsheetResource::TStringVector& values = text->GetRow(row);
        THeroSpecificAbility& ability = g_heroSpecificAbilitiesImp[i];
        ability.m_shortText = values[0];
        ability.m_mediumText = values[1];
        ability.m_longText = values[2];
        row++;
    }
    return true;
}

// Never called.
// The hero screen reads the long description directly.
const char* hero::GetSpecificAbilityText()
{
    return akHeroSpecificAbilities[id].m_longText;
}

const char* hero::GetSpecificAbilityTextShort()
{
    return akHeroSpecificAbilities[id].m_shortText;
}

static bool initialize_move_constants()
{
    TSpreadsheetResource* resource = ResourceManager::GetSpreadsheet(
        "movement.txt");
    if (!resource)
        return false;

    // Two header rows, then one row for each speed from 0 to 20.
    if (resource->GetNumberOfRows() < 2 + (type_movement_constants::MAX_LAND_SPEED + 1)) {
        ResourceManager::Dispose(resource);
        return false;
    }

    i32 row = 2;
    i32 i;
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

bool initialize_ballistics_table()
{
    TSpreadsheetResource* resource = ResourceManager::GetSpreadsheet(
        "ballist.txt");
    if (!resource)
        return false;

    if (resource->GetNumberOfRows() < 6) {
        ResourceManager::Dispose(resource);
        return false;
    }

    i32 i;
    i32 level;
    i32 row = 0;
    i32 column;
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

type_obscuring_object::type_obscuring_object()
{
    initialize();
}

// Never called.
// Return the mine hidden by the hero at its entrance.
mine* type_obscuring_object::get_obscured_mine() const
{
    if (valid && type == MINE && was_trigger)
        return &gpGame->minePool[extra_info];
    return NULL;
}

town* type_obscuring_object::get_obscured_town() const
{
    if (valid && type == TOWN && was_trigger)
        return gpGame->GetTown(extra_info);
    return NULL;
}

void type_obscuring_object::initialize()
{
    mapX = -1;
    mapY = -1;
    mapZ = -1;
    valid = false;
    type = NOTHING;
    was_trigger = false;
    extra_info = 0;
    obscured_location = type_point(0, 0, 0);
}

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

static bool names_some_cell(type_point point)
{
    return gpGame->worldMap.names_cell(point.x, point.y, point.z);
}

// Remember the underlying map object so it can be restored when the
// hero moves. Only the entrance of a town changes its occupant.
//
// Damaged data can put an object off the map, for example at (-1, -1, -1).
// It stays off the map in the HD edition. In the game it counts as placed,
// and no cell is touched when its cell lies outside the map cells, where
// the original wrote.
void type_obscuring_object::obscure_cell(TAdventureObjectType new_type, i32 id)
{
    if (valid)
        return;
    if (gHDOptions.active && !gpGame->worldMap.contains(get_location()))
        return;

    obscured_location = get_location();
    if (!names_some_cell(obscured_location)) {
        valid = true;
        type = NOTHING;
        was_trigger = false;
        extra_info = 0;
        return;
    }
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

// In the HD edition an object whose saved cell is off the map only leaves
// the map. The game writes the saved cell back wherever its place falls,
// except outside the map cells, where the original wrote too.
void type_obscuring_object::restore_cell()
{
    if (!valid)
        return;
    valid = false;
    if (gHDOptions.active && !obscured_cell_on_map())
        return;

    if (names_some_cell(obscured_location)) {
        NewmapCell* cell = gpGame->get_cell(obscured_location);
        cell->type = type;
        cell->is_trigger = was_trigger;
        cell->extraInfo = extra_info;
    }

    if (type == TOWN && was_trigger) {
        town* occupied = gpGame->GetTown(extra_info);
        occupied->occupyingHero = eHeroNone;
    }
}

bool type_obscuring_object::obscured_cell_on_map() const
{
    return gpGame->worldMap.contains(obscured_location);
}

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
    ClearUnusedBits(obscured_location);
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

void hero::hire(i32 iPlayer, type_point point)
{
    playerData* pPlayer = &gpGame->player[iPlayer];
    i32 recruitSlot;
    for (recruitSlot = 0; ; recruitSlot++) {
        if (pPlayer->recruits[recruitSlot] == id)
            break;
    }

    pPlayer->resources[GOLD] =
        pPlayer->resources[GOLD] - gHeroGoldCost;
    PlaceInMap(iPlayer, point, true);
    gpGame->replace_recruit(iPlayer, recruitSlot);
}

void hero::PlaceInMap(i32 iPlayer, type_point point, bool reset_flags)
{
    gpGame->record_show_hero(this, static_cast<i8>(iPlayer),
                             point, false);
    assignMapPosition(iPlayer, point, reset_flags);
    // The visibility hook belongs to recruitment. HE:P/O assigns the
    // Tyrant's heroes directly and reveals them together after the towns.
    UncoverSurroundings();
    Era::lookAround(this);

    // Retail bug: this sends the player whose turn it is, not the hero's
    // owner. Move an ally's hero out of the garrison while you visit the
    // ally's town, and the other machines show the hero as yours.
    CMCRecruitHero change(id, point, giCurPlayer);
    SendMapChange(&change);
    if (reset_flags)
        Era::Troops::arrive(*this);
}

void hero::assignMapPosition(i32 iPlayer, type_point point, bool reset_flags)
{
    playerData* player = &gpGame->player[iPlayer];
    player->heroes[player->numHeroes] = id;
    ++player->numHeroes;
    gpGame->heroAllocInfo[id] = static_cast<i8>(iPlayer);
    gpGame->m_heroPoolMap[id][iPlayer] = true;

    mapX = point.x;
    mapY = point.y;
    mapZ = point.z;
    playerOwner = static_cast<i8>(iPlayer);
    facing = MAP_DIRECTION_EAST;
    if (reset_flags) {
        flags &= ~HERO_FLAG_IN_BOAT;
        flags &= ~HERO_FLAG_FLED_TO_TAVERN;
    }

    obscure_cell();
}

// Never called.
// This older reader follows member order and skips the map identifier,
// biography and locked slot counts. It ignores read failures.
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
i32 hero::load(TAbstractFile* infile, i32 saveVersion)
{
    if (!type_obscuring_object::load(infile))
        return -1;

    if (saveVersion >= SAVE_FORMAT_FIRST_AB) {
        m_sex = TSex(static_cast<i8>(read_char(infile)));
        m_hasCustomBiography = read_char(infile) != 0;
        m_biography = read_string32(infile);
    }

    playerOwner = read_char(infile);
    patrolRadius = read_char(infile);
    moraleBonus = read_char(infile);
    luckBonus = read_char(infile);
    backpack_count = read_char(infile);
    disguiseLevel = static_cast<TSkillMastery>(
        static_cast<i8>(read_char(infile)));
    flightLevel = static_cast<TSkillMastery>(
        static_cast<i8>(read_char(infile)));
    waterWalkLevel = static_cast<TSkillMastery>(
        static_cast<i8>(read_char(infile)));
    dWalkSpellsCast = read_char(infile);
    identifyLevel = static_cast<TSkillMastery>(
        static_cast<i8>(read_char(infile)));
    id = static_cast<THeroID>(read_uchar(infile));
    hero_class = static_cast<THeroClass>(
        static_cast<i8>(read_char(infile)));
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
i32 hero::save(TAbstractFile* outfile)
{
    if (!type_obscuring_object::save(outfile))
        return -1;

    write_char(outfile, m_sex);
    write_char(outfile, m_hasCustomBiography);

    write_string32(outfile, m_biography.original());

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

    // With HD+ the name's buffer is written as zeros after the name.
    if (DeterministicSaves()) {
        name[sizeof(name) - 1] = 0;
        memset(name + strlen(name), 0, sizeof(name) - strlen(name));
    }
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

void hero::initialize(THeroID index)
{
    i16 i;
    const THeroTraits& traits = akHeroTraits[index];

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
    id = index;
    Era::resetCareer(id);
    portrait = static_cast<u8>(index);
    m_sex = traits.m_sex;
    TownSpecialGrantedMask.reset();
    playerOwner = NO_PLAYER;
    facing = MAP_DIRECTION_EAST;

    CharacterSet::copy(name, akHeroTraits[index].m_name, sizeof(name) - 1);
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

    // Two statements fix the order of the draws and round the product to float
    // before the second one, as the original does.
    float lowered = akHeroClassTraits[hero_class].m_aggression * Random(75, 100);
    aggression = lowered / Random(100, 125);

    equipped[eArtifactSlotWarMachine4].type = eArtifactCatapult;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++)
        heroArmy.armies[i] = eCreatureNone;
    targetY = NO_HERO_TARGET;
    targetX = NO_HERO_TARGET;
    targetZ = 0;
    target_distance = 0;
    Level = 1;

    mana = static_cast<i16>(GetMaxMana());

    maxMobility = 0;
    currMobility = 0;
    flightLevel = eMasteryInvalid;
    waterWalkLevel = eMasteryInvalid;
    disguiseLevel = eMasteryInvalid;
    dWalkSpellsCast = 0;
    identifyLevel = eMasteryInvalid;
    m_hasCustomBiography = false;
    m_biography = MapText();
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
void hero::initialize(const HeroExtra* setup)
{
    i32 i;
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
        CharacterSet::copy(name, setup->Name, sizeof(name) - 1);
        name[sizeof(name) - 1] = 0;
    }
    if (setup->bCustomPortraitNumber)
        portrait = setup->PortraitNumber;

    if (setup->m_customPrimarySkills) {
        for (i32 skill = 0; skill < kNumPrimarySkills; skill++)
            SetPrimarySkill(skill, setup->m_primarySkills[skill]);
    }

    if (setup->bCustomSecondarySkills) {
        std::fill_n(SSLevel, sizeof(SSLevel), 0);
        std::fill_n(SSOrder, sizeof(SSOrder), 0);
        numSSs = 0;
        for (i = 0; i < setup->NumSecondarySkills; i++)
            GiveSS(setup->secondarySkill[i], setup->secondarySkillLevel[i]);
    }

    // A custom army can name a random creature of a level, coded as
    // -2 - (2 * level + upgraded). The hero gets that creature of the home
    // town of its class, as in the HD edition. The original kept the
    // negative id, which indexed the creature tables out of range.
    if (setup->bCustomArmies) {
        const i32 firstRandomCreature = -2;
        const i32 creaturesPerLevel = 2;
        const i32 classesPerTown = 2;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            heroArmy.numTroops[i] = setup->numTroops[i];
            if (heroArmy.numTroops[i] > 0)
                heroArmy.armies[i] = setup->armies[i];
            else
                heroArmy.armies[i] = eCreatureNone;
            if (heroArmy.armies[i] < eCreatureNone) {
                const i32 code = firstRandomCreature - heroArmy.armies[i];
                const i32 level = code / creaturesPerLevel;
                const i32 upgraded = code % creaturesPerLevel;
                if (level < kNumCreatureTypesPerTown && u32(hero_class) < kNumHeroClasses) {
                    heroArmy.armies[i] = gDwellingType[hero_class / classesPerTown]
                        [upgraded * kNumCreatureTypesPerTown + level];
                } else {
                    heroArmy.armies[i] = eCreatureNone;
                    heroArmy.numTroops[i] = 0;
                }
            }
        }
    }

    if (setup->m_customSpells) {
        std::fill_n(in_spellbook, sizeof(in_spellbook), false);
        std::fill_n(available_spells, sizeof(available_spells), false);
        for (i32 spell = 0; spell < kNumSpells; spell++) {
            if (setup->m_spells[spell])
                AddSpell(spell);
        }
    }

    if (setup->bCustomArtifacts) {
        i32 slot;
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
        // The map replaces the random starting experience.
        if (experience > 0)
            Era::gained(*this, -experience);
        experience = 0;
        i32 amount = setup->Experience;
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

    mana = static_cast<i16>(GetMaxMana());
    maxMobility = currMobility = GetMobility();
}

// Gem appears as a sorceress in her campaign.
const char* hero::get_class_name() const
{
    const char* alternate = Era::className(this);
    if (alternate)
        return alternate;
    if (id == eHeroGem && gbInCampaign &&
        gpGame->sCampaign.getCurrentCampaign() == CAMPAIGN_GEM)
        return (*GameText)[GENERAL_TEXT_SORCERESS_CLASS_NAME];
    return akHeroClassTraits[hero_class].m_name;
}

bool hero::has_default_name() const
{
    const language::TTable table = { "hotraits.txt", 0 };
    const i32 row = id + kFirstHeroTraitsRow;
    return id >= 0 && id < kNumHeroes
        && language::RowOf(name, table, row, row, kMaxHeroNameLength) >= 0;
}

const char* hero::get_name() const
{
    return language::HeroName(name, id, language::RunningMap());
}

// A custom biography takes precedence. Built-in campaigns recognize
// General Kendal by portrait. A renamed hero displays the new name.
const char* hero::get_biography() const
{
    if (m_hasCustomBiography)
        return m_biography.shown(MAP_TEXT_BIOGRAPHY);

    if (gbInCampaign) {
        i32 campaign = gpGame->sCampaign.getCurrentCampaign();
        if (campaign != CAMPAIGN_CUSTOM &&
            gpHVHero->portrait == GENERAL_KENDAL_PORTRAIT)
            return gHeroBio[GENERAL_KENDAL_PORTRAIT];
    }

    if (has_default_name())
        return Era::biography(id, gHeroBio[id]);
    return get_name();
}

bool hero::belongs_to_human() const
{
    if (playerOwner < 0)
        return false;
    return gpGame->IsHuman(playerOwner) != 0;
}

// Retail bug: countWarMachines skips every equipped slot when true.
// The Thieves' Guild and the altar's All Artifacts button therefore
// count only the contents of the backpack.
i32 hero::get_equipped_artifacts(bool countWarMachines) const
{
    i32 count = 0;
    for (i32 slot = 0; slot < kNumArtifactSlots; slot++) {
        i32 artifactId = equipped[slot].type;
        if (artifactId != eArtifactNone && artifactId != eArtifactSpellbook
            && !countWarMachines && artifactId != eArtifactCatapult
            && artifactId != eArtifactBallista && artifactId != eArtifactAmmoCart
            && artifactId != eArtifactFirstAidTent)
            count++;
    }
    return count;
}

i32 hero::get_number_in_backpack(bool countWarMachines) const
{
    i32 slot;
    i32 count = 0;
    if (countWarMachines)
        return backpack_count;
    for (slot = 0; slot < HERO_BACKPACK_CAPACITY; slot++) {
        i32 artifactId = backpack[slot].type;
        if (artifactId == eArtifactNone)
            continue;
        if (artifactId != eArtifactCatapult && artifactId != eArtifactBallista
            && artifactId != eArtifactAmmoCart && artifactId != eArtifactFirstAidTent)
            count++;
    }
    return count;
}

// Redundant.
// The east/west arm, identical to the default.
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

// Redundant.
// The east/west arm, identical to the default.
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

bool hero::HasArtifact(TArtifact whichArtifact) const
{
    for (i32 slot = 0; slot < kNumArtifactSlots; slot++) {
        if (equipped[slot].type == whichArtifact)
            return true;
    }
    for (i32 backpackSlot = 0; backpackSlot < HERO_BACKPACK_CAPACITY; backpackSlot++) {
        if (backpack[backpackSlot].type == whichArtifact)
            return true;
    }
    return false;
}

// A combination grants the effects of each of its components.
bool hero::IsWieldingArtifact(TArtifact whichArtifact) const
{
    if (whichArtifact == eArtifactSpellbook) {
        return equipped[eArtifactSlotSpellbook].type == whichArtifact;
    } else {
        for (i32 slot = 0; slot < kNumArtifactSlots; slot++) {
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
void hero::DestroySiegeWeaponArtifact(TCreatureType creature_type)
{
    i32 artifact;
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
    for (i32 slot = 0; slot < kNumArtifactSlots; slot++) {
        if (equipped[slot].type == artifact) {
            remove_artifact(TArtifactSlot(slot));
            return;
        }
    }
}

void hero::UseSpell(i32 cost)
{
    mana = max(mana - cost, 0);
    if (gpAdvManager->status == baseManager::STATUS_ACTIVE &&
        gpCurPlayer->IsLocalHuman())
        gpAdvManager->advWindow->UpdateHeroLocator(CURRENT_HERO_LOCATOR);
}

void hero::AddSpell(i32 whichSpell)
{
    SetSpellAccess(SpellID(whichSpell), true, true);
}

void hero::ForgetSpell(SpellID spell)
{
    in_spellbook[spell]=false;
    update_spell_list();
}

void hero::SetSpellAccess(SpellID spell, bool learned, bool available)
{
    in_spellbook[spell] = learned;
    available_spells[spell] = learned || available;
}

std::bitset<kNumSpells> mark_spells(TSpellSchool school)
{
    std::bitset<kNumSpells> granted;
    for (i32 spell = 0; spell < kNumSpells; spell++) {
        if ((akSpellTraits[spell].m_school & school) != 0)
            granted[spell] = true;
    }
    return granted;
}

// Only Titan's Thunder grants its own bolt, even if a tome or the
// Spellbinder's Hat would otherwise include it.
std::bitset<kNumSpells> markArtifactSpells(i32 artifactId)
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
        for (i32 spell = 0; spell < kNumSpells; spell++) {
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
    i32 granted = Era::artifactSpell(artifactId);
    if (granted >= 0)
        result[granted] = true;
    return result;
}

void hero::update_spell_list()
{
    std::copy(in_spellbook, in_spellbook + kNumSpells, available_spells);

    for (i32 slot = 0; slot < kNumArtifactSlots; ++slot) {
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
            i32 comboType = akArtifactTraits[current.type].m_comboType;
            if (comboType != NO_ARTIFACT_COMBINATION) {
                const std::bitset<kNumArtifactTypes>& components =
                    g_combinationArtifacts[comboType].m_components;
                for (i32 component = 0; component < kNumArtifactTypes; component++) {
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

void THeroScreenWindow::HeroMessageUpdate(char* cText)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = STATUS_BAR_ID;
    msg.extra = reinterpret_cast<intptr_t>(cText);
    BroadcastMessage(msg);
    DrawWindow(true, STATUS_BAR_BORDER_ID, STATUS_BAR_ID);
}

void hero::HeroScreenUpdate()
{
    // Never read.
    // The status changes below use the overload taking separate arguments.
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
void hero::UpdateArmies()
{
    i32 slot;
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

            Era::countText(gText, heroArmy.numTroops[slot]);
            Era::showCount(*heroWin, slot + THeroScreenWindow::ARMY_COUNT_FIRST_ID, heroArmy, slot, gText);
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = slot + THeroScreenWindow::ARMY_COUNT_FIRST_ID;
            msg.extra = reinterpret_cast<intptr_t>(gText);
            heroWin->BroadcastMessage(msg);
            msg.codeX = widget::WIDGET_SET_STATUS;
            msg.extra = widget::WIDGET_DRAWN;
            heroWin->BroadcastMessage(msg);

            i32 widgetId = slot + THeroScreenWindow::ARMY_SLOT_0_ID;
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

i32 hero::ScreenDialogY()
{
    return gScreen.highResolutionLayout ? DIALOG_CENTER : HERO_SCREEN_DIALOG_Y;
}

void hero::ViewStat(i32 whichStat, i32 isQuickView)
{
    NormalDialog(gStatDesc[whichStat],
                 isQuickView ? NORMAL_DIALOG_POPUP
                             : NORMAL_DIALOG_DEFAULT,
                 DIALOG_CENTER, ScreenDialogY(),
                 whichStat + RES_PRIMARY_SKILL_ATTACK,
                 static_cast<u16>(GetPrimarySkill(whichStat))
                     | PRIMARY_STAT_RESOURCE_QUANTITY);
}

void hero::ViewArtifact(const type_artifact& artifact, i32 isQuickView)
{
    if (artifact.type == eArtifactSpellScroll)
        NormalDialog(artifact.get_description(this).c_str(),
                     isQuickView ? NORMAL_DIALOG_POPUP
                                 : NORMAL_DIALOG_DEFAULT,
                     DIALOG_CENTER, ScreenDialogY(), RES_SPELL, artifact.spell);
    else
        NormalDialog(artifact.get_description(this).c_str(),
                     isQuickView ? NORMAL_DIALOG_POPUP
                                 : NORMAL_DIALOG_DEFAULT,
                     DIALOG_CENTER, ScreenDialogY());
}

// WoG 33 tells living scrolls from the others. The hero screen and the hero
// meeting ask here, the altar does not.
void hero::inspectArtifact(const type_artifact& artifact, i32 isQuickView, bool ownScreen)
{
    const char* hint = isQuickView && artifact.type == eArtifactSpellScroll
        ? Era::scrollHint(artifact.spell) : NULL;
    if (hint)
        NormalDialog(hint, NORMAL_DIALOG_POPUP, DIALOG_CENTER, DIALOG_CENTER, RES_SPELL, artifact.spell);
    else {
        std::string text;
        if (isQuickView && ownScreen && artifact.type != eArtifactSpellScroll) {
            text = artifact.get_description(this);
            if (!Era::artifactPopup(*this, artifact.type, text))
                text.erase();
        }
        if (text.size())
            NormalDialog(text.c_str(), NORMAL_DIALOG_POPUP, DIALOG_CENTER, ScreenDialogY());
        else
            ViewArtifact(artifact, isQuickView);
    }
}

i32 hero::showDisassembleArtifactDialog(TArtifact artifact)
{
    std::string text =
        type_artifact(artifact)
            .get_description(this);
    text += "\n\n";
    text += (*GameText)[GENERAL_TEXT_COMBINATION_ARTIFACT_DISASSEMBLY_PROMPT];
    NormalDialog(text.c_str(), NORMAL_DIALOG_YESNO, DIALOG_CENTER, ScreenDialogY());
    return gpWindowManager->dialogReturn;
}

// Describe the selected component, but show the assembled artifact's
// name and icon in the question.
i32 hero::showAssembleArtifactDialog(TArtifact artifact)
{
    TArtifact assembled =
        g_combinationArtifacts[akArtifactTraits[artifact].m_targetCombo]
            .m_artifactId;
    std::string text =
        type_artifact(artifact)
            .get_description(this, true);
    text += "\n\n";
    text += format_string((*GameText)[GENERAL_TEXT_COMBINATION_ARTIFACT_ASSEMBLY_PROMPT_FORMAT],
                          akArtifactTraits[assembled].m_name);
    NormalDialog(text.c_str(), NORMAL_DIALOG_YESNO, DIALOG_CENTER, ScreenDialogY(),
                 RES_ARTIFACT, assembled);
    return gpWindowManager->dialogReturn;
}

void hero::Deallocate(bool bGameLoaded, bool remote_move, bool behindScreen)
{
    releaseFromPlayer(playerOwner, bGameLoaded, remote_move, behindScreen);
}

// TrainerX executes HE:O(NO_OWNER) before HE:K. The replay sees an
// ownerless hero, but the old player's list still needs updating.
void hero::disownAndKill()
{
    if (u32(playerOwner) >= kNumPlayers)
        return;
    i32 oldOwner = playerOwner;
    playerOwner = NO_PLAYER;
    releaseFromPlayer(oldOwner, true, false);
}

void hero::releaseBoat()
{
    if (flags & HERO_FLAG_IN_BOAT) {
        boat* currBoat = get_boat();
        if (currBoat)
            currBoat->allocated = false;
        flags &= ~HERO_FLAG_IN_BOAT;
    }
}

// Release the town's garrison before broadcasting a hero's death.
void hero::releaseFromPlayer(i32 oldOwner, bool bGameLoaded, bool remote_move,
                             bool behindScreen)
{
    i32 i;
    i32 townId;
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
        CMCDeadHero change(id, get_location());
        SendMapChange(&change);
        gpGame->record_hide_hero(this, NO_PLAYER, wasTownGarrison);
    }

    // A bandit placed after an invasion may be fighting without an owner
    // (option 725, lines 347-348). He has no roster or tavern to update.
    playerData* player = u32(oldOwner) < kNumPlayers ? &gpGame->player[oldOwner] : NULL;
    // A garrison hero is not on the map, so in the HD edition its death
    // leaves the current hero and its route alone. The game also mobilizes
    // the current player's hero (usually the attacker of the siege, still
    // in the battle's aftermath), moving the view to it, and hides its
    // route. The Game Enhancement Mod leaves the map alone, so that a hero
    // can be dismissed in the town screen (0x4DA23D).
    const bool leaveCurrentHero =
        behindScreen || (gHDOptions.active && wasTownGarrison) || Era::plugins();
    if (bGameLoaded && !leaveCurrentHero)
        gpAdvManager->MobilizeCurrHero();
    if (bGameLoaded && !leaveCurrentHero)
        gpAdvManager->HideRoute(0, 0, 0);

    // Retail bug: the turn replay does not know about the lost boat. Until
    // the hero disappears, it shows the hero standing on the water.
    releaseBoat();
    type_obscuring_object::restore_cell();

    if (!gbSurrenderWin) {
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++)
            heroArmy.Dismiss(i);
    }

    i32 pos = player ? player->FindHero(id) : -1;
    if (pos >= 0) {
        for (i = pos; i < player->numHeroes - 1; i++)
            player->heroes[i] = player->heroes[i + 1];
        player->heroes[player->numHeroes - 1] = eHeroNone;
        player->numHeroes--;
    }
    if (player && player->currHero == id) {
        player->currHero = eHeroNone;
        if (oldOwner == giCurPlayer && gpAdvManager) {
            gpAdvManager->cursorVisible = false;
            gpAdvManager->bCurHeroMobile = false;
        }
    }
    // The map updates its hero list when it is shown again. With HD+ the
    // list, always the local player's, does not scroll back to its top
    // when another player loses a hero.
    if (player && gpAdvManager && gpAdvManager->advWindow) {
        const i32 topOfList = 0;
        if (behindScreen)
            gpAdvManager->advWindow->UpdateHeroLocators(topOfList, false, false);
        else if (!gHDOptions.hdPlus || oldOwner == giCurWatchPlayer)
            gpAdvManager->advWindow->UpdateHeroLocators(topOfList);
    }
    gpGame->heroAllocInfo[id] = HERO_AVAILABILITY_FREE;

    if (player)
        Era::heroLeft(*this, oldOwner, gbRetreatWin || gbSurrenderWin);
    if (player && (gbRetreatWin || gbSurrenderWin)) {
        i32 slot = Random(0, playerData::TAVERN_RECRUIT_COUNT - 1);
        THeroID other = player->recruits[slot];
        if (other != eHeroNone
            && (gpGame->heroPool[other].flags & HERO_FLAG_FLED_TO_TAVERN)) {
            slot = 1 - slot;
            other = player->recruits[slot];
        }
        if (other != eHeroNone
            && gpGame->heroAllocInfo[other] == HERO_AVAILABILITY_RESERVED)
            gpGame->heroAllocInfo[other] = HERO_AVAILABILITY_FREE;
        player->recruits[slot] = id;
        gpGame->heroAllocInfo[id] = HERO_AVAILABILITY_RESERVED;
        flags |= HERO_FLAG_FLED_TO_TAVERN;
    }

    if (gbInCampaign) {
        t_campaign_state* campaign = &gpGame->sCampaign;
        // Dragon's Blood identifies Ordwald by portrait and Playing
        // with Fire identifies Lord Haart by hero ID.
        const i32 ordwaldPortrait = 0x9e;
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
        mana = static_cast<i16>(GetMaxMana());
        maxMobility = currMobility = GetMobility();
    }

    if (!gbSurrenderWin)
        gpGame->SetRandomHeroArmies(id, false, true);
}

i32 hero::GetExperience(i32 iLevel)
{
    i32 i;
    if (iLevel <= 12)
        return gMinExpForLevel[iLevel - 1];
    i32 increment = static_cast<i32>(
        (gMinExpForLevel[11] - gMinExpForLevel[10]) * 1.2);
    i32 total = gMinExpForLevel[11] + increment;
    for (i = 13; i < iLevel; i++) {
        increment *= 1.2;
        if (total>INT_MAX-increment)
            return INT_MAX;
        total += increment;
    }
    return total;
}

i32 hero::GetExperienceIncrement(i32 level)
{
    return GetExperience(level + 1) - GetExperience(level);
}

// Past level twelve, each experience increment grows by a fifth.
// Round down after each step, as in GetExperience.
i32 hero::GetLevel(i32 iExperience)
{
    i32 heroLevel;
    i32 total;
    i32 increment;
    for (heroLevel = 1; heroLevel <= 12; heroLevel++) {
        if (iExperience < gMinExpForLevel[heroLevel - 1])
            return heroLevel - 1;
    }
    increment = static_cast<i32>(
        (gMinExpForLevel[11] - gMinExpForLevel[10]) * 1.2);
    total = gMinExpForLevel[11] + increment;
    heroLevel = 13;
    while (iExperience >= total) {
        increment = static_cast<i32>(increment * 1.2);
        if (total>INT_MAX-increment)
            return heroLevel;
        total += increment;
        heroLevel++;
    }
    return heroLevel - 1;
}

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
    // "game bug fixes extended.dll" (0x4DA8FC): one visit is all a hero gets.
    if ((flags & HERO_FLAG_VISITED_SIRENS) && !Era::plugins())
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

void hero::ApplyBattleLossTemps()
{
    ApplyBattleWinTemps();
}

// The army is not the hero's to put back: it may have fought for a town.
// The flags name the map visits behind the morale and luck bonuses, and
// keep the hero from having them twice.
void hero::UndoBattle(const hero& before)
{
    i32 i;
    for (i = 0; i < kNumArtifactSlots; i++)
        equipped[i] = before.equipped[i];
    for (i = 0; i < kNumArtifactSlotClasses; i++)
        m_lockedSlotCounts[i] = before.m_lockedSlotCounts[i];
    for (i = 0; i < HERO_BACKPACK_CAPACITY; i++)
        backpack[i] = before.backpack[i];
    backpack_count = before.backpack_count;
    for (i = 0; i < kNumSpells; i++) {
        in_spellbook[i] = before.in_spellbook[i];
        available_spells[i] = before.available_spells[i];
    }
    for (i = 0; i < kNumPrimarySkills; i++)
        stats[i] = before.stats[i];
    for (i = 0; i < kNumSecSkills; i++) {
        SSLevel[i] = before.SSLevel[i];
        SSOrder[i] = before.SSOrder[i];
    }
    numSSs = before.numSSs;
    experience = before.experience;
    Level = before.Level;
    mana = before.mana;
    maxMobility = before.maxMobility;
    currMobility = before.currMobility;
    waterWalkLevel = before.waterWalkLevel;
    moraleBonus = before.moraleBonus;
    luckBonus = before.luckBonus;
    flags = before.flags;
}

static TSecondarySkill get_skill_award(const hero* current_hero,
                                TSkillMastery min_level,
                                TSkillMastery max_level,
                                TSecondarySkill excluded, i32 joined, const i8* levels,
                                const i32* offers);

// The campaign uses Solmyr's hero slot for Yog.
static bool isLevelUpCampaignOverride(const hero* currentHero)
{
    if (!gbInCampaign)
        return false;
    if (gpGame->sCampaign.getCurrentCampaign() != CAMPAIGN_YOG)
        return false;
    return currentHero->id == eHeroSolmyr;
}

// An editor can assign extended levels starting at 88. All their XP
// amounts lie on the last ordinary level. Preserve the chosen level until
// the hero falls below that threshold or the editors are disabled.
static i32 levelAfterExperience(const hero& who)
{
    enum { LAST_ORDINARY_LEVEL = Era::HighestLevel + 1, FIRST_EXTENDED_LEVEL = 88 };
    const i32 ordinary = hero::GetLevel(who.experience);
    if (ordinary == LAST_ORDINARY_LEVEL && who.Level >= FIRST_EXTENDED_LEVEL &&
        Era::moduleSetting("development_editor") > 0 && Era::localDevelopment() &&
        who.playerOwner == gpGame->GetLocalPlayerGamePos())
        return who.Level;
    return ordinary;
}

// Seed each level separately. The first magic school offer resets the
// interval before the second skill is selected.
void hero::CheckLevel()
{
    Era::limitExperience(*this);
    Era::learned(*this);
    char cTemp[200];
    i32 new_level = levelAfterExperience(*this);
    if (new_level == Level)
        return;
    i32 i;
    TSecondarySkill iSSSkillChoice[LEVEL_UP_SKILL_CHOICES];
    const i32 old_level = Level;
    Era::LevelBatch batch(this, new_level - Level);
    while (Level < new_level) {
        Level++;
        SRand(iLevelSeed * 156823 + static_cast<u32>(Level) * 214013
              + 154079);

        i32 roll = SRandom(1, 100);
        i32 stat = 0;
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

        // Enter the level before checking career eligibility. Learning,
        // new spells and joined skills can affect the offers for this level.
        Era::LevelPlan plan(this, stat, isLevelUpCampaignOverride(this) ? g_campaignDisabledSkills : NULL);
        Era::levelGained(*this, plan);
        if (!plan.current(this))
            return;
        const bool given = Era::levelOffered(*this, plan);
        if (!plan.current(this))
            return;
        if (given) {
            Era::levelSettled(*this, plan, new_level - Level);
            if (!plan.current(this))
                return;
            continue;
        }
        const i32 joined = plan.joined;
        char note[sizeof(plan.note) + sizeof(plan.words)];
        plan.lines(note);
        // The dialogs of the scripts use the same buffer.
        sprintf(gText,
                (*GameText)[GENERAL_TEXT_LEVEL_UP_TITLE_FORMAT],
                get_name());
        // A banked point has no primary icon until the player spends it.
        const i32 gained = plan.primary < 0 ? NO_SKILL_CHOICE : plan.primary;
        if (gained != NO_SKILL_CHOICE) {
            AdjustPrimarySkill(gained, 1);
            sprintf(cTemp, "\n%s +1", gStatNames[gained]);
            strcat(gText, cTemp);
        }

        const i8* offerLevels = plan.levels;
        const i32* offers = plan.offers;
        iSSSkillChoice[0] = get_skill_award(this, eMasteryBasic, eMasteryExpert,
                                    eSecSkillNone, joined, offerLevels, offers);
        if (iSSSkillChoice[0] == eSecSkillNone)
            iSSSkillChoice[0] = get_skill_award(this, eMasteryNone,
                                        eMasteryExpert, eSecSkillNone, joined, offerLevels, offers);
        if (iSSSkillChoice[0] == eSecSkillSchoolOfFireMagic ||
            iSSSkillChoice[0] == eSecSkillSchoolOfAirMagic ||
            iSSSkillChoice[0] == eSecSkillSchoolOfWaterMagic ||
            iSSSkillChoice[0] == eSecSkillSchoolOfEarthMagic)
            last_magic_school_level = Level;

        iSSSkillChoice[1] = get_skill_award(this, eMasteryNone, eMasteryBasic,
                                    iSSSkillChoice[0], joined, offerLevels, offers);
        if (iSSSkillChoice[1] == eSecSkillNone)
            iSSSkillChoice[1] = get_skill_award(this, eMasteryNone,
                                        eMasteryExpert, iSSSkillChoice[0], joined, offerLevels, offers);

        for (i = 0; i < LEVEL_UP_SKILL_CHOICES; i++) {
            if (iSSSkillChoice[i] == eSecSkillWisdom)
                lastWisdom = static_cast<u8>(Level);
            if (iSSSkillChoice[i] == eSecSkillSchoolOfFireMagic ||
                iSSSkillChoice[i] == eSecSkillSchoolOfAirMagic ||
                iSSSkillChoice[i] == eSecSkillSchoolOfWaterMagic ||
                iSSSkillChoice[i] == eSecSkillSchoolOfEarthMagic)
                last_magic_school_level = Level;
        }

        const int offered[2] = { iSSSkillChoice[0], iSSSkillChoice[1] };
        if (Era::rankedLevel(this, plan, note, offered)) {
            if (!plan.current(this))
                return;
            Era::levelSettled(*this, plan, new_level - Level);
            if (!plan.current(this))
                return;
            continue;
        }
        if (!gbInNewGameSetup && playerOwner >= 0 &&
            gpGame->IsLocalHuman(playerOwner) && Era::LevelBatch::beginLevel(this)) {
            // Show the next mastery. The current level is already the
            // zero-based frame within the offered skill's group.
            if (iSSSkillChoice[0] == eSecSkillNone) {
                TLevelUpWindow level_up_window(this, gained, note);
                if (gpGame->IsMultiplayer() &&
                    g_turnDuration.IsExpired())
                    giDialogTimeout = DIALOG_TIMEOUT_MS;
                level_up_window.DoModal(false);
            } else if (iSSSkillChoice[1] == eSecSkillNone) {
                TLevelUpWindow level_up_window(
                    this, gained, note,
                    (iSSSkillChoice[0] + 1) * kNumMasteries
                        + SSLevel[iSSSkillChoice[0]]);
                if (gpGame->IsMultiplayer() &&
                    g_turnDuration.IsExpired())
                    giDialogTimeout = DIALOG_TIMEOUT_MS;
                level_up_window.DoModal(false);
                if (!plan.unchanged(this))
                    return;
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
                        this, gained, note,
                        (iSSSkillChoice[0] + 1) * kNumMasteries
                            + SSLevel[iSSSkillChoice[0]],
                        (iSSSkillChoice[1] + 1) * kNumMasteries
                            + SSLevel[iSSSkillChoice[1]]);
                    if (gpGame->IsMultiplayer() &&
                        g_turnDuration.IsExpired())
                        giDialogTimeout = DIALOG_TIMEOUT_MS;
                    level_up_window.DoModal(false);
                }
                if (!plan.unchanged(this))
                    return;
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
        if (!plan.current(this))
            return;
        for (i = 0; i < LEVEL_UP_SKILL_CHOICES; ++i) {
            const i32 skill = iSSSkillChoice[i];
            if (skill >= 0 && SSLevel[skill] > plan.ranks[skill]) {
                plan.learned = skill;
                break;
            }
        }
        Era::levelSettled(*this, plan, new_level - Level);
        if (!plan.current(this))
            return;
    }
    Level = new_level;
    if (Level > old_level) {
        Era::lookAround(this);
    }
}

// Offer Wisdom or a school of magic when due. For the general draw,
// an existing skill can still improve even if the scenario forbids
// learning it. Elementalists use the longer gaps between offers, just
// like the Might classes.
static TSecondarySkill get_skill_award(const hero* current_hero,
                                      TSkillMastery min_level, TSkillMastery max_level,
                                      TSecondarySkill excluded, i32 joined,
                                      const i8* levels, const i32* offers)
{
    // A script's own offer. Without a skill on the left both places take the first.
    const i32 set = offers[excluded == eSecSkillNone ? 0 : 1];
    if (set != Era::LevelPlan::GameOffer)
        return TSecondarySkill(set);
    static TSecondarySkill schools[kNumSpellSchools] = {
        eSecSkillSchoolOfFireMagic, eSecSkillSchoolOfAirMagic,
        eSecSkillSchoolOfWaterMagic, eSecSkillSchoolOfEarthMagic
    };
    i32 skill;
    i32 total;
    const THeroClassTraits& classTraits =
        akHeroClassTraits[current_hero->hero_class];
    const bool* skillDisabled = gpGame->m_ssDisabled;
    if (isLevelUpCampaignOverride(current_hero))
        skillDisabled = g_campaignDisabledSkills;

    if (current_hero->numSSs >= Era::maxSkills())
        min_level = eMasteryBasic;
    if (min_level >= max_level)
        return eSecSkillNone;

    i32 wisdomGap = 3;
    i32 levels_between_schools = 3;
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
        const i32 wisdom = levels[eSecSkillWisdom];
        if (wisdom < max_level && wisdom >= min_level
            && excluded != eSecSkillWisdom && !skillDisabled[eSecSkillWisdom])
            return eSecSkillWisdom;
    }
    i32 i;
    i32 chance;
    if (current_hero->last_magic_school_level + levels_between_schools <=
            current_hero->Level &&
        excluded != eSecSkillSchoolOfFireMagic &&
        excluded != eSecSkillSchoolOfAirMagic &&
        excluded != eSecSkillSchoolOfWaterMagic &&
        excluded != eSecSkillSchoolOfEarthMagic) {
        total = 0;
        for (i = 0; i < kNumSpellSchools; i++) {
            skill = schools[i];
            if (levels[skill] >= max_level ||
                levels[skill] < min_level ||
                skillDisabled[skill])
                continue;
            if (levels[skill] > eMasteryNone)
                total++;
            else
                total += classTraits.m_gainSecondarySkillChance[skill];
        }
        if (total > 0) {
            total = Random(1, total);
            for (i = 0; i < kNumSpellSchools; i++) {
                skill = schools[i];
                if (levels[skill] >= max_level ||
                    levels[skill] < min_level ||
                    skillDisabled[skill])
                    continue;
                if (levels[skill] > eMasteryNone)
                    total--;
                else
                    total -= classTraits.m_gainSecondarySkillChance[skill];
                if (total <= 0)
                    return TSecondarySkill(skill);
            }
        }
    }

    // Joined skills are one possible award. Use the best permitted proficiency
    // weight for this class, independently of the displayed icon.
    i32 joinedChance = 0;
    if (joined)
        for (i = 0; i < kNumSecSkills; ++i)
            if (Era::joinedSkill(i) && !skillDisabled[i] &&
                classTraits.m_gainSecondarySkillChance[i] > joinedChance)
                joinedChance = classTraits.m_gainSecondarySkillChance[i];
    total = 0;
    for (skill = 0; skill < kNumSecSkills; skill++) {
        if (levels[skill] >= max_level ||
            levels[skill] < min_level)
            continue;
        if (skill == excluded || (joined && skill != joined && Era::joinedSkill(skill)))
            continue;
        chance = joined && skill == joined ? joinedChance : !skillDisabled[skill]
            ? classTraits.m_gainSecondarySkillChance[skill] : 0;
        if (chance == 0 && levels[skill] > eMasteryNone)
            chance = 1;
        total += chance;
    }
    if (total == 0)
        return eSecSkillNone;

    total = Random(1, total);
    for (skill = 0; skill < kNumSecSkills; skill++) {
        if (levels[skill] >= max_level ||
            levels[skill] < min_level)
            continue;
        if (skill == excluded || (joined && skill != joined && Era::joinedSkill(skill)))
            continue;
        chance = joined && skill == joined ? joinedChance : !skillDisabled[skill]
            ? classTraits.m_gainSecondarySkillChance[skill] : 0;
        if (chance == 0 && levels[skill] > eMasteryNone)
            chance = 1;
        total -= chance;
        if (total <= 0)
            return TSecondarySkill(skill);
    }
    return eSecSkillNone;
}

void update_artifact_slot(i32 id, const type_artifact& artifact)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = id;
    if (artifact.type == eArtifactNone) {
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
    } else {
        SetArtifactIcon(*heroWin, id, artifact);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
    }
    heroWin->BroadcastMessage(msg);
}

void THeroScreenWindow::update_slot(TArtifactSlot slot)
{
    type_artifact artifact = gpHVHero->get_artifact(slot);
    if (artifact.type == eArtifactNone) {
        i32 slotType = akArtifactSlotTraits[slot].m_type;
        u32 remaining = Era::reservedSlots(gpHVHero, slotType);
        if (remaining > 0) {
            const std::bitset<kNumArtifactSlots>& slots =
                aArtifactSlotMasks[slotType];
            i32 i = ARTIFACT_SLOT_COUNT;
            for (;;) {
                --i;
                if (!slots[i])
                    continue;
                if (i == slot) {
                    artifact.type = TArtifact(ARTIFACT_LOCKED_FRAME);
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

void THeroScreenWindow::update_all_slots()
{
    for (i32 slot = ARTIFACT_SLOT_FIRST;
         slot < ARTIFACT_SLOT_COUNT; slot++)
        update_slot(TArtifactSlot(slot));
    Era::labelMachines(heroWin, 0, gpHVHero);
}

void UpdateBackpackItem(i32 i)
{
    update_artifact_slot(i + THeroScreenWindow::BACKPACK_SLOT_0_ID,
                         gpHVHero->get_backpack(i));
}

void UpdateBackpack()
{
    i32 i;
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

    // A command can use both arrows even with no items to scroll. They
    // start active. Setting that flag again on a dimmed button paints it
    // on the map before the window saves its background.
    if (Era::backpackArrows())
        return;
    msg.codeX = gpHVHero->get_last_backpack_index() + 1
                    > THeroScreenWindow::VISIBLE_BACKPACK_SLOTS
        ? widget::WIDGET_SET_STATUS : widget::WIDGET_CLEAR_STATUS;
    msg.extra = widget::WIDGET_ACTIVE;
    msg.codeY = THeroScreenWindow::BACKPACK_SCROLL_LEFT_ID;
    heroWin->BroadcastMessage(msg);
    msg.codeY = THeroScreenWindow::BACKPACK_SCROLL_RIGHT_ID;
    heroWin->BroadcastMessage(msg);
}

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

std::string type_artifact::get_description() const
{
    return get_description(NULL);
}

// Scroll descriptions use brackets to mark where the spell name goes.
std::string type_artifact::get_description(const hero* viewer, bool plain) const
{
    if (type != eArtifactSpellScroll)
        return Era::artifactDetails(type,akArtifactTraits[type].m_description,viewer,plain);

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

void THeroScreenWindow::UpdateHeroScreenStatusBar(message& msg)
{
    i32 slot;
    i32 skillIndex;
    i32 skillPart;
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
                gpHVHero->get_name(), gpHVHero->get_class_name());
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
        if (Era::servicesOffered(gpHVHero))
            strcat(gText, "  (Click the icon for training)");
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
        i32 artifactSlot = msg.codeY - ARTIFACT_SLOT_0_ID;
        gpHVHero->get_artifact(TArtifactSlot(artifactSlot))
            .get_rollover_text(gText);
        break;
    }

    case BACKPACK_SLOT_0_ID: case BACKPACK_SLOT_1_ID:
    case BACKPACK_SLOT_2_ID: case BACKPACK_SLOT_3_ID:
    case BACKPACK_SLOT_4_ID: {
        i32 backpackSlot = msg.codeY - BACKPACK_SLOT_0_ID;
        gpHVHero->get_backpack(backpackSlot).get_rollover_text(gText);
        break;
    }

    case DISMISS_ID:
        sprintf(gText, cHeroScreen[HERO_TEXT_DISMISS_FORMAT],
                gpHVHero->get_name(), gpHVHero->get_class_name());
        break;

    case EXIT_ID:
        strcpy(gText, cHeroScreen[HERO_TEXT_EXIT]);
        break;

    case BACKPACK_BUTTON_ID:
        strcpy(gText, HDText("OpenBackpack", "Open Backpack"));
        break;

    default:
        if (Era::findSkillItem(msg.codeY, skillIndex, skillPart)
            && m_visibleSkills[skillIndex].current(gpHVHero)) {
            const Era::SkillCard& card = m_visibleSkills[skillIndex];
            sprintf(gText, cHeroScreen[HERO_TEXT_SECONDARY_SKILL_FORMAT],
                    card.rankText(), card.name());
            break;
        }
        strcpy(gText, Era::addedHint(msg.codeY).c_str());
        break;
    }

    Era::itemHint(Era::HeroScreen, msg.codeY, gpHVHero, gText, sizeof(gText));
    HeroMessageUpdate(gText);
}

// Right-click inspects the equipped item. Left-click picks it up,
// swaps it or opens the spellbook.
static void handle_artifact_click(i32 code, u8 right_mouse)
{
    i32 slot = code - THeroScreenWindow::ARTIFACT_SLOT_0_ID;
    type_artifact old_artifact = gpHVHero->get_artifact(TArtifactSlot(slot));

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type != eArtifactNone) {
            if (right_mouse) {
                if ((gpGame->iGameType >= GAME_TYPE_SOD || Era::expandedEquipment())) {
                    i32 comboType =
                        akArtifactTraits[old_artifact.type].m_comboType;
                    i32 targetCombo =
                        akArtifactTraits[old_artifact.type].m_targetCombo;
                    if (comboType != NO_ARTIFACT_COMBINATION) {
                        if (Era::singleSlot())
                            gpHVHero->ViewArtifact(old_artifact, right_mouse);
                        else if (gpHVHero->showDisassembleArtifactDialog(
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
                        gpHVHero->inspectArtifact(old_artifact, right_mouse, true);
                    }
                } else {
                    gpHVHero->inspectArtifact(old_artifact, right_mouse, true);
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
                SetArtifactPointer(holding_artifact);
            }
        }
    } else if (!right_mouse && gpHVHero->canReplaceArtifactInSlot(
                holding_artifact.type, slot)) {
        if (old_artifact.type == eArtifactNone) {
            gpHVHero->equip_artifact(
                holding_artifact, TArtifactSlot(slot));
            if ((gpGame->iGameType >= GAME_TYPE_SOD || Era::expandedEquipment()))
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
            if ((gpGame->iGameType >= GAME_TYPE_SOD || Era::expandedEquipment()))
                gpHVHero->offerCombinationArtifactAssembly(slot);
            gpHVHero->UpdateStats();
            holding_artifact = old_artifact;
            heroWin->update_all_slots();
            heroWin->DrawWindow(true);
            SetArtifactPointer(holding_artifact);
        }
    }
}

i32 hero::get_last_backpack_index() const
{
    for (i32 slot = HERO_BACKPACK_CAPACITY; slot--; ) {
        if (backpack[slot].type != eArtifactNone)
            return slot;
    }
    return -1;
}

// The WoG artifact picker moves the next item to the first gap on
// each pass. Even empty slots can still have a scroll's spell in them.
void hero::compactBackpack(bool clearEmptySpells)
{
    for (i32 first = 0; first < HERO_BACKPACK_CAPACITY - 1; ++first)
        for (i32 slot = HERO_BACKPACK_CAPACITY - 1; slot > first; --slot)
            if (backpack[slot - 1].type == eArtifactNone)
                std::swap(backpack[slot - 1], backpack[slot]);
    // artefact merchant fix.dll 0x1000110D clears the unused spell
    // fields to zero. The WoG artifact picker leaves them as they are.
    if (clearEmptySpells)
        for (i32 i = HERO_BACKPACK_CAPACITY - 1; i >= 0 && backpack[i].type == eArtifactNone; --i)
            backpack[i].spell = SpellID(0);
}

// The hero screen shows backpack entries 0 to 4, and its arrows call
// these. Scrolling rotates entries 0 through the last filled one by a
// single place; empty entries in between move too.
//
//     backpack        A  B  C  D  E  F  .  .     last filled = 5
//     rotate left     F  A  B  C  D  E  .  .
//     rotate right    B  C  D  E  F  A  .  .
void hero::rotate_backpack_left()
{
    i32 last = get_last_backpack_index();
    if (last < 0)
        return;
    type_artifact temp = backpack[last];
    while (last > 0) {
        backpack[last] = backpack[last - 1];
        last--;
    }
    backpack[0] = temp;
}

void hero::rotate_backpack_right()
{
    i32 last = get_last_backpack_index();
    if (last <= 0)
        return;
    type_artifact temp = backpack[0];
    for (i32 slot = 0; slot < last; slot++)
        backpack[slot] = backpack[slot + 1];
    backpack[last] = temp;
}

// The pieces must be equipped. Backpack items do not count.
bool hero::hasCombinationArtifactComponents(i32 combination)
{
    std::bitset<kNumArtifactTypes> missingComponents =
        g_combinationArtifacts[combination].m_components;
    for (i32 slot = 0; slot < kNumArtifactSlots; slot++) {
        if (equipped[slot].type != eArtifactNone)
            missingComponents[equipped[slot].type] = false;
    }
    return missingComponents.none();
}

bool hero::assembleCombinationArtifact(i32 combination, i32 slot)
{
    std::bitset<kNumArtifactTypes> components =
        g_combinationArtifacts[combination].m_components;
    if (slot != -1) {
        components[equipped[slot].type] = false;
        remove_artifact(TArtifactSlot(slot));
    }

    i32 i = kNumArtifactSlots;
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

void hero::disassembleCombinationArtifact(i32 slot)
{
    i32 combination =
        akArtifactTraits[equipped[slot].type].m_comboType;
    // The components no longer have places kept for them, so the original
    // lets nobody take such an artifact apart.
    if (Era::singleSlot())
        return;
    remove_artifact(TArtifactSlot(slot));

    const std::bitset<kNumArtifactTypes>& components =
        g_combinationArtifacts[combination].m_components;
    for (i32 artifactId = 0; artifactId < kNumArtifactTypes; artifactId++) {
        if (components[artifactId]) {
            type_artifact artifact(static_cast<TArtifact>(artifactId));
            equip_artifact(artifact, eArtifactSlotAny);
        }
    }
}

// Offer a given combination only once per player.
void hero::offerCombinationArtifactAssembly(i32 slot)
{
    playerData& player = gpGame->player[playerOwner];
    i32 combo = akArtifactTraits[equipped[slot].type].m_comboType;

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
std::string hero::get_morale_description() const
{
    i32 tracked_bonus = 0;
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
        i32 rank = Era::skillRank(this, eSecSkillLeadership);
        if (rank > eMasteryExpert)
            result += format_string("\n%s %s +%d", Era::rankName(rank), akSSkillTraits[eSecSkillLeadership].m_name, rank);
        else
            result += cMoraleInfo[22];
        tracked_bonus += rank;
    }

    if (playerOwner >= 0) {
        playerData& player = gpGame->player[playerOwner];
        town* ownedTown;
        for (i32 i = 0; i < player.numTowns; i++) {
            ownedTown = gpGame->GetTown(player.towns[i]);
            if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true)
                && ownedTown->townType == eTownCastle) {
                result += format_string(
                    "\x0A%s +2",
                    GetBuildingName(eTownCastle, HOLY_GRAIL_ID));
                tracked_bonus += 2;
                break;
            }
        }
    }

    i32 effectiveMorale = this->GetMorale(NULL, false, false);
    if (effectiveMorale - tracked_bonus < 0)
        result += format_string(cMoraleInfo[24], abs(effectiveMorale - tracked_bonus));
    else if (effectiveMorale - tracked_bonus > 0)
        result += format_string(cMoraleInfo[25], abs(effectiveMorale - tracked_bonus));

    return result;
}

std::string hero::get_luck_description() const
{
    i32 tracked_bonus = 0;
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
        i32 rank = Era::skillRank(this, eSecSkillLuck);
        if (rank > eMasteryExpert)
            result += format_string("\n%s %s +%d", Era::rankName(rank), akSSkillTraits[eSecSkillLuck].m_name, rank);
        else
            result += cLuckInfo[17];
        tracked_bonus += rank;
    }

    if (playerOwner >= 0) {
        playerData& player = gpGame->player[playerOwner];
        town* ownedTown;
        for (i32 i = 0; i < player.numTowns; i++) {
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

    i32 effectiveLuck = this->GetLuck(NULL, false, false);
    if (effectiveLuck - tracked_bonus < 0)
        result += format_string(cLuckInfo[19], abs(effectiveLuck - tracked_bonus));
    else if (effectiveLuck - tracked_bonus > 0)
        result += format_string(cLuckInfo[20], abs(effectiveLuck - tracked_bonus));

    return result;
}

static void handle_backpack_click(i32 code, u8 right_mouse)
{
    i32 index = code - THeroScreenWindow::BACKPACK_SLOT_0_ID;
    type_artifact old_artifact = gpHVHero->get_backpack(index);

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type == eArtifactNone)
            return;

        if (right_mouse) {
            gpHVHero->inspectArtifact(old_artifact, right_mouse, true);
            return;
        }

        if (gpCurPlayer->IsLocalHuman()) {
            holding_artifact = old_artifact;
            gpHVHero->remove_backpack_artifact(static_cast<i16>(index));
            UpdateBackpack();
            heroWin->update_all_slots();
            heroWin->DrawWindow(true);
            SetArtifactPointer(holding_artifact);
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

i32 THeroScreenWindow::ExitDialog(message& msg)
{
    gpWindowManager->dialogReturn = DIALOG_RETURN_OK;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = widget::WIDGET_END_DIALOG;
    msg.codeX = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

void THeroScreenWindow::Refresh()
{
    giHeroScreenSrcIndex = HERO_SCREEN_NO_ARMY_SLOT;
    update_all_slots();
    UpdateBackpack();
    gpHVHero->UpdateStats();
    gpHVHero->UpdateArmies();
    gpWindowManager->BroadcastMessage(
        MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, SPLIT_ID,
        widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
    DrawWindow(true);
}

// The army shortcuts (armyshortcuts.h) work on the local player's own
// hero in that player's turn. A Shift click that names a second slot
// for the selected stack, empty or of the same creature, stays the
// game's split.
bool THeroScreenWindow::TakesArmyShortcut(i32 slot, i32 qualifier) const
{
    if (!gHDOptions.active || !kHDHeroWindowExtensions || !gpHVHero
        || m_tavernPreview
        || gpHVHero->playerOwner != gpGame->GetLocalPlayerGamePos()
        || gpGame->GetLocalPlayer() != gpCurPlayer)
        return false;
    const armyGroup& army = gpHVHero->heroArmy;
    if (giHeroScreenSrcIndex != HERO_SCREEN_NO_ARMY_SLOT
        && (qualifier & MESSAGE_MODIFIER_SHIFT)
        && slot != giHeroScreenSrcIndex
        && (army.armies[slot] == eCreatureNone
            || army.armies[slot] == army.armies[giHeroScreenSrcIndex]))
        return false;
    return true;
}

// The hero screen opened from the level-up window.
static bool g_heroScreenFromLevelUp = false;

void SetHeroScreenFromLevelUp(bool fromLevelUp)
{
    g_heroScreenFromLevelUp = fromLevelUp;
}

// The HD edition's hero screen: the owner's crest one pixel lower and
// further right, Dismiss moved right to make room for the Open Backpack
// button under the backpack, and the texts beside Quest Log and Dismiss
// hidden.
void THeroScreenWindow::ArrangeHDLayout()
{
    widget* crest = GetWidget(OWNER_CREST_ID);
    if (crest) {
        crest->x = static_cast<i16>(crest->x + 1);
        crest->y = static_cast<i16>(crest->y + 1);
    }
    // A button of the rules may stand where Dismiss would go. Dismiss
    // then stays, and Open Backpack goes between it and Quest Log.
    i32 backpackX = 427;
    widget* dismiss = GetWidget(DISMISS_ID);
    if (dismiss) {
        const i32 dismissX = 538;
        bool taken = false;
        for (const widget* other : Widgets) {
            if (Era::addedButton(other->id)
                && other->x < dismissX + dismiss->width && other->x + other->width > dismissX
                && other->y < dismiss->y + dismiss->height
                && other->y + other->height > dismiss->y)
                taken = true;
        }
        if (taken)
            backpackX = 384;
        else
            dismiss->x = dismissX;
    }
    for (i32 id = QUEST_LOG_LABEL_ID; id <= DISMISS_LABEL_ID; ++id) {
        widget* label = GetWidget(id);
        if (label)
            label->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    }
    button* openBackpack = new button(backpackX, 430, 0, 0, BACKPACK_BUTTON_ID,
                                      "bckpck.def", button::eButtonNormal,
                                      button::eButtonSelected, false, KEYCODE_NONE);
    openBackpack->FitToImage();
    Widgets.push_back(openBackpack);
    AddWidget(openBackpack, APPEND_PRIORITY);
}

// The backpack window opens over the right part of the screen, with a
// shadow the first time. A place clicked with an artifact in hand takes
// the artifact (closing the window puts it at the first free place);
// Alt puts the clicked item on the doll and keeps the window open; a
// plain click takes the item in hand. Out of the owner's turn the window
// only shows the backpack.
void THeroScreenWindow::OpenBackpackWindow()
{
    bool shadow = true;
    for (;;) {
        const i32 place = ShowBackpackWindow(x + 245, y + 10, *gpHVHero,
                                             shadow, false);
        shadow = false;
        if (gpGame->GetLocalPlayer() != gpCurPlayer)
            break;
        if (place == BACKPACK_WINDOW_CHANGED) {
            Refresh();
            continue;
        }
        if (holding_artifact.type != eArtifactNone) {
            if (gpHVHero->add_to_backpack(holding_artifact, place)) {
                holding_artifact.type = eArtifactNone;
                gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                                           mouseManager::DEFAULT_SET);
            }
            break;
        }
        if (place < 0 || gpHVHero->get_backpack(place).type == eArtifactNone)
            break;
        const type_artifact item = gpHVHero->get_backpack(place);
        if (gpInputManager->GetCurrQuals() & MESSAGE_MODIFIER_ALT) {
            if (gpHVHero->can_equip_artifact(item.type, eArtifactSlotAny)
                && gpHVHero->equip_artifact(item, eArtifactSlotAny))
                gpHVHero->remove_backpack_artifact(static_cast<i16>(place));
            Refresh();
            continue;
        }
        holding_artifact = item;
        gpHVHero->remove_backpack_artifact(static_cast<i16>(place));
        SetArtifactPointer(holding_artifact);
        break;
    }
    gpHVHero->compact_backpack();
    Refresh();
}

// The picker opens left of the slot and over its bottom edge.
void THeroScreenWindow::OpenArtifactPicker(i32 slot)
{
    const widget* slotWidget = GetWidget(ARTIFACT_SLOT_0_ID + slot);
    if (!slotWidget)
        return;
    PickArtifactForSlot(x + slotWidget->x - ARTIFACT_PICKER_MARGIN,
                        y + slotWidget->y + slotWidget->height
                            - ARTIFACT_PICKER_MARGIN,
                        *gpHVHero, TArtifactSlot(slot));
    Refresh();
}

bool THeroScreenWindow::OnHDMessage(message& msg)
{
    if (!gHDOptions.active || !kHDHeroWindowExtensions || !gpHVHero
        || m_tavernPreview
        || gpHVHero->playerOwner != gpGame->GetLocalPlayerGamePos())
        return false;
    const bool ownTurn = gpGame->GetLocalPlayer() == gpCurPlayer;
    const bool rightMouse = (msg.qualifier & MESSAGE_MODIFIER_RIGHT) != 0;
    const bool doll = msg.codeY >= ARTIFACT_SLOT_0_ID
        && msg.codeY <= ARTIFACT_SLOT_18_ID;
    const bool backpack = msg.codeY >= BACKPACK_SLOT_0_ID
        && msg.codeY <= BACKPACK_SLOT_4_ID;

    switch (msg.id) {
    case MESSAGE_MOUSE_WHEEL:
        // As the arrows under the backpack: away from the player to the
        // left.
        if (gpHVHero->get_number_in_backpack(true) > VISIBLE_BACKPACK_SLOTS) {
            if (msg.codeX > 0)
                gpHVHero->rotate_backpack_left();
            else
                gpHVHero->rotate_backpack_right();
            UpdateBackpack();
            DrawWindow(true);
        }
        return true;

    case MESSAGE_MOUSE_MOVE:
        // Outside the window the status line is cleared.
        if (msg.mouseX < x || msg.mouseY < y || msg.mouseX >= x + width
            || msg.mouseY >= y + height) {
            HeroMessageUpdate(const_cast<char*>(""));
            gpWindowManager->lastHover = NO_WIDGET_ID;
            return true;
        }
        return false;

    case MESSAGE_MIDDLE_BUTTON_UP: {
        const widget* hit = findWidgetPtr(msg.mouseX, msg.mouseY);
        if (!hit || hit->id < ARTIFACT_SLOT_0_ID || hit->id > ARTIFACT_SLOT_18_ID
            || !ownTurn || g_heroScreenFromLevelUp)
            return false;
        OpenArtifactPicker(hit->id - ARTIFACT_SLOT_0_ID);
        return true;
    }

    case MESSAGE_KEY_UP:
        // The number keys put on a suit (0 the outfit worn before the
        // last one; Left Shift keeps the leftovers on the doll), Ctrl and
        // a number stores one.
        if (ownTurn && msg.codeX >= KEYCODE_1
            && msg.codeX < KEYCODE_1 + hero::ARTIFACT_SUIT_COUNT) {
            const i32 suit = msg.codeX - KEYCODE_1;
            if (KeyHeld(platform::keyControl)) {
                if (suit < hero::UNDO_SUIT)
                    gpHVHero->StoreSuit(suit);
                return false;
            }
            if (gpHVHero->PutOnSuit(suit, KeyHeld(platform::keyLeftShift))) {
                Refresh();
                button::PlayClickSound();
            }
            return true;
        }
        return false;

    case MESSAGE_WIDGET:
        break;

    default:
        return false;
    }

    // From the level-up window a right click only describes the artifact.
    if (g_heroScreenFromLevelUp && rightMouse && (doll || backpack)) {
        const type_artifact item = doll
            ? gpHVHero->get_artifact(TArtifactSlot(msg.codeY - ARTIFACT_SLOT_0_ID))
            : gpHVHero->get_backpack(msg.codeY - BACKPACK_SLOT_0_ID);
        if (item.type != eArtifactNone)
            gpHVHero->inspectArtifact(item, true, true);
        return true;
    }

    switch (msg.codeX) {
    case widget::WIDGET_SELECT:
        if (rightMouse || !ownTurn)
            return false;
        if (doll && (msg.qualifier & MESSAGE_MODIFIER_SHIFT)) {
            OpenArtifactPicker(msg.codeY - ARTIFACT_SLOT_0_ID);
            return true;
        }
        if (!(msg.qualifier & MESSAGE_MODIFIER_ALT)
            || holding_artifact.type != eArtifactNone)
            return false;
        // Alt moves an artifact between the doll and the backpack.
        if (doll && msg.codeY != ARTIFACT_SLOT_0_ID + eArtifactSlotSpellbook) {
            const TArtifactSlot slot = TArtifactSlot(msg.codeY - ARTIFACT_SLOT_0_ID);
            const type_artifact item = gpHVHero->get_artifact(slot);
            if (item.type == eArtifactNone
                || !gpHVHero->add_to_backpack(item, hero::FIRST_BACKPACK_PLACE))
                return false;
            gpHVHero->remove_artifact(slot);
            Refresh();
            return true;
        }
        if (backpack) {
            const i32 place = msg.codeY - BACKPACK_SLOT_0_ID;
            const type_artifact item = gpHVHero->get_backpack(place);
            if (item.type == eArtifactNone
                || !gpHVHero->can_equip_artifact(item.type, eArtifactSlotAny)
                || !gpHVHero->equip_artifact(item, eArtifactSlotAny))
                return false;
            gpHVHero->remove_backpack_artifact(static_cast<i16>(place));
            Refresh();
            return true;
        }
        return false;

    case widget::WIDGET_RIGHT_SELECT:
        if (!backpack || !ownTurn || holding_artifact.type != eArtifactNone)
            return false;
        if (BackpackRightClick(*gpHVHero, msg.codeY - BACKPACK_SLOT_0_ID, true))
            Refresh();
        return true;

    case widget::WIDGET_DESELECT:
        if (rightMouse)
            return false;
        if (msg.codeY == BACKPACK_BUTTON_ID) {
            OpenBackpackWindow();
            return true;
        }
        // Switching tactics formation off is asked first.
        if (msg.codeY == TACTICS_ID
            && (gpHVHero->formation & hero::PlacementFormation)) {
            NormalDialog(HDText("DisableTacticAsk",
                                "Are you sure you want to disable tactics formation "
                                "in battle for this hero?"),
                         NORMAL_DIALOG_YESNO);
            return gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT;
        }
        return false;
    }
    return false;
}

// Script 43 hides the formation buttons through the last hero locator.
void Era::hideEnemyHeroControls(heroWindow& screen)
{
    for (i32 id = THeroScreenWindow::FORMATION_LOOSE_ID; id <= THeroScreenWindow::HERO_LOCATOR_7_ID; ++id) {
        widget* control = screen.GetWidget(id);
        if (control)
            control->hide();
    }
}

// WoG's shared mouse handler still permits the spellbook, backpack arrows
// and specialty label. Tavern previews use their own restrictions below.
bool Era::blockEnemyHeroClick(const message& msg)
{
    if (msg.id != MESSAGE_WIDGET || (msg.codeX != widget::WIDGET_SELECT && msg.codeX != widget::WIDGET_DESELECT))
        return false;
    const i32 id = msg.codeY;
    return id >= 0 && id <= THeroScreenWindow::ACTIVE_HERO_BORDER_ID &&
        id != THeroScreenWindow::ARTIFACT_SLOT_17_ID && id != THeroScreenWindow::BACKPACK_SCROLL_LEFT_ID &&
        id != THeroScreenWindow::BACKPACK_SCROLL_RIGHT_ID && id != THeroScreenWindow::SPECIALTY_LABEL_ID;
}

// Shift changes the available army actions, so both press and release
// force a new hover message. Only a confirmed dismissal exits here.
i32 THeroScreenWindow::WindowHandler(message& msg)
{
    if (s_viewOnly && Era::blockEnemyHeroClick(msg))
        return MESSAGE_DISPATCH_CONSUME;
    if (msg.id == MESSAGE_KEY_DOWN && (msg.codeX == KEYCODE_PAGE_UP || msg.codeX == KEYCODE_PAGE_DOWN)
        && !(msg.qualifier & (MESSAGE_MODIFIER_SHIFT_KEYS | MESSAGE_MODIFIER_CONTROL_KEYS | MESSAGE_MODIFIER_ALT))
        && Era::changeSkillPage(msg.codeX == KEYCODE_PAGE_UP ? -1 : 1))
        return MESSAGE_DISPATCH_CONSUME;
    if ((!m_tavernPreview || (msg.id == MESSAGE_WIDGET && Era::addedButton(msg.codeY)))
        && Era::screenInput(Era::HeroScreen, msg, gpHVHero))
        return MESSAGE_DISPATCH_CONSUME;
    // The HD edition's picker answers in its window (OnHDMessage).
    if (!(gHDOptions.active && kHDHeroWindowExtensions)
        && Era::pickerClick(msg) && giCurPlayer == gpGame->GetLocalPlayerGamePos()) {
        const i32 item = findWidget(msg.mouseX, msg.mouseY);
        const Era::PickerAnswer answer = Era::pickArtifact(*this, item, gpHVHero, item - ARTIFACT_SLOT_0_ID);
        if (answer == Era::PickerChanged) {
            SetupHeroView();
            DrawWindow(true);
        }
        if (answer != Era::PickerNotAsked)
            return MESSAGE_DISPATCH_CONSUME;
    }
    i32 exitFlag = 0;
    i32 slot;
    bool rightMouse;
    i32 skillIndex;
    i32 skillPart;
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    if (OnHDMessage(msg))
        return MESSAGE_DISPATCH_CONSUME;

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
        if (m_tavernPreview) {
            i32 id = msg.codeY;
            if (id >= ARTIFACT_SLOT_0_ID && id <= ARTIFACT_SLOT_18_ID) {
                TArtifactSlot slot = TArtifactSlot(id - ARTIFACT_SLOT_0_ID);
                type_artifact item = gpHVHero->get_artifact(slot);
                if (rightMouse && item.type != eArtifactNone)
                    gpHVHero->inspectArtifact(item, true, true);
                if (rightMouse || (slot != eArtifactSlotSpellbook && slot != eArtifactSlotWarMachine4))
                    return MESSAGE_DISPATCH_CONSUME;
            }
            // The script blocks the artifacts only. Troops and formation
            // can be changed. The last three belong to the player's own heroes.
            if (!rightMouse && ((id >= BACKPACK_SLOT_0_ID && id <= BACKPACK_SLOT_4_ID)
                || (id >= HERO_LOCATOR_0_ID && id <= HERO_LOCATOR_7_ID)
                || id == DISMISS_ID || id == QUEST_LOG_ID))
                return MESSAGE_DISPATCH_CONSUME;
        }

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
                    // The map shows the quest that was chosen in the list.
                    if (DoQuestLog(gpHVHero->playerOwner))
                        return ExitDialog(msg);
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
                if (holding_artifact.type == eArtifactNone) {
                    const char* story = gpHVHero->get_biography();
                    // WoG tells the hero's usual story also under a new name.
                    if (Era::plugins() && strcmp(story, gpHVHero->get_name()) == 0)
                        story = Era::biography(gpHVHero->id, gHeroBio[gpHVHero->id]);
                    NormalDialog(story,
                                 rightMouse ? NORMAL_DIALOG_POPUP
                                            : NORMAL_DIALOG_DEFAULT);
                }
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
                    if (msg.codeY != SPECIALTY_ICON_ID &&
                        Era::openCup(gpHVHero, msg.codeY == SPECIALTY_LABEL_ID ? Era::CurseCup : Era::GodCup,
                                     rightMouse))
                        break;
                    NormalDialog(Era::specialtyNote(gpHVHero),
                                 rightMouse ? NORMAL_DIALOG_POPUP
                                            : NORMAL_DIALOG_DEFAULT);
                }
                break;

            case MANA_LABEL_ID:
            case MANA_TEXT_ID:
            case MANA_ICON_ID:
                if (holding_artifact.type == eArtifactNone) {
                    sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_SPELL_POINTS_DETAILS_FORMAT],
                            gpHVHero->get_name(), gpHVHero->mana,
                            gpHVHero->GetMaxMana());
                    NormalDialog(gText,
                                 rightMouse ? NORMAL_DIALOG_POPUP
                                            : NORMAL_DIALOG_DEFAULT);
                }
                break;

            case EXPERIENCE_LABEL_ID:
            case EXPERIENCE_TEXT_ID:
            case EXPERIENCE_ICON_ID:
                if (!m_tavernPreview && !m_quickView && !rightMouse && msg.codeY == EXPERIENCE_ICON_ID &&
                    holding_artifact.type == eArtifactNone) {
                    const i32 modifiers = (msg.qualifier | gpInputManager->GetCurrQuals()) &
                        (MESSAGE_MODIFIER_SHIFT_KEYS | MESSAGE_MODIFIER_CONTROL_KEYS | MESSAGE_MODIFIER_ALT);
                    if (!modifiers && Era::offerServices(*gpHVHero)) {
                        SetupHeroView();
                        DrawWindow(true, MIN_WIDGET_ID, MAX_WIDGET_ID);
                        break;
                    }
                }
                if (holding_artifact.type == eArtifactNone) {
                    i32 level = gpHVHero->Level;
                    i32 nextLevelExperience = hero::GetExperience(level + 1);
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
                // Only a rule knows what an artifact in the hand could do there.
                if (holding_artifact.type != eArtifactNone && Era::plugins()) {
                    giHeroScreenSrcIndex = HERO_SCREEN_NO_ARMY_SLOT;
                    SetupHeroView();
                    DrawWindow(true, MIN_WIDGET_ID, MAX_WIDGET_ID);
                    break;
                }
                if (msg.codeX == widget::WIDGET_SELECT
                    && TakesArmyShortcut(slot, msg.qualifier)
                    && ArmyShortcutClick(msg.qualifier, &gpHVHero->heroArmy,
                                         slot, NULL, true, NO_ARMY_SLOT)) {
                    Refresh();
                } else if (!rightMouse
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
                                         && (Era::mayGiveAll() || gpHVHero->heroArmy.GetNumArmies() > 1),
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
                    const TCreatureType slotCreature = gpHVHero->heroArmy.armies[slot];
                    if ((divideStatus
                         || (msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS))
                        && (slotCreature == eCreatureNone
                            || slotCreature == gpHVHero->heroArmy.armies[giHeroScreenSrcIndex])) {
                        divideStatus = 0;
                        gpHVHero->heroArmy.SplitArmy(
                            giHeroScreenSrcIndex, &gpHVHero->heroArmy, slot,
                            false, false);
                    } else if (slotCreature == gpHVHero->heroArmy.armies[giHeroScreenSrcIndex]) {
                        gpHVHero->heroArmy.Combine(giHeroScreenSrcIndex, gpHVHero->heroArmy, slot);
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
                if (holding_artifact.type == eArtifactNone &&
                    Era::findSkillItem(msg.codeY, skillIndex, skillPart) &&
                    m_visibleSkills[skillIndex].current(gpHVHero)) {
                    i32 skill = m_visibleSkills[skillIndex].skill;
                    strcpy(gText, Era::skillText(gpHVHero,skill));
                    NormalDialog(gText,
                                 rightMouse ? NORMAL_DIALOG_POPUP
                                            : NORMAL_DIALOG_DEFAULT,
                                 DIALOG_CENTER, DIALOG_CENTER, RES_SECONDARY_SKILL,
                                 m_visibleSkills[skillIndex].picture());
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

// The hero screen shows eight secondary skills per page, or ten with 10SSkills.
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
THeroScreenWindow::THeroScreenWindow()
    : CAdvPopup(gScreen.originX + 0x40, gScreen.originY + 7, 0x2a0, 0x24a,
                SAVEBACK | DROP_SHADOW)
{
    m_topHeroIndex = 0;
    m_tavernPreview = s_viewOnly || (Era::tavernPreview() && gpHVHero->playerOwner < 0);
    m_skillPage = 0;
    m_skillHero = m_lastPage = -1;
    m_quickView = false;
    Widgets.reserve(123);
    // Never read. The original took the last widget of the empty
    // vector here, reading before its first element.
    m_field64 = NULL;

    const char* backgroundName =
        (gpGame->iGameType >= GAME_TYPE_SOD || Era::expandedEquipment()) ? "heroscr4.pcx" : "heroscr3.pcx";
    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, 0, Era::heroScreenPicture(backgroundName), widget::BITMAP_BORDER));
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
    // The HD edition gives the specialty's name two lines beside its
    // picture and moves the label above it up a little.
    const bool tallSpecialty = gHDOptions.active && kHDMiscChecks;
    if (Era::cupsShown())
        Widgets.push_back(Era::newCup(Era::CurseCup, SPECIALTY_LABEL_ID));
    else
        Widgets.push_back(new textWidget(
            68, tallSpecialty ? 182 : 184, 90, 18, NULL, "smalfont.fnt",
            font::PRIMARY, SPECIALTY_LABEL_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        68, 232, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, EXPERIENCE_LABEL_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        211, 232, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, MANA_LABEL_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        371, 431, 66, 40, NULL, "smalfont.fnt",
        font::PRIMARY, QUEST_LOG_LABEL_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        511, 431, 66, 40, NULL, "smalfont.fnt",
        font::PRIMARY, DISMISS_LABEL_ID, font::LEFT_JUSTIFIED));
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
    const i32 primarySize = PRIMARY_SKILL_ICON_SIZE;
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

    const i32 skillSize = SECONDARY_SKILL_ICON_SIZE;
    const char* skillArt = Era::skillSheet("secskill.def");
    Widgets.push_back(new iconWidget(
        18, 276, skillSize, skillSize, SKILL_ICON_FIRST_ID, skillArt));
    Widgets.push_back(new iconWidget(
        161, 276, skillSize, skillSize, SKILL_ICON_FIRST_ID + 1, skillArt));
    Widgets.push_back(new iconWidget(
        18, 324, skillSize, skillSize, SKILL_ICON_FIRST_ID + 2, skillArt));
    Widgets.push_back(new iconWidget(
        161, 324, skillSize, skillSize, SKILL_ICON_FIRST_ID + 3, skillArt));
    Widgets.push_back(new iconWidget(
        18, 372, skillSize, skillSize, SKILL_ICON_FIRST_ID + 4, skillArt));
    Widgets.push_back(new iconWidget(
        161, 372, skillSize, skillSize, SKILL_ICON_FIRST_ID + 5, skillArt));
    Widgets.push_back(new iconWidget(
        18, 420, skillSize, skillSize, SKILL_ICON_FIRST_ID + 6, skillArt));
    Widgets.push_back(new iconWidget(
        161, 420, skillSize, skillSize, SKILL_ICON_LAST_ID, skillArt));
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

    const i32 artSize = ARTIFACT_ICON_SIZE;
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
    if (gpGame->iGameType >= GAME_TYPE_SOD || Era::expandedEquipment())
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
    if (Era::countsMachines()) {
        Widgets.push_back(Era::machineLabel(499, 22, 0, Era::BallistaMachine));
        Widgets.push_back(Era::machineLabel(545, 22, 0, Era::CartMachine));
        Widgets.push_back(Era::machineLabel(545, 68, 0, Era::TentMachine));
    }
    Widgets.push_back(new iconWidget(
        545, 114, artSize, artSize, ARTIFACT_SLOT_16_ID, "artifact.def"));
    Widgets.push_back(new iconWidget(
        545, 303, artSize, artSize, ARTIFACT_SLOT_17_ID, "artifact.def"));
    if (gpGame->iGameType >= GAME_TYPE_SOD || Era::expandedEquipment())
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

    const i32 locatorWidth = SMALL_HERO_PORTRAIT_WIDTH;
    const i32 locatorHeight = SMALL_HERO_PORTRAIT_HEIGHT;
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
    if (Era::cupsShown()) {
        Widgets.push_back(Era::newCup(Era::GodCup, SPECIALTY_TEXT_ID));
    } else {
        Widgets.push_back(new textWidget(
            68, 204, 90, 18, NULL, "smalfont.fnt",
            font::PRIMARY, SPECIALTY_TEXT_ID, font::LEFT_JUSTIFIED));
        if (tallSpecialty) {
            Widgets.back()->y = 195;
            Widgets.back()->width = 86;
            Widgets.back()->height = 36;
        }
    }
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

    Era::layOutTenSkills(Widgets, skillArt);
    Era::addButtons(Era::HeroScreen, Widgets, width, height, gpHVHero);
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
    if (gHDOptions.active && kHDHeroWindowExtensions)
        ArrangeHDLayout();
}

THeroScreenWindow::~THeroScreenWindow()
{
    if (holding_artifact.type != eArtifactNone) {
        gpHVHero->GiveArtifact(holding_artifact, false, false);
        holding_artifact.type = eArtifactNone;
        gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                                   mouseManager::DEFAULT_SET);
    }

    giHeroScreenSrcIndex = HERO_SCREEN_NO_ARMY_SLOT;
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void THeroScreenWindow::UpdateHeroLocator(i32 iWhich)
{
    playerData* localPlayer = gpGame->GetLocalPlayer();
    if (iWhich >= localPlayer->numHeroes) {
        WidgetClearStatus(iWhich + HERO_LOCATOR_0_ID, widget::WIDGET_ACTIVE);
        return;
    }

    THeroID heroId = localPlayer->heroes[m_topHeroIndex + iWhich];
    hero* displayedHero = gpGame->GetHero(heroId);
    i32 portrait = displayedHero->portrait;
    const char* portraitName = akHeroTraits[portrait].m_small_portrait_name;
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_IMAGE,
                     iWhich + HERO_LOCATOR_0_ID, reinterpret_cast<intptr_t>(portraitName));

    if (m_topHeroIndex + iWhich == g_selectedHeroIndex) {
        WidgetSetStatus(ACTIVE_HERO_BORDER_ID,
                        widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_Y,
                         ACTIVE_HERO_BORDER_ID, 87 + 54 * iWhich);
    }
}

void THeroScreenWindow::UpdateHeroLocators()
{
    WidgetClearStatus(ACTIVE_HERO_BORDER_ID,
                      widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    for (i32 locator = 0; locator < playerData::HERO_SLOT_COUNT; locator++)
        UpdateHeroLocator(locator);
}

void hero::UpdateStats()
{
    i32 i;
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.extra = reinterpret_cast<intptr_t>(gText);

    // Retail bug: the spell points text is not redrawn here. Put on or take
    // off an artifact that gives Knowledge, and the hero screen keeps
    // showing the old maximum.
    for (i = 0; i < kNumPrimarySkills; i++) {
        sprintf(gText, "%d", gpHVHero->GetPrimarySkill(i));
        msg.codeY = i + THeroScreenWindow::PRIMARY_VALUE_FIRST_ID;
        heroWin->BroadcastMessage(msg);
    }

    i32 luckFrame = limit(-MORALE_LUCK_LIMIT, GetLuck(NULL, false, true),
                            MORALE_LUCK_LIMIT);
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = THeroScreenWindow::LUCK_ID;
    msg.extra = luckFrame + MORALE_LUCK_NEUTRAL_FRAME;
    heroWin->BroadcastMessage(msg);

    i32 moraleFrame = limit(-MORALE_LUCK_LIMIT, GetMorale(NULL, false, true),
                            MORALE_LUCK_LIMIT);
    msg.codeY = THeroScreenWindow::MORALE_ID;
    msg.extra = moraleFrame + MORALE_LUCK_NEUTRAL_FRAME;
    heroWin->BroadcastMessage(msg);
    Era::showMoraleAndLuck(this);
}

// The right-click view reads the same slots as the full screen. Avoid
// demobilizing the adventure hero or recalculating movement during combat.
bool Era::quickHeroScreen(hero* who)
{
    if (!who || !gpCurPlayer || !gpWindowManager || network())
        return false;
    hero* previous=gpHVHero;
    THeroScreenWindow* window=heroWin;
    i32 noDismiss=gbNoDismiss;
    THeroID original=iOrigHeroViewID;
    i32 selected=g_selectedHeroIndex;
    gbNoDismiss=true;
    iOrigHeroViewID=who->id;
    gpHVHero=who;
    g_selectedHeroIndex=gpGame->GetLocalPlayer()->FindHero(who->id);
    heroWin=new THeroScreenWindow();
    if (!heroWin)
        MemError();
    SetWinText(heroWin,WIN_TEXT_HERO);
    heroWin->m_tavernPreview=true;
    heroWin->SetupHeroView();
    gpWindowManager->DoQuickView(heroWin);
    delete heroWin;
    heroWin=window;
    gpHVHero=previous;
    g_selectedHeroIndex=selected;
    iOrigHeroViewID=original;
    gbNoDismiss=noDismiss;
    return true;
}

void Era::viewHero(hero* who)
{
    s_viewOnly = true;
    HeroView(who->id,true,true,false);
    s_viewOnly = false;
}

// Without a hero there is nothing to show and nothing is dismissed. The
// original opened the hero screen on the missing hero. With HD+ the full
// screen shows only heroes the local player owns, or nobody owns: another
// player's hero, an ally's included, is not opened, unless a rule shows it.
i32 HeroView(THeroID iHeroID, i32 bNoDismiss, i32 bAlreadyFaded, bool bQuickView)
{
    if (iHeroID == eHeroNone)
        return 0;
    if (gHDOptions.hdPlus && !s_viewOnly) {
        const i32 owner = gpGame->GetHero(iHeroID)->playerOwner;
        if (owner != NO_PLAYER && owner != gpGame->GetLocalPlayerGamePos())
            return 0;
    }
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

    // A dismissed hero must stand on its cell. The level-up window's hero
    // cannot be dismissed, and may be in the middle of a visit: on the cell
    // the hero would hide the object that is being visited.
    if (!g_heroScreenFromLevelUp && gpCurPlayer->IsLocalHuman()
        && gpCurPlayer->currHero == gpHVHero->id) {
        NewmapCell* cell = gpAdvManager->GetCell(gpHVHero->get_location());
        if (cell->type != HERO || !cell->is_trigger)
            gpAdvManager->DemobilizeCurrHero(false, false);
    }

    playerData* localPlayer = gpGame->GetLocalPlayer();
    g_selectedHeroIndex = localPlayer->FindHero(gpHVHero->id);
    heroWin->m_quickView = bQuickView;
    heroWin->SetupHeroView();
    if (s_viewOnly)
        Era::hideEnemyHeroControls(*heroWin);

    if (bQuickView) {
        gpWindowManager->DoQuickView(heroWin);
    } else {
        heroWin->DoModal(false);
        // Retail bug: only the search is renewed, not the arrows on the map.
        // After a change of artifacts they show the old route and colors. The
        // spells Fly and Water Walk leave them unchanged too.
        if (!heroWin->m_tavernPreview)
            gpAdvManager->Reseed();
    }
    bool preview = heroWin->m_tavernPreview;
    delete heroWin;
    if (preview) {
        gpHVHero = NULL;
        return 0;
    }

    if (gpWindowManager->dialogReturn == THeroScreenWindow::DISMISS_ID) {
        gpHVHero->Deallocate(true, false, gHDOptions.hdPlus && bAlreadyFaded);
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

// UN:R3/-1 refreshes the hero on this page, which may be different
// from the one selected on the adventure map.
void Era::refreshHero()
{
    if (heroWin && gpHVHero) {
        heroWin->SetupHeroView();
        heroWin->DrawWindow(true);
    }
}

void THeroScreenWindow::SetupHeroView()
{
    i32 noDismiss = gbNoDismiss;
    // The original keeps a hero who visits a town. With HD+ that hero can
    // be dismissed as well, on the town screen too; so also in the Game
    // Enhancement Mod (0x4E1CDB).
    if (!gHDOptions.hdPlus && !Era::plugins() && gpHVHero->obscures_town())
        noDismiss = 1;
    if (gpGame->sMapHeader.m_lossCondition.CheckForDefeatedHeroLoss(gpHVHero))
        noDismiss = 1;

    playerData* thisPlayer = gpGame->GetLocalPlayer();
    i32 i;
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    BroadcastMessage(msg);

    strcpy(gText, gpHVHero->get_name());
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = HERO_NAME_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    language::FormatText(gText,
            (*GameText)[GENERAL_TEXT_HERO_LEVEL_CLASS_FORMAT],
            gpHVHero->Level, gpHVHero->get_class_name());
    msg.codeY = HERO_LEVEL_CLASS_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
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
                     reinterpret_cast<intptr_t>(
                         akHeroTraits[gpHVHero->portrait].m_large_portrait_name));

    gpHVHero->UpdateStats();

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = SPECIALTY_ICON_ID;
    msg.extra = Era::specialtyPicture(gpHVHero->id);
    BroadcastMessage(msg);

    if (Era::cupsShown()) {
        msg.codeY = SPECIALTY_TEXT_ID;
        msg.extra = Era::cupFrame(gpHVHero, Era::GodCup);
        BroadcastMessage(msg);
        msg.codeY = SPECIALTY_LABEL_ID;
        msg.extra = Era::cupFrame(gpHVHero, Era::CurseCup);
        BroadcastMessage(msg);
    }
    sprintf(gText, "%s", akHeroSpecificAbilities[gpHVHero->id].m_shortText);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = SPECIALTY_TEXT_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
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

    // Secondary Skills Scrolling keeps the switch while Tactics is on another
    // page; WoG's own Tactics (option 218) turns it off for good.
    if ((gpHVHero->HasSecondarySkill(eSecSkillBattleTactics)
            || (Era::pagedSkills() && gpHVHero->SSLevel[eSecSkillBattleTactics] > eMasteryNone))
        && !Era::replaceTactics()) {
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
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = OWNER_CREST_ID;
    // The neutral crest follows the player colors.
    msg.extra = gpHVHero->playerOwner == NO_PLAYER
        ? kNumPlayers : gpHVHero->playerOwner;
    BroadcastMessage(msg);

    gpHVHero->UpdateArmies();

    i32 pages;
    if (m_skillHero != gpHVHero->id)
        m_skillPage = 0;
    m_skillPage = Era::heroSkills(gpHVHero, m_skillPage, m_visibleSkills, pages);
    m_skillHero = gpHVHero->id;
    m_lastPage = m_skillPage;
    for (i = 0; i < Era::shownSkills(); i++) {
        const i32 iconId = Era::skillItem(i, Era::SkillPartPicture);
        const i32 nameId = Era::skillItem(i, Era::SkillPartName);
        const i32 levelId = Era::skillItem(i, Era::SkillPartRank);
        const Era::SkillCard& card = m_visibleSkills[i];
        if (card.skill >= 0) {

            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            msg.codeY = iconId;
            msg.extra = Era::offeredFrame(card.picture());
            BroadcastMessage(msg);

            strcpy(gText, card.name());
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = nameId;
            msg.extra = reinterpret_cast<intptr_t>(gText);
            BroadcastMessage(msg);

            strcpy(gText, card.rankText());
            msg.codeY = levelId;
            BroadcastMessage(msg);

            msg.codeX = widget::WIDGET_SET_STATUS;
            msg.codeY = iconId;
            msg.extra = widget::WIDGET_DRAWN;
            BroadcastMessage(msg);
            msg.codeY = nameId;
            msg.extra = widget::WIDGET_DRAWN;
            BroadcastMessage(msg);
            msg.codeY = levelId;
            msg.extra = widget::WIDGET_DRAWN;
            BroadcastMessage(msg);
        } else {
            // The two places that 10SSkills adds show the empty leather of the first picture.
            const bool added = i >= kNumSecSkillsPerHero;
            msg.codeX = added ? widget::WIDGET_SET_ICON_FRAME : widget::WIDGET_CLEAR_STATUS;
            msg.codeY = iconId;
            msg.extra = added ? 0 : widget::WIDGET_DRAWN;
            BroadcastMessage(msg);
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.codeY = nameId;
            msg.extra = widget::WIDGET_DRAWN;
            BroadcastMessage(msg);
            msg.codeY = levelId;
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

void hero::SetSS(i32 iWhichSS, i32 iLevelToSet)
{
    if (Era::adjustJoined(this, iWhichSS, iLevelToSet))
        return;
    if (iLevelToSet == eMasteryNone) {
        TakeSS(iWhichSS, kNumMasteries);
        return;
    }
    if (SSLevel[iWhichSS] == eMasteryNone) {
        GiveSS(iWhichSS, iLevelToSet);
        return;
    }
    Era::changeSkillLevel(this, iWhichSS, iLevelToSet);
    SSLevel[iWhichSS] = iLevelToSet;
}

i32 hero::TakeSS(i32 iWhichSS, i32 iNumLevelsToTake)
{
    i32 oldLevel = SSLevel[iWhichSS];
    if (Era::adjustJoined(this, iWhichSS, oldLevel - iNumLevelsToTake))
        return oldLevel - SSLevel[iWhichSS];
    if (SSLevel[iWhichSS] > eMasteryNone) {
        Era::changeSkillLevel(this, iWhichSS, oldLevel - iNumLevelsToTake);
        SSLevel[iWhichSS] -= iNumLevelsToTake;
        if (SSLevel[iWhichSS] < eMasteryNone)
            SSLevel[iWhichSS] = eMasteryNone;
        if (SSLevel[iWhichSS] == eMasteryNone) {
            if (Era::pagedSkills()) {
                // An unplaced skill has no ordinal to remove. A vacated
                // slot can also be filled by another unplaced skill.
                SSOrder[iWhichSS] = 0;
                Era::recountSkills(*this);
            } else {
                for (i32 i = 0; i < kNumSecSkills; i++) {
                    if (SSOrder[i] > SSOrder[iWhichSS])
                        SSOrder[i]--;
                }
                SSOrder[iWhichSS] = 0;
                numSSs--;
            }
        }
    }
    return oldLevel - SSLevel[iWhichSS];
}

i32 hero::GiveSS(i32 iWhichSS, i32 iNumLevelsToGive)
{
    assert(iWhichSS >= 0
        && iWhichSS < sizeof(SSLevel) / sizeof(SSLevel[0]));
    i32 oldLevel = SSLevel[iWhichSS];
    if (Era::adjustJoined(this, iWhichSS, oldLevel + iNumLevelsToGive))
        return SSLevel[iWhichSS] - oldLevel;
    Era::changeSkillLevel(this, iWhichSS, oldLevel + iNumLevelsToGive);
    if (SSLevel[iWhichSS] > eMasteryNone) {
        SSLevel[iWhichSS] += iNumLevelsToGive;
    } else {
        if (numSSs < Era::maxSkills()) {
            SSLevel[iWhichSS] = iNumLevelsToGive;
            SSOrder[iWhichSS] = numSSs + 1;
            numSSs++;
        }
    }
    if (SSLevel[iWhichSS] > eMasteryExpert)
        SSLevel[iWhichSS] = eMasteryExpert;
    if (iWhichSS == eSecSkillScouting && SSLevel[iWhichSS] > oldLevel)
        UncoverSurroundings();
    if (iWhichSS == eSecSkillScouting && SSLevel[iWhichSS] != oldLevel)
        Era::lookAround(this);
    return SSLevel[iWhichSS] - oldLevel;
}

i32 hero::CreatureTypeCount(TCreatureType creatureType)
{
    i32 slot;
    i32 count = 0;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
        if (heroArmy.armies[slot] == creatureType && heroArmy.numTroops[slot] > 0)
            count++;
    }
    return count;
}

void hero::UpgradeCreatures(TCreatureType sourceCreatureType, TCreatureType destCreatureType)
{
    for (i32 slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
        if (heroArmy.armies[slot] == sourceCreatureType)
            heroArmy.armies[slot] = destCreatureType;
    }
}

i32 hero::GetNthSS(i32 iWhich)
{
    for (i32 skill = 0; skill < kNumSecSkills; skill++) {
        if (SSOrder[skill] == iWhich + 1)
            return skill;
    }
    return -1;
}

bool hero::HasSecondarySkill(i32 iWhich)
{
    return SSOrder[iWhich] > 0 || (Era::joinedSkill(iWhich) && Era::joinedIcon(this));
}

void hero::TransferArtifacts(hero* src)
{
    if (!src)
        return;
    i32 slot;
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
    for (i32 index = HERO_BACKPACK_CAPACITY - 1; index >= 0; index--) {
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
bool hero::can_equip_artifact(TArtifact artifact, TArtifactSlot slot) const
{
    // A drag operation hands off the incoming item as soon as the slot test
    // succeeds. Reserve room for a displaced copy before accepting the drop.
    if (backpack_count >= HERO_BACKPACK_CAPACITY && Era::duplicateSlot(this,artifact) >= 0)
        return false;
    if (gpGame->iGameType < GAME_TYPE_SOD && slot == eArtifactSlotMisc5 && !Era::expandedEquipment())
        return false;

    u32 remaining = 1;
    if (slot == eArtifactSlotAny) {
        slot = const_first_artifact_slot;
        remaining = kNumArtifactSlots;
    }

    do {
        if (equipped[slot].type == eArtifactNone
            && artifactAllowedInSlot(artifact, slot)) {
            // A curse can reserve a slot even when combinations occupy
            // only one slot. Ignore any combination locks from older saves.
            i32 slotClass = akArtifactSlotTraits[slot].m_type;
            u32 locked = Era::reservedSlots(this, slotClass);
            if (locked > 0) {
                std::bitset<kNumArtifactSlots> classSlots = aArtifactSlotMasks[slotClass];
                size_t capacity = classSlots.count();
                if (locked >= capacity)
                    continue;
                i32 occupied = 0;
                for (i32 i = 0; i < kNumArtifactSlots; i++) {
                    if (classSlots[i] && equipped[i].type != eArtifactNone)
                        occupied++;
                }
                if (locked >= capacity - occupied)
                    continue;
            }

            i32 combination = akArtifactTraits[artifact].m_comboType;
            if (combination == NO_ARTIFACT_COMBINATION || Era::singleSlot())
                return true;

            // Try the locks on a copy. Each lock uses one place in its
            // class, regardless of which physical slot held the component.
            //
            //   Misc slots     9 10 11 12 18
            //   Equipped       X  .  .  X  .     2 in use
            //   Locks                            2 reserved
            //   Room left                        5 - 2 - 2 = 1
            i32 counts[kNumArtifactSlotClasses];
            for (i32 group = 0; group < kNumArtifactSlotClasses; ++group)
                counts[group] = Era::reservedSlots(this, group);
            bool slotFits = true;
            const std::bitset<kNumArtifactTypes>& components =
                g_combinationArtifacts[combination].m_components;
            bool keptSlot = false;
            for (i32 component = 0; component < kNumArtifactTypes; component++) {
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
                i32 occupied =
                    akArtifactTraits[artifact].m_allowableSlotMask == slotClass;
                for (i32 i = 0; i < kNumArtifactSlots; i++) {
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

enum ComponentChange { EquipParts, RemoveParts, PreviewRemoval };

// A preview releases the same secondary slots as a real removal, but
// never applies artifact effects. The main slot belongs to the assembly.
static bool changeComponents(hero& owner, TArtifact artifact, ComponentChange change)
{
    const i32 combination = akArtifactTraits[artifact].m_comboType;
    if (combination == NO_ARTIFACT_COMBINATION)
        return false;
    const std::bitset<kNumArtifactTypes>& parts = g_combinationArtifacts[combination].m_components;
    const i32 delta = change == EquipParts ? 1 : -1;
    const bool locks = !Era::singleSlot();
    bool keptSlot = false, updateSpells = false;
    for (i32 part = 0; part < kNumArtifactTypes; ++part) {
        if (!parts[part])
            continue;
        if (change != PreviewRemoval) {
            for (i32 skill = 0; skill < kNumPrimarySkills; ++skill)
                owner.AdjustPrimarySkill(skill, delta * g_artifactPrimarySkillBonuses[part][skill]);
            updateSpells = updateSpells || akArtifactTraits[part].m_givesSpells;
        }
        if (!locks)
            continue;
        const i32 group = akArtifactTraits[part].m_allowableSlotMask;
        if (!keptSlot && group == akArtifactTraits[artifact].m_allowableSlotMask) {
            keptSlot = true;
            continue;
        }
        owner.m_lockedSlotCounts[group] += delta;
    }
    return updateSpells;
}

bool hero::fitsArtifactSlot(TArtifact artifact, TArtifactSlot slot) const
{
    if (u32(artifact) >= kNumArtifactTypes || u32(slot) >= kNumArtifactSlots ||
        !artifactAllowedInSlot(artifact, slot))
        return false;
    const TArtifact worn = equipped[slot].type;
    if (worn == eArtifactNone)
        return can_equip_artifact(artifact, slot);

    if (u32(worn) >= kNumArtifactTypes)
        return false;
    hero preview = *this;
    preview.equipped[slot] = eArtifactNone;
    changeComponents(preview, worn, PreviewRemoval);
    return preview.can_equip_artifact(artifact, slot);
}

// Keep the ordinary game's temporary removal outside ERA. A preview
// during an ERA game cannot grant a spellbook or fire equipment rules.
bool hero::canReplaceArtifactInSlot(i32 artifact, i32 slot)
{
    if (Era::plugins())
        return fitsArtifactSlot(TArtifact(artifact), TArtifactSlot(slot));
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

    const i32 previous = Era::duplicateSlot(this,artifact.type);
    if (previous >= 0) {
        if (!add_to_backpack(equipped[previous]))
            return false;
        remove_artifact(TArtifactSlot(previous));
    }
    equipped[slot] = artifact;

    if (artifact.type == eArtifactTitansThunder
        && equipped[eArtifactSlotSpellbook].type == eArtifactNone)
        equip_artifact(eArtifactSpellbook, eArtifactSlotSpellbook);

    const bool updateSpells = changeComponents(*this, artifact.type, EquipParts);
    for (i32 skill = 0; skill < kNumPrimarySkills; skill++)
        AdjustPrimarySkill(skill, Era::wornBonus(artifact.type, skill));

    Era::equipped(*this, artifact.type, slot, true);
    if (updateSpells
        || akArtifactTraits[artifact.type].m_givesSpells)
        update_spell_list();
    if (artifact.type == eArtifactSpeculum || artifact.type == eArtifactSpyglass) {
        UncoverSurroundings();
        Era::lookAround(this);
    }
    return true;
}

// Removing a combination also cancels its components' bonuses and
// releases the slots they locked.
void hero::remove_artifact(TArtifactSlot slot)
{
    type_artifact artifact = equipped[slot];
    if (artifact.type == eArtifactNone)
        return;

    const bool updateSpells = changeComponents(*this, artifact.type, RemoveParts);
    equipped[slot] = eArtifactNone;
    for (i32 skill = 0; skill < kNumPrimarySkills; skill++)
        AdjustPrimarySkill(skill, -Era::wornBonus(artifact.type, skill));
    Era::equipped(*this, artifact.type, slot, false);
    if (updateSpells
        || akArtifactTraits[artifact.type].m_givesSpells)
        update_spell_list();
}

void hero::remove_backpack_artifact(i16 slot)
{
    if (backpack[slot].type == eArtifactNone)
        return;
    i32 last = get_last_backpack_index();
    while (slot < last) {
        backpack[slot] = backpack[slot + 1];
        slot++;
    }
    backpack[slot].type = eArtifactNone;
    backpack_count--;
}

// Never read.
// The loop immediately overwrites the initial value of slot.
bool hero::remove_artifact(TArtifact artifact)
{
    if (artifact == eArtifactSpellScroll) {
        return false;
    }
    i16 slot = 0;
    i32 last = get_last_backpack_index();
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

std::string hero::get_backpack_error(TArtifact artifact) const
{
    if (backpack_count >= HERO_BACKPACK_CAPACITY) {
        return std::string((*GameText)[GENERAL_TEXT_BACKPACK_FULL]);
    }
    return format_string((*GameText)[GENERAL_TEXT_BACKPACK_ARTIFACT_FORMAT],
                         akArtifactTraits[artifact].m_name);
}

bool hero::add_to_backpack(const type_artifact& artifact, i32 slot)
{
    if (backpack_count >= HERO_BACKPACK_CAPACITY)
        return false;
    if (artifact.type == eArtifactCatapult ||
        artifact.type == eArtifactBallista ||
        artifact.type == eArtifactAmmoCart ||
        artifact.type == eArtifactFirstAidTent)
        return false;
    if (gHDOptions.active) {
        // The artifacts fill the first places of the backpack. The HD
        // edition closes a gap left by damaged data first, and a place
        // past the last artifact means the end.
        compact_backpack();
        if (slot < 0 || slot > backpack_count)
            slot = backpack_count;
        for (i32 last = backpack_count - 1; last >= slot; last--)
            backpack[last + 1] = backpack[last];
    } else {
        if (slot < 0) {
            for (slot = 0; slot < HERO_BACKPACK_CAPACITY; slot++) {
                if (backpack[slot].type == eArtifactNone)
                    break;
            }
        }
        // Damaged data can count fewer artifacts than the backpack holds,
        // or leave a gap below an artifact in the last place. That
        // artifact has nowhere to go; the original moved it past the end
        // of the backpack.
        if (slot >= HERO_BACKPACK_CAPACITY)
            return false;
        if (backpack[slot].type != eArtifactNone) {
            i32 last = get_last_backpack_index();
            // HE:A3 can leave slot 63 occupied and a hole earlier in the bag.
            // Shift into the next hole, or the preceding one if the suffix is full.
            if (last == HERO_BACKPACK_CAPACITY - 1 && Era::plugins()) {
                i32 gap = slot;
                while (gap <= last && backpack[gap].type != eArtifactNone)
                    ++gap;
                if (gap > last) {
                    gap = slot - 1;
                    while (gap >= 0 && backpack[gap].type != eArtifactNone)
                        --gap;
                    if (gap < 0)
                        return false;
                    for (; gap < slot; ++gap)
                        backpack[gap] = backpack[gap + 1];
                }
                last = gap - 1;
            }
            while (last >= slot) {
                if (last + 1 < HERO_BACKPACK_CAPACITY)
                    backpack[last + 1] = backpack[last];
                last--;
            }
        }
    }
    backpack[slot] = artifact;
    backpack_count++;
    return true;
}

// Move the artifacts to the first places, keeping their order, and
// recount them. A packed backpack is left as it is.
void hero::compact_backpack()
{
    i32 count = 0;
    for (i32 i = 0; i < HERO_BACKPACK_CAPACITY; i++) {
        if (backpack[i].type == eArtifactNone)
            continue;
        if (i != count) {
            backpack[count] = backpack[i];
            backpack[i] = type_artifact();
        }
        count++;
    }
    backpack_count = static_cast<i8>(count);
}

// The artifact suits: the body and miscellaneous slots of each outfit.
namespace {

bool IsSuitSlot(i32 slot)
{
    return slot <= eArtifactSlotMisc4 || slot == eArtifactSlotMisc5;
}

struct TArtifactSuit {
    bool defined;
    type_artifact worn[kNumArtifactSlots];
};

TArtifactSuit g_artifactSuits[hero::ARTIFACT_SUIT_COUNT];

bool SameItem(const type_artifact& a, const type_artifact& b)
{
    return a.type == b.type && a.spell == b.spell;
}

} // namespace

void hero::StoreSuit(i32 suit) const
{
    if (suit < 0 || suit >= ARTIFACT_SUIT_COUNT)
        return;
    TArtifactSuit& stored = g_artifactSuits[suit];
    stored.defined = true;
    for (i32 slot = 0; slot < kNumArtifactSlots; slot++)
        stored.worn[slot] = IsSuitSlot(slot) ? equipped[slot] : type_artifact();
}

bool hero::PutOnSuit(i32 suit, bool keepLeftovers)
{
    if (suit < 0 || suit >= ARTIFACT_SUIT_COUNT || !g_artifactSuits[suit].defined)
        return false;
    const TArtifactSuit wanted = g_artifactSuits[suit];
    i32 worn = 0;
    i32 slot;
    for (slot = 0; slot < kNumArtifactSlots; slot++) {
        if (IsSuitSlot(slot) && equipped[slot].type != eArtifactNone)
            worn++;
    }
    if (HERO_BACKPACK_CAPACITY - backpack_count < worn)
        return false;
    type_artifact removed[kNumArtifactSlots];
    bool differs = false;
    for (slot = 0; slot < kNumArtifactSlots; slot++) {
        removed[slot] = IsSuitSlot(slot) ? equipped[slot] : type_artifact();
        if (!SameItem(removed[slot], wanted.worn[slot]))
            differs = true;
    }
    if (suit < UNDO_SUIT && differs)
        StoreSuit(UNDO_SUIT);
    for (slot = 0; slot < kNumArtifactSlots; slot++) {
        if (removed[slot].type != eArtifactNone)
            remove_artifact(TArtifactSlot(slot));
    }
    for (slot = 0; slot < kNumArtifactSlots; slot++) {
        const type_artifact& item = wanted.worn[slot];
        if (item.type == eArtifactNone)
            continue;
        const i32 notWorn = -1;
        i32 source = notWorn;
        for (i32 i = 0; i < kNumArtifactSlots && source == notWorn; i++) {
            if (SameItem(removed[i], item))
                source = i;
        }
        if (source != notWorn) {
            if (equip_artifact(item, TArtifactSlot(slot)))
                removed[source] = type_artifact();
            continue;
        }
        for (i32 place = 0; place < HERO_BACKPACK_CAPACITY; place++) {
            if (SameItem(backpack[place], item)) {
                if (equip_artifact(item, TArtifactSlot(slot)))
                    remove_backpack_artifact(static_cast<i16>(place));
                break;
            }
        }
    }
    for (slot = 0; slot < kNumArtifactSlots; slot++) {
        const type_artifact item = removed[slot];
        if (item.type == eArtifactNone)
            continue;
        if (!keepLeftovers && add_to_backpack(item))
            continue;
        if (can_equip_artifact(item.type, TArtifactSlot(slot))
            && equip_artifact(item, TArtifactSlot(slot)))
            continue;
        if (can_equip_artifact(item.type, eArtifactSlotAny)
            && equip_artifact(item, eArtifactSlotAny))
            continue;
        if (keepLeftovers)
            add_to_backpack(item);
    }
    return true;
}

// The places of the parts the backpack holds for the combination of the
// component at index, each part counted once; the component itself is
// not among them. Returns whether every part was found.
static bool FindBackpackParts(const hero& owner, i32 index,
                              bool (&isPart)[HERO_BACKPACK_CAPACITY])
{
    const TArtifact component = owner.get_backpack(index).type;
    const i32 combination = akArtifactTraits[component].m_targetCombo;
    std::bitset<kNumArtifactTypes> missing =
        g_combinationArtifacts[combination].m_components;
    missing[component] = false;
    for (i32 i = 0; i < HERO_BACKPACK_CAPACITY; i++) {
        isPart[i] = false;
        const TArtifact item = owner.get_backpack(i).type;
        if (i == index || item <= eArtifactSpellScroll || !missing[item])
            continue;
        missing[item] = false;
        isPart[i] = true;
    }
    return missing.none();
}

bool hero::CanAssembleInBackpack(i32 index) const
{
    const TArtifact item = backpack[index].type;
    if (item <= eArtifactSpellScroll
        || akArtifactTraits[item].m_comboType != NO_ARTIFACT_COMBINATION
        || akArtifactTraits[item].m_targetCombo == NO_ARTIFACT_COMBINATION)
        return false;
    bool isPart[HERO_BACKPACK_CAPACITY];
    return FindBackpackParts(*this, index, isPart);
}

void hero::AssembleInBackpack(i32 index)
{
    bool isPart[HERO_BACKPACK_CAPACITY];
    if (!FindBackpackParts(*this, index, isPart))
        return;
    const i32 combination = akArtifactTraits[backpack[index].type].m_targetCombo;
    backpack[index] = type_artifact(g_combinationArtifacts[combination].m_artifactId);
    for (i32 i = 0; i < HERO_BACKPACK_CAPACITY; i++) {
        if (isPart[i])
            backpack[i] = type_artifact();
    }
    compact_backpack();
}

bool hero::CanDisassembleInBackpack(i32 index) const
{
    const TArtifact item = backpack[index].type;
    if (item <= eArtifactSpellScroll || Era::singleSlot()
        || akArtifactTraits[item].m_comboType == NO_ARTIFACT_COMBINATION)
        return false;
    const i32 parts = static_cast<i32>(
        g_combinationArtifacts[akArtifactTraits[item].m_comboType].m_components.count());
    return parts <= HERO_BACKPACK_CAPACITY - backpack_count + 1;
}

void hero::DisassembleInBackpack(i32 index)
{
    if (!CanDisassembleInBackpack(index))
        return;
    const std::bitset<kNumArtifactTypes> components = g_combinationArtifacts[
        akArtifactTraits[backpack[index].type].m_comboType].m_components;
    backpack[index] = type_artifact();
    i32 place = index;
    i32 added = 0;
    for (i32 part = 0; part < kNumArtifactTypes; part++) {
        if (!components[part])
            continue;
        while (place < HERO_BACKPACK_CAPACITY
               && backpack[place].type != eArtifactNone)
            place++;
        if (place == HERO_BACKPACK_CAPACITY)
            break;
        backpack[place] = type_artifact(TArtifact(part));
        added++;
        place = FIRST_BACKPACK_PLACE;
    }
    backpack_count = static_cast<i8>(backpack_count + added - 1);
}

void hero::give_backpack(hero& receiver)
{
    for (i32 i = 0; i < HERO_BACKPACK_CAPACITY && !receiver.is_backpack_full(); i++) {
        if (backpack[i].type != eArtifactNone && receiver.add_to_backpack(backpack[i]))
            backpack[i] = type_artifact();
    }
    compact_backpack();
    receiver.compact_backpack();
}

void hero::swap_backpack(hero& other)
{
    for (i32 i = 0; i < HERO_BACKPACK_CAPACITY; i++)
        std::swap(backpack[i], other.backpack[i]);
    std::swap(backpack_count, other.backpack_count);
}

// Mark the combination as offered even when assembly is disabled.
// A computer player assembles it without a prompt when assembly is allowed.
bool hero::GiveArtifact(const type_artifact& artifact,
                        bool allowAssembly, bool bCheckEnd)
{
    bool placed = false;
    if (equip_artifact(artifact, eArtifactSlotAny)) {
        placed = true;
        if ((gpGame->iGameType >= GAME_TYPE_SOD || Era::expandedEquipment())) {
            i32 targetCombo =
                akArtifactTraits[artifact.type].m_targetCombo;
            if (targetCombo != NO_ARTIFACT_COMBINATION
                && playerOwner >= 0 && playerOwner < kNumPlayers
                && hasCombinationArtifactComponents(targetCombo)) {
                playerData& player = gpGame->player[playerOwner];
                if (allowAssembly) {
                    if (playerOwner == gpGame->GetLocalPlayerGamePos() &&
                        !player.m_offeredCombinations[targetCombo]) {
                        i32 assembled =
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

// Never called.
// Award 1,000 gold if no artifact in the first three classes remains.
i32 hero::GiveRandomArtifact()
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

i32 hero::GiveExperience(i32 howMuch, i32 bCheckLevel,
                         bool show_cap_window)
{
    i32 origLev = Level;
    i32 maxLevel=Era::levelCap();
    if (maxLevel > MAP_NO_HERO_LEVEL_LIMIT) {
        i32 cap=GetExperience(maxLevel);
        if (static_cast<i64>(experience)+howMuch>cap) {
            const i32 room = experience < cap ? cap-experience : 0;
            Era::experienceEarned(*this, howMuch, room);
            Era::gained(*this, room);
            if (experience < cap) {
                experience = cap;
                if (bCheckLevel)
                    CheckLevel();
            }
            if (experience > cap)
                experience = cap;
            if (show_cap_window && gpGame->IsLocalHuman(playerOwner) && Era::levelNotice(id)) {
                std::string message =
                    format_string((*GameText)[GENERAL_TEXT_HERO_EXPERIENCE_LIMIT_FORMAT], get_name());
                NormalDialog(message.c_str(), NORMAL_DIALOG_DEFAULT,
                             DIALOG_CENTER, DIALOG_CENTER, RES_EXPERIENCE, 0);
            }
            return 0;
        }
    }

    if (howMuch>0 && experience>INT_MAX-howMuch)
        howMuch=INT_MAX-experience;
    experience += howMuch;
    Era::limitExperience(*this);
    Era::experienceEarned(*this, howMuch, howMuch);
    Era::gained(*this, howMuch);
    i32 newLevel = levelAfterExperience(*this);
    if (bCheckLevel)
        CheckLevel();
    return newLevel - origLev;
}

void hero::GiveResource(i32 whichRes, i32 howMuch)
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

i32 hero::GetLuck(const hero* otherHero, bool on_cursed_ground,
                  bool apply_limits) const
{
    static const i32 luck_bonus[kNumMasteries + 1] = { 0, 1, 2, 3 };
    // In ERA neither the ground nor the Hourglass changes the hero's own
    // luck. They act on each stack.
    if (!Era::plugins() && !(flags & HERO_FLAG_CHEAT_LUCK)) {
        if (on_cursed_ground)
            return 0;
        if (IsWieldingArtifact(eArtifactHourglassOfTheEvilHour) ||
            (otherHero &&
             otherHero->IsWieldingArtifact(
                 eArtifactHourglassOfTheEvilHour)))
            return 0;
    }

    i32 luck = Era::skillValue(this,eSecSkillLuck,luck_bonus[SSLevel[eSecSkillLuck]]);
    if (SSLevel[eSecSkillLuck] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillLuck)
            luck = Era::specialtyAmount(*this, luck);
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
        for (i32 i = 0; i < player.numTowns; i++) {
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

i32 hero::GetMorale(const hero* otherHero, bool on_cursed_ground,
                    bool apply_limits) const
{
    static const i32 leadership_bonus[kNumMasteries + 1] = { 0, 1, 2, 3 };
    i32 morale;

    if (on_cursed_ground)
        return 0;

    morale = Era::skillValue(this,eSecSkillLeadership,leadership_bonus[SSLevel[eSecSkillLeadership]]);
    if (SSLevel[eSecSkillLeadership] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillLeadership)
            morale = Era::specialtyAmount(*this, morale);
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
        for (i32 i = 0; i < player.numTowns; i++) {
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

TCreatureType hero::getNecromancyCreature()
{
    i32 replacement=Era::raisedCreature(this,eCreatureNone);
    if (replacement>=0)
        return TCreatureType(replacement);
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

float hero::GetNecromancyFactor(bool apply_limit) const
{
    static const float SSNecromancyFactor[kNumMasteries + 1] =
        { 0.0f, 0.1f, 0.2f, 0.3f };
    float factor = Era::necromancy(*this,
                                    SSNecromancyFactor[SSLevel[eSecSkillNecromancy]]);
    factor = Era::skillPercent(this,eSecSkillNecromancy,factor);
    if (SSLevel[eSecSkillNecromancy] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillNecromancy)
            factor = (Level * Era::skillSpecialty() + 1.0f) * factor;

        // The artifacts give fixed percentages independently of specialty growth.
        if (IsWieldingArtifact(eArtifactAmuletOfTheUndertaker))
            factor += 0.05f;
        if (IsWieldingArtifact(eArtifactVampiresCowl))
            factor += 0.1f;
        if (IsWieldingArtifact(eArtifactDeadMansBoots))
            factor += 0.15f;

        if (playerOwner >= 0) {
            i32 i;
            playerData& player = gpGame->player[playerOwner];
            for (i = 0; i < player.numTowns; i++) {
                town* ownedTown = gpGame->GetTown(player.towns[i]);
                if (ownedTown->townType != eTownNecropolis)
                    continue;
                if (ownedTown->HasBuilding(const_necromancy_amplifier, true))
                    factor += 0.1f;
                if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true))
                    factor += Era::necromancyGrail(*this);
            }
        }
    } else if (IsWieldingArtifact(eArtifactCloakOfTheUndeadKing)) {
        factor += 0.3f;
    }

    factor=Era::raisingFactor(this,factor);
    if (apply_limit && factor > 1.0f)
        factor = 1.0f;
    return factor;
}

i32 hero::GetMysticismBonus() const
{
    static const i32 mysticism_bonus[kNumMasteries + 1] = { 1, 2, 3, 4 };
    i32 bonus = mysticism_bonus[SSLevel[eSecSkillMysticism]];
    if (SSLevel[eSecSkillMysticism] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillMysticism) {
            bonus = Era::specialtyAmount(*this, bonus);
            bonus++;
        }
    }
    if (IsWieldingArtifact(eArtifactCharmOfMana))
        bonus++;
    if (IsWieldingArtifact(eArtifactTalismanOfMana))
        bonus += 2;
    if (IsWieldingArtifact(eArtifactMysticOrbOfMana))
        bonus += 3;
    return Era::nightMana(*this, bonus);
}

// Retail bug: nothing applies this radius when it grows. A hero who is
// hired, learns Scouting or puts on a Speculum uncovers nothing until the
// next step, or until the next day if any town has a Cover of Darkness.
// HD+ uncovers the map at once (UncoverSurroundings).
i32 hero::GetVisibility() const
{
    static const i32 SSScoutingRange[kNumMasteries + 1] = { 5, 6, 7, 8 };
    i32 visibility = 5+Era::skillValue(this,eSecSkillScouting,SSScoutingRange[SSLevel[eSecSkillScouting]]-5);
    if (SSLevel[eSecSkillScouting] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillScouting)
            visibility = Era::specialtyAmount(*this, visibility);
    }
    if (IsWieldingArtifact(eArtifactSpeculum))
        visibility++;
    if (IsWieldingArtifact(eArtifactSpyglass))
        visibility++;
    return visibility;
}

void hero::UncoverSurroundings() const
{
    if (!gHDOptions.active || !gHDOptions.hdPlus || playerOwner < 0
        || playerOwner >= kNumPlayers || mapX < 0 || mapY < 0 || mapZ < 0
        || mapZ >= gpGame->GetNumMapLevels())
        return;
    gpGame->SetVisibility(mapX, mapY, mapZ, playerOwner, GetVisibility(), false);
}

float hero::GetArcheryFactor() const
{
    static const float SSArcheryMod[kNumMasteries + 1] =
        { 0.0f, 0.1f, 0.25f, 0.5f };
    float factor = SSArcheryMod[SSLevel[eSecSkillArchery]];
    factor = Era::skillPercent(this,eSecSkillArchery,factor);
    if (SSLevel[eSecSkillArchery] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillArchery) {
            factor = (Level * Era::skillSpecialty() + 1.0f) * factor;
        }
        if (IsWieldingArtifact(eArtifactBowOfElvenCherrywood))
            factor += 0.05f;
        if (IsWieldingArtifact(eArtifactBowstringOfTheUnicornsMane))
            factor = factor + 0.1f;
        if (IsWieldingArtifact(eArtifactAngelFeatherArrows))
            factor = factor + 0.15f;
    }
    return factor;
}

float hero::GetOffenseFactor() const
{
    static const float offense_factor[kNumMasteries + 1] =
        { 0.0f, 0.1f, 0.2f, 0.3f };
    float factor = offense_factor[SSLevel[eSecSkillOffense]];
    factor = Era::skillPercent(this,eSecSkillOffense,factor);
    if (SSLevel[eSecSkillOffense] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillOffense)
            factor = (Level * Era::skillSpecialty() + 1.0f) * factor;
    }
    return factor;
}

double hero::GetDefenseFactor() const
{
    static const float defense_factor[kNumMasteries + 1] =
        { 0.0f, 0.05f, 0.1f, 0.15f };
    float factor = defense_factor[SSLevel[eSecSkillDefense]];
    factor = Era::skillPercent(this,eSecSkillDefense,factor);
    if (SSLevel[eSecSkillDefense] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillDefense)
            factor = (Level * Era::skillSpecialty() + 1.0f) * factor;
    }
    if (factor > 1.0f)
        factor = 1.0f;
    return 1.0 - factor;
}

i32 hero::GetEstatesBonus() const
{
    static const i32 estates_bonus[kNumMasteries + 1] = { 0, 125, 250, 500 };
    i32 bonus = Era::skillValue(this,eSecSkillEstates, estates_bonus[SSLevel[eSecSkillEstates]]);
    if (SSLevel[eSecSkillEstates] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillEstates)
            bonus = Era::specialtyAmount(*this, bonus);
    }
    if (akHeroSpecificAbilities[id].m_type == eHeroAbilityResource
        && akHeroSpecificAbilities[id].m_subject == GOLD)
        bonus += 350;
    return bonus;
}

float hero::GetEagleEyeChance() const
{
    static const float SSEagleEyeChance[kNumMasteries + 1] =
        { 0.0f, 0.4f, 0.5f, 0.6f };
    float factor = SSEagleEyeChance[SSLevel[eSecSkillEagleEye]];
    factor = Era::skillPercent(this,eSecSkillEagleEye,factor);
    if (SSLevel[eSecSkillEagleEye] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillEagleEye)
            factor = (Level * Era::skillSpecialty() + 1.0f) * factor;
        if (IsWieldingArtifact(eArtifactBirdOfPerception))
            factor += 0.05f;
        if (IsWieldingArtifact(eArtifactStoicWatchman))
            factor = factor + 0.1f;
        if (IsWieldingArtifact(eArtifactEmblemOfCognizance))
            factor = factor + 0.15f;
    }
    if (factor > 1.0f)
        factor = 1.0f;
    return factor;
}

double hero::GetSurrenderCostFactor() const
{
    static const float SSDiplomacyFactor[kNumMasteries + 1] =
        { 0.0f, 0.2f, 0.4f, 0.6f };
    const float discountPerArtifact = 0.1f;
    const float maxDiscount = 0.9f;
    float factor = SSDiplomacyFactor[SSLevel[eSecSkillDiplomacy]];
    if (SSLevel[eSecSkillDiplomacy] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillDiplomacy)
            factor = (Level * Era::skillSpecialty() + 1.0f) * factor;
    }
    if (IsWieldingArtifact(eArtifactStatesmansMedal))
        factor = factor + discountPerArtifact;
    if (IsWieldingArtifact(eArtifactDiplomatsRing))
        factor = factor + discountPerArtifact;
    if (IsWieldingArtifact(eArtifactAmbassadorsSash))
        factor = factor + discountPerArtifact;
    if (factor > maxDiscount)
        factor = maxDiscount;
    return 1.0 - factor;
}

double hero::GetMagicResistanceFactor() const
{
    static const float resistance_factor[kNumMasteries + 1] =
        { 0.0f, 0.05f, 0.1f, 0.2f };
    float factor = resistance_factor[SSLevel[eSecSkillMagicResistance]];
    if (SSLevel[eSecSkillMagicResistance] == eMasteryExpert)
        factor = Era::expertResistance() / 100.0f;
    factor = Era::skillPercent(this,eSecSkillMagicResistance,factor);
    if (SSLevel[eSecSkillMagicResistance] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillMagicResistance)
            factor = (Level * Era::skillSpecialty() + 1.0f) * factor;
    }
    if (IsWieldingArtifact(eArtifactGarnitureOfInterference))
        factor += 0.05f;
    if (IsWieldingArtifact(eArtifactSurcoatOfCounterpoise))
        factor = factor + 0.1f;
    if (IsWieldingArtifact(eArtifactBootsOfPolarity))
        factor = factor + 0.15f;
    if (factor > 1.0f)
        factor = 1.0f;
    return 1.0 - factor;
}

double hero::GetExperienceBonusFactor() const
{
    static const float learning_factor[kNumMasteries + 1] =
        { 0.0f, 0.05f, 0.1f, 0.15f };
    float factor = learning_factor[SSLevel[eSecSkillLearning]];
    factor = Era::skillPercent(this,eSecSkillLearning,factor);
    if (SSLevel[eSecSkillLearning] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillLearning)
            factor = (Level * Era::skillSpecialty() + 1.0f) * factor;
    }
    return 1.0 + factor;
}

double hero::GetLogisticsFactor() const
{
    static const float logistics_factor[kNumMasteries + 1] =
        { 0.0f, 0.1f, 0.2f, 0.3f };
    float factor = logistics_factor[SSLevel[eSecSkillLogistics]];
    factor = Era::skillPercent(this,eSecSkillLogistics,factor);
    if (SSLevel[eSecSkillLogistics] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillLogistics)
            factor = (Level * Era::skillSpecialty() + 1.0f) * factor;
    }
    return 1.0 + factor;
}

i32 hero::GetNavigationFactor() const
{
    i32 specialty = 0;
    if (SSLevel[eSecSkillNavigation] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillNavigation)
            specialty = move_constants.m_sea[eMasteryNone] * Level / 20;
    }
    const i32 base = move_constants.m_sea[eMasteryNone];
    const i32 ordinary = move_constants.m_sea[SSLevel[eSecSkillNavigation]] + specialty;
    const i32 percent = base > 0 ? (ordinary - base) * 100 / base : 0;
    const i32 bonus = Era::navigationBonus(*this, percent);
    return bonus == percent ? ordinary : base + base * bonus / 100;
}

double hero::GetSorceryFactor() const
{
    static const float sorcery_factor[kNumMasteries + 1] =
        { 0.0f, 0.05f, 0.1f, 0.15f };
    float factor = sorcery_factor[SSLevel[eSecSkillSorcery]];
    factor = Era::skillPercent(this,eSecSkillSorcery,factor);
    if (SSLevel[eSecSkillSorcery] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillSorcery)
            factor = (Level * Era::skillSpecialty() + 1.0f) * factor;
    }
    return 1.0 + factor;
}

double hero::GetIntelligenceFactor() const
{
    static const float intelligence_factor[kNumMasteries + 1] =
        { 0.0f, 0.25f, 0.5f, 1.0f };
    float factor = intelligence_factor[SSLevel[eSecSkillIntelligence]];
    factor = Era::skillPercent(this,eSecSkillIntelligence,factor);
    if (SSLevel[eSecSkillIntelligence] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillIntelligence)
            factor = (Level * Era::skillSpecialty() + 1.0f) * factor;
    }
    return 1.0 + factor;
}

double hero::GetFirstAidFactor() const
{
    static const float firstaid_factor[kNumMasteries + 1] =
        { 0.0f, 1.0f, 2.0f, 3.0f };
    float factor = firstaid_factor[SSLevel[eSecSkillFirstAid]];
    if (SSLevel[eSecSkillFirstAid] > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillFirstAid)
            factor = (Level * Era::skillSpecialty() + 1.0f) * factor;
    }
    return 1.0 + factor;
}

i32 hero::GetMobility(bool sea_movement) const
{
    if (flags & HERO_FLAG_CHEAT_MOVEMENT)
        return 1000000;

    i32 mobility;
    if (sea_movement) {
        mobility = GetNavigationFactor();

        if (playerOwner != NO_PLAYER)
            mobility += move_constants.m_lighthouseBonus *
                        gpGame->MineTypesOwned(playerOwner, mine::MINE_TYPE_LIGHTHOUSE);

        if (IsWieldingArtifact(eArtifactSeaCaptainsHat))
            mobility += move_constants.m_lighthouseBonus;

        // Retail bug: Castle lighthouses grant the bonus even to enemy heroes.
        // In ERA the town has to belong to the hero's owner.
        for (u32 t = 0; t < gpGame->townPool.size(); t++) {
            if (Era::plugins() && gpGame->townPool[t].playerOwner != playerOwner)
                continue;
            if (gpGame->townPool[t].townType == eTownCastle &&
                gpGame->townPool[t].HasBuilding(LIGHTHOUSE_ID, false))
                mobility += move_constants.m_lighthouseBonus;
        }

        if (IsWieldingArtifact(eArtifactNecklaceOfOceanGuidance))
            mobility += move_constants.m_oceanGuidanceBonus;
    } else {
        i32 slowest = type_movement_constants::MAX_LAND_SPEED;
        for (i32 slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
            if (heroArmy.armies[slot] != eCreatureNone) {
                TCreatureType creature = heroArmy.armies[slot];
                i32 speed = akCreatureTypeTraits[creature].speed;
                if (akHeroSpecificAbilities[id].m_type == eHeroAbilityCreature) {
                    TCreatureType specialty =
                        akHeroSpecificAbilities[id].m_creature;
                    if (Era::specialCreature(specialty, creature))
                        speed++;
                }
                if (speed < slowest)
                    slowest = speed;
            }
        }

        mobility = Era::movementBySpeed(*this, move_constants, slowest);
        mobility = static_cast<i32>(mobility * GetLogisticsFactor());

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
    return Era::dailyMovement(*this, sea_movement, mobility);
}

i32 hero::GetMobility() const
{
    return GetMobility((flags & HERO_FLAG_IN_BOAT) != 0);
}

i32 hero::GetSpellDurationBonus() const
{
    i32 bonus = 0;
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

TAdventureObjectType hero::get_special_terrain() const
{
    // A script can grant experience before the hero is placed. AI spell
    // evaluation then asks for terrain with mapX and mapY set but mapZ -1.
    if (mapZ < 0 || mapZ >= gpGame->GetNumMapLevels()
        || mapX < 0 || mapX >= MAP_WIDTH || mapY < 0 || mapY >= MAP_HEIGHT)
        return NOTHING;
    return gpGame->get_cell(get_location())->get_special_terrain();
}

// Return the terrain's magical effect. get_special_terrain returns the
// adventure object type.
TSpecialTerrainType hero::get_location_special_terrain() const
{
    return NewmapCell::spellMasteryTerrain(get_special_terrain());
}

TSkillMastery hero::get_spell_level(SpellID spell,
                                    TSpecialTerrainType magicTerrain) const
{
    if (spell == eSpellFirestorm
        && IsWieldingArtifact(eArtifactArmageddonsBlade))
        return eMasteryExpert;
    return GetSpellSchoolLevel(akSpellTraits[spell].m_school, magicTerrain);
}

// Keep the game's school tie order while including temporary mastery
// in both the casting level and the choice of a spell's best school.
static TSpellSchool strongestSchool(const hero& who, TSpellSchool mask, TSkillMastery& level)
{
    static const TSpellSchool schools[] = {eSchoolAir, eSchoolFire, eSchoolEarth, eSchoolWater};
    static const i32 skills[] = {eSecSkillSchoolOfAirMagic, eSecSkillSchoolOfFireMagic,
                                 eSecSkillSchoolOfEarthMagic, eSecSkillSchoolOfWaterMagic};
    TSpellSchool best = const_invalid_school;
    level = eMasteryNone;
    for (i32 i = 0; i < kNumSpellSchools; ++i) {
        if (!(mask & schools[i]))
            continue;
        const i32 rank = Era::castingRank(who, skills[i]);
        if (best == const_invalid_school || rank > level) {
            level = TSkillMastery(rank);
            best = schools[i];
        }
    }
    return best;
}

TSkillMastery hero::GetSpellSchoolLevel(TSpellSchool school_mask,
                                        TSpecialTerrainType magicTerrain) const
{
    if (school_mask & boostedSpellSchools(magicTerrain))
        return eMasteryExpert;
    TSkillMastery level;
    strongestSchool(*this, school_mask, level);
    return level;
}

TSpellSchool hero::GetHighestSchool(TSpellSchool school_mask) const
{
    TSkillMastery level;
    return strongestSchool(*this, school_mask, level);
}

i32 hero::GetManaCost(SpellID iWhichSpell, const armyGroup* enemy,
    TSpecialTerrainType magicTerrain) const
{
    if (iWhichSpell == eSpellTitansLightningBolt || Era::freeSpell(iWhichSpell))
        return 0;
    TSkillMastery mastery = this->get_spell_level(iWhichSpell, magicTerrain);
    i32 cost = akSpellTraits[iWhichSpell].m_manaCost[mastery];
    if (Era::pricesListed(*this))
        cost = Era::spellPrice(*this, iWhichSpell, cost);
    // Adventure summons quote a combat cast without an opposing army.
    // The caster's Mages and discounts still count.
    if (enemy || (Era::Catalog::spellElemental(iWhichSpell) &&
                  (akSpellTraits[iWhichSpell].m_flags & SPELL_FLAG_ADVENTURE))) {
        if (enemy && (enemy->IsMember(eCreaturePegasus)
            || enemy->IsMember(eCreatureSilverPegasus)))
            cost += 2;
        // gem_scripts.erm 771 sees the largest reduction after stack experience.
        const i32 reduction = HasArmy(eCreatureMage) || HasArmy(eCreatureArchMage) ? 2 : 0;
        cost -= Era::spellDiscount(*this, iWhichSpell, reduction);
    }
    if (cost < 1)
        cost = 1;
    return cost;
}

// The last three frames of each gauge cover wider intervals.
i32 hero::GetMobilityFrame() const
{
    i32 frame;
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

i32 hero::GetManaFrame() const
{
    i32 frame;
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

bool hero::VisitedArena(const NewmapCell* cell) const
{
    return (ArenaFlags & (1 << cell->extraInfo)) != 0;
}

void hero::SetVisitedArena(const NewmapCell* cell)
{
    ArenaFlags |= 1 << cell->extraInfo;
}

float hero::get_combat_value_modifier() const
{
    return static_cast<float>(
        sqrt((GetPrimarySkill(ePriSkillAttack) * 0.05 + 1.0)
             * (GetPrimarySkill(ePriSkillDefense) * 0.05 + 1.0)));
}

// The boat the hero sails in, or NULL on land. A hero marked as sailing
// whose boat is missing counts as on land, so the map draws the hero on
// foot. The original looked the boat up and used the missing one.
boat* hero::get_boat() const
{
    if (!(flags & HERO_FLAG_IN_BOAT))
        return NULL;
    return gpGame->GetHeroBoat(id, true);
}

boat* hero::find_summonable_boat() const
{
    boat* result = gpGame->GetHeroBoat(id, false);
    if (result)
        return result;

    i32 distance;
    i32 closestDistance = 0;
    for (std::vector<boat>::iterator candidate = gpGame->boatPool.begin();
         candidate != gpGame->boatPool.end(); candidate++) {
        if (candidate->allocated && !candidate->occupied
            && (candidate->playerOwner == giCurPlayer
                || candidate->playerOwner == NO_PLAYER)) {
            distance = abs(candidate->mapX - mapX) + abs(candidate->mapY - mapY);
            if (result && distance > closestDistance)
                continue;
            result = &*candidate;
            closestDistance = distance;
        }
    }
    return result;
}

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

playerData* hero::get_player() const
{
    if (playerOwner < 0)
        return NULL;
    return &gpGame->player[playerOwner];
}

bool hero::is_in_patrol_radius(type_point point) const
{
    if (patrolRadius < 0 || patrolX == kPatrolNone)
        return true;
    if (point.z != mapZ)
        return false;
    i32 distance = abs(point.x - patrolX) + abs(point.y - patrolY);
    return distance <= patrolRadius;
}

i32 hero::modify_spell_damage(SpellID spell, i32 damage,
                              const class army* target_army) const
{
    float value = static_cast<float>(Era::spellStrength(*this, spell, damage));
    i32 school = akSpellTraits[spell].m_school;
    if (((school & eSchoolAir) && IsWieldingArtifact(eArtifactOrbOfTheFirmament))
        || ((school & eSchoolEarth) && IsWieldingArtifact(eArtifactOrbOfSilt))
        || ((school & eSchoolFire) && IsWieldingArtifact(eArtifactOrbOfTempestuousFire))
        || ((school & eSchoolWater) && IsWieldingArtifact(eArtifactOrbOfDrivingRain))) {
        value = value * Era::elementalOrb(*this);
    }
    value = GetSorceryFactor() * value;
    if (target_army)
        value = static_cast<float>(Era::spellSpecialty(*this, spell,
                    GetHeroSpellBonus(spell, target_army->sMonInfo.level,
                                      static_cast<i32>(value))))
                + value;
    return static_cast<i32>(value);
}

i16 hero::get_primary_skill_total() const
{
    i16 skill;
    i16 total = 0;
    for (skill = 0; skill < kNumPrimarySkills; ++skill) {
        total += GetPrimarySkill(skill);
    }
    // ArchBugFixes.era (0x100010F8) tests the active player's local flag.
    if (Era::engineRepairs() && gpCurPlayer && !gpCurPlayer->isLocal)
        total = total < 0 ? 0 : (total > 380 ? 380 : total);
    return total;
}

void hero::Fly(i32 level)
{
    flightLevel = static_cast<TSkillMastery>(level);
    UseSpell(GetManaCost(eSpellFlight));
}

i32 hero::get_combat_speed_bonus() const
{
    i32 bonus = 0;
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

i32 hero::get_hit_point_bonus(TCreatureType creatureType) const
{
    i32 bonus = 0;
    if (IsWieldingArtifact(eArtifactRingOfVitality))
        bonus++;
    if (IsWieldingArtifact(eArtifactRingOfLife))
        bonus++;
    if (IsWieldingArtifact(eArtifactVialOfLifeblood))
        bonus += 2;
    if ((akCreatureTypeTraits[creatureType].attributes & creatureAlive)
        && IsWieldingArtifact(eArtifactElixirOfLife))
        bonus += akCreatureTypeTraits[creatureType].hitPoints / 4;
    // Forecasts and deployed armies receive the same ring and First Aid bonuses.
    return Era::hitPointBonus(this, creatureType, bonus);
}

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

void hero::WalkOnWater(i32 level)
{
    waterWalkLevel = static_cast<TSkillMastery>(level);
}

TSkillMastery hero::get_identify_level() const
{
    if (identifyLevel < eMasteryExpert
        && heroArmy.get_creature_total(eCreatureRogue) != 0)
        return eMasteryExpert;
    return identifyLevel;
}

// Never read.
// Storage for minRange.
bool hero::IsInIdentifyRange(const type_point& location) const
{
    TSkillMastery identifyMastery = get_identify_level();
    i32 range = GetPrimarySkill(ePriSkillPower)
        * akSpellTraits[eSpellIdentify].m_mastery_bonus[identifyMastery];
    const i32 minRange = 3;
    if (range < minRange)
        range = minRange;

    if (mapZ == location.z) {
        if (location.DistanceSquared(type_point(mapX, mapY, mapZ)) < range * range)
            return true;
    }
    return false;
}

bool hero::IsMobile() const
{
    NewmapCell* cell = gpAdvManager->GetCell(get_location());
    i32 cost;
    if (flags & HERO_FLAG_IN_BOAT)
        cost = MinimumTerrainCost(
            cell, currMobility, get_secondary_skill(eSecSkillPathfinding), eMasteryInvalid, eMasteryInvalid,
            heroArmy.get_creature_total(eCreatureNomad) > 0, this);
    else
        cost = MinimumTerrainCost(
            cell, currMobility, get_secondary_skill(eSecSkillPathfinding),
            flightLevel, waterWalkLevel,
            heroArmy.get_creature_total(eCreatureNomad) > 0, this);
    return currMobility >= cost;
}

i32 hero::GetHeroSpellBonus(SpellID spell_id, i32 target_level, i32 value) const
{
    // By the target's level 0 to 6: spell_bonus is 3 - level / 2 and
    // slayer_bonus is 4 - level, never below 0.
    static const i32 spell_bonus[kNumCreatureLevels] = { 3, 3, 2, 2, 1, 1, 0 };
    static const i32 slayer_bonus[kNumCreatureLevels] = { 4, 3, 2, 1, 0, 0, 0 };
    assert(id >= 0);
    assert(id < sizeof(akHeroSpecificAbilities)
        / sizeof(akHeroSpecificAbilities[0]));
    i32 bonus = 0;
    if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySpell
        && akHeroSpecificAbilities[id].m_subject == spell_id) {
        switch (spell_id) {
        case eSpellBloodLust:
        case eSpellPrecision:
        case eSpellWeakness:
        case eSpellToughSkin:
        case eSpellPrayer:
        case eSpellTailWind:
            // The bonus has tapered to zero by the last standard tier.
            // WoG also sends higher tiers and units without a level.
            if (u32(target_level) < kNumCreatureLevels)
                bonus = spell_bonus[target_level];
            break;
        case eSpellSlayer:
            if (u32(target_level) < kNumCreatureLevels)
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
            if (target_level >= 0) {
                const i32 ordinary = static_cast<i32>(ceil(value * (Level / (target_level + 1)) * 0.03));
                bonus = Era::specialtyAmount(*this, value, ordinary, target_level);
            }
            break;
        }
    }
    return bonus;
}

void hero::applyCreatureStatBonuses(TCreatureType creatureType,
                           TCreatureTypeTraits* traits, bool battle) const
{
    const THeroSpecificAbility& ability = akHeroSpecificAbilities[id];
    const bool specialist = ability.m_type == eHeroAbilityDragons
        ? (akCreatureTypeTraits[creatureType].attributes & creatureDragon) != 0
        : (ability.m_type == eHeroAbilityCreature || ability.m_type == eHeroAbilityCreatureUniversal)
            && Era::specialCreature(ability.m_creature, creatureType);
    const bool replaced = Era::troopStats(*this, creatureType, specialist, battle, *traits);
    traits->attackSkill += GetPrimarySkill(ePriSkillAttack);
    traits->defenseSkill += GetPrimarySkill(ePriSkillDefense);

    if (IsWieldingArtifact(eArtifactVialOfDragonBlood)
        && (traits->attributes & creatureDragon)) {
        traits->attackSkill += g_vialOfDragonBloodBonus;
        traits->defenseSkill += g_vialOfDragonBloodBonus;
    }

    switch (ability.m_type) {
    case eHeroAbilityCreature:
    case eHeroAbilityCreatureUniversal: {
        if (specialist) {
            // The scripts change only the bonuses that grow with the level (0x4E6515).
            if (ability.m_type == eHeroAbilityCreature && replaced)
                break;
            if (ability.m_type == eHeroAbilityCreature) {
                // A tier-3 specialist gets another 5 percent every three
                // hero levels. With base Attack 8, the bonus rounds up
                // from 0.8 to 1 at level 8 and from 1.2 to 2 at level 9.
                double scale = Level / (traits->level + 1) * 0.05;
                traits->attackSkill = static_cast<i32>(
                    traits->attackSkill
                    + ceil(akCreatureTypeTraits[creatureType].attackSkill * scale));
                traits->defenseSkill = static_cast<i32>(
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
    if (traits->speed)
        traits->speed += Era::battleSpeed(*this, creatureType, traits->speed);
    traits->hitPoints += get_hit_point_bonus(creatureType);
}

// Never called.
// Clear all artifacts except the spellbook and catapult.
void hero::reset_artifacts()
{
    i32 slot;
    type_artifact artifact;
    for (slot = 0;
         slot < static_cast<i32>(sizeof(equipped) / sizeof(equipped[0]));
         ++slot) {
        artifact = equipped[slot];
        if (artifact.type != eArtifactNone
            && artifact.type != eArtifactSpellbook
            && artifact.type != eArtifactCatapult) {
            remove_artifact(TArtifactSlot(slot));
        }
    }
    for (i32 i = HERO_BACKPACK_CAPACITY - 1; i >= 0; --i) {
        artifact = backpack[i];
        if (artifact.type != eArtifactNone) {
            remove_backpack_artifact(static_cast<i16>(i));
        }
    }
}

template
const i32& t_limit(const i32& minimum, const i32& value, const i32& maximum);
