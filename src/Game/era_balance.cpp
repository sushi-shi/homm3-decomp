#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_creatures.h"
#include "era_dwelling_types.h"
#include "era_balance.h"
#include "era_specialty.h"
#include "era_fate.h"
#include "era_career.h"
#include "era_sites.h"
#include "era_cells.h"
#include "era_rules.h"
#include "era_skills.h"
#include "herotraits.h"
#include "bridge.h"
#include "state.h"
#include "expansion.h"
#include "textresource.h"

#include <stdio.h>
#include <string.h>
#include <string>

extern THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes];

namespace Era {
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];

// The specialties of the heroes before a rule changed them, and the words
// that it wrote for them.
static THeroSpecificAbility s_original[kNumHeroes];
static bool s_kept;
static std::string s_titles[kNumHeroes], s_details[kNumHeroes];
static std::string s_stories[kNumHeroes];
static int s_pictures[kNumHeroes];
static bool s_playing;

static void keepSpecialties()
{
    if (s_kept)
        return;
    s_kept = true;
    memcpy(s_original,g_heroSpecificAbilitiesImp,sizeof(s_original));
    for (int id=0; id<kNumHeroes; ++id)
        s_pictures[id] = -1;
}

static bool allowed(int kind, int subject, int other, int into)
{
    switch (kind) {
    case CatalogSpecialtyNone: return true;
    case eHeroAbilitySecondarySkill: return unsigned(subject) < kNumSecSkills;
    case eHeroAbilityCreature:
    case eHeroAbilityCreatureUniversal: return subject == eCreatureBallista || unitAvailable(subject);
    case eHeroAbilitySpell: return unsigned(subject) < kNumSpells;
    case eHeroAbilityResource: return unsigned(subject) < NUM_RESOURCES;
    case eHeroAbilitySpeed: return unsigned(subject) < 10;
    case eHeroAbilityCreatureUpgrade:
        return unitAvailable(subject) && unitAvailable(other) && unitAvailable(into) && subject != into && other != into;
    case eHeroAbilityDragons: return true;
    default: return false;
    }
}

bool changeSpecialty(int id, int kind, int subject, int other, int into, int attack, int defense, int damage)
{
    if (specialtyInForce(id) || !allowed(kind,subject,other,into))
        return false;
    keepSpecialties();
    THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[id];
    a.m_type = kind;
    a.m_subject = subject;
    a.m_upgradeAlternateSubject = TCreatureType(other);
    a.m_upgradeResult = TCreatureType(into);
    a.m_creatureAttackBonus = attack;
    a.m_creatureDefenseBonus = defense;
    a.m_creatureDamageBonus = damage;
    return true;
}

bool writeSpecialty(int id, const char* title, const char* text)
{
    if (specialtyInForce(id))
        return false;
    keepSpecialties();
    THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[id];
    if (title && *title) {
        s_titles[id] = title;
        a.m_shortText = a.m_mediumText = s_titles[id].c_str();
    }
    if (text && *text) {
        s_details[id] = text;
        a.m_longText = s_details[id].c_str();
    }
    return true;
}

void drawSpecialty(int id, int frame)
{
    keepSpecialties();
    s_pictures[id] = frame;
}

// Frames of un32.def and un44.def.
enum { FirstWogPicture = 155, AdventureSpellPicture = 353 };

// ES 788:107 clears the old picture. WoG's FindHeroSpecIcon then looks up
// the new specialty in the same order in un32.def and un44.def. An upgrade
// specialist shows the creature that the two starting kinds become.
static bool rebirthCurse(unsigned subject) { return subject <= eSpellViewEarth; }
static bool rebirthSpell(unsigned subject) { return subject >= eSpellMagicBolt && subject <= eSpellFirestorm; }

static int newPicture(const THeroSpecificAbility& a, int fallback)
{
    // h3era.exe 0x799448, 0x7994B8, 0x7997CC and 0x7997F8. The game bug
    // fixes plugin exchanges Fireball and Inferno (0x79984C, 0x799850).
    static const short skills[] = {
        300, 0, 23, 302, 295, 3, 297, 304, 41, 299, 294, 13, 69, 4,
        145, 292, 305, 296, 301, 303, 293, 298, 102, 16, 26, 62, 20, 8
    };
    static const short creatures[] = {
        158, 159, 1, 160, 2, 161, 5, 162, 12, 163, 7, 164, 165, 166,
        167, 168, 17, 169, 21, 170, 31, 171, 19, 172, 22, 173, 174, 175,
        176, 177, 32, 178, 34, 179, 44, 180, 33, 181, 37, 182, 183, 184,
        51, 185, 53, 186, 48, 187, 50, 188, 55, 189, 49, 190, 155, 191,
        71, 192, 64, 193, 67, 194, 65, 195, 66, 196, 68, 197, 198, 199,
        87, 200, 80, 201, 83, 202, 203, 204, 82, 205, 86, 206, 207, 208,
        100, 209, 103, 210, 98, 211, 101, 212, 99, 213, 96, 214, 215, 149,
        113, 216, 114, 217, 116, 220, 117, 218, 112, 219, 119, 221, 222, 223,
        226, 129, 130, 131, 234, 235, 224, 225, 128, 231, 353, 228, 353, 230,
        353, 227, 353, 229, 232, 233, 236, 237, 238, 239, 147, 148, 240, 241,
        242, 243, 244, 245, 246, 247, 6, 248, 249, 356, 250, 251, 252, 253,
        254, 255, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267,
        268, 269, 270, 271, 272, 273, 274, 275, 276, 277, 278, 279, 280, 281,
        282, 274, 275, 276, 277, 278, 279, 280, 281, 282, 283, 284, 285, 286, 355
    };
    static const short resources[] = {287, 38, 288, 60, 94, 111, 15};
    // The rebirth draws spell 15 through 26, or a curse with an explicit
    // picture (ES 788:395) in place of adventure spell 0 through 3.
    static const short spells[] = {138, 30, 315, 324, 45, 11, 63, 57, 73, 72, 313, 330};
    const unsigned subject = a.m_subject;
    switch (a.m_type) {
    case eHeroAbilitySecondarySkill:
        return subject < sizeof(skills)/sizeof(*skills) ? skills[subject] : fallback;
    case eHeroAbilityCreature:
    case eHeroAbilityCreatureUpgrade: {
        const unsigned unit = a.m_type == eHeroAbilityCreature ? subject : unsigned(a.m_upgradeResult);
        return unit < sizeof(creatures)/sizeof(*creatures) ? creatures[unit] : fallback;
    }
    case eHeroAbilityResource:
        return subject < sizeof(resources)/sizeof(*resources) ? resources[subject] : fallback;
    case eHeroAbilitySpell:
        if (rebirthCurse(subject))
            return AdventureSpellPicture;
        return rebirthSpell(subject) ? spells[subject - eSpellMagicBolt] : fallback;
    }
    return fallback;
}

int championPicture(int id)
{
    const THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[id];
    if (respecialized(id))
        return newPicture(a, id);
    if (s_kept && s_pictures[id]>=0)
        return s_pictures[id];
    return a.m_type==eHeroAbilityWoG ? FirstWogPicture+a.m_subject : id;
}

// Advanced Classes brings its own names and descriptions of the specialties.
static void classTalents()
{
    static TSpreadsheetResource* s_sheet;
    if (!s_sheet)
        s_sheet = ResourceManager::ClassTable("HeroSpec.txt");
    if (!s_sheet || s_sheet->GetNumberOfRows() < kNumHeroes+FirstTalent) {
        report("Advanced Classes: HeroSpec.txt is missing from the mod's archive");
        return;
    }
    for (int i=0; i<kNumHeroes; ++i) {
        const TSpreadsheetResource::TStringVector& row = s_sheet->GetRow(i+FirstTalent);
        if (row.size() < TalentColumns)
            continue;
        g_heroSpecificAbilitiesImp[i].m_shortText = row[ShortText];
        g_heroSpecificAbilitiesImp[i].m_mediumText = row[MediumText];
        g_heroSpecificAbilitiesImp[i].m_longText = row[LongText];
    }
}

void changeBiography(int id, const char* text)
{
    s_stories[id] = text;
}

const char* biography(int id, const char* original)
{
    return unsigned(id)<kNumHeroes && !s_stories[id].empty() ? s_stories[id].c_str() : original;
}

// Before the rules on Configuring, which change some of the specialties.
void configureBalance(bool loading)
{
    s_playing = loading;
    if (!classMedia())
        return;
    keepSpecialties();
    classTalents();
}

void restoreBalance()
{
    if (s_kept)
        memcpy(g_heroSpecificAbilitiesImp,s_original,sizeof(s_original));
    for (int id=0; id<kNumHeroes; ++id)
        s_stories[id].erase();
    s_kept=false;
    s_playing = false;
}

// The first troops of all heroes come from the game's own table, before the
// map begins.
void recruitTable(int id, THeroTraits& t)
{
    if (!s_playing || !handles(onHeroTroops))
        return;
    HeroTroops e = {id};
    HeroTroopsResult r = {{t.m_1stStack,t.m_2ndStack,t.m_3rdStack},
        {t.m_1stStackLow,t.m_2ndStackLow,t.m_3rdStackLow},
        {t.m_1stStackHigh,t.m_2ndStackHigh,t.m_3rdStackHigh}};
    if (!emit(e,r) || !unitAvailable(r.creature[0]) || !r.low[0])
        return;
    for (int i=0; i<3; ++i)
        if (r.low[i] > r.high[i] || (r.creature[i] >= 0 && !unitAvailable(r.creature[i]) &&
            r.creature[i] != eCreatureBallista && r.creature[i] != eCreatureFirstAidTent))
            return;
    t.m_1stStack = TCreatureType(r.creature[0]);
    t.m_2ndStack = TCreatureType(r.creature[1]);
    t.m_3rdStack = TCreatureType(r.creature[2]);
    t.m_1stStackLow = r.low[0]; t.m_1stStackHigh = r.high[0];
    t.m_2ndStackLow = r.low[1]; t.m_2ndStackHigh = r.high[1];
    t.m_3rdStackLow = r.low[2]; t.m_3rdStackHigh = r.high[2];
}

void startHeroes()
{
    s_playing = true;
}

// "41 wog - rebalanced factions.erm", line 705: no hero upgrades a creature to
// itself, or to one that would be upgraded back to it.
int heroUpgrade(int unit, int upgrade)
{
    if (!setting(World::SettingUpgradeLoops) && upgrade != eCreatureNone &&
        (upgrade == unit || gpGame->get_upgraded_creature_type(TCreatureType(upgrade)) == unit))
        return eCreatureNone;
    return upgrade;
}
}
