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
#include "era_training.h"
#include "era_spies.h"
#include "era_creatures.h"
#include "era_skills.h"
#include "era_achievements.h"
#include "sskilltraits.h"
#include "army.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static const int s_war[] = { eSecSkillSiegeBallistics, eSecSkillBattlefieldBallistics, eSecSkillFirstAid };

bool warfareMember(int skill)
{
    return skill == s_war[0] || skill == s_war[1] || skill == s_war[2];
}

int warfareIcon(const hero* who)
{
    if (handles(onWarfare))
        for (int i = 0; i < 3; ++i)
            if (who->SSOrder[s_war[i]])
                return s_war[i];
    return 0;
}

// Keep SSOrder as a dense sequence. The two hidden aliases have mastery,
// but no ordinal, so they never consume an extra slot or enter another page.
static int group(hero* who, int change, int skill, int level)
{
    Warfare e = { change, warfareIcon(who), skill, level };
    WarfareResult r = { -1, 0 };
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
    if (r.level && !e.current && who->numSSs >= maxSkills())
        return -1;
    int count = 0;
    for (int pos = 1; pos <= kNumSecSkills; ++pos) {
        if (pos == order && r.level)
            ++count;
        for (i = 0; i < kNumSecSkills; ++i)
            if (!warfareMember(i) && who->SSOrder[i] == pos)
                who->SSOrder[i] = ++count;
    }
    if (r.level && !e.current)
        order = ++count;
    for (i = 0; i < 3; ++i) {
        who->SSLevel[s_war[i]] = (signed char)r.level;
        who->SSOrder[s_war[i]] = r.level && s_war[i] == r.representative ? (signed char)order : 0;
    }
    who->numSSs = count;
    return r.level ? r.representative : -1;
}

void organizeSkills()
{
    if (!handles(onWarfare))
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->id == i && warfareIcon(who))
            group(who, 0, -1, 0);
    }
}

bool adjustWarfare(hero* who, int skill, int level)
{
    if (!warfareMember(skill) || !handles(onWarfare))
        return false;
    return group(who, 1, skill, level < 0 ? 0 : level > 3 ? 3 : level) != 0;
}

int warfareOffer(const hero* who)
{
    if (!handles(onWarfare))
        return 0;
    Warfare e = { 4, warfareIcon(who), -1 };
    WarfareResult r = { -1, 0 };
    if (!e.current)
        e.roll = Random(0, 2);
    for (int i = 0; i < 3; ++i)
        e.mastery[i] = who->SSLevel[s_war[i]];
    return emit(e, r) && warfareMember(r.representative) ? r.representative : 0;
}

bool witchHut(hero* who, int skill, bool human)
{
    if (!handles(onWitchHut) || unsigned(skill) >= kNumSecSkills ||
        unsigned(who->playerOwner) >= kNumPlayers)
        return false;
    long& gold = gpGame->player[who->playerOwner].resources[GOLD];
    // After learning Basic the visitor can buy Advanced in the same visit.
    for (int phase = 0; phase < 2; ++phase) {
        WitchHut e = { human, who->numSSs >= maxSkills(), skill };
        e.level = who->SSLevel[skill];
        e.gold = gold;
        const char* name = warfareMember(skill) && handles(onWarfare) ? "Warfare" :
                           akSSkillTraits[skill].m_name;
        if (name)
            strncpy(e.name, name, sizeof(e.name)-1);
        WitchHutResult r = {0};
        if (!emit(e, r) || !r.action)
            return phase > 0;
        if (human && r.prompt[0]) {
            int rank = e.level >= 2 ? e.level : e.level + 1;
            NormalDialog(r.prompt, r.action == 1 ? NORMAL_DIALOG_DEFAULT : NORMAL_DIALOG_YESNO,
                         -1, -1, RES_SECONDARY_SKILL, skill*3+2+rank,
                         r.cost ? GOLD : -1, r.cost, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return true;
        }
        if (r.action == 1 || r.cost > gold || (e.full && !e.level))
            return true;
        int target = r.action == 2 ? 1 : r.action == 3 ? 2 : 0;
        if (target && e.level >= target)
            return true;
        who->SetSS(skill, target);
        if (who->SSLevel[skill] != target)
            return true;
        gold -= r.cost;
        if (!e.level && target)
            achieve(who, Witcher, human);
        if (r.action != 2)
            return true;
    }
    return true;
}

static bool specializes(const hero* who, int skill)
{
    return unsigned(who->id) < kNumHeroes &&
           akHeroSpecificAbilities[who->id].m_type == eHeroAbilitySecondarySkill &&
           akHeroSpecificAbilities[who->id].m_skill == skill;
}

int estateIncome(const hero* who)
{
    if (!handles(onEstates) || !who->SSLevel[eSecSkillEstates])
        return 0;
    Estates e = { who->Level, who->experience, who->SSLevel[eSecSkillEstates],
                  specializes(who, eSecSkillEstates), read(EstateChoice, who->id) };
    EstatesResult r = {0};
    return emit(e, r) ? r.extra : 0;
}

static bool payout(const hero* who, bool pay, EstatePayoutResult& r)
{
    int selection = read(EstateChoice, who->id);
    int luck = who->GetLuck(NULL, false, false);
    bool random = who->Level < 10 && !selection;
    int roll = !pay ? 0 : random ? Random(0, 5) : selection == 15 ||
        (selection < 8 && who->Level >= 10 && hasMithril()) ? Random(0, 10) : 0;
    EstatePayout e = { who->Level, who->SSLevel[eSecSkillEstates],
        specializes(who, eSecSkillEstates), gpGame->day, luck, hasMithril(), selection, roll };
    return emit(e, r);
}

void estateDay()
{
    if (!handles(onEstatePayout))
        return;
    for (int id = 0; id < kNumHeroes; ++id) {
        hero* who = gpGame->GetHero(THeroID(id));
        int p = who->playerOwner;
        if (unsigned(p) >= kNumPlayers || who->id != id || !who->SSLevel[eSecSkillEstates])
            continue;
        EstatePayoutResult r = {0};
        if (!payout(who, true, r))
            continue;
        store(EstateChoice, id, r.choice);
        for (int i = 0; i < NUM_RESOURCES; ++i) {
            long& value = gpGame->player[p].resources[i];
            if (value <= INT_MAX - r.bonuses[i])
                value += r.bonuses[i];
        }
        int balance = read(Mithril, p);
        if (balance <= INT_MAX - r.bonuses[7])
            store(Mithril, p, balance + r.bonuses[7]);
    }
}

bool chooseSkill(hero* who, int skill, bool right)
{
    if (skill==eSecSkillScouting && toggleRogues(who,right))
        return true;
    if (!right && skill==eSecSkillScouting && manageSpy(who))
        return true;
    if (warfareMember(skill) && handles(onWarfare)) {
        if (right) {
            int rank = who->SSLevel[skill];
            NormalDialog("Warfare combines three skills in one.", NORMAL_DIALOG_POPUP,
                -1, -1, RES_SECONDARY_SKILL, s_war[0]*3+2+rank, RES_SECONDARY_SKILL,
                s_war[1]*3+2+rank, RES_SECONDARY_SKILL, s_war[2]*3+2+rank, -1, 0);
        } else if (who->playerOwner == gpGame->GetLocalPlayerGamePos()) {
            const char* choices[] = { "Ballistics", "Artillery", "First Aid" };
            int picked = choose("Choose the skill to display for Warfare.", choices, 3);
            if (picked >= 0)
                group(who, 3, s_war[picked], 0);
        }
        return true;
    }
    if (skill == eSecSkillEstates && handles(onEstatePayout) && !right &&
        who->playerOwner == gpGame->GetLocalPlayerGamePos()) {
        EstatePayoutResult r = {0};
        if (!payout(who, false, r) || !r.selectable)
            return false;
        const char* choices[] = { "Weekly rotation", "Wood and Ore", "Mercury", "Sulfur",
            "Crystal", "Gems", "Gold", "Chance for Mithril" };
        int picked = choose("What should your Estates produce each day?", choices, hasMithril() ? 8 : 7);
        if (picked >= 0)
            store(EstateChoice, who->id, 8 + picked);
        return true;
    }
    return false;
}

int protectedDuration(const army* target, int spell, int rounds)
{
    if (!handles(onElementalWard) || unsigned(spell) >= kNumSpells || rounds <= 0)
        return rounds;
    const TSpellTraits& traits = akSpellTraits[spell];
    ElementalWard e = { spell, traits.m_school, traits.m_karma < 0,
                        (traits.m_flags & SPELL_FLAG_AI_ENCHANTMENT) != 0 };
    for (int i = 0; i < 4; ++i) {
        int ward = eSpellProtectionFromAir + i;
        e.protection[i] = target->spellInfluence[ward] > 0 ? int(target->spell_level[ward]) : -1;
    }
    ElementalWardResult r = { rounds };
    return emit(e, r) && r.rounds > 0 ? r.rounds : rounds;
}

static FieldHospitalResult hospital(const hero* who)
{
    FieldHospitalResult r = { who && who->IsWieldingArtifact(eArtifactFirstAidTent) ? 1 : 0 };
    if (who && handles(onFieldHospital)) {
        FieldHospital e = { who->SSLevel[eSecSkillFirstAid], who->Level,
            specializes(who, eSecSkillFirstAid), upgradedTent(), r.tents };
        emit(e, r);
    }
    return r;
}

int tentCount(const hero* who)
{
    return hospital(who).tents;
}

void cure(army* target, const hero* healer, int count)
{
    if (!target || !healer || !handles(onFieldHospital))
        return;
    int rank = hospital(healer).cure;
    if (rank)
        target->Cure(rank, count, healer);
}

HospitalSpells::HospitalSpells(hero* who) : m_hero(who), m_count(hospital(who).spells)
{
    for (int i = 0; i < m_count; ++i) {
        int spell = eSpellCure + i;
        m_known[i] = who->is_in_spellbook(SpellID(spell));
        m_available[i] = who->SpellIsAvailable(spell);
        who->AddSpell(spell);
    }
}

HospitalSpells::~HospitalSpells()
{
    for (int i = 0; i < m_count; ++i) {
        m_hero->SetSpellAccess(SpellID(eSpellCure + i), m_known[i], m_available[i]);
    }
}

static TCreatureType s_roster[kNumTownTypes][TOWN_DWELLING_SLOTS];
static int s_less[kNumTownTypes][kNumCreatureTypesPerTown];
static bool s_swapped;

void configureRoster()
{
    if (!handles(onTownRoster))
        return;
    memcpy(s_roster, gDwellingType, sizeof(s_roster));
    s_swapped = true;
    for (int t = 0; t < kNumTownTypes; ++t)
        for (int i = 0; i < kNumCreatureTypesPerTown; ++i) {
            int up = i + kNumCreatureTypesPerTown;
            TownRoster e = { t, i, unitAvailable(eCreatureDiamondDragon) };
            TownRosterResult r = { s_roster[t][i], s_roster[t][up] };
            if (emit(e, r) && unitAvailable(r.basic) && unitAvailable(r.upgrade)) {
                gDwellingType[t][i] = TCreatureType(r.basic);
                gDwellingType[t][up] = TCreatureType(r.upgrade);
                s_less[t][i] = r.castleReduction;
            }
        }
}

void restoreRoster()
{
    if (s_swapped) {
        memcpy(gDwellingType, s_roster, sizeof(s_roster));
        memset(s_less, 0, sizeof(s_less));
        s_swapped = false;
    }
}

int growthReduction(int townType, int slot)
{
    return s_swapped && unsigned(townType) < kNumTownTypes && unsigned(slot) < 14 ?
           s_less[townType][slot % 7] : 0;
}
}
