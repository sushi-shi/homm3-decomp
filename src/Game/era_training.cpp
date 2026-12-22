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
#include "era_balance.h"
#include "era_ranks.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

void teachSpell(hero* who, bool weekly, bool notify)
{
    if (!handles(onLesson) || !who || who->playerOwner<0 ||
        !who->SSLevel[weekly ? eSecSkillMagicScholar : eSecSkillEagleEye] ||
        !who->IsWieldingArtifact(eArtifactSpellbook))
        return;
    Lesson e={weekly,who->SSLevel[eSecSkillEagleEye],who->SSLevel[eSecSkillWisdom],
              who->SSLevel[eSecSkillMagicScholar],true,who->numSSs<maxSkills()};
    for (int spell=0; spell<kNumSpells; ++spell)
        if (!gpGame->m_spellDisabledInfo[spell] && !who->is_in_spellbook(SpellID(spell)))
            e.level[spell]=akSpellTraits[spell].m_level;
    for (int i=0; i<3; ++i)
        e.draw[i]=roll16();
    LessonResult r={-1,-1};
    if (!emit(e,r))
        return;
    if (r.retire && !weekly && !handles(onCounterSpell)) {
        who->SetSS(eSecSkillEagleEye,0);
        if (notify)
            NormalDialog("All eligible spells are known. Eagle Eye frees a skill slot.",
                         NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
        return;
    }
    if (r.first<0 || r.second<0 || !e.level[r.first] || !e.level[r.second])
        return;
    int id=r.second;
    if (notify && r.first!=r.second) {
        const char* names[]={akSpellTraits[r.first].m_name,akSpellTraits[r.second].m_name};
        id=choose("Eagle Eye: learn a spell",names,2)==0 ? r.first : r.second;
    } else if (notify) {
        NormalDialog(weekly ? "Your Scholar researched a spell." : "Eagle Eye revealed a spell.",
                     NORMAL_DIALOG_DEFAULT,-1,-1,RES_SPELL,id,-1,0,-1,0,-1,0);
    }
    who->AddSpell(id);
}

void trainHero(hero* who,bool notify)
{
    if (who->playerOwner<0 || unsigned(who->id)>=kNumHeroes)
        return;
    bool show=notify && gpGame->IsLocalHuman(who->playerOwner);
    teachSpell(who,false,show);
    if (!handles(onExtraTraining) || !who->SSLevel[eSecSkillLearning])
        return;
    ExtraTraining e={who->SSLevel[eSecSkillLearning],Random(1,100),Random(0,3)};
    ExtraTrainingResult r={-1};
    if (emit(e,r) && r.increase>=0 && who->GetStoredPrimarySkill(r.increase)<99) {
        who->AdjustPrimarySkill(r.increase,1);
        if (show) {
            static const char* notes[]={"Learning grants +1 Attack.","Learning grants +1 Defense.",
                "Learning grants +1 Spell Power.","Learning grants +1 Knowledge."};
            NormalDialog(notes[r.increase],NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
        }
    }
}

bool toggleRogues(hero* who,bool right)
{
    if (!factionPolicy().rogues || right!=handles(onSpyOrders) ||
        who->playerOwner!=gpGame->GetLocalPlayerGamePos())
        return false;
    bool paused=read(RejectRogues,who->id)!=0;
    NormalDialog(paused ? "Resume daily Rogue recruitment?" : "Stop daily Rogue recruitment?",
                 NORMAL_DIALOG_YESNO,-1,-1,-1,0,-1,0,-1,0,-1,0);
    if (gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT)
        store(RejectRogues,who->id,!paused);
    return true;
}

void skillMorning(hero* who,bool rivals)
{
    int day=gpGame->get_current_turn();
    if (who->playerOwner<0 || day<=1 || unsigned(who->id)>=kNumHeroes)
        return;
    bool human=gpGame->IsLocalHuman(who->playerOwner);
    if (gpGame->day==1)
        teachSpell(who,true,human);
    if (!handles(onSkillMorning))
        return;
    SkillMorning e={day,gpGame->day};
    SkillMorningResult r={0};
    for (int s=0; s<kNumSecSkills; ++s)
        e.skills[s]=who->SSLevel[s];
    e.ai=!gpGame->IsHuman(who->playerOwner) || gbGoSolo;
    e.rivals=rivals;
    e.spyglass=who->IsWieldingArtifact(eArtifactSpyglass);
    e.speculum=who->IsWieldingArtifact(eArtifactSpeculum);
    e.disabled=read(RejectRogues,who->id)!=0;
    int i;
    for (i=0; i<3; ++i)
        r.estate[i]=e.estate[i]=read(EstateGoods,who->id*3+i)-1;
    if (e.weekday==1 && e.skills[eSecSkillEstates])
        for (i=0; i<6; ++i)
            e.roll[i]=roll16();
    if (!emit(e,r))
        return;
    for (i=0; i<3; ++i)
        if (r.estate[i]!=e.estate[i])
            store(EstateGoods,who->id*3+i,r.estate[i]+1);
    for (i=0; i<6; ++i)
        if (r.payout[i] && gpGame->player[who->playerOwner].resources[i]<=INT_MAX-r.payout[i])
            who->GiveResource(EGameResource(i),r.payout[i]);
    if (r.rogues && !who->heroArmy.Add(eCreatureRogue,r.rogues,-1) && human && !e.ai) {
        const char* labels[7];
        char names[7][110];
        for (i=0; i<7; ++i) {
            sprintf(names[i],"%d %.75s",who->heroArmy.numTroops[i],
                    GetArmyName(who->heroArmy.armies[i],who->heroArmy.numTroops[i]));
            labels[i]=names[i];
        }
        int slot=choose("Dismiss a stack to accept the Rogues, or cancel to decline.",labels,7);
        if (slot>=0) {
            who->heroArmy.Dismiss(slot);
            who->heroArmy.Add(eCreatureRogue,r.rogues,slot);
        }
    }
    if (r.experience>0 && who->experience<=INT_MAX-r.experience &&
        (!gpGame->sMapHeader.m_maxHeroLevel || who->Level<gpGame->sMapHeader.m_maxHeroLevel))
        who->GiveExperience(r.experience,1,false);
}

void skillMorning(int owner)
{
    if (!handles(onSkillMorning) && !handles(onLesson))
        return;
    int living=0;
    for (int p=0; p<kNumPlayers; ++p)
        if (!gpGame->playerDead[p])
            ++living;
    for (int h=0; h<kNumHeroes; ++h) {
        hero* who=gpGame->GetHero(THeroID(h));
        if (who->id==h && who->playerOwner==owner)
            skillMorning(who,living>1);
    }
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

// Use the first creature in roster order with the matching upgrade.
// The original defender owns the army. Only restore surviving slots
// still holding the downgraded type, keeping their actual losses.
Disarmed::Disarmed() : group(NULL) {}

void Disarmed::apply(const hero* who,armyGroup* target)
{
    if (group || !handles(onDisarm) || !who || !target || !who->SSLevel[eSecSkillMagicResistance])
        return;
    int lower[kNumCreatureAndSiegeWeaponTypes];
    int u;
    for (u=0; u<kNumCreatureAndSiegeWeaponTypes; ++u)
        lower[u]=-1;
    for (u=0; u<kNumCreatureAndSiegeWeaponTypes; ++u) {
        if (!unitAvailable(u))
            continue;
        int up=hillFort(u);
        if (unitAvailable(up) && lower[up]<0)
            lower[up]=u;
    }
    Disarm e={who->SSLevel[eSecSkillMagicResistance]};
    int i;
    for (i=0; i<7; ++i) {
        int type=target->armies[i];
        before[i]=type;
        after[i]=unitAvailable(type) ? lower[type] : -1;
        if (after[i]<0 || target->numTroops[i]<=0)
            continue;
        int price=akCreatureTypeTraits[type].cost[GOLD]-akCreatureTypeTraits[after[i]].cost[GOLD];
        if (price>0)
            e.loss[i]=target->numTroops[i]>(INT_MAX-1)/price ? INT_MAX-1 : target->numTroops[i]*price;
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
}
}
