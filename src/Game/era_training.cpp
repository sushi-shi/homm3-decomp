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
#include "era_hooks.h"
#include "era_rules.h"
#include "bridge.h"

#include <stdio.h>
#include <string.h>

namespace Era {

// A spell the hero can still learn on this particular map.
static int available(const hero* who,int spell)
{
    return gpGame->m_spellDisabledInfo[spell] || who->is_in_spellbook(SpellID(spell))
        ? -1 : akSpellTraits[spell].m_level;
}

static void readMasteries(const hero& who,int* ranks)
{
    for (int id=0; id<kNumSecSkills; ++id)
        ranks[id]=min(3,int(who.SSLevel[id]));
}

static void research(hero* who,bool human)
{
    Research e={gpGame->get_current_turn(),gpGame->day};
    readMasteries(*who,e.ranks);
    e.book=who->IsWieldingArtifact(eArtifactSpellbook);
    for (int spell=0; spell<kNumSpells; ++spell)
        e.level[spell]=max(0,available(who,spell));
    strncpy(e.hero,who->name,sizeof(e.hero)-1);
    ResearchResult r={-1};
    if (!emit(e,r) || r.spell<0 || !e.book || !e.level[r.spell])
        return;
    who->AddSpell(r.spell);
    if (human) {
        std::vector<type_dialog_resource> pictures;
        addPicture(pictures,RES_SPELL,r.spell);
        askPictures(r.notice,pictures,NORMAL_DIALOG_DEFAULT,NULL);
    }
}

void weeklyResearch(int owner)
{
    if (unsigned(owner)>=kNumPlayers || !handles(onResearch))
        return;
    const bool human=gpGame->IsLocalHuman(owner);
    for (int i=0; i<kNumHeroes; ++i) {
        hero* who=gpGame->GetHero(THeroID(i));
        if (who->id==i && who->playerOwner==owner)
            research(who,human);
    }
}

// What the rules add to the speed of a creature.
int battleSpeed(const hero& who, int unit, int speed)
{
    return heroNumber(HeroNumberSpeed, &who, speed, speed, unit) - speed;
}

bool replaceTactics() { return !setting(World::SettingTacticsPhase); }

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
    Listener listener;
    if (group || !who || !target || !firstListener(onDisarm,listener))
        return;
    Disarm e={{0}};
    readMasteries(*who,e.ranks);
    for (int u=0; u<kNumCreatureAndSiegeWeaponTypes; ++u) {
        e.upgrade[u]=-1;
        if (!unitAvailable(u))
            continue;
        e.gold[u]=akCreatureTypeTraits[u].cost[GOLD];
        const int up=gpGame->get_upgraded_creature_type(TCreatureType(u));
        if (up!=u && unitAvailable(up))
            e.upgrade[u]=up;
    }
    DisarmResult accepted={{0}};
    int i;
    for (i=0; i<7; ++i) {
        accepted.base[i]=-1;
        before[i]=target->armies[i];
        e.unit[i]=unitAvailable(before[i]) && target->numTroops[i]>0 ? before[i] : -1;
        if (e.unit[i]>=0)
            e.count[i]=target->numTroops[i];
    }
    // Validate the entire proposal before temporarily changing any slot.
    bool answered=false;
    do {
        DisarmResult r=accepted;
        if (!emitOne(listener,e,r))
            continue;
        for (i=0; i<7; ++i)
            if (r.base[i]>=0 && (!e.count[i] || e.upgrade[r.base[i]]!=e.unit[i]))
                break;
        if (i<7) {
            rejectRequest(listener,"invalid temporary creature downgrade");
            continue;
        }
        accepted=r;
        answered=true;
    } while (nextListener(listener));
    if (!answered)
        return;
    group=target;
    for (i=0; i<7; ++i) {
        after[i]=accepted.base[i];
        if (after[i]>=0)
            group->armies[i]=TCreatureType(after[i]);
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
