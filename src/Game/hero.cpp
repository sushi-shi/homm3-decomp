#include "text.h"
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

type_artifact holding_artifact;
int stables_bonus;

static hero* g_currentHero;
int g_heroScreenHeroPosition;
int gbNoDismiss;
int iOrigHeroViewID;
THeroScreenWindow* heroWin;
int divideStatus;

type_movement_constants move_constants;

static type_ballistics_traits g_ballisticsTraits[4];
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
    { eHeroAbilitySpeed, { 2 } },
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
const THeroSpecificAbility (&akHeroSpecificAbilities)[kNumHeroes] =
    g_heroSpecificAbilitiesImp;
const type_ballistics_traits (&const_ballistics_traits)[4] =
    g_ballisticsTraits;
// Experience needed to REACH each level, levels 1..12.
static short g_experienceForLevel[12] = {
    0, 1000, 2000, 3200, 4600, 6200,
    8000, 10000, 12200, 14700, 17500, 20600
};
// Per-campaign disabled secondary skills, one byte per TSecondarySkill.
// - Read only through
// get_skill_award's campaign arm, where it REPLACES the scenario's own
// gpGame->m_ssDisabled row.
static char g_campaignDisabledSkills[kNumSecSkills] = {
    0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 1, 1, 0,
    1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 0, 0
};

// One row per artifact: the combination walks below read rows 0..143.
const signed char g_artifactPrimarySkillBonuses[kNumArtifacts][4] = {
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

// The per-mastery skill rows (luck_bonus .. firstaid_factor) and the two
// spell-specialty ladders are function-local statics of their getters.
static const int g_fifthLevelSpell = 5;
// SetWinText loads this text bank for the hero screen.
static const int g_heroScreenWinText = 6;
// hero::applyCreatureStatBonuses's source-private values. The Vial of
// Dragon Blood gives +5 attack and +5 defense to dragons (creatureDragon,
// NH3API's CF_DRAGON); hero 155 is the one hero whose universal-creature
// specialty also grants +1 speed - NH3API names him Xeron.
static const int g_vialOfDragonBloodBonus = 5;

void SetWinText(heroWindow* win, int winId);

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

    for (int i = 2; i < kNumHeroes + 2; i++) {
        const TSpreadsheetResource::TStringVector& row = text->GetRow(i);
        g_heroSpecificAbilitiesImp[i - 2].m_shortText = row[0];
        g_heroSpecificAbilitiesImp[i - 2].m_mediumText = row[1];
        g_heroSpecificAbilitiesImp[i - 2].m_longText = row[2];
    }
    return true;
}

inline const char* hero::GetSpecificAbilityText()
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

    if (resource->GetNumberOfRows() < 23) {
        ResourceManager::Dispose(resource);
        return false;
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
    stables_bonus = atoi(resource->GetRow(i++)[5]);
    move_constants.m_lighthouseBonus = atoi(resource->GetRow(i)[5]);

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

type_obscuring_object::type_obscuring_object()
{
    initialize();
}

mine* type_obscuring_object::get_obscured_mine() const
{
    if (valid && type == MINE && was_trigger)
        return gpGame->GetMine(extra_info);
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
}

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

// 444/445 are the unbraced `if (valid) return;` guard (scope depth 1 -> 2,
// both closed before 449, whose statements sit at depth 0), and 459 -> 464/465
// a braced town update (depth 1 -> 3) with GetTown's row on 464 and the
// store's on 465. That is one statement written over two lines.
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
    cell->is_trigger = 1;
    cell->type = new_type;
    cell->extraInfo = id;

    if (type == TOWN && was_trigger) {
        gpGame->GetTown(extra_info)
            ->occupyingHero = id;
    }
}

void type_obscuring_object::restore_cell()
{
    if (valid) {
        NewmapCell* cell = gpGame->get_cell(obscured_location);
        valid = false;
        cell->type = type;
        cell->is_trigger = was_trigger;
        cell->extraInfo = extra_info;

        if (type == TOWN && was_trigger)
            gpGame->GetTown(extra_info)->occupyingHero = -1;
    }
}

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

void hero::hire(int iPlayer, type_point point)
{
    playerData* pPlayer = &gpGame->player[iPlayer];
    int recruitSlot = 0;
    while (pPlayer->recruits[recruitSlot] != id)
        recruitSlot++;

    pPlayer->resources[GOLD] =
        pPlayer->resources[GOLD] - gHeroGoldCost;
    PlaceInMap(iPlayer, point, true);
    gpGame->replace_recruit(iPlayer, recruitSlot);
}

void hero::PlaceInMap(int iPlayer, type_point point, bool reset_flags)
{
    playerData* player = &gpGame->player[iPlayer];
    gpGame->record_show_hero(this, static_cast<signed char>(iPlayer),
                             point, false);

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

    CMCRecruitHero change(id, point, giCurPlayer);
    SendMapChange(&change);
}

// save's twin, field for field and in the same order. Three SAVE-VERSION gates are the
// only asymmetry, and each is a real format migration:
// Only type_obscuring_object::load's result is checked; every scalar Read is unchecked.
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
        infile->read(m_lockedSlotCounts, sizeof(m_lockedSlotCounts));

    IsSleeping = readValue<unsigned char>(infile) != 0;

    TownSpecialGrantedMask = readPackedBits<48>(infile);
    return 0;
}

// The record serialiser. Typed scratch locals carry every scalar into the
// stream, so the write widths are independent of the member widths (the
// byte writes of `sex`, `id`, `heroClass`, `disguiseLevel`, `flightLevel`,
// `waterWalkLevel` and `identifyLevel` truncate four-byte members).

// Only the leading type_obscuring_object::save is checked; every
// hero-level Write ignores its result and the body always returns 0.
// The custom name goes out as its length followed by c_str()'s bytes.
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
    outfile->write(m_lockedSlotCounts, sizeof(m_lockedSlotCounts));

    writeValue(outfile, static_cast<unsigned char>(IsSleeping));

    writePackedBits(outfile, TownSpecialGrantedMask);
    return 0;
}

// The base and the four constructed members run in declaration order; the
// body then re-clears the identity band and also writes the two hero-SCREEN
// globals (the window pointer HeroView news up and the selected army slot).

// Identity fields are assigned before coordinates; the artifact fills pass
// eArtifactNone to std::fill_n.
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
    std::fill_n(m_lockedSlotCounts, sizeof(m_lockedSlotCounts), static_cast<unsigned char>(0));
    std::fill_n(backpack, 64, eArtifactNone);
    TownSpecialGrantedMask.reset();

    heroWin = NULL;
    giHeroScreenSrcIndex = -1;
    IsSleeping = 0;
}

void hero::initialize(short index)
{
    const TSex& initialSex = akHeroTraits[index].m_sex;

    type_obscuring_object::initialize();
    std::fill_n(in_spellbook, sizeof(in_spellbook),
                static_cast<unsigned char>(0));
    std::fill_n(available_spells, sizeof(available_spells),
                static_cast<unsigned char>(0));

    short i;
    std::fill_n(equipped, kNumArtifactSlots + 1, eArtifactNone);

    std::fill_n(m_lockedSlotCounts, sizeof(m_lockedSlotCounts), 0);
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
    if (akHeroTraits[index].m_startingSpell != eSpellNone)
        AddSpell(akHeroTraits[index].m_startingSpell);

    aggression = static_cast<float>(Random(75, 100)) *
                akHeroClassTraits[hero_class].m_aggression /
                static_cast<float>(Random(100, 125));

    equipped[eArtifactSlotWarMachine4].type = eArtifactCatapult;
    for (i = 0; i < static_cast<int>(sizeof(heroArmy.armies) / sizeof(heroArmy.armies[0])); ++i)
        heroArmy.armies[i] = eCreatureNone;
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

// Copies one map/scenario setup record into the hero; its single caller
// walks the 156 records.

// Complete moved map-hero setup from the game.cpp free function into this
// hero member.
void hero::initialize_hero(const HeroExtra* setup)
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
                heroArmy.armies[i] = setup->armies[i];
            else
                heroArmy.armies[i] = eCreatureNone;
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
            && gpGame->sCampaign.isCurrentScenario(CAMPAIGN_BLOOD, GAME_SCENARIO_3)) {
            int level = gpGame->GetHero(eHeroMutare)->Level
                       + SCampaign::MUTARE_START_LEVEL_BONUS;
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
const char* hero::getClassName()
{
    if (id == eHeroGem && gbInCampaign &&
        gpGame->sCampaign.iCurrentCampaign == CAMPAIGN_GEM)
        return GameText->GetText(GENERAL_TEXT_SORCERESS_CLASS_NAME);
    return akHeroClassTraits[hero_class].m_name;
}

// The custom name when its flag is set; otherwise the shared name table
// entry, but only while the live name still equals the akHeroTraits default.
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

bool hero::belongs_to_human() const
{
    if (playerOwner < 0)
        return false;
    return gpGame->IsHuman(playerOwner) != 0;
}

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

// Complete returns in AL.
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

// Complete returns in AL; the recursive call tests AL.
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
    for (int slot = 0; slot < kNumArtifactSlots + 1; slot++) {
        if (equipped[slot].type == artifact) {
            remove_artifact(slot);
            return;
        }
    }
}

void hero::UseSpell(int cost)
{
    int remainingMana = max(mana - cost, 0);
    mana = remainingMana;
    if (gpAdvManager->status == baseManager::STATUS_ACTIVE &&
        gpCurPlayer->IsLocalHuman())
        gpAdvManager->advWindow->UpdateHeroLocator(-1, true, true);
}

void hero::AddSpell(int whichSpell)
{
    in_spellbook[whichSpell] = true;
    available_spells[whichSpell] = true;
}

std::bitset<kNumSpells> mark_spells(TSpellSchool school)
{
    std::bitset<kNumSpells> granted;
    for (int spell = 0; spell < kNumSpells; spell++) {
        if ((akSpellTraits[spell].m_school & school) != 0)
            granted[spell] = true;
    }
    return granted;
}

// Eight real cases.

// The four Tome arms build a separate bitset and copy-assign it into the
// result; the level arm and the four literal arms write the result in
// place. All four Tome arms are written identically.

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

void hero::update_spell_list()
{
    std::copy(in_spellbook, in_spellbook + kNumSpells, available_spells);

    for (int slot = 0; slot < kNumArtifactSlots + 1; ++slot) {
        type_artifact current = equipped[slot];
        int artifactId = current.type;
        long extra = current.spell;
        if (artifactId != eArtifactNone) {
            if (artifactId == eArtifactSpellScroll) {
                available_spells[extra] = true;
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

void hero::HeroScreenUpdate()
{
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
    heroWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                  heroWindow::MAX_WIDGET_ID);
}

// One message local, a seven-army-slot loop, and the same
// empty/populated/selected widget branches. Seven army slots, widget ids
// 0x44..0x4a, each with an icon at id-14, a count text at id-7 and the slot
// itself.

// The selected-widget ID is named.
void hero::UpdateArmies()
{
    message msg;
    msg.id = MESSAGE_WIDGET;

    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (heroArmy.armies[slot] == eCreatureNone) {
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.codeY = slot + 0x36;
            msg.extra = widget::WIDGET_DRAWN;
            heroWin->BroadcastMessage(msg);
            msg.codeY = slot + 0x3d;
            heroWin->BroadcastMessage(msg);
            if (divideStatus)
                msg.codeX = widget::WIDGET_SET_STATUS;
            msg.codeY = slot + 0x44;
            heroWin->BroadcastMessage(msg);
            continue;
        }

        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = slot + 0x36;
        msg.extra = heroArmy.armies[slot] + 2;
        heroWin->BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        heroWin->BroadcastMessage(msg);

        sprintf(gText, "%d", heroArmy.numTroops[slot]);
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = slot + 0x3d;
        msg.extra = reinterpret_cast<int>(gText);
        heroWin->BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        heroWin->BroadcastMessage(msg);

        int widgetId = slot + 0x44;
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

// Reads both arguments and passes gStatDesc plus the quick/normal dialog
// type to NormalDialog.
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
void hero::ViewArtifact(const type_artifact& artifact, int isQuickView)
{
    if (artifact.type == eArtifactSpellScroll)
        NormalDialog(artifact.get_description().c_str(),
                     isQuickView ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                 : hero::PRIMARY_STAT_DIALOG_TYPE,
                     -1, PRIMARY_STAT_DIALOG_Y, RES_SPELL, artifact.spell,
                     -1, 0, -1, 0, -1, 0);
    else
        NormalDialog(artifact.get_description().c_str(),
                     isQuickView ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                 : hero::PRIMARY_STAT_DIALOG_TYPE,
                     -1, PRIMARY_STAT_DIALOG_Y, -1, 0, -1, 0, -1, 0,
                     -1, 0);
}

int hero::showDisassembleArtifactDialog(int artifact)
{
    // Complete's combination prompt receives an integer id.
    type_artifact record(static_cast<TArtifact>(artifact));
    std::string text = record.get_description();
    text += "\n\n";
    text += GameText->GetText(GENERAL_TEXT_COMBINATION_ARTIFACT_DISASSEMBLY_PROMPT);
    NormalDialog(text.c_str(), NORMAL_DIALOG_YESNO, -1, PRIMARY_STAT_DIALOG_Y,
                 -1, 0, -1, 0, -1, 0, -1, 0);
    return gpWindowManager->dialogReturn;
}

// It reads the component's targetCombo, describes the ASSEMBLED artifact,
// and asks general text 733 - the same prompt
// hero::offerCombinationArtifactAssembly uses - with the assembled
// artifact's name formatted in and its icon shown beside the question. The
// record describes the COMPONENT, not the assembled artifact.
int hero::showAssembleArtifactDialog(int artifact)
{
    int assembled =
        g_combinationArtifacts[akArtifactTraits[artifact].m_targetCombo]
            .m_artifactId;
    std::string text =
        type_artifact(static_cast<TArtifact>(artifact))
            .get_description();
    text += "\n\n";
    text += format_string((*GameText)[GENERAL_TEXT_COMBINATION_ARTIFACT_ASSEMBLY_PROMPT_FORMAT],
                          akArtifactTraits[assembled].m_name);
    NormalDialog(text.c_str(), NORMAL_DIALOG_YESNO, -1, PRIMARY_STAT_DIALOG_Y,
                 RES_ARTIFACT, assembled, -1, 0, -1, 0, -1, 0);
    return gpWindowManager->dialogReturn;
}

// Complete releases the visited town slot before broadcasting death.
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
    if (player->currHero == id) {
        player->currHero = -1;
        if (giCurPlayer == playerOwner)
            gpAdvManager->cursorVisible = false;
        if (oldOwner == giCurPlayer)
            gpAdvManager->bCurHeroMobile = false;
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

int hero::GetExperienceIncrement(int level)
{
    return GetExperience(level + 1) - GetExperience(level);
}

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

void hero::ApplyBattleLossTemps()
{
    ApplyBattleWinTemps();
}

TSecondarySkill AI_choose_secondary_skill(const hero* our_hero,
                                          TSecondarySkill first,
                                          TSecondarySkill second,
                                          bool complex_choice);

static TSecondarySkill get_skill_award(const hero* current_hero,
                                       TSkillMastery min_level,
                                       TSkillMastery max_level,
                                       TSecondarySkill excluded);

bool hero::isLevelUpCampaignOverride() const
{
    if (!gbInCampaign)
        return false;
    if (gpGame->sCampaign.iCurrentCampaign != CAMPAIGN_YOG)
        return false;
    return id == eHeroSolmyr;
}

// The level-up loop. Three TLevelUpWindow locals live in three mutually
// exclusive arms. The magic-school test on skills[0] really is made twice -
// once before skills[1] is drawn and again inside the two-entry loop. The
// inner braces in the third arm matter: that window's destructor runs before
// the dialogReturn chain, where the second arm's GiveSS runs inside its
// window's lifetime. The primary-skill roll reseeds from the level and
// iLevelSeed.
void hero::CheckLevel()
{
    int new_level = GetLevel(experience);
    if (Level != new_level) {
        while (Level < new_level) {
            Level = Level + 1;
            sprintf(gText,
                    (*GameText)[GENERAL_TEXT_LEVEL_UP_TITLE_FORMAT],
                    name);
            SRand(static_cast<unsigned>(Level) * 214013
                  + iLevelSeed * 156823 + 154079);

            int roll = SRandom(1, 100);
            int stat = 0;
            const char* chances;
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
                    gpCurPlayer->IsLocalHuman();

                if (skills[0] == eSecSkillNone) {
                    TLevelUpWindow level_up_window(this, stat, -1, -1);
                    if (gpGame->IsMultiplayer() &&
                        g_turnDuration.IsExpired())
                        giDialogTimeout = 15000;
                    level_up_window.DoModal(false);
                } else if (skills[1] == eSecSkillNone) {
                    TLevelUpWindow level_up_window(
                        this, stat,
                        skills[0] * 3 + 3 + SSLevel[skills[0]], -1);
                    if (gpGame->IsMultiplayer() &&
                        g_turnDuration.IsExpired())
                        giDialogTimeout = 15000;
                    level_up_window.DoModal(false);
                    GiveSS(skills[0], 1);
                } else {
                    sprintf(text,
                            (*GameText)[GENERAL_TEXT_LEVEL_UP_CHOICE_FORMAT],
                            gSecondarySkillLevels[SSLevel[skills[0]]],
                            akSSkillTraits[skills[0]].m_name,
                            gSecondarySkillLevels[SSLevel[skills[1]]],
                            akSSkillTraits[skills[1]].m_name);
                    strcat(gText, text);
                    {
                        TLevelUpWindow level_up_window(
                            this, stat,
                            skills[0] * 3 + 3 + SSLevel[skills[0]],
                            skills[1] * 3 + 3 + SSLevel[skills[1]]);
                        if (gpGame->IsMultiplayer() &&
                            g_turnDuration.IsExpired())
                            giDialogTimeout = 15000;
                        level_up_window.DoModal(false);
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
        Level = new_level;
    }
}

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

// The campaign gate is the ordinary hero::isLevelUpCampaignOverride
// member.
static TSecondarySkill get_skill_award(const hero* current_hero, TSkillMastery min_level, TSkillMastery max_level, TSecondarySkill excluded)
{
    static TSecondarySkill schools[kNumSpellSchools] = {
        eSecSkillSchoolOfFireMagic, eSecSkillSchoolOfAirMagic,
        eSecSkillSchoolOfWaterMagic, eSecSkillSchoolOfEarthMagic
    };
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
    long levels_between_schools;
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

    if (current_hero->lastWisdom + wisdomGap <= current_hero->Level &&
        current_hero->get_secondary_skill(eSecSkillWisdom) < max_level &&
        current_hero->get_secondary_skill(eSecSkillWisdom) >= min_level &&
        excluded != eSecSkillWisdom &&
        !skillDisabled[eSecSkillWisdom])
        return eSecSkillWisdom;

    int i;
    if (current_hero->last_magic_school_level + levels_between_schools <=
            current_hero->Level &&
        excluded != eSecSkillSchoolOfFireMagic &&
        excluded != eSecSkillSchoolOfAirMagic &&
        excluded != eSecSkillSchoolOfWaterMagic &&
        excluded != eSecSkillSchoolOfEarthMagic) {
        int schoolTotal = 0;
        for (i = 0; i < kNumSpellSchools; i++) {
            TSecondarySkill school = schools[i];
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
                TSecondarySkill school = schools[i];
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

// The message constructor owns zero initialization.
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

void THeroScreenWindow::update_slot(TArtifactSlot slot)
{
    TArtifact artifact = TArtifact(g_currentHero->get_artifact(slot).type);
    if (artifact == eArtifactNone) {
        int slotType = akArtifactSlotTraits[slot].m_type;
        unsigned int remaining = g_currentHero->m_lockedSlotCounts[slotType];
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

    if (holding_artifact.type != eArtifactNone
        && g_currentHero->canReplaceArtifactInSlot(
               holding_artifact.type, slot)) {
        update_artifact_slot(slot + 0x15, artifact);
        update_artifact_slot(slot + 2, TArtifact(0x90));
    } else {
        update_artifact_slot(slot + 0x15, eArtifactNone);
        update_artifact_slot(slot + 2, artifact);
    }
}

void THeroScreenWindow::update_all_slots()
{
    for (long slot = ARTIFACT_SLOT_FIRST;
         slot < ARTIFACT_SLOT_COUNT; slot++)
        update_slot(TArtifactSlot(slot));
}

inline void UpdateBackpackItem(int i)
{
    update_artifact_slot(i + 0x28,
                       TArtifact(g_currentHero->get_backpack(i).type));
}

void UpdateBackpack()
{
    message msg;
    msg.codeX = 0;
    msg.codeY = 0;
    msg.qualifier = 0;
    msg.mouseX = 0;
    msg.mouseY = 0;
    msg.extra = 0;
    msg.window = NULL;
    msg.id = MESSAGE_WIDGET;

    for (int i = 0; i < 5; i++)
        UpdateBackpackItem(i);

    msg.codeX = g_currentHero->get_last_backpack_index() + 1 > 5
                       ? widget::WIDGET_CLEAR_STATUS
                       : widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_DIMMED_NODRAW;
    msg.codeY = 0x4d;
    heroWin->BroadcastMessage(msg);
    msg.codeY = 0x4e;
    heroWin->BroadcastMessage(msg);

    msg.codeX = g_currentHero->get_last_backpack_index() + 1 > 5
                       ? widget::WIDGET_SET_STATUS
                       : widget::WIDGET_CLEAR_STATUS;
    msg.extra = widget::WIDGET_ACTIVE;
    msg.codeY = 0x4d;
    heroWin->BroadcastMessage(msg);
    msg.codeY = 0x4e;
    heroWin->BroadcastMessage(msg);
}

void type_artifact::get_rollover_text(char* buffer) const
{
    if (type == eArtifactNone)
        strcpy(buffer, cHeroScreen[11]);
    else if (type == eArtifactSpellbook)
        strcpy(buffer, cHeroScreen[14]);
    else
        sprintf(buffer, cHeroScreen[15],
                akArtifactTraits[type].m_name);
}

// Everything but a SPELL SCROLL returns the traits description straight
// into the return slot. A scroll's description carries a `[...]`
// placeholder, and the body walks it by hand: copy up to the '[', splice
// in akSpellTraits[spell].name, skip to the ']' and append whatever
// follows.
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

void THeroScreenWindow::UpdateHeroScreenStatusBar(message* msg)
{
    if (holding_artifact.type != eArtifactNone)
        return;

    switch (msg->codeY) {
    case PRIMARY_SKILL_0_ID:
    case PRIMARY_SKILL_1_ID:
    case PRIMARY_SKILL_2_ID:
    case PRIMARY_SKILL_3_ID:
        sprintf(gText, cHeroScreen[1],
                gStatNames[msg->codeY - PRIMARY_SKILL_0_ID]);
        break;

    case PORTRAIT_ID:
        sprintf(gText,
                GameText->GetText(GENERAL_TEXT_HERO_ROLLOVER_FORMAT),
                g_currentHero->name, g_currentHero->getClassName());
        break;

    case MORALE_ID:
        if (g_currentHero->GetMorale(NULL, false, true) > 0)
            strcpy(gText, cHeroScreen[3]);
        else if (g_currentHero->GetMorale(NULL, false, true) == 0)
            strcpy(gText, cHeroScreen[4]);
        else
            strcpy(gText, cHeroScreen[5]);
        break;

    case LUCK_ID:
        if (g_currentHero->GetLuck(NULL, false, true) > 0)
            strcpy(gText, cHeroScreen[6]);
        else if (g_currentHero->GetLuck(NULL, false, true) == 0)
            strcpy(gText, cHeroScreen[7]);
        else
            strcpy(gText, cHeroScreen[8]);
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
            if (g_currentHero->heroArmy.armies[slot] != eCreatureNone)
                sprintf(gText, cHeroScreen[10],
                        GetArmyName(g_currentHero->heroArmy.armies[slot], 1));
            else
                strcpy(gText, cHeroScreen[11]);
        } else if (giHeroScreenSrcIndex == slot) {
            sprintf(gText, cHeroScreen[10],
                    GetArmyName(g_currentHero->heroArmy.armies[slot], 1));
        } else if (castleOpen != 0) {
            if (g_currentHero->heroArmy.armies[slot] != eCreatureNone)
                sprintf(gText, cHeroScreen[10],
                        GetArmyName(g_currentHero->heroArmy.armies[slot], 1));
            else
                strcpy(gText, cHeroScreen[11]);
        } else if (g_currentHero->heroArmy.armies[slot] == eCreatureNone) {
            if (divideStatus)
                sprintf(gText, cHeroScreen[20],
                        GetArmyName(g_currentHero->heroArmy.armies[
                                        giHeroScreenSrcIndex],
                                    2));
            else
                sprintf(gText, cHeroScreen[12],
                        GetArmyName(g_currentHero->heroArmy.armies[
                                        giHeroScreenSrcIndex],
                                    2));
        } else if (g_currentHero->heroArmy.armies[slot]
                   == g_currentHero->heroArmy.armies[giHeroScreenSrcIndex]) {
            sprintf(gText, cHeroScreen[19],
                    GetArmyName(g_currentHero->heroArmy.armies[slot], 2));
        } else {
            sprintf(gText, cHeroScreen[13],
                    GetArmyName(g_currentHero->heroArmy.armies[
                                    giHeroScreenSrcIndex],
                                1),
                    GetArmyName(g_currentHero->heroArmy.armies[slot], 1));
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
        strcpy(gText, cHeroScreen[27]);
        break;

    case EXPERIENCE_LABEL_ID:
    case EXPERIENCE_TEXT_ID:
    case EXPERIENCE_ICON_ID:
        strcpy(gText, cHeroScreen[9]);
        break;

    case MANA_LABEL_ID:
    case MANA_TEXT_ID:
    case MANA_ICON_ID:
        strcpy(gText, cHeroScreen[22]);
        break;

    case FORMATION_LOOSE_ID:
        strcpy(gText, cHeroScreen[23]);
        break;

    case FORMATION_TIGHT_ID:
        strcpy(gText, cHeroScreen[24]);
        break;

    case TACTICS_ID:
        if (g_currentHero->formation & hero::PlacementFormation)
            strcpy(gText, cHeroScreen[25]);
        else
            strcpy(gText, cHeroScreen[26]);
        break;

    case SPLIT_ID:
        sprintf(gText, cHeroScreen[20],
                GameText->GetText(GENERAL_TEXT_GENERIC_CREATURE_PLURAL));
        break;

    case QUEST_LOG_ID:
        strcpy(gText, cHeroScreen[0]);
        break;

    case DISMISS_ID:
        sprintf(gText, cHeroScreen[16],
                g_currentHero->name, g_currentHero->getClassName());
        break;

    case EXIT_ID:
        strcpy(gText, cHeroScreen[17]);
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
            sprintf(gText, cHeroScreen[21],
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

static void handle_artifact_click(long code, unsigned char right_mouse)
{
    long slot = code - THeroScreenWindow::ARTIFACT_SLOT_0_ID;
    type_artifact old_artifact = g_currentHero->get_artifact(TArtifactSlot(slot));

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type != eArtifactNone) {
            if (right_mouse) {
                if (gpGame->getGameVersion() >= 2) {
                    int comboType =
                        akArtifactTraits[old_artifact.type].m_comboType;
                    int targetCombo =
                        akArtifactTraits[old_artifact.type].m_targetCombo;
                    if (comboType != -1) {
                        if (g_currentHero->showDisassembleArtifactDialog(
                                old_artifact.type)
                            == DIALOG_RETURN_ACCEPT) {
                            g_currentHero->disassembleCombinationArtifact(slot);
                            g_currentHero->UpdateStats();
                            heroWin->update_all_slots();
                            heroWin->DrawWindow(
                                true, heroWindow::MIN_WIDGET_ID,
                                heroWindow::MAX_WIDGET_ID);
                        }
                        return;
                    }
                    if (targetCombo != -1) {
                        if (g_currentHero->hasCombinationArtifactComponents(targetCombo)) {
                            if (g_currentHero->showAssembleArtifactDialog(
                                    old_artifact.type)
                                == DIALOG_RETURN_ACCEPT) {
                                g_currentHero->assembleCombinationArtifact(targetCombo,
                                                               slot);
                                g_currentHero->UpdateStats();
                                heroWin->update_all_slots();
                                heroWin->DrawWindow(
                                    true, heroWindow::MIN_WIDGET_ID,
                                    heroWindow::MAX_WIDGET_ID);
                            }
                            return;
                        }
                    }
                    g_currentHero->ViewArtifact(old_artifact, right_mouse);
                } else {
                    g_currentHero->ViewArtifact(old_artifact, right_mouse);
                }
            } else if (slot == eArtifactSlotSpellbook) {
                TSpellbookWindow spell_book_window(
                    *g_currentHero, NULL, TSpellbookWindow::eContextNeither,
                    g_currentHero->get_special_terrain());
                spell_book_window.DoModal(false);
            } else if (slot == eArtifactSlotWarMachine4) {
                NormalDialog(
                    GameText->GetText(GENERAL_TEXT_CATAPULT_MUST_BE_EQUIPPED),
                    NORMAL_DIALOG_DEFAULT, -1, -1, RES_ARTIFACT, 3, -1, 0, -1,
                    0, -1, 0);
            } else if (gpCurPlayer->IsLocalHuman()) {
                holding_artifact = old_artifact;
                g_currentHero->remove_artifact(slot);
                g_currentHero->UpdateStats();
                heroWin->update_all_slots();
                heroWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                               heroWindow::MAX_WIDGET_ID);
                gpMouseManager->SetPointer(
                    holding_artifact.type,
                    mouseManager::ARTIFACT_SET);
            }
        }
    } else if (!right_mouse && g_currentHero->canReplaceArtifactInSlot(
                holding_artifact.type, slot)) {
        if (old_artifact.type == eArtifactNone) {
            g_currentHero->equip_artifact(
                holding_artifact, slot);
            if (gpGame->getGameVersion() >= 2)
                g_currentHero->offerCombinationArtifactAssembly(slot);
            g_currentHero->UpdateStats();
            holding_artifact.type = eArtifactNone;
            heroWin->update_all_slots();
            heroWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                           heroWindow::MAX_WIDGET_ID);
            gpMouseManager->SetPointer(0,
                                       mouseManager::DEFAULT_SET);
        } else {
            g_currentHero->remove_artifact(slot);
            g_currentHero->equip_artifact(
                holding_artifact, slot);
            if (gpGame->getGameVersion() >= 2)
                g_currentHero->offerCombinationArtifactAssembly(slot);
            g_currentHero->UpdateStats();
            holding_artifact = old_artifact;
            heroWin->update_all_slots();
            heroWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                           heroWindow::MAX_WIDGET_ID);
            gpMouseManager->SetPointer(
                holding_artifact.type,
                mouseManager::ARTIFACT_SET);
        }
    }
}

long hero::get_last_backpack_index() const
{
    for (long slot = HERO_BACKPACK_CAPACITY; slot--; ) {
        if (backpack[slot].type != eArtifactNone)
            return slot;
    }
    return -1;
}

void hero::rotate_backpack_left()
{
    long last = get_last_backpack_index();
    if (last < 0)
        return;
    type_artifact temp = backpack[last];
    for (long slot = last; slot > 0; slot--)
        backpack[slot] = backpack[slot - 1];
    backpack[0] = temp;
}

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

bool hero::hasCombinationArtifactComponents(int combination)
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

bool hero::assembleCombinationArtifact(int combination, long slot)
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
        // The Complete combination table stores the added artifact ordinal.
        type_artifact(static_cast<TArtifact>(g_combinationArtifacts[combination].m_artifactId)),
        -1);
}

void hero::disassembleCombinationArtifact(long slot)
{
    int combination =
        akArtifactTraits[equipped[slot].type].m_comboType;
    remove_artifact(slot);

    const std::bitset<kNumArtifacts>& components =
        g_combinationArtifacts[combination].m_components;
    for (int artifactId = 0; artifactId < kNumArtifacts; artifactId++) {
        if (components.test(artifactId)) {
            type_artifact artifact(static_cast<TArtifact>(artifactId));
            equip_artifact(artifact, -1);
        }
    }
}

// `b[i]` and `b[i] = true` are used rather than test()/set() at all three
// sites.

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
    std::string prompt = format_string((*GameText)[GENERAL_TEXT_COMBINATION_ARTIFACT_ASSEMBLY_PROMPT_FORMAT],
                                       akArtifactTraits[assembled].m_name);
    NormalDialog(prompt.c_str(), NORMAL_DIALOG_YESNO, -1, -1,
                 RES_ARTIFACT, assembled, -1, 0, -1, 0, -1, 0);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
        assembleCombinationArtifact(targetCombo, slot);
}

// Called from armyGroup::get_morale_description and the hero-screen status
// path.

// The description twin of hero::GetMorale: the same modifier ladder, but
// each rung appends its ARRAYTXT line and accumulates what it described, and
// the tail prints GetMorale's own answer MINUS that sum as the "other
// modifiers" line. The opening flag arm assigns rather than appends.
std::string hero::get_morale_description() const
{
    int morale = 0;
    std::string result;

    if (flags & HERO_FLAG_CHEAT_MORALE) {
        result = (*GameText)[GENERAL_TEXT_CHEAT_MAXIMUM];
        morale += 500;
    }

    if (this->IsWieldingArtifact(eArtifactPendantOfCourage)) {
        result += cMoraleInfo[26];
        morale += 3;
    }
    if (this->IsWieldingArtifact(eArtifactStillEyeOfTheDragon)) {
        result += cMoraleInfo[4];
        morale++;
    }
    if (this->IsWieldingArtifact(eArtifactBadgeOfCourage)) {
        result += cMoraleInfo[5];
        morale++;
    }
    if (this->IsWieldingArtifact(eArtifactCrestOfValor)) {
        result += cMoraleInfo[6];
        morale++;
    }
    if (this->IsWieldingArtifact(eArtifactGlyphOfGallantry)) {
        result += cMoraleInfo[7];
        morale++;
    }

    if (flags & HERO_FLAG_IDOL_MORALE) {
        result += cMoraleInfo[8];
        morale++;
    }
    if (flags & HERO_FLAG_VISITED_BUOY) {
        result += cMoraleInfo[9];
        morale++;
    }
    if (flags & HERO_FLAG_VISITED_OASIS) {
        result += cMoraleInfo[10];
        morale++;
    }
    if (flags & HERO_FLAG_VISITED_TEMPLE) {
        result += cMoraleInfo[11];
        morale++;
    }
    if (flags & HERO_FLAG_TEMPLE_SUNDAY) {
        result += cMoraleInfo[12];
        morale += 2;
    }
    if (flags & HERO_FLAG_EMPTY_SEPULCHER) {
        result += cMoraleInfo[13];
        morale--;
    }
    if (flags & HERO_FLAG_EMPTY_SHIPWRECK) {
        result += cMoraleInfo[14];
        morale--;
    }
    if (flags & HERO_FLAG_VISITED_WATERING_HOLE) {
        result += cMoraleInfo[15];
        morale++;
    }
    if (flags & HERO_FLAG_EMPTY_DERELICT_SHIP) {
        result += cMoraleInfo[16];
        morale--;
    }
    if (flags & HERO_FLAG_VISITED_RALLY_FLAG) {
        result += cMoraleInfo[17];
        morale++;
    }
    if (flags & HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH) {
        result += cMoraleInfo[18];
        morale++;
    }
    if (flags & HERO_FLAG_VISITED_WARRIOR_TOMB) {
        result += cMoraleInfo[19];
        morale -= 3;
    }

    if (SSLevel[eSecSkillLeadership] == eMasteryBasic) {
        result += cMoraleInfo[20];
        morale++;
    }
    if (SSLevel[eSecSkillLeadership] == eMasteryAdvanced) {
        result += cMoraleInfo[21];
        morale += 2;
    }
    if (SSLevel[eSecSkillLeadership] == eMasteryExpert) {
        result += cMoraleInfo[22];
        morale += 3;
    }

    if (playerOwner >= 0) {
        playerData& player = gpGame->player[playerOwner];
        for (int i = 0; i < player.numTowns; i++) {
            town* ownedTown = gpGame->GetTown(player.towns[i]);
            if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true)
                && ownedTown->townType == TOWN_CASTLE) {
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
        result += format_string(cMoraleInfo[24], abs(effectiveMorale - morale));
    else if (effectiveMorale - morale > 0)
        result += format_string(cMoraleInfo[25], abs(effectiveMorale - morale));

    return result;
}

// Called from armyGroup::get_luck_description and the hero-screen status
// path.

// hero::GetLuck's describer, the exact shape of the morale twin. FOUR of
// the flag rungs carry a SIGN as a format argument instead of their own
// line: they share ONE carrier format, cLuckInfo[10], and pass the literals
// "-1"/"+1"/"+2"/"+3". The Grail arm credits TOWN_RAMPART.

std::string hero::get_luck_description() const
{
    int luck = 0;
    std::string result;

    if (flags & HERO_FLAG_CHEAT_LUCK) {
        result = (*GameText)[GENERAL_TEXT_CHEAT_MAXIMUM];
        luck += 500;
    }

    if (this->IsWieldingArtifact(eArtifactPendantOfCourage)) {
        result += cLuckInfo[21];
        luck += 3;
    }
    if (this->IsWieldingArtifact(eArtifactStillEyeOfTheDragon)) {
        result += cLuckInfo[4];
        luck++;
    }
    if (this->IsWieldingArtifact(eArtifactCloverOfFortune)) {
        result += cLuckInfo[5];
        luck++;
    }
    if (this->IsWieldingArtifact(eArtifactCardsOfProphecy)) {
        result += cLuckInfo[6];
        luck++;
    }
    if (this->IsWieldingArtifact(eArtifactLadybirdOfLuck)) {
        result += cLuckInfo[7];
        luck++;
    }

    if (flags & HERO_FLAG_VISITED_CLOVER_FIELD) {
        result += cLuckInfo[8];
        luck += 2;
    }
    if (flags & HERO_FLAG_IDOL_LUCK) {
        result += cLuckInfo[9];
        luck++;
    }
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_MINUS_1) {
        result += format_string(cLuckInfo[10], "-1");
        luck--;
    }
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_PLUS_1) {
        result += format_string(cLuckInfo[10], "+1");
        luck++;
    }
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_PLUS_2) {
        result += format_string(cLuckInfo[10], "+2");
        luck += 2;
    }
    if (flags & HERO_FLAG_FOUNTAIN_LUCK_PLUS_3) {
        result += format_string(cLuckInfo[10], "+3");
        luck += 3;
    }
    if (flags & HERO_FLAG_EMPTY_PYRAMID) {
        result += cLuckInfo[11];
        luck -= 2;
    }
    if (flags & HERO_FLAG_VISITED_FAERIE_RING) {
        result += cLuckInfo[12];
        luck++;
    }
    if (flags & HERO_FLAG_VISITED_MERMAID) {
        result += cLuckInfo[13];
        luck++;
    }
    if (flags & HERO_FLAG_VISITED_RALLY_FLAG) {
        result.append(cLuckInfo[14]);
        luck++;
    }

    if (SSLevel[eSecSkillLuck] == eMasteryBasic) {
        result += cLuckInfo[15];
        luck++;
    }
    if (SSLevel[eSecSkillLuck] == eMasteryAdvanced) {
        result += cLuckInfo[16];
        luck += 2;
    }
    if (SSLevel[eSecSkillLuck] == eMasteryExpert) {
        result += cLuckInfo[17];
        luck += 3;
    }

    if (playerOwner >= 0) {
        playerData& player = gpGame->player[playerOwner];
        for (int i = 0; i < player.numTowns; i++) {
            town* ownedTown = gpGame->GetTown(player.towns[i]);
            if (ownedTown->HasBuilding(HOLY_GRAIL_ID, true)
                && ownedTown->townType == TOWN_RAMPART) {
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
        result += format_string(cLuckInfo[19], abs(otherModifier));
    else if (otherModifier > 0)
        result += format_string(cLuckInfo[20], abs(otherModifier));

    return result;
}

// Inspection precedes dragging, both refreshes call update_all_slots, and
// get_backpack_error initializes std::string msg.
static void handle_backpack_click(long code, unsigned char right_mouse)
{
    long index = code - THeroScreenWindow::BACKPACK_SLOT_0_ID;
    type_artifact old_artifact = g_currentHero->get_backpack(index);

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type == eArtifactNone)
            return;

        if (right_mouse) {
            g_currentHero->ViewArtifact(old_artifact, right_mouse);
            return;
        }

        if (!gpCurPlayer->IsLocalHuman())
            return;
        holding_artifact = old_artifact;
        g_currentHero->remove_backpack_artifact(static_cast<short>(index));
        UpdateBackpack();
        heroWin->update_all_slots();
        heroWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                       heroWindow::MAX_WIDGET_ID);
        gpMouseManager->SetPointer(
            holding_artifact.type,
            mouseManager::ARTIFACT_SET);
    } else {
        if (right_mouse)
            return;
        if (!g_currentHero->add_to_backpack(
                holding_artifact, index)) {
            std::string msg = g_currentHero->get_backpack_error(
                holding_artifact.type);
            NormalDialog(msg.c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
        UpdateBackpack();
        holding_artifact.type = eArtifactNone;
        heroWin->update_all_slots();
        heroWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                       heroWindow::MAX_WIDGET_ID);
        gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
        return;
    }
}

int THeroScreenWindow::ExitDialog(message& msg)
{
    gpWindowManager->dialogReturn = DIALOG_RETURN_OK;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = 10;
    msg.codeX = 10;
    return MESSAGE_DISPATCH_FORWARD;
}

// The following controls describe their recorded older source baselines.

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
            NormalDialog((*GameText)[GENERAL_TEXT_DISMISS_HERO_PROMPT], 2, -1, -1, -1, 0,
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
            divideStatus = 1;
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
            if (holding_artifact.type != eArtifactNone)
                break;
            g_currentHero->ViewStat(msg.codeY - PRIMARY_SKILL_0_ID,
                                            rightMouse);
            break;

        case PORTRAIT_ID:
            if (holding_artifact.type != eArtifactNone)
                break;
            NormalDialog(g_currentHero->getBiography(),
                         rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                     : hero::PRIMARY_STAT_DIALOG_TYPE,
                         -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            break;

        case MORALE_ID:
            if (holding_artifact.type != eArtifactNone)
                break;
            gpGame->ShowMoraleInfo(g_currentHero,
                                   rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                               : hero::PRIMARY_STAT_DIALOG_TYPE);
            break;

        case LUCK_ID:
            if (holding_artifact.type != eArtifactNone)
                break;
            gpGame->ShowLuckInfo(g_currentHero,
                                 rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                             : hero::PRIMARY_STAT_DIALOG_TYPE);
            break;

        case SPECIALTY_LABEL_ID:
        case SPECIALTY_ICON_ID:
        case SPECIALTY_TEXT_ID:
            if (holding_artifact.type != eArtifactNone)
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
                if (holding_artifact.type != eArtifactNone)
                    break;
                sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_SPELL_POINTS_DETAILS_FORMAT],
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
            if (holding_artifact.type != eArtifactNone)
                break;
            sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_EXPERIENCE_DETAILS_FORMAT],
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
                    if (g_currentHero->heroArmy.armies[slot] != eCreatureNone) {
                        giHeroScreenSrcIndex = slot;
                        g_currentHero->HeroScreenUpdate();
                    }
                } else if ((rightMouse
                            && g_currentHero->heroArmy.armies[slot]
                                   != eCreatureNone)
                           || (!rightMouse && giHeroScreenSrcIndex == slot)) {
                    divideStatus = 0;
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
                    if (g_currentHero->heroArmy.armies[slot] != eCreatureNone) {
                        giHeroScreenSrcIndex = slot;
                        g_currentHero->HeroScreenUpdate();
                    }
                } else if (!rightMouse) {
                    if ((divideStatus
                         || (msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS))
                        && (g_currentHero->heroArmy.armies[slot] == eCreatureNone
                            || g_currentHero->heroArmy.armies[slot]
                                   == g_currentHero->heroArmy
                                          .armies[giHeroScreenSrcIndex])) {
                        divideStatus = 0;
                        g_currentHero->heroArmy.SplitArmy(
                            giHeroScreenSrcIndex, &g_currentHero->heroArmy, slot,
                            false, false);
                    } else if (g_currentHero->heroArmy.armies[slot]
                               == g_currentHero->heroArmy
                                      .armies[giHeroScreenSrcIndex]) {
                        g_currentHero->heroArmy.numTroops[slot] +=
                            g_currentHero->heroArmy.numTroops[giHeroScreenSrcIndex];
                        g_currentHero->heroArmy.numTroops[giHeroScreenSrcIndex] = 0;
                        g_currentHero->heroArmy.armies[giHeroScreenSrcIndex] =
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
                TQuickHeroWindow infowin(
                    gpGame->GetHero(localPlayer->heroes[
                        m_topHero + msg.codeY - HERO_LOCATOR_0_ID]),
                    TQuickHeroWindow::ViewAll);
                infowin.x = 0x1a4;
                infowin.y = 0x172;
                infowin.QuickWindowWait();
                break;
            }
            if (giHeroScreenSrcIndex != HERO_SCREEN_NO_ARMY_SLOT)
                break;
            if (holding_artifact.type != eArtifactNone)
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
                NormalDialog(cHeroScreen[28], 4, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;
        case FORMATION_LOOSE_ID:
            if (rightMouse)
                NormalDialog(cHeroScreen[29], 4, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;
        case FORMATION_TIGHT_ID:
            if (rightMouse)
                NormalDialog(cHeroScreen[30], 4, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;
        case TACTICS_ID:
            if (rightMouse)
                NormalDialog(cHeroScreen[31], 4, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;
        case SPLIT_ID:
            if (rightMouse)
                NormalDialog(cHeroScreen[32], 4, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;

        default: {
            if (holding_artifact.type != eArtifactNone)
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
// rows.
THeroScreenWindow::THeroScreenWindow()
    : CAdvPopup(0x40, 7, 0x2a0, 0x24a,
                SAVEBACK | DROP_SHADOW)
{
    ResourceManager::del_Spr_from_Cache();
    m_topHero = 0;
    Widgets.reserve(121);
    m_field64 = Widgets.back();

    const char* backgroundName =
        gpGame->m_gameVersion >= GAME_VERSION_SOD ? "heroscr4.pcx" : "heroscr3.pcx";
    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, 0, backgroundName, 0x800));
    Widgets.push_back(new textWidget(
        82, 30, 220, 40, NULL, "bigfont.fnt",
        font::HEADING, 0x1, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        82, 57, 220, 30, NULL, "medfont.fnt",
        font::PRIMARY, 0x8c, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new bitmapBorder(
        19, 19, 58, 64, 0x2d, NULL, 0x800));
    Widgets.push_back(new textWidget(
        20, 91, 66, 18, NULL, "smalfont.fnt",
        font::HEADING, 0x67, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        90, 91, 66, 18, NULL, "smalfont.fnt",
        font::HEADING, 0x68, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        160, 91, 66, 18, NULL, "smalfont.fnt",
        font::HEADING, 0x69, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        230, 91, 66, 18, NULL, "smalfont.fnt",
        font::HEADING, 0x6a, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        68, 184, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x6b, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        68, 232, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x6c, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        211, 232, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x6d, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        371, 431, 66, 40, NULL, "smalfont.fnt",
        font::PRIMARY, 0x6e, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        511, 431, 66, 40, NULL, "smalfont.fnt",
        font::PRIMARY, 0x6f, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        31, 158, 44, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x2e, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        101, 158, 44, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x2f, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        171, 158, 44, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x30, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        241, 158, 44, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x31, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new iconWidget(
        15, 485, 58, 64, 0x36, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        81, 485, 58, 64, 0x37, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        147, 485, 58, 64, 0x38, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        213, 485, 58, 64, 0x39, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        279, 485, 58, 64, 0x3a, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        345, 485, 58, 64, 0x3b, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        411, 485, 58, 64, 0x3c, "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(
        15, 534, 58, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x3d, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        81, 534, 58, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x3e, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        147, 534, 58, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x3f, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        213, 534, 58, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x40, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        279, 534, 58, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x41, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        345, 534, 58, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x42, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        411, 534, 58, 18, NULL, "Verd10B.fnt",
        font::PRIMARY, 0x43, font::RIGHT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new iconWidget(
        32, 111, 42, 42, 0x32, "pskil42.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        102, 111, 42, 42, 0x33, "pskil42.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        172, 111, 42, 42, 0x34, "pskil42.def",
        0x2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        242, 111, 42, 42, 0x35, "pskil42.def",
        0x5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        15, 485, 58, 64, 0x44, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        81, 485, 58, 64, 0x45, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        147, 485, 58, 64, 0x46, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        213, 485, 58, 64, 0x47, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        279, 485, 58, 64, 0x48, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        345, 485, 58, 64, 0x49, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        411, 485, 58, 64, 0x4a, "twcrport.def",
        0x1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        18, 276, 44, 44, 0x4f, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        161, 276, 44, 44, 0x50, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        18, 324, 44, 44, 0x51, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        161, 324, 44, 44, 0x52, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        18, 372, 44, 44, 0x53, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        161, 372, 44, 44, 0x54, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        18, 420, 44, 44, 0x55, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        161, 420, 44, 44, 0x56, "secskill.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(
        68, 300, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x57, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        211, 300, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x58, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        68, 347, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x59, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        211, 347, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x5a, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        68, 395, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x5b, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        211, 395, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x5c, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        68, 443, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x5d, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        211, 443, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x5e, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        68, 280, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x5f, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        211, 280, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x60, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        68, 328, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x61, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        211, 328, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x62, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        68, 376, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x63, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        211, 376, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x64, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        68, 424, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x65, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        211, 424, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x66, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new iconWidget(
        444, 22, 44, 44, 0x15, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        503, 234, 44, 44, 0x16, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        444, 72, 44, 44, 0x17, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        318, 61, 44, 44, 0x18, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        497, 176, 44, 44, 0x19, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        444, 123, 44, 44, 0x1a, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        366, 61, 44, 44, 0x1b, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        545, 176, 44, 44, 0x1c, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        450, 287, 44, 44, 0x1d, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        318, 135, 44, 44, 0x1e, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        334, 185, 44, 44, 0x1f, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        350, 236, 44, 44, 0x20, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        366, 287, 44, 44, 0x21, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        499, 22, 44, 44, 0x22, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        545, 22, 44, 44, 0x23, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        545, 68, 44, 44, 0x24, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        545, 114, 44, 44, 0x25, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        545, 303, 44, 44, 0x26, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    if (gpGame->m_gameVersion >= GAME_VERSION_SOD)
        Widgets.push_back(new iconWidget(
            316, 287, 44, 44, 0x27, "artifact.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        444, 22, 44, 44, 0x2, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        503, 234, 44, 44, 0x3, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        444, 72, 44, 44, 0x4, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        318, 61, 44, 44, 0x5, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        497, 176, 44, 44, 0x6, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        444, 123, 44, 44, 0x7, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        366, 61, 44, 44, 0x8, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        545, 176, 44, 44, 0x9, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        450, 287, 44, 44, 0xa, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        318, 135, 44, 44, 0xb, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        334, 185, 44, 44, 0xc, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        350, 236, 44, 44, 0xd, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        366, 287, 44, 44, 0xe, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        499, 22, 44, 44, 0xf, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        545, 22, 44, 44, 0x10, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        545, 68, 44, 44, 0x11, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        545, 114, 44, 44, 0x12, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        545, 303, 44, 44, 0x13, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    if (gpGame->m_gameVersion >= GAME_VERSION_SOD)
        Widgets.push_back(new iconWidget(
            316, 287, 44, 44, 0x14, "artifact.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        338, 357, 44, 44, 0x28, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        384, 357, 44, 44, 0x29, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        430, 357, 44, 44, 0x2a, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        476, 357, 44, 44, 0x2b, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        522, 357, 44, 44, 0x2c, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        182, 184, 44, 44, 0x74, "imrlb.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        240, 184, 44, 44, 0x75, "ilckb.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        18, 180, 44, 44, 0x76, "un44.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        19, 229, 42, 42, 0x77, "pskil42.def",
        0x4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        162, 229, 42, 42, 0x78, "pskil42.def",
        0x3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        605, 7, 58, 64, 0x8d, "crest58.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new bitmapBorder(
        611, 87, 48, 32, 0x82, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        611, 141, 48, 32, 0x83, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        611, 195, 48, 32, 0x84, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        611, 249, 48, 32, 0x85, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        611, 303, 48, 32, 0x86, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        611, 357, 48, 32, 0x87, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        611, 411, 48, 32, 0x88, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        611, 465, 48, 32, 0x89, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(
        611, 87, 48, 32, 0x8a, "hpsyyy.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(
        8, 559, 656, 19, 0x72, "HeroBar.pcx", 0x800));
    Widgets.push_back(new textWidget(
        8, 559, 656, 19, NULL, "smalfont.fnt",
        font::PRIMARY, 0x73, font::CENTER_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        68, 204, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x8b, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        68, 252, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x70, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new textWidget(
        211, 252, 90, 18, NULL, "smalfont.fnt",
        font::PRIMARY, 0x71, font::LEFT_JUSTIFIED, 0, 0x8));
    Widgets.push_back(new button(
        539, 519, 54, 32, 0x7f, "hsbtns9.def",
        0, 0x1, false, 0, 0x2));
    Widgets.push_back(new button(
        315, 430, 52, 36, 0x80, "hsbtns4.def",
        0, 0x1, false, 0x10, 0x2));
    Widgets.push_back(new button(
        454, 430, 52, 36, 0x81, "hsbtns2.def",
        0, 0x1, false, 0x20, 0x2));
    button* exitButton = new button(
        610, 516, 52, 36, EXIT_ID, "hsbtns.def",
        0, 0x1, true, 0x1c, 0x2);
    exitButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(exitButton);
    Widgets.push_back(new button(
        314, 356, 22, 46, 0x4d, "hsbtns3.def",
        0, 0x1, false, 0x4b, 0x2));
    Widgets.push_back(new button(
        567, 356, 22, 46, 0x4e, "hsbtns5.def",
        0, 0x1, false, 0x4d, 0x2));
    Widgets.push_back(new button(
        481, 483, 54, 32, 0x7a, "hsbtns6.def",
        0, 0x1, false, 0x26, 0x2));
    Widgets.push_back(new button(
        481, 519, 54, 32, 0x7c, "hsbtns7.def",
        0, 0x1, false, 0x14, 0x2));
    Widgets.push_back(new button(
        539, 483, 54, 32, 0x7e, "hsbtns8.def",
        0, 0x1, false, 0x30, 0x2));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

THeroScreenWindow::~THeroScreenWindow()
{
    if (holding_artifact.type != eArtifactNone) {
        g_currentHero->GiveArtifact(holding_artifact, 0, false);
        holding_artifact.type = eArtifactNone;
        gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
    }

    giHeroScreenSrcIndex = -1;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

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
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_IMAGE,
                     iWhich + HERO_LOCATOR_0_ID, reinterpret_cast<int>(portraitName));

    if (m_topHero + iWhich == g_heroScreenHeroPosition) {
        WidgetSetStatus(0x8a, widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_Y, 0x8a,
                         0x57 + 54 * iWhich);
    }
}

void THeroScreenWindow::UpdateHeroLocators()
{
    WidgetClearStatus(0x8a,
                      widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    for (int locator = 0; locator < 8; locator++)
        UpdateHeroLocator(locator);
}

void hero::UpdateStats()
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.extra = reinterpret_cast<int>(gText);

    for (int i = 0; i < kNumPrimarySkills; i++) {
        sprintf(gText, "%d", g_currentHero->GetPrimarySkill(i));
        msg.codeY = i + 0x2e;
        heroWin->BroadcastMessage(msg);
    }

    int luckFrame = limit(-3, GetLuck(NULL, false, true), 3) + 3;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = 0x75;
    msg.extra = luckFrame;
    heroWin->BroadcastMessage(msg);

    int moraleFrame = limit(-3, GetMorale(NULL, false, true), 3) + 3;
    msg.codeY = 0x74;
    msg.extra = moraleFrame;
    heroWin->BroadcastMessage(msg);
}

int HeroView(int iHeroID, int bNoDismiss, int bAlreadyFaded, bool bQuickView)
{
    gbNoDismiss = bNoDismiss;
    iOrigHeroViewID = iHeroID;
    holding_artifact.type = eArtifactNone;
    divideStatus = 0;
    gpAdvManager->TrimLoopingSounds(4);

    g_currentHero = gpGame->GetHero(iHeroID);

    heroWin = new THeroScreenWindow();
    if (!heroWin)
        MemError();
    SetWinText(heroWin, g_heroScreenWinText);

    if (gpCurPlayer->IsLocalHuman()
        && gpCurPlayer->currHero == g_currentHero->id) {
        type_point position = g_currentHero->get_location();
        NewmapCell* cell = gpAdvManager->GetCell(position);
        if (cell->type != HERO || !cell->is_trigger)
            gpAdvManager->DemobilizeCurrHero(false, false);
    }

    playerData* localPlayer = gpGame->GetLocalPlayer();
    g_heroScreenHeroPosition = localPlayer->FindHero(g_currentHero->id);
    heroWin->SetupHeroView();

    if (bQuickView) {
        gpWindowManager->DoQuickView(heroWin);
    } else {
        heroWin->DoModal(false);
        gpAdvManager->Reseed(0, 0);
    }
    delete heroWin;

    if (gpWindowManager->dialogReturn == THeroScreenWindow::DISMISS_ID) {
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

void THeroScreenWindow::SetupHeroView()
{
    int noDismiss = gbNoDismiss;
    if (g_currentHero->obscures_town())
        noDismiss = 1;
    if (gpGame->sMapHeader.m_lossCondition.CheckForDefeatedHeroLoss(g_currentHero))
        noDismiss = 1;

    playerData* thisPlayer = gpGame->GetLocalPlayer();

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
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    sprintf(gText,
            (*GameText)[GENERAL_TEXT_HERO_LEVEL_CLASS_FORMAT],
            g_currentHero->Level, g_currentHero->getClassName());
    msg.codeY = 0x8c;
    msg.extra = reinterpret_cast<int>(gText);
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
        (thisPlayer->numTowns || thisPlayer->numHeroes != 1)) {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, DISMISS_ID,
                         widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, DISMISS_ID,
                         widget::WIDGET_DIMMED_NODRAW);
    } else {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, DISMISS_ID,
                         widget::WIDGET_DIMMED_NODRAW);
    }

    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_IMAGE, PORTRAIT_ID,
                     reinterpret_cast<int>(
                         akHeroTraits[g_currentHero->portrait].m_large_portrait_name));

    g_currentHero->UpdateStats();

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = SPECIALTY_ICON_ID;
    msg.extra = g_currentHero->id;
    BroadcastMessage(msg);

    sprintf(gText, akHeroSpecificAbilities[g_currentHero->id].m_shortText);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = SPECIALTY_TEXT_ID;
    msg.extra = reinterpret_cast<int>(gText);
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
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = 0x8d;
    if (g_currentHero->playerOwner == -1)
        msg.extra = 8;
    else
        msg.extra = g_currentHero->playerOwner;
    BroadcastMessage(msg);

    g_currentHero->UpdateArmies();

    for (int i = 0; i < kNumSecSkillsPerHero; i++) {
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
            msg.extra = reinterpret_cast<int>(gText);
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
    if (SSLevel[iWhichSS] > eMasteryExpert)
        SSLevel[iWhichSS] = eMasteryExpert;
    return SSLevel[iWhichSS] - oldLevel;
}

bool hero::HasSecondarySkill(int iWhich)
{
    return SSOrder[iWhich] > 0;
}

int hero::CreatureTypeCount(int creatureType)
{
    int count = 0;
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
        if (heroArmy.armies[slot] == creatureType && heroArmy.numTroops[slot] > 0)
            count++;
    }
    return count;
}

void hero::UpgradeCreatures(int sourceCreatureType, int destCreatureType)
{
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
        if (heroArmy.armies[slot] == sourceCreatureType)
            heroArmy.armies[slot] = static_cast<TCreatureType>(destCreatureType);
    }
}

int hero::GetNthSS(int iWhich)
{
    for (int skill = 0; skill < kNumSecSkills; skill++) {
        if (SSOrder[skill] == iWhich + 1)
            return skill;
    }
    return -1;
}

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

// The redundant-looking DOUBLE capacity check in each block is real.

// The component loop is a do/while on purpose.
bool hero::canEquipArtifactInEmptySlot(long artifact, long slot)
{
    if (gpGame->getGameVersion() < GAME_VERSION_SOD && slot == EQUIPPED_SLOT_SOD_MISC)
        return false;

    long remaining = 1;
    if (slot == -1) {
        slot = 0;
        remaining = kNumArtifactSlots + 1;
    }

    bool found = false;
    do {
        bool skipSlot = false;
        if (get_artifact(TArtifactSlot(slot)).type != eArtifactNone)
            skipSlot = true;
        else if (!artifactAllowedInSlot(TArtifact(artifact), TArtifactSlot(slot)))
            skipSlot = true;
        else {
            int slotClass = akArtifactSlotTraits[slot].m_type;
            unsigned int locked = m_lockedSlotCounts[slotClass];
            if (locked > 0) {
                std::bitset<kNumArtifactSlots + 1> classSlots = g_artifactSlotMasks[slotClass];
                size_t capacity = classSlots.count();
                if (locked >= capacity)
                    skipSlot = true;
                else {
                    int occupied = 0;
                    for (int i = 0; i < kNumArtifactSlots + 1; i++) {
                        if (classSlots[i] &&
                            get_artifact(TArtifactSlot(i)).type != eArtifactNone)
                            occupied++;
                    }
                    if (locked >= capacity - occupied)
                        skipSlot = true;
                }
            }

            if (!skipSlot) {
                int combination = akArtifactTraits[artifact].m_comboType;
                if (combination != -1) {
                    int counts[15];
                    std::copy(m_lockedSlotCounts, m_lockedSlotCounts + 15, counts);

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
    if (found)
        return true;
    return false;
}

// The wrapper: it validates the physical slot against the artifact's allowable-slot
// class, then hands the real work to hero::canEquipArtifactInEmptySlot - but when the
// slot is already occupied it SAVES the displaced record, removes it, runs the attempt,
// and puts the displaced artifact back whatever the answer was. The restore runs on
// BOTH paths; the normal-path restore is repeated below. The slot's record is bound
// once, at entry, ahead of the placement gate.
bool hero::canReplaceArtifactInSlot(long artifact, long slot)
{
    const type_artifact& current = get_artifact(TArtifactSlot(slot));
    if (!artifactAllowedInSlot(TArtifact(artifact), TArtifactSlot(slot)))
        return false;

    if (current.type == eArtifactNone)
        return canEquipArtifactInEmptySlot(artifact, slot);

    type_artifact displaced = current;
    remove_artifact(slot);
    bool accepted;
    try {
        accepted = canEquipArtifactInEmptySlot(artifact, slot);
    } catch (...) {
        equip_artifact(displaced, slot);
        throw;
    }
    equip_artifact(displaced, slot);
    return accepted;
}

// Complete dereferences the supplied record without a null branch.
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
                    m_lockedSlotCounts[componentSlot]++;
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

// Dismantling a combination artifact removes every component's four primary
// skill bonuses, maintains the per-slot counts (preserving the one component
// that occupies the assembled artifact's slot), then removes the assembled
// artifact's own bonuses. The spell list is rebuilt if either the assembled
// artifact or any component affects it.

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
                    m_lockedSlotCounts[componentSlot]--;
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

bool hero::remove_artifact(TArtifact artifact)
{
    if (artifact == eArtifactSpellScroll) {
        return false;
    }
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

std::string hero::get_backpack_error(TArtifact artifact) const
{
    if (backpack_count >= HERO_BACKPACK_CAPACITY) {
        return std::string((*GameText)[GENERAL_TEXT_BACKPACK_FULL]);
    }
    return format_string((*GameText)[GENERAL_TEXT_BACKPACK_ARTIFACT_FORMAT],
                         akArtifactTraits[artifact].m_name);
}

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
        for (long i = last; i >= slot; i--)
            backpack[i + 1] = backpack[i];
    }
    backpack[slot] = artifact;
    backpack_count++;
    return true;
}

unsigned char hero::GiveArtifact(const type_artifact& artifact,
                                 unsigned char announce,
                                 bool bCheckEnd)
{
    bool placed;
    if (equip_artifact(artifact, -1)) {
        placed = true;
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
                            (*GameText)[GENERAL_TEXT_COMBINATION_ARTIFACT_ASSEMBLY_PROMPT_FORMAT],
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

    if (bCheckEnd
        && gpGame->sMapHeader.m_victoryCondition.CheckForArtifactWin()) {
        CheckEndGame(0);
    }
    return 1;
}

int hero::GiveRandomArtifact()
{
    type_artifact artifact(gpGame->GetRandomArtifactId(
        ArtifactClassTreasure | ArtifactClassMinor | ArtifactClassMajor));
    if (artifact.type == eArtifactNone)
        GiveResource(GOLD, 1000);
    else
        GiveArtifact(artifact, 1, true);
    return artifact.type;
}

int hero::GiveExperience(int howMuch, int bCheckLevel,
                         bool show_cap_window)
{
    int origLev = Level;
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
                std::string message =
                    format_string((*GameText)[GENERAL_TEXT_HERO_EXPERIENCE_LIMIT_FORMAT], name);
                NormalDialog(message.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_EXPERIENCE, 0, -1, 0, -1, 0, -1, 0);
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

// The body's content is not recorded.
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

// The mastery-scaled getters below (getLuck through GetFirstAidFactor, and
// GetHeroSpellBonus) test the hero's specialty row by indexing the table
// afresh for each field. Their mastery reads go through Hero.h's
// get_secondary_skill.
int hero::GetLuck(const hero* otherHero, bool on_cursed_ground,
                  bool apply_limits) const
{
    static const int luck_bonus[kNumMasteries] = { 0, 1, 2, 3 };
    if (!(flags & HERO_FLAG_CHEAT_LUCK)) {
        if (on_cursed_ground)
            return 0;
        if (IsWieldingArtifact(eArtifactHourglassOfTheEvilHour) ||
            (otherHero &&
             otherHero->IsWieldingArtifact(
                 eArtifactHourglassOfTheEvilHour)))
            return 0;
    }

    int luck = luck_bonus[get_secondary_skill(eSecSkillLuck)];
    if (get_secondary_skill(eSecSkillLuck) > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillLuck)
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

int hero::GetMorale(const hero* otherHero, bool on_cursed_ground,
                    bool apply_limits) const
{
    static const int leadership_bonus[kNumMasteries] = { 0, 1, 2, 3 };
    int morale;

    if (on_cursed_ground)
        return 0;

    morale = leadership_bonus[get_secondary_skill(eSecSkillLeadership)];
    if (get_secondary_skill(eSecSkillLeadership) > eMasteryNone) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillLeadership)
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

TCreatureType hero::getNecromancyCreature()
{
    if (IsWieldingArtifact(eArtifactCloakOfTheUndeadKing)) {
        if (get_secondary_skill(eSecSkillNecromancy) >= eMasteryExpert)
            return eCreatureLich;
        if (get_secondary_skill(eSecSkillNecromancy) >= eMasteryAdvanced)
            return eCreatureWight;
        if (get_secondary_skill(eSecSkillNecromancy) >= eMasteryBasic)
            return eCreatureWalkingDead;
    }
    return eCreatureSkeleton;
}

float hero::GetNecromancyFactor(bool apply_limit) const
{
    static const float SSNecromancyFactor[kNumMasteries] =
        { 0.0f, 0.1f, 0.2f, 0.3f };
    float factor = SSNecromancyFactor[get_secondary_skill(eSecSkillNecromancy)];
    if (get_secondary_skill(eSecSkillNecromancy) > 0) {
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

int hero::GetMysticismBonus() const
{
    static const int mysticism_bonus[kNumMasteries] = { 1, 2, 3, 4 };
    int bonus = mysticism_bonus[get_secondary_skill(eSecSkillMysticism)];
    if (get_secondary_skill(eSecSkillMysticism) > 0) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillMysticism) {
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

int hero::GetVisibility() const
{
    static const int SSScoutingRange[kNumMasteries] = { 5, 6, 7, 8 };
    int visibility = SSScoutingRange[get_secondary_skill(eSecSkillScouting)];
    if (get_secondary_skill(eSecSkillScouting) > 0) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillScouting)
            visibility = (Level * 0.05f + 1.0f) * visibility;
    }
    if (IsWieldingArtifact(eArtifactSpeculum))
        visibility++;
    if (IsWieldingArtifact(eArtifactSpyglass))
        visibility++;
    return visibility;
}

float hero::GetArcheryFactor() const
{
    static const float SSArcheryMod[kNumMasteries] =
        { 0.0f, 0.1f, 0.25f, 0.5f };
    float factor = SSArcheryMod[get_secondary_skill(eSecSkillArchery)];
    if (get_secondary_skill(eSecSkillArchery) > 0) {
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

float hero::GetOffenseFactor() const
{
    static const float offense_factor[kNumMasteries] =
        { 0.0f, 0.1f, 0.2f, 0.3f };
    float factor = offense_factor[get_secondary_skill(eSecSkillOffense)];
    if (get_secondary_skill(eSecSkillOffense) > 0) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillOffense)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return factor;
}

float hero::GetDefenseFactor() const
{
    static const float defense_factor[kNumMasteries] =
        { 0.0f, 0.05f, 0.1f, 0.15f };
    float factor = defense_factor[get_secondary_skill(eSecSkillDefense)];
    if (get_secondary_skill(eSecSkillDefense) > 0) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillDefense)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    if (factor > 1.0f)
        factor = 1.0f;
    return 1.0f - factor;
}

int hero::GetEstatesBonus() const
{
    static const int estates_bonus[kNumMasteries] = { 0, 125, 250, 500 };
    int bonus = estates_bonus[get_secondary_skill(eSecSkillEstates)];
    if (get_secondary_skill(eSecSkillEstates) > 0) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillEstates) {
            bonus = static_cast<int>((Level * 0.05f + 1.0f) * bonus);
        }
    }
    if (akHeroSpecificAbilities[id].m_type == eHeroAbilityResource
        && akHeroSpecificAbilities[id].m_subject == GOLD)
        bonus += 350;
    return bonus;
}

float hero::GetEagleEyeChance() const
{
    static const float SSEagleEyeChance[kNumMasteries] =
        { 0.0f, 0.4f, 0.5f, 0.6f };
    float factor = SSEagleEyeChance[get_secondary_skill(eSecSkillEagleEye)];
    if (get_secondary_skill(eSecSkillEagleEye) > 0) {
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

float hero::GetSurrenderCostFactor() const
{
    static const float SSDiplomacyFactor[kNumMasteries] =
        { 0.0f, 0.2f, 0.4f, 0.6f };
    float factor = SSDiplomacyFactor[get_secondary_skill(eSecSkillDiplomacy)];
    if (get_secondary_skill(eSecSkillDiplomacy) > 0) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillDiplomacy)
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

float hero::GetMagicResistanceFactor() const
{
    static const float resistance_factor[kNumMasteries] =
        { 0.0f, 0.05f, 0.1f, 0.2f };
    float factor = resistance_factor[get_secondary_skill(eSecSkillMagicResistance)];
    if (get_secondary_skill(eSecSkillMagicResistance) > 0) {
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

float hero::GetExperienceBonusFactor() const
{
    static const float learning_factor[kNumMasteries] =
        { 0.0f, 0.05f, 0.1f, 0.15f };
    float factor = learning_factor[get_secondary_skill(eSecSkillLearning)];
    if (get_secondary_skill(eSecSkillLearning) > 0) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillLearning)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return factor + 1.0f;
}

float hero::GetLogisticsFactor() const
{
    static const float logistics_factor[kNumMasteries] =
        { 0.0f, 0.1f, 0.2f, 0.3f };
    float factor = logistics_factor[get_secondary_skill(eSecSkillLogistics)];
    if (get_secondary_skill(eSecSkillLogistics) > 0) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillLogistics)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return factor + 1.0f;
}

long hero::GetNavigationFactor() const
{
    long movement = move_constants.m_sea[get_secondary_skill(eSecSkillNavigation)];
    if (get_secondary_skill(eSecSkillNavigation) > 0) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillNavigation)
            movement += Level * move_constants.m_sea[0] / 20;
    }
    return movement;
}

float hero::GetSorceryFactor() const
{
    static const float sorcery_factor[kNumMasteries] =
        { 0.0f, 0.05f, 0.1f, 0.15f };
    float factor = sorcery_factor[get_secondary_skill(eSecSkillSorcery)];
    if (get_secondary_skill(eSecSkillSorcery) > 0) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillSorcery)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return factor + 1.0f;
}

float hero::GetIntelligenceFactor() const
{
    static const float intelligence_factor[kNumMasteries] =
        { 0.0f, 0.25f, 0.5f, 1.0f };
    float factor = intelligence_factor[get_secondary_skill(eSecSkillIntelligence)];
    if (get_secondary_skill(eSecSkillIntelligence) > 0) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillIntelligence)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return factor + 1.0f;
}

float hero::GetFirstAidFactor() const
{
    static const float firstaid_factor[kNumMasteries] =
        { 0.0f, 1.0f, 2.0f, 3.0f };
    float factor = firstaid_factor[get_secondary_skill(eSecSkillFirstAid)];
    if (get_secondary_skill(eSecSkillFirstAid) > 0) {
        if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySecondarySkill
            && akHeroSpecificAbilities[id].m_skill == eSecSkillFirstAid)
            factor = (Level * 0.05f + 1.0f) * factor;
    }
    return factor + 1.0f;
}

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
            TCreatureType creature = heroArmy.armies[slot];
            if (creature != eCreatureNone) {
                int speed = akCreatureTypeTraits[creature].speed;
                if (akHeroSpecificAbilities[id].m_type == eHeroAbilityCreature) {
                    if (creature == akHeroSpecificAbilities[id].m_creature)
                        speed++;
                    else if (akHeroSpecificAbilities[id].m_creature !=
                                 eCreatureBallista &&
                             creature == gpGame->upgradedCreatureType(
                                 akHeroSpecificAbilities[id].m_creature))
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

    // Retail bug (likely; behaviour kept): the bound is 6, not
    // kNumPlayers, so computer players 6 and 7 never get the hard-difficulty
    // movement bonus.
    if (playerOwner >= 0 && playerOwner < 6 && !gpGame->IsHuman(playerOwner) &&
        gpGame->sSetup.difficulty > 2) {
        mobility += 75;
        if (gpGame->player[playerOwner].personality == AI_PERSONALITY_EXPLORER)
            mobility += 50;
    }
    return mobility;
}

int hero::GetMobility() const
{
    return GetMobility((flags & HERO_FLAG_IN_BOAT) != 0);
}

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

TAdventureObjectType hero::getSpecialTerrainObjectType()
{
    type_point point = get_location();

    type_point invalid(-1, -1, -1);

    if (invalid == point)
        return NOTHING;

    const NewmapCell* cell = gpGame->get_cell(point);
    return cell->get_special_terrain();
}

inline int hero::get_special_terrain() const
{
    type_point location = get_location();
    if (location == type_point(-1, -1, -1))
        return MAGIC_TERRAIN_INVALID;
    NewmapCell* cell = gpGame->get_cell(location);
    return cell->getMagicTerrainType();
}

TSkillMastery hero::get_spell_level(SpellID spell, int magicTerrain) const
{
    if (spell == eSpellArmageddon
        && IsWieldingArtifact(eArtifactArmageddonsBlade))
        return eMasteryExpert;
    return GetSpellSchoolLevel(akSpellTraits[spell].m_school, magicTerrain);
}

TSkillMastery hero::GetSpellSchoolLevel(TSpellSchool school_mask,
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

int hero::GetManaCost(int iWhichSpell, const armyGroup* enemy,
    int magicTerrain) const
{
    if (iWhichSpell == eSpellTitansLightningBolt)
        return 0;
    TSkillMastery mastery = this->get_spell_level(SpellID(iWhichSpell), magicTerrain);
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
    int attackValue = GetPrimarySkill(ePriSkillAttack);
    int defenseValue = GetPrimarySkill(ePriSkillDefense);
    return static_cast<float>(sqrt((attackValue * 0.05 + 1.0)
                                   * (defenseValue * 0.05 + 1.0)));
}

boat* hero::find_summonable_boat() const
{
    boat* result = gpGame->GetHeroBoat(id, false);
    if (result)
        return result;

    int closestDistance = 0;
    for (boat* candidate = gpGame->boatPool.begin();
         candidate != gpGame->boatPool.end(); candidate++) {
        if (candidate->allocated && !candidate->occupied
            && (candidate->playerOwner == giCurPlayer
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

bool hero::can_summon_boat() const
{
    if (!SpellIsAvailable(eSpellSummonBoat))
        return false;

    TSkillMastery baseMastery = get_spell_level(
        eSpellSummonBoat, MAGIC_TERRAIN_INVALID);

    int cost = GetManaCost(eSpellSummonBoat);
    if (mana < cost)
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
    long distance = abs(point.x - patrolX) + abs(point.y - patrolY);
    return distance <= patrolRadius;
}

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

short hero::get_primary_skill_total() const
{
    short total = 0;
    for (short skill = 0; skill < kNumPrimarySkills; ++skill) {
        total += GetPrimarySkill(skill);
    }
    return total;
}

void hero::Fly(int level)
{
    // The original setter takes int; the stored field has the mastery domain.
    flightLevel = static_cast<TSkillMastery>(level);
    UseSpell(GetManaCost(eSpellFly));
}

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

bool hero::can_land() const
{
    NewmapCell* cell = gpGame->get_cell(get_location());
    if ((cell->GroundSet == eTerrainWater)
        == ((flags & HERO_FLAG_IN_BOAT) == 0)) {
        return false;
    }
    if (!cell->Passable)
        return false;
    if (cell->is_trigger && akAdvObjectTypeTraits[cell->type].m_blocksLanding)
        return false;
    return true;
}

void hero::WalkOnWater(int level)
{
    // The original setter takes int; the stored field has the mastery domain.
    waterWalkLevel = static_cast<TSkillMastery>(level);
}

TSkillMastery hero::getIdentifyLevel() const
{
    if (identifyLevel < eMasteryExpert
        && heroArmy.get_creature_total(eCreatureRogue) != 0)
        return eMasteryExpert;
    return identifyLevel;
}

bool hero::IsInIdentifyRange(const type_point& location) const
{
    TSkillMastery identifyMastery = getIdentifyLevel();
    int range = akSpellTraits[eSpellVisions].m_mastery_bonus[identifyMastery]
        * GetPrimarySkill(ePriSkillPower);
    if (range < 3)
        range = 3;

    if (mapZ == location.z) {
        type_point heroLocation(mapX, mapY, mapZ);

        if (location.DistanceSquared(heroLocation) < range * range)
            return true;
    }
    return false;
}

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

int hero::GetHeroSpellBonus(SpellID spell_id, int target_level, int value) const
{
    static const int spell_bonus[7] = { 3, 3, 2, 2, 1, 1, 0 };
    static const int slayer_bonus[7] = { 4, 3, 2, 1, 0, 0, 0 };
    assert(m_id >= 0);
    assert(m_id < sizeof(akHeroSpecificAbilities)
        / sizeof(akHeroSpecificAbilities[0]));
    int bonus = 0;
    if (akHeroSpecificAbilities[id].m_type == eHeroAbilitySpell
        && static_cast<int>(akHeroSpecificAbilities[id].m_skill) == spell_id) {
        switch (spell_id) {
        case eSpellBloodLust:
        case eSpellPrecision:
        case eSpellWeakness:
        case eSpellStoneSkin:
        case eSpellPrayer:
        case eSpellHaste:
            return spell_bonus[target_level];
        case eSpellSlayer:
            return slayer_bonus[target_level];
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

void hero::applyCreatureStatBonuses(int creatureType,
                           TCreatureTypeTraits* traits) const
{
    traits->attackSkill += GetPrimarySkill(ePriSkillAttack);
    traits->defenseSkill += GetPrimarySkill(ePriSkillDefense);

    const THeroSpecificAbility& ability = akHeroSpecificAbilities[id];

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

void hero::reset_artifacts()
{
    type_artifact artifact;
    int slot;
    for (slot = 0; slot < sizeof(equipped) / sizeof(equipped[0]); ++slot) {
        artifact = equipped[slot];
        if (artifact.type != eArtifactNone
            && artifact.type != eArtifactSpellbook
            && artifact.type != eArtifactCatapult) {
            remove_artifact(slot);
        }
    }
    for (slot = HERO_BACKPACK_CAPACITY - 1; slot >= 0; --slot) {
        artifact = backpack[slot];
        if (artifact.type != eArtifactNone) {
            remove_backpack_artifact(static_cast<short>(slot));
        }
    }
}

// THeroScreenWindow's constructor calls the widget vector's begin/end. The COMDATs
// and bodies are respectively 8b4104c3 / 8b4108c3.

template
const int& t_limit(const int& minimum, const int& value, const int& maximum);

// The bitset<70> cleanup shared by LoadMap, markArtifactSpells and
// readTownData.

// bitset<70>::reference::operator=, called by markArtifactSpells and
// game::LoadMap.
