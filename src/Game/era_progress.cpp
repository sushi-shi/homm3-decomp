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
#include "era_rule_events.h"
#include "era_rule_host.h"
#include "era_options.h"
#include "era_classes.h"
#include "era_human_ai.h"
#include "era_undressed.h"
#include "spelldefs.h"
#include "era_engineering.h"
#include "era_charter.h"
#include "era_training.h"
#include "era_spies.h"
#include "era_officers.h"
#include "cmbtmgr.h"
#include "era_level_window.h"
#include "era_dialog.h"
#include "era_skills.h"
#include "era_repairs.h"
#include "advmgr.h"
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

// A paid award must fit the current scenario cap before anything is spent.
int experienceRoom(const hero& h)
{
    const int limit = levelCap();
    const int cap = limit > 0 && limit <= 75 ? hero::GetExperience(limit) : INT_MAX;
    return max(0, cap - max(0, int(h.experience)));
}

static void teach(hero* teacher, hero* student, int credit, bool human)
{
    const int owner = teacher->playerOwner;
    if (credit <= 0 || !teacher->SSLevel[eSecSkillMagicScholar] || owner != giCurPlayer ||
        student->playerOwner != owner || (human && !gpGame->IsLocalHuman(owner)))
        return;
    const THeroID tutorID = teacher->id, pupilID = student->id;
    const MemoryActor tutor = MemoryActor::forHero(tutorID, owner);
    const MemoryActor pupil = MemoryActor::forHero(pupilID, owner);
    const int day = gpGame->get_current_turn();
    const int balance = read(ScholarPool, tutorID);
    const int prior = student->experience;
    const type_point from(teacher->mapX, teacher->mapY, teacher->mapZ);
    const type_point to(student->mapX, student->mapY, student->mapZ);
    ShareExperience e = {{0}};
    strncpy(e.teacher, teacher->name, sizeof(teacher->name));
    strncpy(e.student, student->name, sizeof(student->name));
    e.female = !teacher->IsMale();
    e.mastery = teacher->SSLevel[eSecSkillMagicScholar];
    e.credit = min(credit, min(balance, experienceRoom(*student)));
    e.movement = teacher->currMobility;
    e.available = student->currMobility;
    e.human = human;
    ShareExperienceResult r = {0};
    if (!emit(e, r) || r.experience <= 0 || r.experience > e.credit ||
        r.cost <= 0 || r.cost > e.available || r.cost > e.movement)
        return;
    if (human) {
        NormalDialog(r.prompt, NORMAL_DIALOG_YESNO);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return;
    }
    if (!tutor.current() || !pupil.current() || day != gpGame->get_current_turn() ||
        owner != giCurPlayer || (human && !gpGame->IsLocalHuman(owner)))
        return;
    teacher = gpGame->GetHero(tutorID);
    student = gpGame->GetHero(pupilID);
    if (teacher->mapX != from.x || teacher->mapY != from.y || teacher->mapZ != from.z ||
        student->mapX != to.x || student->mapY != to.y || student->mapZ != to.z ||
        teacher->SSLevel[eSecSkillMagicScholar] != e.mastery || read(ScholarPool, tutorID) != balance ||
        student->experience != prior || experienceRoom(*student) < r.experience ||
        teacher->currMobility != e.movement || student->currMobility != e.available)
        return;
    teacher->currMobility -= r.cost;
    student->currMobility -= r.cost;
    store(ScholarPool, tutorID, balance - r.experience);
    student->GiveExperience(r.experience, true, true);
}

void heroMeeting(hero* first, hero* other, bool human)
{
    meetScholar(first,other);
    if (!handles(onShareExperience) || first == other || first->id == other->id ||
        unsigned(first->playerOwner) >= kNumPlayers || first->playerOwner != other->playerOwner ||
        unsigned(first->id) >= kNumHeroes || unsigned(other->id) >= kNumHeroes)
        return;
    // Experience earned through this meeting is usable at the next one.
    int firstCredit = read(ScholarPool, first->id);
    int otherCredit = read(ScholarPool, other->id);
    const MemoryActor a = MemoryActor::forHero(first->id, first->playerOwner);
    const MemoryActor b = MemoryActor::forHero(other->id, other->playerOwner);
    teach(first, other, firstCredit, human);
    if (a.current() && b.current())
        teach(other, first, otherCredit, human);
}

void prepareArmy(hero* who, bool tavern)
{
    if (!handles(onStartingArmy) || !who || unsigned(who->id) >= kNumHeroes ||
        who->hero_class < 0 || who->hero_class >= kNumHeroClasses ||
        (tavern && (who->playerOwner >= 0 || who->mapX > 0 || (who->flags & hero::HERO_FLAG_FLED_TO_TAVERN))) ||
        (!tavern && who->playerOwner < 0))
        return;
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    int type = a.m_type == eHeroAbilityCreatureUpgrade ? a.m_upgradeResult : a.m_subject;
    const bool troops = a.m_type == eHeroAbilityCreature || a.m_type == eHeroAbilityCreatureUniversal ||
                        a.m_type == eHeroAbilityCreatureUpgrade;
    int tier = troops && ordinaryUnit(type) ? akCreatureTypeTraits[type].level : -1;
    int promoted = a.m_type == eHeroAbilityCreatureUpgrade ? type : -1;
    if (promoted < 0 && tier >= 0) {
        int next = gpGame->get_upgraded_creature_type(TCreatureType(type));
        if (ordinaryUnit(next))
            promoted = next;
    }
    StartingArmy e = { a.m_type, a.m_subject, promoted, tier,
        who->SSLevel[eSecSkillSiegeBallistics] || who->IsWieldingArtifact(eArtifactAmmoCart),
        who->SSLevel[eSecSkillBattlefieldBallistics] || who->IsWieldingArtifact(eArtifactBallista),
        who->SSLevel[eSecSkillFirstAid] || who->IsWieldingArtifact(eArtifactFirstAidTent),
        neutralTown(), tavern, gpGame->get_current_turn(),
        read(TavernReturn, who->id), generatedMap() };
    e.resultTier = -1;
    if (ordinaryUnit(promoted)) {
        e.resultTier = akCreatureTypeTraits[promoted].level;
        e.resultFight = akCreatureTypeTraits[promoted].baseFightValue;
    }
    StartingArmyResult r = {{0}};
    int i;
    for (i = 0; i < 3; ++i)
        r.creatures[i] = gDwellingType[int(who->hero_class) / 2][i];
    if (!emit(e, r) || !r.budget)
        return;
    ArmyBudget draw = {{0}};
    for (i = 0; i < 3; ++i) {
        if (!ordinaryUnit(r.creatures[i]))
            continue;
        draw.fight[i] = akCreatureTypeTraits[r.creatures[i]].baseFightValue;
    }
    draw.budget = r.budget;
    ArmyBudgetResult sizes = {0};
    if (!emit(draw, sizes))
        return;
    int cost = 0;
    for (i = 0; i < 3; ++i) {
        if (!sizes.counts[i])
            continue;
        if (draw.fight[i] <= 0 || sizes.counts[i] < 0 || sizes.counts[i] > (draw.budget - cost) / draw.fight[i])
            return;
        cost += sizes.counts[i] * draw.fight[i];
    }
    if (!cost)
        return;
    int filled = 0;
    for (i = 0; i < 3; ++i) {
        if (sizes.counts[i]) {
            who->heroArmy.armies[filled] = TCreatureType(r.creatures[i]);
            who->heroArmy.numTroops[filled++] = sizes.counts[i];
        }
        TArtifactSlot slot = TArtifactSlot(eArtifactSlotWarMachine1 + i);
        if (r.machines[i] && who->get_artifact(slot).type == eArtifactNone)
            who->equip_artifact(TArtifact(eArtifactBallista + i), slot);
    }
    for (; filled < 3; ++filled) {
        who->heroArmy.armies[filled] = eCreatureNone;
        who->heroArmy.numTroops[filled] = 0;
    }
}

void returnToTavern(hero* who)
{
    if (handles(onStartingArmy))
        store(TavernReturn, who->id, gpGame->get_current_turn());
}


static bool identity(const hero* who, ClassIdentityResult& r)
{
    if (!handles(onClassIdentity) || !who || who->id < 0 || who->id >= kNumHeroes ||
        who->hero_class < 0 || who->hero_class >= kNumHeroClasses)
        return false;
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    ClassIdentity e = {who->id, who->hero_class, a.m_type, a.m_subject};
    return emit(e, r);
}

const char* className(const hero* who)
{
    if (hasCareers()) {
        const char* title = occupation(who);
        if (title)
            return title;
    }
    static char names[kNumHeroes][36];
    ClassIdentityResult r = {{0}};
    if (!identity(who, r) || !r.name[0])
        return NULL;
    strcpy(names[who->id], r.name);
    return names[who->id];
}

// Option 733 takes the book and the spells from the specialists for First Aid. What a map or a
// campaign gives them comes later and stays.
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

LevelPlan::LevelPlan(const hero* who, int stat, int last, const bool* bans)
    : primary(stat), selected(0), target(last), learned(-1), heroId(who->id),
      owner(who->playerOwner), level(who->Level), warfare(0),
      scope(MemoryActor::forMap()), active(scope.current()), third(false), banked(false), interactive(true)
{
    note[0] = 0;
    forbidden = bans ? bans : gpGame->m_ssDisabled;
    options[0] = options[1] = GameOffer;
    options[2] = -1;
    readRanks(who);
}

void LevelPlan::readRanks(const hero* who)
{
    memcpy(levels, who->SSLevel, sizeof(levels));
    for (int i = 0; i < kNumSecSkills; ++i)
        ranks[i] = skillRank(who, i);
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

namespace {
void describeLevel(const hero& h, const LevelPlan& plan, int phase, HeroLevel& e)
{
    e.phase = phase;
    e.hero = h.id;
    e.profession = h.hero_class;
    e.level = h.Level;
    e.previous = phase == HeroLevelPhaseBatch ? plan.target : h.Level - 1;
    e.target = phase == HeroLevelPhaseBatch ? h.Level : plan.target;
    e.lastWisdom = h.lastWisdom;
    e.lastSchool = h.last_magic_school_level;
    e.third = plan.third;
    e.selected = plan.selected;
    e.combat = gpCombatManager != 0;
    e.primary = plan.primary;
    e.owner = unsigned(h.playerOwner) < kNumPlayers ? h.playerOwner : -1;
    e.owned = e.owner >= 0;
    e.human = e.owned && gpGame->IsHuman(e.owner);
    e.started = e.owned && !gbInNewGameSetup;
    if (phase == HeroLevelPhaseLessons || phase == HeroLevelPhaseLearned)
        describeRival(h,e);
    e.setup = !!gbInNewGameSetup;
    e.interactive = plan.interactive && e.started && gpGame->IsLocalHuman(e.owner);
    e.career = hasCareers();
    e.mapRules = activeMapRules();
    strncpy(e.name, h.name, sizeof(e.name)-1);
    e.representative = phase == HeroLevelPhaseEnter ? warfareIcon(&h) : plan.warfare;
    e.trained = hasSpy(e.hero);
    for (int body = 0; body < kNumArtifactSlots; ++body) {
        const int item = h.get_artifact(TArtifactSlot(body)).type;
        if (unsigned(item) < kNumArtifactTypes)
            ++e.worn[item];
    }
    e.solo = !!gbGoSolo;
    e.difficulty = gpGame->sSetup.difficulty;
    e.scholar = h.SSLevel[eSecSkillMagicScholar];
    e.limit = maxSkills();
    e.warfare = handles(onWarfare);
    e.learned = plan.learned;
    e.banked = plan.banked;
    for (int i = 0; i < kNumSecSkills; ++i) {
        e.levels[i] = plan.levels[i];
        e.ranks[i] = skillRank(&h, i);
        e.forbidden[i] = plan.forbidden[i];
    }
    // Automatic gains use the stored byte. Manual purchases have a
    // separate cap, which is lower than the storage limit.
    for (int j = 0; j < kNumPrimarySkills; ++j)
        e.room[j] = min(255, max(0, primaryLimit() - h.GetStoredPrimarySkill(j)));
    if (phase == HeroLevelPhaseEnter)
        describeStudy(&h, e);
    for (int slot = 0; slot < 3; ++slot)
        e.options[slot] = plan.options[slot];
}

bool validChoices(const hero* h, const HeroLevel& e, const HeroLevelResult& r, bool replace)
{
    const int count = learnedSkills(h);
    bool machine = false;
    for (int i = 0; i < 3; ++i) {
        int skill = r.options[i];
        if ((replace && skill == GameOffer) || (i && r.options[i - 1] == -1 && skill != -1))
            return false;
        if (!replace && i == 2 && skill != -1)
            return false;
        if (skill < 0)
            continue;
        if (e.levels[skill] >= 3 || e.ranks[skill] >= 5 ||
            (!e.ranks[skill] && (e.forbidden[skill] || count >= e.limit)))
            return false;
        for (int j = 0; j < i; ++j)
            if (r.options[j] == skill)
                return false;
        if (e.warfare && warfareMember(skill)) {
            if (machine)
                return false;
            machine = true;
        }
    }
    return r.selected == 0 || (replace && r.options[r.selected] >= 0);
}

void improveStats(hero* who, const HeroLevelResult& r)
{
    for (int i = 0; i < kNumPrimarySkills; ++i)
        if (r.gains[i])
            who->AdjustPrimarySkill(i, r.gains[i]);
}

bool grantLevel(hero* who, LevelPlan& plan, const HeroLevel& e, const HeroLevelResult& r,
                const Listener& listener)
{
    const int xp = read(ScholarPool, who->id);
    const int credit = read(PrimaryCredit, who->id);
    if ((r.lessons && (xp < 0 || xp > INT_MAX - r.lessons)) ||
        (r.credit && (!e.human || e.setup || plan.third || plan.banked || credit < 0 ||
          credit > INT_MAX - r.credit || !provides(listener, "primary_credit") ||
          !subscribed(onHeroCommand, listener.module))))
        return false;
    if (r.lessons)
        store(ScholarPool, who->id, xp + r.lessons);
    improveStats(who, r);
    // The level dialog has one line. A later lesson must leave room for
    // the note that already accompanied an earlier award.
    if (r.note[0] && (e.phase == HeroLevelPhaseEnter || !plan.note[0]))
        strcpy(plan.note, r.note);
    if (r.credit) {
        store(PrimaryCredit, who->id, credit + r.credit);
        plan.banked = true;
    }
    return true;
}

// Validate the full ordered sequence before changing any skills. A
// replacement spends one learned skill at the same mastery. Warfare
// can remove two additional representatives of that same skill.
static bool validStudy(const HeroLevel& e, const HeroLevelResult& r)
{
    const LevelStudy& study = r.study;
    const bool travel = r.action == HeroLevelActionTravel;
    const bool retrain = r.action == HeroLevelActionRetrain;
    if (e.rival.bare && !retrain && r.action != HeroLevelActionPass)
        return false;
    if (travel != (study.portal || study.fly) ||
        (travel && (!e.rival.active || e.rival.tyrant || e.phase != HeroLevelPhaseLessons)) ||
        (retrain && (!e.rival.active || !e.rival.rank || e.phase != HeroLevelPhaseLearned)) ||
        (study.steps && (!retrain || !e.rival.bare)))
        return false;
    int i;
    for (i = study.steps; i < 48; ++i)
        if (study.skill[i] || study.level[i])
            return false;
    if (!study.steps)
        return true;
    int skills[kNumSecSkills];
    for (i = 0; i < kNumSecSkills; ++i)
        skills[i] = e.rival.skills[i];
    int previous = -1, mastery = 0;
    for (i = 0; i < study.steps; ++i) {
        const int skill = study.skill[i], next = study.level[i];
        if (!next) {
            if (!skills[skill])
                return false;
            if (previous < 0) {
                previous = skill;
                mastery = skills[skill];
            } else if (!e.warfare || !warfareMember(previous) || !warfareMember(skill)) {
                return false;
            }
        } else {
            if (previous < 0 || skill == previous || skills[skill] || next != mastery)
                return false;
            if (e.warfare && (warfareMember(skill) || warfareMember(previous))) {
                // Joined machine skills share one mastery and one slot.
                if (warfareMember(skill) && warfareMember(previous))
                    return false;
                for (int j = 0; j < kNumSecSkills; ++j)
                    if (warfareMember(j) && skills[j])
                        return false;
            }
            previous = -1;
        }
        skills[skill] = next;
    }
    return previous < 0;
}

static void resetAward(HeroLevelResult& r)
{
    r.first = r.second = -1;
    r.options[0] = r.options[1] = r.options[2] = -1;
}

bool acceptLevel(hero* who, LevelPlan& plan, const HeroLevel& e, const HeroLevelResult& r,
                 const Listener& listener)
{
    const bool entering = e.phase == HeroLevelPhaseEnter;
    const bool grants = r.action == HeroLevelActionGrant;
    const bool award = e.phase == HeroLevelPhaseAward;
    const bool preparing = e.phase == HeroLevelPhasePrepare;
    if (!checkOfficer(e,r) || !checkLesson(e,r) || !validStudy(e,r))
        return false;
    const int limit = preparing ? 2 : e.phase == HeroLevelPhaseLessons && e.rival.active ? 3 : 1;
    int total = 0;
    for (int i = 0; i < kNumPrimarySkills; ++i) {
        if (r.gains[i] > e.room[i] || r.gains[i] > limit)
            return false;
        total += r.gains[i];
    }
    if ((total && !grants && r.action != HeroLevelActionPrepare) ||
        total > (preparing ? 2 : e.phase == HeroLevelPhaseLessons ? 4 : 1) ||
        ((r.credit || r.lessons) && (!grants || !award)) ||
        (r.note[0] && (!grants || (!entering && e.phase != HeroLevelPhaseLessons) || !total)) ||
        (r.notice[0] && r.action != HeroLevelActionPrepare) ||
        (r.representative && r.action != HeroLevelActionWarfare) ||
        (r.action != HeroLevelActionSpell && (r.first >= 0 || r.second >= 0 || r.prompt[0] || r.retire)))
        return false;
    if (r.action != HeroLevelActionGifts) {
        if (r.single[0] || r.multiple[0])
            return false;
        for (int gift = 0; gift < 75; ++gift)
            if (r.qualities[gift])
                return false;
    }
    if (r.action != HeroLevelActionPrepare && r.action != HeroLevelActionChoices &&
        (r.selected || r.options[0] != -1 || r.options[1] != -1 || r.options[2] != -1))
        return false;
    switch (r.action) {
    case HeroLevelActionPass:
        return true;
    case HeroLevelActionPrepare:
    case HeroLevelActionChoices: {
        const bool choices = r.action == HeroLevelActionChoices;
        if ((!preparing && !(choices && award)) || plan.third || plan.banked ||
            !validChoices(who, e, r, choices))
            return false;
        plan.primary = r.primary;
        memcpy(plan.options, r.options, sizeof(plan.options));
        plan.selected = r.selected;
        plan.third = choices;
        improveStats(who, r);
        if (r.notice[0] && e.started && gpGame->IsLocalHuman(e.owner))
            NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT);
        return true;
    }
    case HeroLevelActionGrant:
        return (entering || award || e.phase == HeroLevelPhaseLessons) && grantLevel(who, plan, e, r, listener);
    case HeroLevelActionSpell:
        return entering && studySpell(who, plan, e, r);
    case HeroLevelActionRecruit:
        return entering && !e.trained && provides(listener, "assignments") && trainSpy(e.hero);
    case HeroLevelActionWarfare:
        if (!entering || !e.warfare || !warfareMember(r.representative) ||
            (e.representative && r.representative != e.representative))
            return false;
        plan.warfare = r.representative;
        return true;
    case HeroLevelActionGifts:
        return grantLevelGifts(who, plan, e, r);
    case HeroLevelActionTrain:
        if (e.phase != HeroLevelPhaseLessons || (!e.career && !r.officer.train) || !e.owned ||
            (e.setup && e.human) || e.leader.hero != e.hero)
            return false;
        applyOfficer(who, e, r);
        applyLessons(who, e, r);
        return true;
    case HeroLevelActionTravel:
        if (r.study.portal)
            who->SetSpellAccess(eSpellPortal,true,true);
        if (r.study.fly)
            who->SetSpellAccess(eSpellFlight,true,true);
        return true;
    case HeroLevelActionRetrain: {
        if (e.rival.bare) {
            for (int i = 0; i < r.study.steps; ++i)
                setSkill(who,r.study.skill[i],r.study.level[i]);
            return true;
        }
        // Only the requesting listener runs again. Keep the same natural
        // ranks through validation and application, then restore the gear.
        Undressed bare(who);
        if (!plan.current(who) || !activeListener(listener))
            return false;
        HeroLevel natural = e;
        natural.rival.bare = true;
        for (int i = 0; i < kNumSecSkills; ++i)
            natural.rival.skills[i] = min(3,int(who->SSLevel[i]));
        HeroLevelResult reply = {0};
        resetAward(reply);
        if (!emitOne(listener,natural,reply))
            return true;
        return plan.current(who) && activeListener(listener) && acceptLevel(who,plan,natural,reply,listener);
    }

    case HeroLevelActionReview:
        if (e.phase != HeroLevelPhaseLearned || !e.started || !e.career)
            return false;
        reviewCareer(who, true);
        return true;
    }
    return false;
}
} // namespace

void runLevel(hero* who, LevelPlan& plan, LevelPhase phase)
{
    Listener listener;
    if (!who || unsigned(who->id) >= kNumHeroes || unsigned(who->hero_class) >= kNumHeroClasses ||
        !firstListener(onHeroLevel, listener))
        return;
    // Both ordinary and career three-choice levels bypass the native draw.
    // Record a successful lesson before notifying the other level rules.
    if (phase == HeroLevelPhaseLearned && plan.third && plan.current(who)) {
        if (plan.learned == eSecSkillWisdom)
            who->lastWisdom = who->Level;
        if (plan.learned >= eSecSkillSchoolOfFireMagic && plan.learned <= eSecSkillSchoolOfEarthMagic)
            who->last_magic_school_level = who->Level;
    }
    ClassIdentityResult c = {{0}};
    const bool choosing = phase == HeroLevelPhasePrepare || phase == HeroLevelPhaseAward;
    if (choosing)
        identity(who, c);
    // Each listener gets a new result. Passing leaves the immutable
    // input unchanged, including the spell list and the equipment survey.
    HeroLevel e;
    bool refresh = true;
    do {
        if (!plan.current(who))
            return;
        if (refresh) {
            memset(&e, 0, sizeof(e));
            describeLevel(*who, plan, phase, e);
            if (phase == HeroLevelPhaseLessons && e.owned) {
                if (e.career)
                    describeLessons(who, e);
                describeOfficer(who, e);
            }
            if (choosing) {
                e.path = c.path;
                e.land = landMap();
            }
            refresh = false;
        }
        HeroLevelResult r = {0};
        resetAward(r);
        if (!emitOne(listener, e, r))
            continue;
        if (!acceptLevel(who, plan, e, r, listener))
            rejectRequest(listener, "invalid level award or skill offer");
        else
            refresh = r.action != HeroLevelActionPass;
    } while (nextListener(listener));
}

// Standalone three-choice levels settle here. Under Advanced Classes the
// same proposal is evaluated before lessons, with virtual promotion ranks.
bool promotion(hero* who, LevelPlan& plan, bool interactive)
{
    const bool prepared = plan.third;
    runLevel(who, plan, HeroLevelPhaseAward);
    if (!plan.current(who))
        return true;
    if (!plan.third || prepared)
        return false;
    const int owner = who->playerOwner;
    const bool prompt = interactive && !gbInNewGameSetup && unsigned(owner) < kNumPlayers &&
                        gpGame->IsLocalHuman(owner);
    int choice = plan.selected;
    who->AdjustPrimarySkill(plan.primary, 1);
    if (prompt) {
        const MemoryActor actor = MemoryActor::forHero(who->id, owner);
        int offers[3];
        for (int i = 0; i < 3; ++i) {
            const int skill = plan.options[i];
            offers[i] = skill < 0 ? -1 : skillOffer(skill, plan.ranks[skill] + 1);
        }
        const int selected = askThreeSkills(who, plan.primary, offers);
        if (!actor.current() || !plan.unchanged(who) || !gpGame->IsLocalHuman(owner))
            return true;
        if (selected >= 0 && selected < 3 && plan.options[selected] >= 0)
            choice = selected;
    }
    if (plan.options[choice] >= 0) {
        const int skill = plan.options[choice];
        if (!plan.ranks[skill] && (plan.forbidden[skill] || learnedSkills(who) >= maxSkills()))
            return true;
        plan.selected = choice;
        who->GiveSS(skill, 1);
        if (who->SSLevel[skill] > plan.ranks[skill])
            plan.learned = skill;
    }
    if (prompt)
        refreshMapLocators();
    return true;
}

int primaryCap()
{
    return archRepairs() ? 249 : kMaxPrimarySkillLevel;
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
float necromancyGrail(const hero& who)
{
    if (!handles(onSkillRules))
        return 0.2f;
    return (20 + rates(skillRank(&who, eSecSkillNecromancy)).extraGrail) / 100.0f;
}

float elementalOrb(const hero& who)
{
    if (!handles(onSkillRules))
        return 1.5f;
    return (150 + rates(skillRank(&who, eSecSkillSorcery)).extraOrb) / 100.0f;
}

// Level-dependent specialties share a projection. For a secondary skill
// the amount is the new total, for a spell it is the bonus alone.
int specialtyAmount(const hero& who, int base, int ordinary, int targetLevel)
{
    if (!handles(onSkillRules) || unsigned(who.id) >= kNumHeroes)
        return ordinary;
    const THeroSpecificAbility& ability = akHeroSpecificAbilities[who.id];
    SkillRules e = {0, SkillContextSpecialty};
    e.unit = -1;
    e.level = who.Level;
    e.ability = ability.m_type;
    e.subject = ability.m_subject;
    e.targetLevel = targetLevel;
    e.base = base;
    e.sailing = (who.flags & hero::HERO_FLAG_IN_BOAT) != 0;
    for (int i = 0; i < kNumSecSkills; ++i)
        e.skills[i] = skillRank(&who, i);
    if (e.ability == eHeroAbilitySecondarySkill && unsigned(e.subject) < kNumSecSkills)
        e.rank = e.skills[e.subject];
    for (int slot = 0; slot < kNumArtifactSlots; ++slot) {
        const int item = who.get_artifact(TArtifactSlot(slot)).type;
        if (unsigned(item) < kNumArtifactTypes)
            e.worn[item] = true;
    }
    SkillRulesResult r = {{0}};
    r.specialtyAmount = ordinary;
    if (!emit(e, r))
        return ordinary;
    if (e.ability == eHeroAbilitySecondarySkill)
        return unsigned(r.specialtyAmount) <= 1000000 ? r.specialtyAmount : ordinary;
    const __int64 sum = (__int64)base + r.specialtyAmount;
    return sum >= INT_MIN && sum <= INT_MAX ? r.specialtyAmount : ordinary;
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

// The new day adjustment precedes income. A replacement instead owns
// the later outdoor, guild, well and screen calculations together.
enum RecoveryMode { RecoveryNormal, RecoveryAdjustment, RecoveryReplacement, RecoverySupplement };
enum RecoveryPhase { RecoveryRate, RecoveryRules, RecoveryBefore, RecoveryOrdinary, RecoveryAfter, RecoveryDisplay };

static int recoveryMode(int* refillItem = NULL)
{
    ManaRecovery e = {0};
    e.phase = RecoveryRules;
    ManaRecoveryResult r = {0};
    r.refillItem = eArtifactWizardsWell;
    const bool answered = handles(onManaRecovery) && emit(e,r);
    if (refillItem)
        *refillItem = answered ? r.refillItem : eArtifactWizardsWell;
    return answered ? r.mode : RecoveryNormal;
}

static bool recovery(const hero* who, int guild, bool well, ManaRecoveryResult& r,
                     int phase = RecoveryRate, int base = 0)
{
    if (!handles(onManaRecovery) || !who || unsigned(who->id) >= kNumHeroes)
        return false;
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    ManaRecovery e = {0};
    e.phase = phase;
    e.base = base;
    e.specialist = a.m_type == eHeroAbilitySecondarySkill && a.m_subject == eSecSkillMysticism;
    e.guild = guild;
    e.visit = well;
    if (phase == RecoveryAfter || phase == RecoveryDisplay) {
        e.maximum = spellLimit(who);
        e.mysticism = skillRank(who, eSecSkillMysticism);
        const SkillRulesResult& rank = rates(e.mysticism);
        e.flat = rank.skill[eSecSkillMysticism];
        e.percent = rank.manaPercent;
        e.supply = supplyMana(who);
        e.charm = wornOnce(who, eArtifactCharmOfMana);
        e.talisman = wornOnce(who, eArtifactTalismanOfMana);
        e.orb = wornOnce(who, eArtifactMysticOrbOfMana);
        e.well = wornOnce(who, eArtifactWizardsWell);
    } else {
        e.maximum = who->GetMaxMana();
        e.mysticism = who->SSLevel[eSecSkillMysticism];
        e.charm = who->IsWieldingArtifact(eArtifactCharmOfMana);
        e.talisman = who->IsWieldingArtifact(eArtifactTalismanOfMana);
        e.orb = who->IsWieldingArtifact(eArtifactMysticOrbOfMana);
        e.well = who->IsWieldingArtifact(eArtifactWizardsWell);
    }
    e.level = who->Level;
    e.mana = r.mana = who->mana;
    e.human = unsigned(who->playerOwner) < kNumPlayers && gpGame->IsHuman(who->playerOwner);
    if (unsigned(who->playerOwner) < kNumPlayers && !e.human)
        e.difficulty = gpGame->sSetup.difficulty;
    if (!emit(e,r))
        return false;
    if (phase == RecoveryRate)
        return r.mode == RecoveryReplacement;
    if (phase == RecoveryBefore)
        return r.mode == RecoveryAdjustment;
    if (phase == RecoveryOrdinary)
        return r.mode == RecoveryReplacement || r.mode == RecoverySupplement;
    if (phase == RecoveryAfter && (r.mana < e.mana || r.mana > max(e.mana, e.maximum)))
        return false;
    return r.mode == RecoverySupplement;
}

// The regular increment and the complete rate printed on a hero's card.
int recoveryBonus(const hero* who, bool display, int ordinary)
{
    ManaRecoveryResult r = {0};
    if (display)
        return recovery(who, 0, false, r, RecoveryDisplay) ? r.rate : 0;
    if (!who)
        return ordinary;
    const bool answered = recovery(who, 0, false, r, RecoveryOrdinary, ordinary);
    if (answered && r.mode == RecoveryReplacement)
        return min(int(SHRT_MAX), r.rate);
    const int base = Rules::recovery(*who, ordinary);
    return min(int(SHRT_MAX), base + (answered ? r.rate : 0));
}

// At map start and after normal recovery, including town guilds. A day
// may start with extra mana. Only a gain below the cap can change it.
void finishRecovery()
{
    if (recoveryMode() != RecoverySupplement)
        return;
    for (int id = 0; id < kNumHeroes; ++id) {
        hero* who = gpGame->GetHero(THeroID(id));
        if (who->id != id || unsigned(who->playerOwner) >= kNumPlayers)
            continue;
        ManaRecoveryResult r = {0};
        if (recovery(who, 0, false, r, RecoveryAfter) && r.mana > who->mana && r.mana <= SHRT_MAX)
            who->mana = short(r.mana);
    }
}

void prepareRecovery()
{
    if (recoveryMode() != RecoveryAdjustment)
        return;
    for (int id = 0; id < kNumHeroes; ++id) {
        hero* who = gpGame->GetHero(THeroID(id));
        if (unsigned(who->playerOwner) >= kNumPlayers || who->id != id)
            continue;
        ManaRecoveryResult r = {0};
        if (recovery(who,0,false,r,RecoveryBefore) && r.mana >= 0 && r.mana <= SHRT_MAX)
            who->mana = short(r.mana);
    }
}

int manaRate(const hero* who, int guild, bool well)
{
    ManaRecoveryResult r = {0};
    if (recovery(who, guild, well, r))
        return r.rate;
    int refillItem;
    recoveryMode(&refillItem);
    if (guild || well || (refillItem >= 0 && who->IsWieldingArtifact(TArtifact(refillItem))))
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

bool restoreMana(int& refillItem)
{
    if (recoveryMode(&refillItem) != RecoveryReplacement)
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

int manaHint(const hero* who, bool map)
{
    const bool linked = Rules::available(Rules::Recovery);
    if (!who || (!linked && !handles(onManaRecovery)))
        return 0;
    int guild = 0;
    for (int i = 0; i < gpGame->townPool.size(); ++i) {
        const town* site = gpGame->GetTown(i);
        if (site->occupyingHero == who->id || site->garrisonHero == who->id) {
            guild = guildLevel(site);
            break;
        }
    }
    if (linked) {
        const int cap = who->GetMaxMana();
        const int rate = manaRate(who, guild, false);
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
    ManaRecoveryResult r = {0};
    if (!recovery(who, guild, false, r))
        return 0;
    std::string line = map ? r.mapHint : r.details;
    formatAmount(line, "@currSp@", who->mana);
    formatAmount(line, "@maxSp@", who->GetMaxMana());
    formatAmount(line, "@regenSp@", r.rate);
    std::string::size_type index = line.find("@hero@");
    if (index != std::string::npos)
        line.replace(index, 6, who->name);
    // The original joins the two texts without a break.
    if (!map)
        line = std::string(gText) + line;
    if (line.empty() || line.size() >= sizeof(gText)) {
        report("mana hint does not fit");
        return 0;
    }
    strcpy(gText, line.c_str());
    return r.rate;
}
}
