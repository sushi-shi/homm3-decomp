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
#include "era_difficulty.h"
#include "era_hooks.h"
#include "era_human_ai.h"
#include "era_classes.h"
#include "era_inventory.h"
#include "era_changes.h"
#include "era_options.h"
#include "era_factions.h"
#include "era_fate.h"
#include "era_ranks.h"
#include "era_repairs.h"
#include "era_skills.h"
#include "advmgr.h"
#include "philai.h"
#include "spelldefs.h"
#include "era_creatures.h"
#include "bridge.h"
#include "era_undressed.h"
#include "module_memory.h"
#include "era_turn_order.h"
#include "state.h"

#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include <algorithm>

namespace Era {

enum { BAG = kNumArtifactSlots, ALL_SLOTS = kNumArtifactSlots + HERO_BACKPACK_CAPACITY };

static type_artifact itemAt(const hero* h,int slot)
{
    return slot<BAG ? h->get_artifact(TArtifactSlot(slot)) : h->get_backpack(slot-BAG);
}

// huAI_GetArtCount. An item counts only with the same modifier.
static int copies(const hero* h,const type_artifact& item,bool wornOnly)
{
    int n=0;
    for (int i=0;i<(wornOnly ? BAG : ALL_SLOTS);++i) {
        type_artifact entry=itemAt(h,i);
        if (entry.type==item.type && entry.spell==item.spell) ++n;
    }
    return n;
}

// huAI_AddArtToBackpack. Only remove the source after the destination
// accepts the same artifact, including its spell.
static bool stow(hero* h,const type_artifact& item)
{
    return h->add_to_backpack(item,-1);
}

// War machines and spellbooks remain with their bearer.
static int nextSlot(int slot)
{
    return slot+1==eArtifactSlotWarMachine1 ? eArtifactSlotMisc5 : slot+1;
}

// huAI_UnequipArt
static bool unequip(hero* h,int slot,const type_artifact& item)
{
    if (item.type==eArtifactNone) return true;
    if (!stow(h,item)) return false;
    h->remove_artifact(TArtifactSlot(slot));
    return true;
}

void describeRival(const hero& h,HeroLevel& e)
{
    if (!e.started || e.human || !e.owned || gpGame->playerDead[e.owner])
        return;
    LevelRival& rival=e.rival;
    rival.active=true;
    challenge(rival.options);
    if (e.phase!=HeroLevelPhaseLearned)
        return;
    const THeroSpecificAbility& a=akHeroSpecificAbilities[h.id];
    rival.ability=a.m_type;
    rival.subject=a.m_subject;
    if (a.m_type==eHeroAbilitySpell && unsigned(a.m_subject)<kNumSpells)
        rival.schools=akSpellTraits[a.m_subject].m_school;
}

// The normal combat aftermath already raises the dead from the losing army.
void ArmyRecord::begin(const hero* left,const armyGroup* attack,const hero* right,const armyGroup* defense,bool people)
{
    human=people;
    noted=left && attack && defense;
    if (!noted) return;
    army[0]=*attack;
    army[1]=*defense;
    id[0]=left->id;
    owner[0]=left->playerOwner;
    id[1]=right ? right->id : -1;
    owner[1]=right ? right->playerOwner : -1;
    mana=right ? -1 : left->mana;
}

void ArmyRecord::won(hero* h,int side) const
{
    if (!noted || !h || unsigned(side)>=2 || h->id!=id[side] || h->playerOwner!=owner[side] ||
        unsigned(owner[side])>=kNumPlayers || gpGame->playerDead[owner[side]])
        return;
    heroWon(*h,side==0,army[side],unsigned(id[1-side])<kNumHeroes ? gpGame->GetHero(THeroID(id[1-side])) : NULL,
            owner[1-side],side ? -1 : mana,human);
    Troops::settle(h->heroArmy);
}

// -------------------------------------------- artifacts for the Difficulty Mod

int artifactCopies(const hero* h,int id,bool worn)
{
    return copies(h,type_artifact(TArtifact(id)),worn);
}

void stowWornArtifacts(hero* h,int id,int keep)
{
    for (int i=0;i<BAG;i=nextSlot(i)) {
        const type_artifact item=itemAt(h,i);
        if (item.type!=id) continue;
        if (keep>0) --keep;
        else if (!unequip(h,i,item)) break;
    }
}

void preferArtifact(hero* h,int id,int previous)
{
    const type_artifact item=type_artifact(TArtifact(id));
    for (int i=0;i<BAG;i=nextSlot(i)) {
        const type_artifact worn=itemAt(h,i);
        if (worn.type!=previous || !artifactAllowedInSlot(item.type,TArtifactSlot(i))) continue;
        const TArtifactSlot slot = TArtifactSlot(i);
        // The incoming item frees room for the old one even in a full bag.
        if (!takeFromBag(h,item)) return;
        h->remove_artifact(slot);
        const bool fits = h->equip_artifact(item,slot);
        if (!fits) h->equip_artifact(worn,slot);
        stow(h,fits ? worn : item);
        return;
    }
}

void stowArtifact(hero* h,int id)
{
    stow(h,type_artifact(TArtifact(id)));
}

} // namespace Era
