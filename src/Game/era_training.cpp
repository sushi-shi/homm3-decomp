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
#include "advmgr.h"
#include "era_training.h"
#include "era_classes.h"
#include "era_career.h"
#include "era_skills.h"
#include "era_balance.h"
#include "era_ranks.h"
#include "era_dialog.h"
#include "era_landmarks.h"
#include "era_repairs.h"
#include "cmbtmgr.h"
#include "army.h"
#include "combatwindow.h"
#include "soundmgr.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// The menu uses the spells the hero can still learn on this particular map.
static int available(const hero* who,int spell)
{
    return gpGame->m_spellDisabledInfo[spell] || who->is_in_spellbook(SpellID(spell))
        ? -1 : akSpellTraits[spell].m_level;
}

void describeStudy(const hero* who, HeroLevel& e)
{
    e.book=who->IsWieldingArtifact(eArtifactSpellbook);
    e.vacant=learnedSkills(who)<e.limit;
    e.female=who->get_sex()!=eSexMale;
    for (int spell=0; spell<kNumSpells; ++spell)
        e.spells[spell]=available(who,spell);
    for (int i=0; i<kNumPrimarySkills; ++i)
        if (gStatNames[i])
            strncpy(e.stats[i],gStatNames[i],sizeof(e.stats[i])-1);
}

bool studySpell(hero* who,LevelPlan& plan,const HeroLevel& e,const HeroLevelResult& r)
{
    const int rank=e.ranks[eSecSkillEagleEye];
    const bool spells=r.first>=0;
    if (!rank || e.setup || spells!=(r.second>=0) || (r.retire && spells) ||
        ((r.retire || spells) && !e.book) ||
        (spells && (e.spells[r.first]<0 || e.spells[r.second]<0)))
        return false;
    int id=r.second;
    if (e.interactive && r.prompt[0]) {
        const bool pair=spells && r.first!=r.second;
        int kind=r.retire ? RES_SECONDARY_SKILL : spells ? RES_SPELL : -1;
        NormalDialog(r.prompt,pair ? NORMAL_DIALOG_CHOOSE : NORMAL_DIALOG_DEFAULT,-1,-1,
                     kind,r.retire ? skillOffer(eSecSkillEagleEye,rank) : r.first,
                     pair ? RES_SPELL : -1,r.second,-1,0,-1,0);
        if (!plan.unchanged(who) || !gpGame->IsLocalHuman(e.owner) ||
            e.book != int(who->IsWieldingArtifact(eArtifactSpellbook)))
            return true;
        for (int spell=0; spell<kNumSpells; ++spell)
            if (e.spells[spell]!=available(who,spell))
                return true;
        if (pair) {
            if (gpWindowManager->dialogReturn==DIALOG_RETURN_CHOICE_1)
                id=r.first;
            else if (gpWindowManager->dialogReturn!=DIALOG_RETURN_CHOICE_2)
                return true;
        }
    }
    if (r.retire) {
        setSkill(who,eSecSkillEagleEye,0);
        plan.readRanks(who);
    } else if (id>=0)
        who->AddSpell(id);
    return true;
}

// WoG 205: experience every morning.
static void learn(hero* who,int players)
{
    LearningDay e={who->SSLevel[eSecSkillLearning],players};
    LearningDayResult r={0};
    if (emit(e,r) && r.experience>0 && who->experience<=INT_MAX-r.experience &&
        (!gpGame->sMapHeader.m_maxHeroLevel || who->Level<gpGame->sMapHeader.m_maxHeroLevel))
        who->GiveExperience(r.experience,1,false);
}

// WoG 203: resources every week. The hero keeps the kinds from the first time on.
static void collectEstates(hero* who,bool human)
{
    EstateWeek e={who->SSLevel[eSecSkillEstates]};
    EstateWeekResult r={{0}};
    int i;
    for (i=0; i<3; ++i)
        r.goods[i]=e.goods[i]=read(EstateGoods,who->id*3+i)-1;
    strncpy(e.hero,who->name,sizeof(e.hero)-1);
    if (!emit(e,r))
        return;
    std::vector<type_dialog_resource> pictures;
    for (i=0; i<3; ++i) {
        if (r.goods[i]!=e.goods[i])
            store(EstateGoods,who->id*3+i,r.goods[i]+1);
        if (r.amount[i])
            addPicture(pictures,r.goods[i],r.amount[i]);
    }
    if (human)
        askPictures(r.notice,pictures,NORMAL_DIALOG_DEFAULT,NULL);
    for (i=0; i<3; ++i)
        if (r.amount[i])
            who->GiveResource(EGameResource(r.goods[i]),r.amount[i]);
}

// WoG 211: a spell every week.
static void research(hero* who,bool human)
{
    Research e={who->SSLevel[eSecSkillMagicScholar],who->SSLevel[eSecSkillWisdom],
                who->IsWieldingArtifact(eArtifactSpellbook)};
    for (int spell=0; spell<kNumSpells; ++spell)
        if (!gpGame->m_spellDisabledInfo[spell] && !who->is_in_spellbook(SpellID(spell)))
            e.level[spell]=akSpellTraits[spell].m_level;
    strncpy(e.hero,who->name,sizeof(e.hero)-1);
    ResearchResult r={-1};
    if (!emit(e,r) || r.spell<0 || !e.level[r.spell])
        return;
    who->AddSpell(r.spell);
    if (human) {
        std::vector<type_dialog_resource> pictures;
        addPicture(pictures,RES_SPELL,r.spell);
        askPictures(r.notice,pictures,NORMAL_DIALOG_DEFAULT,NULL);
    }
}

void skillWeek(hero* who,bool human)
{
    if (handles(onEstateWeek) && who->SSLevel[eSecSkillEstates])
        collectEstates(who,human);
    if (handles(onResearch) && who->SSLevel[eSecSkillMagicScholar])
        research(who,human);
}

// Script 30: every hero of the player learns before the weekly part starts.
void skillMorning(int owner)
{
    if (gpGame->get_current_turn()<=1 || owner<0)
        return;
    const bool human=gpGame->IsLocalHuman(owner);
    int players=0, i;
    for (i=0; i<kNumPlayers; ++i)
        if (!gpGame->playerDead[i])
            ++players;
    hero* own[kNumHeroes];
    int count=0;
    for (i=0; i<kNumHeroes; ++i) {
        hero* who=gpGame->GetHero(THeroID(i));
        if (who->id==i && who->playerOwner==owner)
            own[count++]=who;
    }
    if (handles(onLearningDay))
        for (i=0; i<count; ++i)
            if (own[i]->SSLevel[eSecSkillLearning])
                learn(own[i],players);
    if (gpGame->day==1)
        for (i=0; i<count; ++i)
            skillWeek(own[i],human);
}

int tacticsSpeed(const hero* who)
{
    if (!handles(onFieldTactics) || !who || !who->SSLevel[eSecSkillBattleTactics])
        return 0;
    FieldTactics e={who->SSLevel[eSecSkillBattleTactics]};
    FieldTacticsResult r={0};
    return emit(e,r) ? r.speed : 0;
}

bool replaceTactics()
{
    if (!handles(onFieldTactics))
        return false;
    FieldTactics e={0};
    FieldTacticsResult r={0};
    return emit(e,r) && r.replace;
}

// The encounter owns a temporary formation for the wandering army.
// Restore surviving slots that still hold the downgraded type before
// the map counts the survivors.
Disarmed::Disarmed() : leader(NULL), group(NULL) {}

static const hero* s_resistant;
static bool s_reduced[7];

// The reduced stacks light up as soon as the battlefield is visible.
void disarmVisible(combatManager& battle)
{
    if (!s_resistant || battle.IsQuickCombat())
        return;
    bool stacks[2][combatManager::MAX_COMBAT_ARMIES]={{false}};
    for (int i=0; i<battle.numArmies[COMBAT_DEFENDER]; ++i) {
        const army& stack=battle.Armies[COMBAT_DEFENDER][i];
        if (unsigned(stack.origPos)<7 && stack.numTroops>0)
            stacks[COMBAT_DEFENDER][i]=s_reduced[stack.origPos];
    }
    launch_sample("Resurect.wav");
    battle.ShowMassSpell(stacks,57,false);
}

void disarmRound(combatManager& battle)
{
    if (!s_resistant || battle.IsQuickCombat() || !battle.mainWindow)
        return;
    DisarmNotice e={{0}};
    strncpy(e.hero,s_resistant->name,sizeof(e.hero)-1);
    e.female=s_resistant->get_sex()!=eSexMale;
    // WoG 72 can give a wandering army a hero before the first round.
    const hero* defender=battle.Heroes[COMBAT_DEFENDER];
    if (defender)
        strncpy(e.defender,defender->name,sizeof(e.defender)-1);
    DisarmNoticeResult r={{0}};
    if (emit(e,r) && r.message[0])
        battle.mainWindow->combat_message(r.message,true,false);
    s_resistant=NULL;
}

void Disarmed::apply(const hero* who,armyGroup* target)
{
    s_resistant=NULL;
    if (group || !handles(onDisarm) || !who || !target || !who->SSLevel[eSecSkillMagicResistance])
        return;
    int lower[kNumCreatureAndSiegeWeaponTypes];
    int u;
    for (u=0; u<kNumCreatureAndSiegeWeaponTypes; ++u)
        lower[u]=-1;
    for (u=0; u<kNumCreatureAndSiegeWeaponTypes; ++u) {
        if (!unitAvailable(u))
            continue;
        int up=gpGame->get_upgraded_creature_type(TCreatureType(u));
        if (up!=u && unitAvailable(up) && lower[up]<0 &&
            akCreatureTypeTraits[up].cost[GOLD]>akCreatureTypeTraits[u].cost[GOLD])
            lower[up]=u;
    }
    Disarm e={who->SSLevel[eSecSkillMagicResistance]};
    __int64 premium[7]={0};
    bool overflow=false;
    int i;
    for (i=0; i<7; ++i) {
        int type=target->armies[i];
        before[i]=type;
        after[i]=unitAvailable(type) ? lower[type] : -1;
        if (after[i]<0 || target->numTroops[i]<=0)
            continue;
        const __int64 price=__int64(akCreatureTypeTraits[type].cost[GOLD])-akCreatureTypeTraits[after[i]].cost[GOLD];
        if (price>0) {
            premium[i]=target->numTroops[i]*price;
            if (premium[i]>INT_MAX)
                overflow=true;
        }
    }
    // The rule only compares positive losses. If one exceeds the event's
    // integer range, send the relative order and preserve ties.
    for (i=0; i<7; ++i) {
        if (!premium[i])
            continue;
        e.loss[i]=overflow ? 1 : int(premium[i]);
        if (overflow)
            for (int j=0; j<7; ++j)
                if (premium[j]>0 && premium[j]<premium[i])
                    ++e.loss[i];
    }
    DisarmResult r={0};
    if (!emit(e,r))
        return;
    group=target;
    for (i=0; i<7; ++i) {
        if (e.loss[i] && r.replace[i])
            group->armies[i]=TCreatureType(after[i]);
        else
            after[i]=-1;
        s_reduced[i]=after[i]>=0;
        if (s_reduced[i])
            s_resistant=leader=who;
    }
}

void Disarmed::restore()
{
    if (!group)
        return;
    for (int i=0; i<7; ++i)
        if (after[i]>=0 && group->armies[i]==after[i] && group->numTroops[i]>0)
            group->armies[i]=TCreatureType(before[i]);
    group=NULL;
    leader=s_resistant=NULL;
}

void Disarmed::again()
{
    s_resistant=leader;
}
}
