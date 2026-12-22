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
#include "era.h"
#include "era_career.h"
#include "era_options.h"
#include "era_classes.h"
#include "creaturetype.h"
#include "era_creatures.h"
#include "winmgr.h"
#include "sskilltraits.h"
#include "text.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
static void teach(hero* teacher, hero* student, int credit, bool human)
{
    if (credit <= 0 || !teacher->SSLevel[eSecSkillMagicScholar])
        return;
    ShareExperience e = {{0}};
    strncpy(e.teacher, teacher->name, sizeof(teacher->name));
    strncpy(e.student, student->name, sizeof(student->name));
    e.female = !teacher->IsMale();
    e.mastery = teacher->SSLevel[eSecSkillMagicScholar];
    e.credit = credit;
    e.movement = teacher->currMobility;
    e.available = student->currMobility;
    e.human = human;
    ShareExperienceResult r = {0};
    if (!emit(e, r) || !r.experience || r.experience > credit ||
        r.cost > e.available || r.cost > e.movement || student->experience > INT_MAX - r.experience)
        return;
    if (human) {
        NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, RES_EXPERIENCE, r.experience,
                     -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return;
    }
    teacher->currMobility -= r.cost;
    student->currMobility -= r.cost;
    store(ScholarPool, teacher->id, read(ScholarPool, teacher->id) - r.experience);
    student->GiveExperience(r.experience, true, true);
}

void heroMeeting(hero* first, hero* other, bool human)
{
    meetScholar(first,other);
    if (!handles(onShareExperience) || first == other || first->playerOwner < 0 ||
        first->playerOwner != other->playerOwner)
        return;
    // Experience earned through this meeting is usable at the next one.
    int firstCredit = read(ScholarPool, first->id);
    int otherCredit = read(ScholarPool, other->id);
    teach(first, other, firstCredit, human);
    teach(other, first, otherCredit, human);
}

void prepareArmy(hero* who, bool tavern)
{
    if (!handles(onStartingArmy) || who->hero_class < 0 || who->hero_class >= kNumHeroClasses ||
        (tavern && (who->playerOwner >= 0 || who->mapX > 0)) ||
        (!tavern && who->playerOwner < 0))
        return;
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    int type = a.m_type == eHeroAbilityCreatureUpgrade ? a.m_upgradeResult : a.m_subject;
    int tier = unitAvailable(type) ? akCreatureTypeTraits[type].level : -1;
    StartingArmy e = { a.m_type, a.m_subject, a.m_type == eHeroAbilityCreatureUpgrade ? type : -1,
        tier, who->SSLevel[eSecSkillSiegeBallistics], who->SSLevel[eSecSkillBattlefieldBallistics],
        who->SSLevel[eSecSkillFirstAid], false, tavern, gpGame->get_current_turn(),
        read(TavernReturn, who->id), generatedMap() };
    StartingArmyResult r = {{0}};
    int i;
    for (i = 0; i < 3; ++i)
        r.creatures[i] = gDwellingType[int(who->hero_class) / 2][i];
    if (!emit(e, r) || !r.budget)
        return;
    ArmyBudget draw = {{0}};
    for (i = 0; i < 3; ++i) {
        if (!unitAvailable(r.creatures[i]))
            return;
        draw.fight[i] = akCreatureTypeTraits[r.creatures[i]].baseFightValue;
    }
    draw.budget = r.budget;
    draw.third = Random(0, 32767);
    draw.second = Random(0, 32767);
    ArmyBudgetResult sizes = {0};
    if (!emit(draw, sizes) || !sizes.counts[0] || !sizes.counts[1] || !sizes.counts[2])
        return;
    for (i = 0; i < 3; ++i) {
        who->heroArmy.armies[i] = TCreatureType(r.creatures[i]);
        who->heroArmy.numTroops[i] = sizes.counts[i];
        TArtifactSlot slot = TArtifactSlot(eArtifactSlotWarMachine1 + i);
        if (r.machines[i] && who->get_artifact(slot).type == eArtifactNone)
            who->equip_artifact(TArtifact(eArtifactBallista + i), slot);
    }
}

void returnToTavern(hero* who)
{
    if (handles(onStartingArmy))
        store(TavernReturn, who->id, gpGame->get_current_turn() + 2);
}


static bool applyLevel(hero* who, int primary, bool bankable)
{
    if (!handles(onLevelUp) || who->playerOwner < 0 || who->hero_class < 0 ||
        who->hero_class >= 18 || primary < 0 || primary >= kNumPrimarySkills)
        return false;
    LevelUp e = { gpGame->IsHuman(who->playerOwner), who->hero_class, who->Level,
        primary, who->SSLevel[eSecSkillMagicScholar], gpGame->sSetup.difficulty };
    if (!e.human) {
        e.gate = SRandom(0, 3);
        if (e.gate < e.difficulty)
            e.draw = SRandom(0, 5);
    }
    LevelUpResult r = { -1 };
    if (!emit(e, r))
        return false;
    if (r.lessons) {
        int xp = read(ScholarPool, who->id);
        if (xp >= 0 && xp <= INT_MAX - r.lessons)
            store(ScholarPool, who->id, xp + r.lessons);
    }
    if (r.extra >= 0 && who->GetPrimarySkill(r.extra) < 99)
        who->AdjustPrimarySkill(r.extra, 1);
    if (!bankable || !e.human || !r.credit || !handles(onSpendPrimary))
        return false;
    int credit = read(PrimaryCredit, who->id);
    if (credit < 0 || credit > INT_MAX - r.credit)
        return false;
    store(PrimaryCredit, who->id, credit + r.credit);
    return true;
}

bool levelUp(hero* who, int primary)
{
    return applyLevel(who, primary, true);
}

static bool identity(const hero* who, ClassIdentityResult& r)
{
    if (!handles(onClassIdentity) || !who || who->id < 0 || who->id >= kNumHeroes ||
        who->hero_class < 0 || who->hero_class >= kNumHeroClasses)
        return false;
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    ClassIdentity e = {who->hero_class, a.m_type, a.m_subject};
    return emit(e, r);
}

const char* className(const hero* who)
{
    if (advancedClasses())
        return occupation(who);
    static char names[kNumHeroes][36];
    ClassIdentityResult r = {{0}};
    if (!identity(who, r) || !r.name[0])
        return NULL;
    strcpy(names[who->id], r.name);
    return names[who->id];
}

void classSetup()
{
    if (handles(onClassIdentity))
        for (int i = 0; i < kNumHeroes; ++i) {
            hero* who = gpGame->GetHero(THeroID(i));
            ClassIdentityResult r = {{0}};
            if (identity(who, r) && r.removeBook) {
                who->remove_artifact(eArtifactSpellbook);
                who->clear_spellbook();
            }
        }
}

// An alternate level choice owns the primary award. Its interaction with
// Scholar XP and AI training is the same as the standard two-choice dialog.
bool promotion(hero* who, bool interactive)
{
    if (advancedClasses() || !handles(onSkillChoices) || who->playerOwner < 0)
        return false;
    ClassIdentityResult c = {{0}};
    if (!identity(who, c))
        return false;
    SkillChoices e = { who->hero_class / 2, c.path, gpGame->IsHuman(who->playerOwner), landMap() };
    e.limit = maxSkills();
    int i;
    for (i = 0; i < kNumSecSkills; ++i)
        e.mastery[i] = who->SSLevel[i];
    for (i = 0; i < 5; ++i)
        e.rolls[i] = SRandom(0, 99);
    for (i = 0; i < 3; ++i)
        e.picks[i] = SRandom(0, 32767);
    if (!e.human)
        e.ai = SRandom(0, 2);
    SkillChoicesResult r = {0};
    r.options[0] = r.options[1] = r.options[2] = -1;
    if (!emit(e, r))
        return false;
    int count = 0;
    for (i = 0; i < 3; ++i) {
        int sk = r.options[i];
        if (sk < 0)
            continue;
        if (count != i || e.mastery[sk] == 3 || (!e.mastery[sk] && who->numSSs >= e.limit))
            return false;
        for (int j = 0; j < i; ++j)
            if (sk == r.options[j])
                return false;
        ++count;
    }
    applyLevel(who, r.primary, false);
    who->AdjustPrimarySkill(r.primary, 1);
    int choice = r.selected < count ? r.selected : 0;
    if (interactive && e.human && gpGame->IsLocalHuman(who->playerOwner)) {
        char title[250], labels[3][110];
        const char* names[3];
        const char* details[3];
        sprintf(title, "{%s}   Level %d %s\n%s +1\n%s", who->name, who->Level, c.name,
                gStatNames[r.primary], count ? "Choose a skill. Right-click for details." : "No skills to learn.");
        for (i = 0; i < count; ++i) {
            int skill = r.options[i], rank = e.mastery[skill];
            sprintf(labels[i], "%.40s %.60s", gSecondarySkillLevels[rank], akSSkillTraits[skill].m_name);
            names[i] = labels[i];
            details[i] = akSSkillTraits[skill].m_levelDescriptions[rank];
        }
        if (count) {
            int selected = chooseDetails(title, names, count, details);
            if (selected >= 0)
                choice = selected;
        } else {
            NormalDialog(title, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_PRIMARY_SKILL_ATTACK + r.primary, 1, -1, 0, -1, 0, -1, 0);
        }
    }
    if (count) {
        int skill = r.options[choice];
        who->GiveSS(skill, 1);
        if (skill == eSecSkillWisdom)
            who->lastWisdom = who->Level;
        if (skill >= eSecSkillSchoolOfFireMagic && skill <= eSecSkillSchoolOfEarthMagic)
            who->last_magic_school_level = who->Level;
    }
    return true;
}

bool spendPrimary(hero* who, int primary, int amount)
{
    if (!handles(onSpendPrimary) || primary < 0 || primary >= kNumPrimarySkills ||
        amount < 1 || amount > 99 - who->GetPrimarySkill(primary))
        return false;
    int credit = read(PrimaryCredit, who->id);
    if (amount > credit / 100)
        return false;
    who->AdjustPrimarySkill(primary, amount);
    store(PrimaryCredit, who->id, credit - 100 * amount);
    return true;
}

bool studyMovement(hero* who, bool inTown, int survivors)
{
    if (who->currMobility <= 0)
        return false;
    StudyMovement e = { who->currMobility, who->SSLevel[eSecSkillLearning], inTown,
        survivors, who->Level, gpGame->sMapHeader.m_maxHeroLevel };
    StudyMovementResult r = {0};
    if (!emit(e, r) || !r.consume || who->experience > INT_MAX - r.experience)
        return false;
    who->currMobility = 0;
    if (r.experience)
        who->GiveExperience(r.experience, true, false);
    return true;
}

void studyMovement(int player)
{
    if (!handles(onStudyMovement))
        return;
    int alive = 0;
    int i;
    for (i = 0; i < kNumPlayers; ++i)
        if (!gpGame->playerDead[i])
            ++alive;
    const playerData& p = gpGame->player[player];
    for (i = 0; i < p.numTowns; ++i) {
        const town* site = gpGame->GetTown(p.towns[i]);
        int id = site->occupyingHero != eHeroNone ? site->occupyingHero : site->garrisonHero;
        if (id >= 0)
            studyMovement(gpGame->GetHero(THeroID(id)), true, alive);
    }
    for (i = 0; i < p.numHeroes; ++i)
        if (p.heroes[i] >= 0)
            studyMovement(gpGame->GetHero(p.heroes[i]), false, alive);
}

static int guildLevel(const town* site)
{
    int rank = 0;
    while (rank < 5 && site->HasBuilding(MAGE_GUILD_ID + rank, true))
        ++rank;
    return rank;
}

static bool recovery(const hero* who, int guild, bool well, ManaRecoveryResult& r)
{
    if (!handles(onManaRecovery))
        return false;
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    ManaRecovery e = { who->GetMaxMana(), who->SSLevel[eSecSkillMysticism],
        a.m_type == eHeroAbilitySecondarySkill && a.m_subject == eSecSkillMysticism,
        who->IsWieldingArtifact(eArtifactCharmOfMana),
        who->IsWieldingArtifact(eArtifactTalismanOfMana),
        who->IsWieldingArtifact(eArtifactMysticOrbOfMana),
        who->IsWieldingArtifact(eArtifactWizardsWell), 0, guild, well };
    if (who->playerOwner >= 0 && !gpGame->IsHuman(who->playerOwner))
        e.difficulty = gpGame->sSetup.difficulty;
    return emit(e, r);
}

int manaRate(const hero* who, int guild, bool well)
{
    ManaRecoveryResult r = {0};
    if (recovery(who, guild, well, r))
        return r.rate;
    if (guild || well || who->IsWieldingArtifact(eArtifactWizardsWell))
        return who->GetMaxMana();
    return who->GetMysticismBonus();
}

static int restored(const hero* who, int guild, bool well)
{
    int limit = who->GetMaxMana();
    if (who->mana >= limit)
        return who->mana;
    int mana = who->mana + manaRate(who, guild, well);
    return mana < limit ? mana : limit;
}

int manaWell(const hero* who)
{
    return restored(who, 0, true);
}

bool restoreMana()
{
    if (!handles(onManaRecovery))
        return false;
    int guild[kNumHeroes] = {0};
    int i;
    for (i = 0; i < gpGame->townPool.size(); ++i) {
        const town* site = gpGame->GetTown(i);
        int rank = guildLevel(site);
        if (site->occupyingHero >= 0)
            guild[site->occupyingHero] = rank;
        if (site->garrisonHero >= 0)
            guild[site->garrisonHero] = rank;
    }
    for (i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->id >= 0 && who->id < kNumHeroes)
            who->mana = static_cast<short>(restored(who, guild[i], false));
    }
    return true;
}

static void formatAmount(std::string& line, const char* key, int amount)
{
    char value[16];
    sprintf(value, "%d", amount);
    std::string::size_type index = line.find(key);
    if (index != std::string::npos)
        line.replace(index, strlen(key), value);
}

bool manaHint(const hero* who, bool map)
{
    if (!handles(onManaRecovery))
        return false;
    int guild = 0;
    for (int i = 0; i < gpGame->townPool.size(); ++i) {
        const town* site = gpGame->GetTown(i);
        if (site->occupyingHero == who->id || site->garrisonHero == who->id) {
            guild = guildLevel(site);
            break;
        }
    }
    ManaRecoveryResult r = {0};
    if (!recovery(who, guild, false, r))
        return false;
    std::string line = map ? r.mapHint : r.details;
    formatAmount(line, "@currSp@", who->mana);
    formatAmount(line, "@maxSp@", who->GetMaxMana());
    formatAmount(line, "@regenSp@", r.rate);
    std::string::size_type index = line.find("@hero@");
    if (index != std::string::npos)
        line.replace(index, 6, who->name);
    if (!map)
        line = std::string(gText) + "\n\n" + line;
    if (line.empty() || line.size() >= sizeof(gText))
        return false;
    strcpy(gText, line.c_str());
    return true;
}
}
