#include "era_hooks.h"
#include "era_skills.h"
#include "era_balance.h"
#include "era_world_impl.h"
#include "era_creatures.h"
#include "resourcemanager.h"
#include "era_career.h"
#include "era_repairs.h"
#include "era_frame.h"
#include "modpicture.h"
#include "era_rules.h"
#include "era_rule_host.h"
#include "creaturetype.h"
#include "creaturegenerator.h"
#include "advmgr_objects.h"
#include "herotraits.h"
#include "secondaryskill.h"
#include "bridge.h"

#include <limits.h>
#include <string>
#include <string.h>

extern THeroTraits g_heroTraitsStorage[kNumHeroPortraits];
extern THeroClassTraits g_heroClassTraits[kNumHeroClasses];

namespace Era {
namespace {

struct SettingRow {
    const char* name;
    int low, high, start;
    bool on;
};

const SettingRow s_rows[] = {
#include "world_settings.inc"
};

int s_values[World::SettingCount];
bool s_filled;
int s_factions;

// The .def files of the heroes in battles, by class and sex.
enum { Professions = 18 };
std::string s_generals[Professions][2];
// Frames of .def files that show another picture.
std::vector<std::pair<std::string, int> > s_repainted;

}

int setting(World::Setting which)
{
    if (!s_filled)
        plainRules();
    return s_values[which];
}

void changeSetting(World::Setting which, int value)
{
    setting(which);
    s_values[which] = value;
}

void plainRules()
{
    for (int i = 0; i < World::SettingCount; ++i)
        s_values[i] = s_rows[i].start;
    s_filled = true;
    s_factions = 0;
    plainSkillPower();
    clearAuras();
    for (int k = 0; k < Professions; ++k)
        s_generals[k][false] = s_generals[k][true] = "";
    for (unsigned j = 0; j < s_repainted.size(); ++j)
        ResourceManager::RedirectFrame(s_repainted[j].first.c_str(), s_repainted[j].second, NULL);
    s_repainted.clear();
}

int randomTownChoices(int allowed)
{
    const int available = allowed & s_factions;
    return available ? available : allowed;
}

std::string generalSprite(int profession, bool female)
{
    return unsigned(profession) < Professions ? s_generals[profession][female] : std::string();
}

int* settingValues()
{
    plainRules();
    if (const char* mask = content("randomTowns"))
        s_factions = atoi(mask);
    return s_values;
}

namespace World {

int readSetting(Call& c, Setting which) { return number(c, setting(which)); }

int assignSetting(Call& c, Setting which)
{
    const SettingRow& row = s_rows[which];
    if (c.args[0] < row.low || c.args[0] > row.high)
        return fault(c, "the value is out of its range");
    changeSetting(which, c.args[0]);
    return Done;
}

// The creature tables before the first rule changed them.
struct CreatureRow { int town, speed; unsigned attributes; };
static CreatureRow s_creatures[kMaxCreatureRows];
static TCreatureType s_dwellings[kNumTownTypes][TOWN_DWELLING_SLOTS];
static TCreatureType s_single[ERA_CREATURE_GENERATOR_1_TYPE_COUNT];
static TCreatureType s_shared[CREATURE_GENERATOR_4_TYPE_COUNT][GENERATOR_CREATURE_SLOTS];
static bool s_kept;

static void keepTables()
{
    if (s_kept)
        return;
    s_kept = true;
    memcpy(s_dwellings, gDwellingType, sizeof(s_dwellings));
    memcpy(s_single, gCreatureGenerator1Types, sizeof(s_single));
    memcpy(s_shared, gCreatureGenerator4Types, sizeof(s_shared));
    for (int i = 0; i < kMaxCreatureRows; ++i) {
        s_creatures[i].town = creatureTable[i].townType;
        s_creatures[i].speed = creatureTable[i].speed;
        s_creatures[i].attributes = creatureTable[i].attributes;
    }
}

void restoreTables()
{
    if (!s_kept)
        return;
    s_kept = false;
    memcpy(gDwellingType, s_dwellings, sizeof(s_dwellings));
    memcpy(gCreatureGenerator1Types, s_single, sizeof(s_single));
    memcpy(gCreatureGenerator4Types, s_shared, sizeof(s_shared));
    for (int i = 0; i < kMaxCreatureRows; ++i) {
        creatureTable[i].townType = TTownType(s_creatures[i].town);
        creatureTable[i].speed = s_creatures[i].speed;
        creatureTable[i].attributes = s_creatures[i].attributes;
    }
}

static bool townDwelling(const Call& c)
{
    return unsigned(c.args[0]) < kNumTownTypes && unsigned(c.args[1]) < TOWN_DWELLING_SLOTS;
}

int rulesNameProfession(Call& c)
{
    if (unsigned(c.args[0]) >= kNumHeroClasses)
        return fault(c, "unknown hero class");
    if (!beingConfigured())
        return refuse(c, "the heroes are ready");
    if (!validName(c.text, 19))
        return refuse(c, "a class name has 1 to 19 characters without %");
    return rewrite(TextProfession, c.args[0], 0, c.text) ? Done : refuse(c, "the name is too long");
}

int rulesNameFaction(Call& c)
{
    if (unsigned(c.args[0]) >= kNumTownTypes)
        return fault(c, "unknown faction");
    if (!beingConfigured())
        return refuse(c, "the towns are ready");
    if (!validName(c.text, 19))
        return refuse(c, "a faction name has 1 to 19 characters without %");
    return rewrite(TextFaction, c.args[0], 0, c.text) ? Done : refuse(c, "the name is too long");
}

int rulesDescribeDwelling(Call& c)
{
    if (!townDwelling(c))
        return fault(c, "expected a faction and a dwelling 0 to 13");
    if (!beingConfigured())
        return refuse(c, "the towns are ready");
    if (!validName(c.text, 39) || !validName(c.more, 300))
        return refuse(c, "expected a name up to 39 characters and a description up to 300 without %");
    rewrite(TextDwelling, c.args[0], c.args[1], c.text);
    rewrite(TextDwellingInfo, c.args[0], c.args[1], c.more);
    return Done;
}

int rulesDwellingName(Call& c)
{
    return townDwelling(c) ? words(c, tableText(TextDwelling, c.args[0], c.args[1]))
                           : fault(c, "expected a faction and a dwelling 0 to 13");
}

int rulesDwellingText(Call& c)
{
    return townDwelling(c) ? words(c, tableText(TextDwellingInfo, c.args[0], c.args[1]))
                           : fault(c, "expected a faction and a dwelling 0 to 13");
}

int rulesBred(Call& c)
{
    if (!townDwelling(c))
        return fault(c, "expected a faction and a dwelling 0 to 13");
    const int unit = gDwellingType[c.args[0]][c.args[1]];
    return handle(c, findCreature(unit) ? unit : eCreatureNone);
}

int rulesBreed(Call& c)
{
    if (!townDwelling(c))
        return fault(c, "expected a faction and a dwelling 0 to 13");
    if (!unitAvailable(c.args[2]))
        return refuse(c, "this game lacks the creature");
    keepTables();
    gDwellingType[c.args[0]][c.args[1]] = TCreatureType(c.args[2]);
    creatureTable[c.args[2]].townType = TTownType(c.args[0]);
    return Done;
}

int rulesRandomTowns(Call& c)
{
    if (!beingConfigured())
        return refuse(c, "the map factions are ready");
    if (!c.listc)
        return fault(c, "expected at least one faction");
    int mask = 0;
    for (int i = 0; i < c.listc; ++i) {
        if (unsigned(c.list[i]) >= kNumTownTypes || (mask & (1 << c.list[i])))
            return fault(c, "expected distinct town factions");
        mask |= 1 << c.list[i];
    }
    s_factions = mask;
    return Done;
}

// These rows are used before any dwelling is placed, including the
// random ones. The ordinary generator then computes guards and bonuses.
static int stock(Call& c, bool shared, const int* units, int count)
{
    const int kind = c.args[0];
    const unsigned limit = shared ? unsigned(CREATURE_GENERATOR_4_TYPE_COUNT)
                                  : unsigned(ERA_CREATURE_GENERATOR_1_TYPE_COUNT);
    if (unsigned(kind) >= limit || count < 1 || count > GENERATOR_CREATURE_SLOTS)
        return fault(c, "unknown dwelling or invalid number of recruits");
    if (!beingConfigured())
        return refuse(c, "the map dwellings are ready");
    if (!validName(c.text, 39))
        return refuse(c, "a dwelling name has 1 to 39 characters without %");
    for (int i = 0; i < count; ++i)
        if (!ordinaryUnit(units[i]))
            return refuse(c, "the dwelling needs an available creature");
    keepTables();
    rewrite(shared ? TextSharedGenerator : TextGenerator, kind, 0, c.text);
    TCreatureType* row = shared ? gCreatureGenerator4Types[kind] : &gCreatureGenerator1Types[kind];
    const int size = shared ? GENERATOR_CREATURE_SLOTS : 1;
    for (int slot = 0; slot < size; ++slot)
        row[slot] = slot < count ? TCreatureType(units[slot]) : eCreatureNone;
    return Done;
}

int rulesStockDwelling(Call& c)
{
    return stock(c, false, &c.args[2], 1);
}

int rulesStockSharedDwelling(Call& c)
{
    return stock(c, true, c.list, c.listc);
}

int rulesSetLine(Call& c)
{
    const int faction = c.args[0], tier = c.args[1] - 1;
    if (unsigned(faction) >= kNumTownTypes || unsigned(tier) >= kNumCreatureTypesPerTown ||
        !findCreature(c.args[2]) || !findCreature(c.args[3]))
        return fault(c, "a line needs a faction 0 to 8, a tier 1 to 7 and two creatures of this game");
    if (!beingConfigured())
        return refuse(c, "the towns are ready");
    changeLine(faction, tier, c.args[2], c.args[3]);
    return Done;
}

int rulesSlowCastle(Call& c)
{
    const int faction = c.args[0], tier = c.args[1] - 1;
    if (unsigned(faction) >= kNumTownTypes || unsigned(tier) >= kNumCreatureTypesPerTown || c.args[2] < 0)
        return fault(c, "expected a faction 0 to 8, a tier 1 to 7 and a number of creatures");
    if (!beingConfigured())
        return refuse(c, "the towns are ready");
    slowCastle(faction, tier, c.args[2]);
    return Done;
}

int rulesSpeed(Call& c)
{
    if (!unitAvailable(c.args[0]) || unsigned(c.args[1]) > 99)
        return fault(c, "expected a creature of this game and a speed up to 99");
    keepTables();
    creatureTable[c.args[0]].speed = c.args[1];
    return Done;
}

int rulesTrait(Call& c)
{
    if (!unitAvailable(c.args[0]) || unsigned(c.args[1]) >= 32 || (1U << c.args[1]) & creatureDoubleWide)
        return fault(c, "expected a creature of this game and a trait that can change");
    keepTables();
    if (c.args[2])
        creatureTable[c.args[0]].attributes |= 1U << c.args[1];
    else
        creatureTable[c.args[0]].attributes &= ~(1U << c.args[1]);
    return Done;
}

static THeroTraits* openingOf(Call& c, int& answer)
{
    if (unsigned(c.args[0]) >= kNumHeroes) {
        answer = fault(c, "unknown hero");
        return NULL;
    }
    answer = beingConfigured() ? Done : refuse(c, "the heroes are ready");
    return answer == Done ? &g_heroTraitsStorage[c.args[0]] : NULL;
}

int rulesInitialPrimary(Call& c)
{
    if (unsigned(c.args[0]) >= kNumHeroClasses)
        return fault(c, "unknown hero class");
    if (!beingConfigured())
        return refuse(c, "the heroes are ready");
    for (int i = 1; i <= kNumPrimarySkills; ++i)
        if (unsigned(c.args[i]) > SCHAR_MAX)
            return fault(c, "expected four primary skills from 0 to 127");
    for (int skill = 0; skill < kNumPrimarySkills; ++skill)
        g_heroClassTraits[c.args[0]].m_initialPrimarySkill[skill] = char(c.args[1+skill]);
    return Done;
}

int rulesOpenProfession(Call& c)
{
    int answer;
    THeroTraits* row = openingOf(c, answer);
    if (!row)
        return answer;
    if (unsigned(c.args[1]) >= kNumHeroClasses)
        return fault(c, "unknown hero class");
    row->m_class = THeroClass(c.args[1]);
    row->m_sex = c.args[2] ? eSexFemale : eSexMale;
    return Done;
}

int rulesOpenName(Call& c)
{
    int answer;
    if (!openingOf(c, answer))
        return answer;
    if (!validName(c.text, kMaxHeroNameLength))
        return refuse(c, "a hero's name has 1 to 12 characters without %");
    return rewrite(TextHeroName, c.args[0], 0, c.text) ? Done : refuse(c, "the name is too long");
}

int rulesOpenPortrait(Call& c)
{
    int answer;
    if (!openingOf(c, answer))
        return answer;
    return portray(c.args[0], c.text, c.more) ? Done : refuse(c, "a picture is missing or no .pcx file");
}

int rulesOpenSkills(Call& c)
{
    int answer;
    THeroTraits* row = openingOf(c, answer);
    if (!row)
        return answer;
    const int first = c.args[1], second = c.args[3];
    if (first >= kNumSecSkills || second >= kNumSecSkills || (first >= 0) != (c.args[2] > 0) || (second >= 0) != (c.args[4] > 0) ||
        c.args[2] > eMasteryExpert || c.args[4] > eMasteryExpert)
        return fault(c, "expected two skills, each with a rank 1 to 3, or -1 and 0 for none");
    row->m_1stSkill = TSecondarySkill(first < 0 ? int(eSecSkillNone) : first);
    row->m_2ndSkill = TSecondarySkill(second < 0 ? int(eSecSkillNone) : second);
    row->m_1stSkillLevel = TSkillMastery(max(0, c.args[2]));
    row->m_2ndSkillLevel = TSkillMastery(max(0, c.args[4]));
    return Done;
}

int rulesOpenBook(Call& c)
{
    int answer;
    THeroTraits* row = openingOf(c, answer);
    if (!row)
        return answer;
    if (c.args[2] < eSpellNone || c.args[2] >= kNumSpells)
        return fault(c, "expected a spell, or -1");
    row->m_startsWithSpellbook = c.args[1] != 0;
    if (c.args[2] >= 0)
        row->m_startingSpell = SpellID(c.args[2]);
    return Done;
}

int rulesClearStartingSpell(Call& c)
{
    int answer;
    if (THeroTraits* row = openingOf(c, answer))
        row->m_startingSpell = eSpellNone;
    return answer;
}

// The places of the army that a hero begins with.
enum { OpeningPlaces = 3 };

int rulesOpenTroops(Call& c)
{
    int answer;
    THeroTraits* row = openingOf(c, answer);
    if (!row)
        return answer;
    const int place = c.args[1] - 1, unit = c.args[2], low = c.args[3], high = c.args[4];
    // The second place can hold a war machine.
    const bool machine = place == 1 && (unit == eCreatureBallista || unit == eCreatureFirstAidTent);
    if (unsigned(place) >= OpeningPlaces || !(unitAvailable(unit) || machine) || low < 0 || high < low || high > SHRT_MAX)
        return fault(c, "expected a place 1 to 3, a creature and its least and largest number");
    TCreatureType* const units[] = { &row->m_1stStack, &row->m_2ndStack, &row->m_3rdStack };
    *units[place] = TCreatureType(unit);
    if (!place) {
        row->m_1stStackLow = low;
        row->m_1stStackHigh = high;
    } else if (place == 1) {
        row->m_2ndStackLow = low;
        row->m_2ndStackHigh = high;
    } else {
        row->m_3rdStackLow = low;
        row->m_3rdStackHigh = high;
    }
    return Done;
}

int rulesAdmit(Call& c)
{
    int answer;
    if (THeroTraits* row = openingOf(c, answer)) {
        row->m_availableInExpansion = true;
        row->m_special = false;
    }
    return answer;
}

int rulesGeneral(Call& c)
{
    if (unsigned(c.args[0]) >= Professions)
        return fault(c, "unknown hero class");
    if (!ResourceManager::PointToSpriteResource(c.text))
        return refuse(c, "the picture is missing");
    s_generals[c.args[0]][c.args[1] != 0] = c.text;
    return Done;
}

int rulesRepaint(Call& c)
{
    const std::string sprite = c.text;
    if (c.args[1] < 0 || sprite.size() < 5 || sprite.size() > 15)
        return fault(c, "a .def file and one of its frames, and a .pcx picture");
    if (!havePicture("of a rule", c.more, false))
        return refuse(c, "the picture is missing");
    ResourceManager::RedirectFrame(sprite.c_str(), c.args[1], c.more);
    s_repainted.push_back(std::make_pair(sprite, c.args[1]));
    return Done;
}

int rulesSkillPower(Call& c)
{
    return setSkillPower(c.args[0], c.args[1], c.args[2]) ? Done
        : fault(c, "expected a secondary skill, a rank from 1 to 5 and an amount from 0 upward");
}

int rulesSpecialty(Call& c)
{
    const int* const a = c.args;
    if (unsigned(a[0]) >= kNumHeroes)
        return fault(c, "a hero is 0 to 155");
    for (int i = 5; i < 8; ++i)
        if (a[i] < -20 || a[i] > 50)
            return fault(c, "a bonus is -20 to 50");
    return changeSpecialty(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]) ? Done
        : refuse(c, "this game has no such specialty, or the hero got one for good");
}

int rulesSpecialtyText(Call& c)
{
    if (unsigned(c.args[0]) >= kNumHeroes)
        return fault(c, "a hero is 0 to 155");
    return writeSpecialty(c.args[0], c.text, c.more) ? Done : refuse(c, "the hero got a specialty for good");
}

int rulesSpecialtyPicture(Call& c)
{
    enum { Frames = 357 };
    if (unsigned(c.args[0]) >= kNumHeroes || c.args[1] < -1 || c.args[1] >= Frames)
        return fault(c, "a hero is 0 to 155 and a picture up to 356");
    drawSpecialty(c.args[0], c.args[1]);
    return Done;
}

int rulesAura(Call& c)
{
    enum { AuraKinds = 4 };
    static const char* const kinds[AuraKinds] = { "morale", "enemyMorale", "luck", "enemyLuck" };
    int kind = 0;
    while (kind < AuraKinds && strcmp(c.text, kinds[kind]))
        ++kind;
    if (kind == AuraKinds || c.args[2] < 0 || c.args[2] > 5)
        return fault(c, "an aura is morale, enemyMorale, luck or enemyLuck of 0 to 5");
    if (!unitAvailable(c.args[0]))
        return refuse(c, "this game lacks the creature");
    setAura(kind, c.args[0], c.args[2]);
    return Done;
}

}
}
