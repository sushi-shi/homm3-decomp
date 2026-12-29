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
#include "era_training.h"
#include "era_creatures.h"
#include "era_skills.h"
#include "era_machines.h"
#include "era_achievements.h"
#include "era_career.h"
#include "era_commanders.h"
#include "era_dialog.h"
#include "era_window.h"
#include "sskilltraits.h"
#include "army.h"
#include "cmbtmgr.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include <string>

namespace Era {

static int s_war[3];
static int s_rankSkill;

// What the choice of a picture for the three skills says.
static std::string s_prompt;

static void configureGroup()
{
    if (s_rankSkill || !handles(onWarfare))
        return;
    Warfare e = { 4 };
    WarfareResult r = { -1 };
    if (!emit(e,r))
        return;
    bool represented = false;
    for (int i = 0; i < 3; ++i) {
        int id = r.members[i];
        if (id <= 0 || id >= kNumSecSkills)
            return;
        for (int j = 0; j < i; ++j)
            if (r.members[j] == id)
                return;
        if (r.representative == id)
            represented = true;
    }
    if (represented) {
        memcpy(s_war, r.members, sizeof(s_war));
        s_rankSkill = r.representative;
        s_prompt = r.prompt;
    }
}

// Until the map is complete these are three ordinary skills, also for the levels that the map
// gives its heroes ("14 wog - tobyn's scripts.erm", lines 32 and 1198, OnAfterErmInstructions).
static bool s_apart;

void joinWarfare(bool join)
{
    configureGroup();
    s_apart = !join;
}

int warfareRankSkill()
{
    return s_rankSkill;
}

bool warfareMember(int skill)
{
    return s_rankSkill && (skill == s_war[0] || skill == s_war[1] || skill == s_war[2]);
}

static int warfareSlot(const hero* who)
{
    if (s_rankSkill)
        for (int i = 0; i < 3; ++i)
            if (who->SSOrder[s_war[i]])
                return s_war[i];
    return 0;
}

// The skill that stands for all three. It has no slot while the hero window
// shows another page.
int warfareIcon(const hero* who)
{
    int icon = warfareSlot(who);
    if (!icon && s_rankSkill) {
        if (gpGame && unsigned(who->id)<kNumHeroes && gpGame->GetHero(who->id)==who) {
            const int saved=read(WarfareShown,who->id);
            if (warfareMember(saved) && who->SSLevel[saved])
                return saved;
        }
        for (int i = 0; i < 3 && !icon; ++i)
            if (who->SSLevel[s_war[i]])
                icon = s_war[i];
    }
    return icon;
}

// Script 14 keeps its chosen icon in w48 even when a hero is initialized
// again, independently of the visible slot. A temporary copy, such as the
// one used to plan a level-up, must not change the hero's choice.
static bool ownsWarfare(const hero* who)
{
    return gpGame && unsigned(who->id) < kNumHeroes && gpGame->GetHero(who->id) == who;
}

static int preferredWarfare(const hero* who, int current)
{
    if (current || !ownsWarfare(who))
        return current;
    const int icon = read(WarfareShown, who->id);
    return warfareMember(icon) ? icon : 0;
}

static void rememberWarfare(const hero* who, int icon)
{
    if (ownsWarfare(who))
        store(WarfareShown, who->id, icon);
}

// One learned entry owns the ordinal. The engine reads the three native
// proficiency bytes directly, so update them together from that entry.
static int group(hero* who, int change, int skill, int level)
{
    const int current = warfareIcon(who);
    Warfare e = { change, preferredWarfare(who, current), skill, level };
    WarfareResult r = { -1, 0 };
    memcpy(r.members, s_war, sizeof(s_war));
    int order = kNumSecSkills + 1;
    int i;
    for (i = 0; i < 3; ++i) {
        e.mastery[i] = who->SSLevel[s_war[i]];
        int old = who->SSOrder[s_war[i]];
        if (old && old < order)
            order = old;
    }
    if (!emit(e, r) || (r.level && !warfareMember(r.representative)))
        return 0;
    if (r.level && !current && who->numSSs >= maxSkills())
        return -1;
    int count = 0;
    for (int pos = 1; pos <= kNumSecSkills; ++pos) {
        if (pos == order && r.level)
            ++count;
        for (i = 0; i < kNumSecSkills; ++i)
            if (!warfareMember(i) && who->SSOrder[i] == pos)
                who->SSOrder[i] = ++count;
    }
    if (r.level && order > kNumSecSkills)
        order = current ? 0 : ++count;
    for (i = 0; i < 3; ++i) {
        changeSkillLevel(who,s_war[i],r.level);
        who->SSLevel[s_war[i]] = (signed char)r.level;
        who->SSOrder[s_war[i]] = r.level && s_war[i] == r.representative ? (signed char)order : 0;
    }
    who->numSSs = count;
    // A gain also restores the recorded choice from older saves that
    // retained the icon only in the hero's visible skill order.
    if (r.level || current)
        rememberWarfare(who, r.level ? r.representative : 0);
    if (pagedSkills())
        recountSkills(*who);
    return r.level ? r.representative : -1;
}

void organizeSkills()
{
    if (!s_rankSkill)
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        store(WarfareShown, i, 0);
        // Also a hero whose machine skill has no place in the hero window.
        if (who->id != i || !warfareIcon(who))
            continue;
        // Fold map-granted skills into their earliest slot, at the best rank.
        group(who, 0, -1, 0);
    }
}

bool adjustWarfare(hero* who, int skill, int level)
{
    if (s_apart || !warfareMember(skill) || !handles(onWarfare))
        return false;
    return group(who, 1, skill, level < 0 ? 0 : level > 3 ? 3 : level) != 0;
}

// Set a skill as the original's scripts do. A skill that is taken away leaves its place
// to the last one. A hero without a free slot gets the level all the same: the skill
// works, but the hero screen does not show it.
void setSkill(hero* who, int skill, int level)
{
    if (adjustWarfare(who,skill,level))
        return;
    const bool removing = !level && who->SSLevel[skill] != 0;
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
        place = 0;
        --who->numSSs;
    }
    // A paged skill can have no slot at all, even when it counted at the
    // learning limit. Recount after the whole Warfare group has been updated.
    if (removing && pagedSkills() && (!s_apart || !handles(onWarfare)))
        recountSkills(*who);
}

int learnedSkills(const hero* who)
{
    int count = 0;
    bool war = false;
    for (int i = 0; i < kNumSecSkills; ++i)
        if (who->SSLevel[i]) {
            if (warfareMember(i) && handles(onWarfare))
                war = true;
            else
                ++count;
        }
    return war ? count + 1 : count;
}

// Every member shows its own level. The left button picks the one in the hero's slot.
bool chooseWarfareSkill(hero* who, int skill, bool right)
{
    if (!warfareMember(skill))
        return false;
    if (!right && who->playerOwner != gpGame->GetLocalPlayerGamePos())
        return true;
    const int rank = who->SSLevel[skill];
    if (right) {
        std::vector<type_dialog_resource> pictures;
        for (int i = 0; i < 3; ++i)
            addPicture(pictures, RES_SECONDARY_SKILL, s_war[i]*3+2+rank);
        showPictures(s_prompt.c_str(), pictures, NORMAL_DIALOG_POPUP);
        return true;
    }
    Box box;
    beginBox(box, BoxChooseOrCancel, s_prompt.c_str());
    box.wide = true;
    for (int i = 0; i < 3; ++i)
        boxPicture(box, RES_SECONDARY_SKILL, s_war[i]*3+2+rank);
    const int picked = showBox(box);
    if (picked > 0) {
        group(who, 3, s_war[picked-1], 0);
        refreshDialog();
    }
    return true;
}

int protectedDuration(const army* target, int spell, int rounds)
{
    if (!handles(onElementalWard) || unsigned(spell) >= kNumSpells ||
        !gpCombatManager || gpCombatManager->giNextAction != COMBAT_ACTION_CAST_SPELL)
        return rounds;
    const TSpellTraits& traits = akSpellTraits[spell];
    ElementalWard e = { spell, traits.m_school, traits.m_karma < 0,
                        (traits.m_flags & SPELL_FLAG_AI_ENCHANTMENT) != 0,
                        {0}, rounds };
    // Ward IDs and school bits both run Air, Fire, Water, Earth.
    for (int i = 0; i < kNumSpellSchools; ++i) {
        const int ward = eSpellProtectionFromAir + i;
        e.wards[i] = target->spellInfluence[ward] > 0 ? int(target->spell_level[ward]) : -1;
    }
    ElementalWardResult r = { rounds };
    return emit(e, r) && r.rounds > 0 ? r.rounds : rounds;
}

static FieldHospitalResult hospital(const hero* who, bool bank=false, int deployed=0)
{
    FieldHospitalResult r = { who && who->IsWieldingArtifact(eArtifactFirstAidTent) ? 1 : 0 };
    if (who && handles(onFieldHospital)) {
        FieldHospital e = {{0}};
        for (int i=0; i<kNumSecSkills; ++i)
            e.skills[i]=who->SSLevel[i];
        e.level=who->Level;
        e.specialty=-1;
        if (unsigned(who->id)<kNumHeroes) {
            const THeroSpecificAbility& ability=akHeroSpecificAbilities[who->id];
            if (ability.m_type==eHeroAbilitySecondarySkill && unsigned(ability.m_skill)<kNumSecSkills)
                e.specialty=ability.m_skill;
        }
        e.upgraded=upgradedTent();
        e.equipped=r.tents;
        e.bank=bank;
        e.deployed=max(0,deployed);
        emit(e, r);
    }
    return r;
}

int tentCount(const hero* who, bool creatureBank)
{
    return hospital(who, creatureBank).tents;
}

void pitchTents(combatManager& battle, bool creatureBank)
{
    static const int hexes[2] = {combatManager::LEFT_FIRSTAID_GRIDINDEX, combatManager::RIGHT_FIRSTAID_GRIDINDEX};
    for (int side = 0; side < 2; ++side) {
        const hero* who = battle.Heroes[side];
        if (!who || !machineEnabled(*who,eCreatureFirstAidTent))
            continue;
        const int count = tentCount(who, creatureBank) - (who->IsWieldingArtifact(eArtifactFirstAidTent) ? 1 : 0);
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
            hex = -1;
            for (int index = 0; index < COMBAT_GRID_CELLS; ++index) {
                const int distance = combatManager::get_distance(hexes[side], index);
                if (distance < best && openHex(battle, index)) {
                    hex = index;
                    best = distance;
                }
            }
        }
        if (hex >= 0)
            battle.AddArmy(ECombatSide(side), eCreatureFirstAidTent, count, hex, 0, 0);
    }
}

// The recipient is alive and still waiting for the tent's ordinary healing.
// Only Cure and beneficial timed enchantments can use that target.
void tentCure(combatManager& battle, const army* tents, const army* target)
{
    const hero* healer = battle.Heroes[tents->group];
    if (!target || !healer || !handles(onFieldHospital))
        return;
    FieldHospitalResult r = hospital(healer, false, tents->numTroops);
    if (r.spell<eSpellFirstCombatSpell || !r.power || r.power>tents->numTroops)
        return;
    const TSpellTraits& spell=akSpellTraits[r.spell];
    if (r.spell!=eSpellCure && (spell.m_karma<=0 || !(spell.m_flags & SPELL_FLAG_DURATION) ||
        (spell.m_flags & SPELL_FLAG_DAMAGE)))
        return;
    castAs(*tents, r.spell, target->gridIndex, r.mastery, r.power, true);
}

static HospitalSpells* s_patients[2];

HospitalSpells::HospitalSpells(hero* who) : m_hero(NULL), m_healer(NULL), m_count(0), m_tent(false)
{
    if (!who || !handles(onFieldHospital))
        return;
    FieldHospitalResult r = hospital(who);
    if (!r.spells)
        return;
    m_tent = who->IsWieldingArtifact(eArtifactFirstAidTent);
    for (int i = 0; i < r.spells; ++i) {
        const int id = r.lessons[i];
        if (id < 10 || id >= 70)
            return;
        for (int j = 0; j < i; ++j)
            if (m_spells[j] == id)
                return;
        m_spells[i] = id;
        m_known[i] = who->is_in_spellbook(SpellID(id));
        m_available[i] = who->SpellIsAvailable(id);
    }
    m_count = r.spells;
    m_healer = who;
    again();
}

void HospitalSpells::again()
{
    if (!m_healer || m_hero)
        return;
    m_hero = m_healer;
    for (int i = 0; i < m_count; ++i)
        m_hero->AddSpell(m_spells[i]);
    s_patients[s_patients[0] ? 1 : 0] = this;
}

void HospitalSpells::end()
{
    if (!m_hero)
        return;
    // A tome can grant access without teaching its spells.
    for (int i = 0; i < m_count; ++i)
        m_hero->SetSpellAccess(SpellID(m_spells[i]), m_known[i], m_available[i]);
    const TArtifactSlot slot = TArtifactSlot(eArtifactSlotWarMachine1 + eArtifactFirstAidTent - eArtifactBallista);
    if (m_tent && m_hero->get_artifact(slot).type == eArtifactNone)
        m_hero->equip_artifact(eArtifactFirstAidTent, slot);
    m_hero = NULL;
    s_patients[s_patients[0] == this ? 0 : 1] = NULL;
}

HospitalSpells::~HospitalSpells()
{
    end();
}

void leaveHospital()
{
    for (int i = 0; i < 2; ++i)
        if (s_patients[i])
            s_patients[i]->end();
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
    s_rankSkill = 0;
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
