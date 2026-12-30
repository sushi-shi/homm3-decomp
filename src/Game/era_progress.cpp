#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "artifact.h"
#include "town.h"
#include "kb.h"
#include "misc.h"
#include "era_rules.h"
#include "era.h"
#include "era_career.h"
#include "era_rule_events.h"
#include "era_options.h"
#include "era_classes.h"
#include "spelldefs.h"
#include "cmbtmgr.h"
#include "era_skills.h"
#include "era_repairs.h"
#include "advmgr.h"
#include "creaturetype.h"
#include "era_creatures.h"
#include "sskilltraits.h"
#include "text.h"
#include "era_world_impl.h"
#include "bridge.h"
#include "era_hooks.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// A paid award must fit the current scenario cap before anything is spent.
int experienceRoom(const hero& h)
{
    const int limit = levelCap();
    const int cap = limit > 0 && limit <= 75 ? hero::GetExperience(limit) : INT_MAX;
    return max(0, cap - max(0, int(h.experience)));
}

const char* className(const hero* who)
{
    static char names[kNumHeroes][36];
    if (!who || unsigned(who->id) >= kNumHeroes || unsigned(who->hero_class) >= kNumHeroClasses)
        return NULL;
    classTitle(*who, names[who->id], sizeof(names[who->id]));
    return names[who->id][0] ? names[who->id] : NULL;
}

static const LevelPlan* s_plan;

LevelPlan::LevelPlan(const hero* who, int stat, const bool* bans)
    : primary(stat), learned(-1), heroId(who->id), owner(who->playerOwner), level(who->Level), joined(0),
      scope(MemoryActor::forMap()), active(scope.current()), forbidden(bans ? bans : gpGame->m_ssDisabled)
{
    note[0] = words[0] = 0;
    offers[0] = offers[1] = GameOffer;
    read(who);
}

void LevelPlan::read(const hero* who)
{
    memcpy(levels, who->SSLevel, sizeof(levels));
    const bool rises = skillRanks() > 3 && who->playerOwner >= 0 && !gbInNewGameSetup;
    for (int i = 0; i < kNumSecSkills; ++i) {
        ranks[i] = skillRank(who, i);
        if (rises && ranks[i] >= 3 && ranks[i] < skillRanks() && heroNumber(HeroNumberSkillCap, who, 3, 3, i) > ranks[i])
            levels[i] = 2;
    }
    if (handles(onWarfare)) {
        const int icon = warfareIcon(who);
        const int offered = heroNumber(HeroNumberJoinedSkill, who, icon, icon);
        joined = warfareMember(offered) ? offered : icon;
    }
}

bool LevelPlan::current(const hero* who) const
{
    return (!active || scope.current()) && who && who->id == heroId && who->playerOwner == owner &&
           who->Level == level;
}

bool LevelPlan::unchanged(const hero* who) const
{
    if (!current(who))
        return false;
    for (int i = 0; i < kNumSecSkills; ++i)
        if (skillRank(who, i) != ranks[i])
            return false;
    return true;
}

bool LevelPlan::mayOffer(const hero* who, int skill) const
{
    if (unsigned(skill) >= kNumSecSkills || levels[skill] >= 3 || ranks[skill] >= 5 ||
        (joined && warfareMember(skill) && skill != joined))
        return false;
    return ranks[skill] || (!forbidden[skill] && learnedSkills(who) < maxSkills());
}

const char* LevelPlan::lines(char* text) const
{
    strcpy(text, primary < 0 ? words : "");
    if (*text && *note)
        strcat(text, "\n");
    return strcat(text, note);
}

bool mayLearn(const hero& who, int skill)
{
    return s_plan && s_plan->current(&who) ? s_plan->mayOffer(&who, skill) : LevelPlan(&who, 0).mayOffer(&who, skill);
}

static bool known(const hero& who)
{
    return gpGame && running() && unsigned(who.id) < kNumHeroes && unsigned(who.hero_class) < kNumHeroClasses;
}

void levelGained(hero& who, LevelPlan& plan)
{
    if (!handles(onLevelGained) || !known(who))
        return;
    LevelGained e = { who.id, who.Level, gbInNewGameSetup != 0 };
    LevelGainedResult r = {{0}};
    const bool answered = emit(e, r);
    World::settle();
    if (answered)
        strcpy(plan.note, r.note);
    if (plan.current(&who))
        plan.read(&who);
}

// Wisdom and the magic schools come at least every few levels. A skill that a
// rule gave counts like one of the game's.
static void remember(hero& who, int skill)
{
    if (skill == eSecSkillWisdom)
        who.lastWisdom = who.Level;
    if (skill >= eSecSkillSchoolOfFireMagic && skill <= eSecSkillSchoolOfEarthMagic)
        who.last_magic_school_level = who.Level;
}

bool levelOffered(hero& who, LevelPlan& plan)
{
    if (!handles(onLevelOffered) || !known(who))
        return false;
    LevelOffered e = { who.id, who.Level, gbInNewGameSetup != 0 };
    LevelOfferedResult r;
    memset(&r, 0, sizeof(r));
    r.primary = plan.primary;
    r.offers[0] = r.offers[1] = LevelPlan::GameOffer;
    const LevelPlan* outer = s_plan;
    s_plan = &plan;
    const bool answered = emit(e, r);
    s_plan = outer;
    World::settle();
    if (!answered || !plan.current(&who))
        return false;
    if (r.handled) {
        for (int i = 0; i < kNumSecSkills && plan.learned < 0; ++i)
            if (skillRank(&who, i) > plan.ranks[i])
                plan.learned = i;
        remember(who, plan.learned);
        return true;
    }
    plan.primary = r.primary;
    strcpy(plan.words, r.words);
    for (int i = 0; i < 2; ++i) {
        const int skill = r.offers[i];
        const bool twice = i && skill >= 0 && skill == plan.offers[0];
        plan.offers[i] = skill < 0 ? skill : twice || !plan.mayOffer(&who, skill) ? eSecSkillNone : skill;
    }
    return false;
}

void levelSettled(const hero& who, const LevelPlan& plan, int more)
{
    if (!handles(onLevelSettled) || !known(who))
        return;
    LevelSettled e = { who.id, who.Level, gbInNewGameSetup != 0, plan.learned, more };
    LevelSettledResult r;
    emit(e, r);
    World::settle();
}

int primaryCap()
{
    return setting(World::SettingPrimaryTop);
}

int primaryRoom(const hero* who, int primary, int limit)
{
    if (!who || unsigned(primary) >= kNumPrimarySkills)
        return 0;
    const int value = who->GetStoredPrimarySkill(primary);
    const int cap = min(primaryCap(), limit);
    return value >= 0 && value < cap ? cap - value : 0;
}

// These percentages enter the ordinary floating-point calculation at
// the same point as their town and artifact bonuses.
float necromancyGrail(const hero&) { return setting(World::SettingGrailNecromancy) / 100.0f; }
float elementalOrb(const hero&) { return (100 + setting(World::SettingOrbPower)) / 100.0f; }

// Of a secondary skill the amount is the new total, of a spell it is what the
// specialty adds.
int specialtyAmount(const hero& who, int base, int ordinary, int)
{
    if (unsigned(who.id) >= kNumHeroes)
        return ordinary;
    const THeroSpecificAbility& ability = akHeroSpecificAbilities[who.id];
    const int amount = heroNumber(HeroNumberSpecialty, &who, ordinary, base, ability.m_subject);
    if (ability.m_type == eHeroAbilitySecondarySkill)
        return unsigned(amount) <= 1000000 ? amount : ordinary;
    const __int64 sum = (__int64)base + amount;
    return sum >= INT_MIN && sum <= INT_MAX ? amount : ordinary;
}

int specialtyAmount(const hero& who, int base)
{
    const int ordinary = int(base * (who.Level * skillSpecialty() + 1.0f));
    return specialtyAmount(who, base, ordinary, -1);
}

static int guildLevel(const town* site)
{
    int rank = 0;
    while (rank < 5 && site->HasBuilding(MAGE_GUILD_ID + rank, true))
        ++rank;
    return rank;
}

// The buildings of learning: mage guilds and the one of the Tower, the Dungeon
// or the Conflux.
int studyBuildings(const town* site, int& guild)
{
    guild = guildLevel(site);
    int extra = site->townType == eTownTower ? LIBRARY_ID : site->townType == eTownDungeon ? 23 :
        site->townType == eTownConflux ? MAGIC_UNIVERSITY_ID : -1;
    return guild + (extra >= 0 && site->HasBuilding(extra, true));
}

// What the hero's own rest brings back overnight.
int recoveryBonus(const hero* who, int ordinary)
{
    return who ? min(int(SHRT_MAX), nightMana(*who, Rules::recovery(*who, ordinary))) : ordinary;
}

int manaHint(const hero* who, bool map)
{
    if (!who || !Rules::available(Rules::Recovery))
        return 0;
    int guild = 0;
    for (int i = 0; i < gpGame->townPool.size(); ++i) {
        const town* site = gpGame->GetTown(i);
        if (site->occupyingHero == who->id || site->garrisonHero == who->id) {
            guild = guildLevel(site);
            break;
        }
    }
    const int cap = who->GetMaxMana();
    const int rate = guild ? cap : who->IsWieldingArtifact(eArtifactWizardsWell) ? nightMana(*who, cap) : who->GetMysticismBonus();
    char hint[180];
    const int gain = min(max(0, cap - who->mana), rate);
    sprintf(hint, "%.*s   %d/%d spell points\nNext morning   +%d", 24, who->name, who->mana, cap, gain);
    std::string text = map ? "" : std::string(gText) + "\n\n";
    text += hint;
    if (text.size() >= sizeof(gText))
        return 0;
    strcpy(gText, text.c_str());
    // Keep the popup visible at full or overfull mana as well.
    return max(1, rate);
}
}
