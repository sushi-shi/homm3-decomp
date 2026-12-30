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
#include "era_battle.h"
#include "era_creatures.h"
#include "era_skills.h"
#include "era_machines.h"
#include "era_career.h"
#include "era_classes.h"
#include "era_window.h"
#include "sskilltraits.h"
#include "army.h"
#include "cmbtmgr.h"
#include "spelldefs.h"
#include "era_battle_hooks.h"
#include "era_hooks.h"
#include "era_rule_host.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include <string>

namespace Era {

// The skills that a feature joins, see "joinedSkills" in definitions.cpp, and
// the one that stands for them until a player picks another.
static int s_joined[8];
static int s_joinedCount, s_usualIcon;
enum { NoPlace = 0 };       // of a skill in the hero window, see hero::SSOrder

static void configureGroup()
{
    if (s_joinedCount)
        return;
    const char* id;
    while (s_joinedCount < sizeof(s_joined) / sizeof(s_joined[0]) &&
           (id = contentRow("joinedSkills.skills", s_joinedCount)) != NULL)
        s_joined[s_joinedCount++] = atoi(id);
    if (const char* shown = content("joinedSkills.shown"))
        s_usualIcon = atoi(shown);
}

// Until the map is complete these are ordinary skills, also for the levels that the map
// gives its heroes ("14 wog - tobyn's scripts.erm", lines 32 and 1198, OnAfterErmInstructions).
static bool s_apart;

void joinSkills(bool join)
{
    configureGroup();
    s_apart = !join;
}

bool joinedSkill(int skill)
{
    for (int i = 0; i < s_joinedCount; ++i)
        if (s_joined[i] == skill)
            return true;
    return false;
}

// Script 14 keeps its chosen icon in w48 even when a hero is initialized
// again, independently of the visible slot. A temporary copy, such as the
// one used to plan a level-up, must not change the hero's choice.
static bool ownsChoice(const hero* who)
{
    return gpGame && unsigned(who->id) < kNumHeroes && gpGame->GetHero(who->id) == who;
}

int rankSkill(int skill)
{
    return joinedSkill(skill) ? s_usualIcon : skill;
}

// The skill that stands for all of them. It has no slot while the hero window
// shows another page.
int joinedIcon(const hero* who)
{
    int i;
    for (i = 0; i < s_joinedCount; ++i)
        if (who->SSOrder[s_joined[i]])
            return s_joined[i];
    if (s_joinedCount && ownsChoice(who)) {
        const int saved = read(JoinedSkillShown, who->id);
        if (joinedSkill(saved) && who->SSLevel[saved])
            return saved;
    }
    for (i = 0; i < s_joinedCount; ++i)
        if (who->SSLevel[s_joined[i]])
            return s_joined[i];
    return NoJoinedSkill;
}

static int preferredIcon(const hero* who, int current)
{
    if (current)
        return current;
    const int saved = ownsChoice(who) ? read(JoinedSkillShown, who->id) : NoJoinedSkill;
    return joinedSkill(saved) ? saved : s_usualIcon;
}

// The best rank of the joined skills, for a hero who learned them apart.
static int bestRank(const hero* who)
{
    int best = eMasteryNone;
    for (int i = 0; i < s_joinedCount; ++i)
        best = max(best, int(who->SSLevel[s_joined[i]]));
    return best;
}

// One learned entry owns the ordinal. The engine reads the proficiency bytes
// of the single skills directly, so update them together from that entry.
static void setJoined(hero* who, int level, int icon)
{
    const int current = joinedIcon(who);
    if (!icon)
        icon = preferredIcon(who, current);
    if (level && !current && who->numSSs >= maxSkills())
        return;
    int order = kNumSecSkills + 1;
    int i;
    for (i = 0; i < s_joinedCount; ++i) {
        const int old = who->SSOrder[s_joined[i]];
        if (old && old < order)
            order = old;
    }
    int count = 0;
    for (int pos = 1; pos <= kNumSecSkills; ++pos) {
        if (pos == order && level)
            ++count;
        for (i = 0; i < kNumSecSkills; ++i)
            if (!joinedSkill(i) && who->SSOrder[i] == pos)
                who->SSOrder[i] = ++count;
    }
    if (level && order > kNumSecSkills)
        order = current ? NoPlace : ++count;
    for (i = 0; i < s_joinedCount; ++i) {
        const int skill = s_joined[i];
        changeSkillLevel(who, skill, level);
        who->SSLevel[skill] = (signed char)level;
        who->SSOrder[skill] = level && skill == icon ? (signed char)order : NoPlace;
    }
    who->numSSs = count;
    // A gain also restores the recorded choice from older saves that
    // retained the icon only in the hero's visible skill order.
    if ((level || current) && ownsChoice(who))
        store(JoinedSkillShown, who->id, level ? icon : NoJoinedSkill);
    if (pagedSkills())
        recountSkills(*who);
}

void organizeSkills()
{
    if (!s_joinedCount)
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        store(JoinedSkillShown, i, NoJoinedSkill);
        // Fold map-granted skills into their earliest slot, at the best rank.
        // Also for a hero whose skill has no place in the hero window.
        if (who->id == i && joinedIcon(who))
            setJoined(who, bestRank(who), NoJoinedSkill);
    }
}

bool adjustJoined(hero* who, int skill, int level)
{
    if (s_apart || !joinedSkill(skill))
        return false;
    setJoined(who, level < 0 ? eMasteryNone : level > eMasteryExpert ? eMasteryExpert : level, NoJoinedSkill);
    return true;
}

// Set a skill as the original's scripts do. A skill that is taken away leaves its place
// to the last one. A hero without a free slot gets the level all the same: the skill
// works, but the hero screen does not show it.
void setSkill(hero* who, int skill, int level)
{
    if (adjustJoined(who, skill, level))
        return;
    const bool removing = !level && who->SSLevel[skill] != eMasteryNone;
    changeSkillLevel(who, skill, level);
    who->SSLevel[skill] = (signed char)level;
    unsigned char& place = who->SSOrder[skill];
    if (level) {
        if (!place && who->numSSs < maxSkills())
            place = (unsigned char)++who->numSSs;
    } else if (place) {
        for (int i = 0; i < kNumSecSkills; ++i)
            if (i != skill && who->SSOrder[i] == who->numSSs)
                who->SSOrder[i] = place;
        place = NoPlace;
        --who->numSSs;
    }
    // A paged skill can have no slot at all, even when it counted at the
    // learning limit. Recount after the whole group has been updated.
    if (removing && pagedSkills() && (!s_apart || !s_joinedCount))
        recountSkills(*who);
}

int learnedSkills(const hero* who)
{
    int count = 0;
    for (int i = 0; i < kNumSecSkills; ++i)
        if (who->SSLevel[i] && !joinedSkill(i))
            ++count;
    return bestRank(who) > 0 ? count + 1 : count;
}

bool showSkill(hero& who, int skill)
{
    if (!joinedSkill(skill) || !who.SSLevel[skill])
        return false;
    setJoined(&who, bestRank(&who), skill);
    return true;
}

int protectedDuration(const army* target, int spell, int rounds)
{
    if (!gpCombatManager || gpCombatManager->giNextAction != COMBAT_ACTION_CAST_SPELL || rounds <= 0)
        return rounds;
    return max(1, stackNumber(*target, NumberRounds, rounds, NULL, false, spell));
}

void pitchTents(combatManager& battle)
{
    static const int hexes[combatManager::NUM_SIDES] = {combatManager::LEFT_FIRSTAID_GRIDINDEX,
                                                         combatManager::RIGHT_FIRSTAID_GRIDINDEX};
    for (int side = 0; side < combatManager::NUM_SIDES; ++side) {
        const hero* who = battle.Heroes[side];
        if (!who || !machineEnabled(*who,eCreatureFirstAidTent))
            continue;
        const int own = who->IsWieldingArtifact(eArtifactFirstAidTent);
        const int count = heroNumber(HeroNumberTents, who, own, own, eCreatureFirstAidTent) - own;
        if (count <= 0)
            continue;
        // Reinforce the deployed machine. In particular the defender's
        // tent stands at 169, next to the last army slot at 168.
        army* tents = NULL;
        for (int i = 0; i < battle.numArmies[side]; ++i) {
            army& a = battle.Armies[side][i];
            if (a.armyType == eCreatureFirstAidTent && a.numTroops > 0) {
                tents = &a;
                break;
            }
        }
        if (tents) {
            tents->numTroops += count;
            tents->origNumTroops += count;
            continue;
        }
        // The normal machine position lies in the margin. If something
        // else occupies it, use the nearest open fighting hex.
        int hex = hexes[side];
        if (battle.cell[hex].HasArmy() || (battle.cell[hex].attributes & hexcell::IS_OBSTACLIZED)) {
            int best = COMBAT_GRID_CELLS;
            hex = combatManager::INVALID_HEX_INDEX;
            for (int index = 0; index < COMBAT_GRID_CELLS; ++index) {
                const int distance = combatManager::get_distance(hexes[side], index);
                if (distance < best && openHex(battle, index)) {
                    hex = index;
                    best = distance;
                }
            }
        }
        if (hex >= 0)
            battle.AddArmy(ECombatSide(side), eCreatureFirstAidTent, count, hex, 0, false);
    }
}

static SpellLoans* s_loans;

SpellLoans::SpellLoans() : m_open(true), m_lent(true)
{
    s_loans = this;
}

bool SpellLoans::lend(hero& who, SpellID spell)
{
    if (!m_open)
        return false;
    for (unsigned i = 0; i < m_loans.size(); ++i)
        if (m_loans[i].who == &who && m_loans[i].spell == spell)
            return true;
    Loan loan = {&who, spell, who.is_in_spellbook(spell), who.SpellIsAvailable(spell)};
    m_loans.push_back(loan);
    who.AddSpell(spell);
    return true;
}

void SpellLoans::again()
{
    for (unsigned i = 0; !m_lent && i < m_loans.size(); ++i)
        m_loans[i].who->AddSpell(m_loans[i].spell);
    m_lent = true;
}

void SpellLoans::end()
{
    // A tome can grant access without teaching its spells.
    for (unsigned i = 0; m_lent && i < m_loans.size(); ++i)
        m_loans[i].who->SetSpellAccess(m_loans[i].spell, m_loans[i].known, m_loans[i].available);
    m_lent = false;
}

SpellLoans::~SpellLoans()
{
    end();
    s_loans = NULL;
}

bool lendSpell(hero& who, SpellID spell) { return s_loans && s_loans->lend(who, spell); }

void returnLoans()
{
    if (s_loans)
        s_loans->end();
}

static TCreatureType s_roster[kNumTownTypes][TOWN_DWELLING_SLOTS];
static int s_less[kNumTownTypes][kNumCreatureTypesPerTown];
static bool s_swapped, s_changed;

struct TownLine {
    int basic, upgraded, less;
};
static TownLine s_lines[kNumTownTypes][kNumCreatureTypesPerTown];

void changeLine(int town, int tier, int basic, int upgraded)
{
    s_lines[town][tier].basic = basic;
    s_lines[town][tier].upgraded = upgraded;
    s_changed = true;
}

void slowCastle(int town, int tier, int less)
{
    s_lines[town][tier].less = less;
    s_changed = true;
}

void configureRoster()
{
    configureGroup();
    if (!s_changed)
        return;
    memcpy(s_roster, gDwellingType, sizeof(s_roster));
    s_swapped = true;
    for (int t = 0; t < kNumTownTypes; ++t)
        for (int i = 0; i < kNumCreatureTypesPerTown; ++i) {
            const TownLine& line = s_lines[t][i];
            s_less[t][i] = line.less;
            if (line.basic || line.upgraded) {
                gDwellingType[t][i] = TCreatureType(line.basic);
                gDwellingType[t][i + kNumCreatureTypesPerTown] = TCreatureType(line.upgraded);
            }
        }
}

void restoreRoster()
{
    s_joinedCount = s_usualIcon = 0;
    memset(s_lines, 0, sizeof(s_lines));
    s_changed = false;
    if (s_swapped) {
        memcpy(gDwellingType, s_roster, sizeof(s_roster));
        memset(s_less, 0, sizeof(s_less));
        s_swapped = false;
    }
}

// Map stacks keep their original faction line even when a town recruits
// a different creature in the corresponding dwelling.
int originalDwelling(int town,int slot)
{
    if (unsigned(town)>=kNumTownTypes || unsigned(slot)>=TOWN_DWELLING_SLOTS)
        return eCreatureNone;
    return s_swapped ? s_roster[town][slot] : gDwellingType[town][slot];
}

// Apply the dwelling's curve when computing its bonus. Growth previews,
// the AI, the Legion and actual production now agree, including week one.
int castleGrowth(int faction, int unit, int growth)
{
    if (!s_swapped || unsigned(faction) >= kNumTownTypes)
        return growth;
    for (int i = 0; i < kNumCreatureTypesPerTown; ++i)
        if (s_less[faction][i] && (gDwellingType[faction][i] == unit ||
            gDwellingType[faction][i + kNumCreatureTypesPerTown] == unit))
            return max(0, growth - s_less[faction][i]);
    return growth;
}
}
