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
#include "era_career.h"
#include "era_dialog.h"
#include "era_window.h"
#include "era_relics.h"
#include "era_gear.h"
#include "era_hooks.h"
#include "era_skills.h"
#include "era_creatures.h"
#include "era_creature_bank.h"
#include "cmbtmgr.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <memory>
#include <string.h>

namespace Era {

int wornBonus(int item,int skill)
{
    return g_artifactPrimarySkillBonuses[item][skill] + artifactBonus(item,skill);
}

static ItemSlot position(const type_artifact& artifact)
{
    ItemSlot item;
    item.item=unsigned(artifact.type)<kNumArtifactTypes ? artifact.type : -1;
    item.spell=item.item==eArtifactSpellScroll && unsigned(artifact.spell)<kNumSpells ? artifact.spell : -1;
    return item;
}

void snapshotInventory(Inventory& inventory,const hero& who)
{
    for (int i=0; i<kNumArtifactSlots; ++i) {
        const ItemSlot item=position(who.get_artifact(TArtifactSlot(i)));
        inventory.body[i]=item.item;
        inventory.bodySpells[i]=item.spell;
    }
    for (int j=0; j<HERO_BACKPACK_CAPACITY; ++j) {
        const ItemSlot item=position(who.get_backpack(j));
        inventory.pack[j]=item.item;
        inventory.packSpells[j]=item.spell;
    }
    inventory.switches=unsigned(who.id)<kNumHeroes ? read(GearDisabled,who.id) : 0;
}

bool matchesInventory(const Inventory& inventory,const hero& who)
{
    Inventory live;
    snapshotInventory(live,who);
    return !memcmp(&inventory,&live,sizeof(live));
}

int carried(const hero* h,int item)
{
    int n=0;
    int i;
    for (i=0; i<kNumArtifactSlots; ++i)
        if (h->get_artifact(TArtifactSlot(i)).type==item)
            ++n;
    for (i=0; i<HERO_BACKPACK_CAPACITY; ++i)
        if (h->get_backpack(i).type==item)
            ++n;
    return n;
}

// Match equip_artifact without taking the hero's gear off. The combination
// grants each component's built-in stats and only the product's script bonuses.
int equippedBonus(const hero& who,int skill)
{
    int bonus=0;
    for (int slot=0; slot<kNumArtifactSlots; ++slot) {
        const int id=who.get_artifact(TArtifactSlot(slot)).type;
        if (unsigned(id)>=kNumArtifactTypes)
            continue;
        bonus+=wornBonus(id,skill);
        const int combo=akArtifactTraits[id].m_comboType;
        if (combo!=NO_ARTIFACT_COMBINATION) {
            const std::bitset<kNumArtifactTypes>& pieces=g_combinationArtifacts[combo].m_components;
            for (int part=0; part<kNumArtifactTypes; ++part)
                if (pieces[part])
                    bonus+=g_artifactPrimarySkillBonuses[part][skill];
        }
    }
    return bonus;
}

static const BattleEquipment* s_equipment;

BattleEquipment::BattleEquipment(const hero* left,const hero* right,const combatManager* battle)
    : m_previous(s_equipment), m_battle(battle)
{
    m_owners[0]=left;
    m_owners[1]=right;
    m_power[0]=battlePower(left);
    m_power[1]=battlePower(right);
    s_equipment=m_power[0] || m_power[1] ? this : NULL;
}

BattleEquipment::~BattleEquipment()
{
    s_equipment=m_previous;
}

int combatPower(const hero* who,int base)
{
    const BattleEquipment* fight=s_equipment;
    if (!fight || (fight->m_battle && fight->m_battle->bBattleOver))
        return base;
    for (int side=0; side<2; ++side)
        if (who==fight->m_owners[side])
            return min(primaryCap(),base+fight->m_power[side]);
    return base;
}

bool relicList(const hero* h,int item,std::string& text)
{
    if (!h || unsigned(item)>=kNumArtifactTypes || !handles(onHeroSheet))
        return false;
    HeroDetail detail={0};
    detail.topic=TopicArtifact;
    ArtifactRecipe& recipe=detail.recipe;
    recipe.item=item;
    recipe.product=-1;
    snapshotInventory(recipe.inventory,*h);
    const int combo=akArtifactTraits[item].m_targetCombo;
    if (unsigned(combo)<kNumCombinationArtifacts) {
        const TArtifactComboTraits& whole=g_combinationArtifacts[combo];
        int product=whole.m_artifactId;
        if (unsigned(product)<kNumArtifactTypes && akArtifactTraits[product].m_name) {
            recipe.product=product;
            recipe.named=text.find(akArtifactTraits[product].m_name)!=std::string::npos;
            for (int i=0; i<kNumArtifactTypes; ++i) {
                if (!whole.m_components[i])
                    continue;
                if (recipe.count>=12)
                    return false;
                recipe.parts[recipe.count++]=i;
            }
        }
    }
    DetailNote note;
    if (!heroDetail(*h,detail,note))
        return false;
    text+=note.text;
    return true;
}

// The AI estimate skips battlefield setup. Capture both sides before
// that branch, including battles against an unled army.
void battleOwners(const hero* attacker,const hero* defender)
{
    store(BattleOwner,0,attacker ? attacker->playerOwner : -1);
    store(BattleOwner,1,defender ? defender->playerOwner : -1);
}

bool keptOwner(const hero* h,int side)
{
    return h && unsigned(h->id)<kNumHeroes && unsigned(h->playerOwner)<kNumPlayers &&
        h->playerOwner==read(BattleOwner,side);
}

}
