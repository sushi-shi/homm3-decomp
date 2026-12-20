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
#include "era_repairs.h"
#include "era_options.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static ClassicRulesResult s_rules;

void classicRules(bool clear)
{
    memset(&s_rules,0,sizeof(s_rules));
    if (!clear && handles(onClassicRules)) {
        ClassicRules e={generatedMap()};
        emit(e,s_rules);
    }
}

bool expandedEquipment() { return s_rules.equipment!=0; }
bool checkOwner() { return s_rules.ownerCheck!=0; }

int levelCap()
{
    int map=gpGame->sMapHeader.m_maxHeroLevel;
    if (!s_rules.oneNotice)
        return map;
    if (s_rules.limit && (!map || map>s_rules.limit))
        return s_rules.limit;
    return map>74 ? 74 : map;
}

void limitExperience(hero& h)
{
    if (!s_rules.oneNotice)
        return;
    if (h.experience<0)
        h.experience=0;
    int limit=levelCap();
    if (limit>0 && h.experience>hero::GetExperience(limit))
        h.experience=hero::GetExperience(limit);
}

bool levelNotice(int id)
{
    if (!s_rules.oneNotice || unsigned(id)>=kNumHeroes)
        return true;
    if (read(LevelNotice,id))
        return false;
    store(LevelNotice,id,1);
    return true;
}

static bool place(hero& h,TArtifact artifact,bool backpack)
{
    type_artifact item(artifact);
    if (backpack && h.add_to_backpack(item,-1))
        return true;
    if (h.equip_artifact(item,eArtifactSlotAny))
        return true;
    return !backpack && h.add_to_backpack(item,-1);
}

static bool splitParts(hero& h,const TArtifactComboTraits& recipe,bool pack)
{
    for (int id=0;id<kNumArtifactTypes;++id)
        if (recipe.m_components[id] && !place(h,TArtifact(id),pack))
            return false;
    return true;
}

bool workArtifact(hero& h,int slot,bool backpack,bool ask)
{
    if (!handles(onArtifactWork) || unsigned(slot)>=(backpack ? HERO_BACKPACK_CAPACITY : kNumArtifactSlots)
        || h.playerOwner!=giCurPlayer || unsigned(giCurPlayer)>=kNumPlayers ||
        !gpGame->IsLocalHuman(giCurPlayer) || gpGame->IsMultiplayer())
        return false;
    TArtifact id=backpack ? h.get_backpack(slot).type : h.get_artifact(TArtifactSlot(slot)).type;
    if (id<=eArtifactSpellScroll || id>=kNumArtifactTypes)
        return false;
    const TArtifactTraits& traits=akArtifactTraits[id];
    bool split=traits.m_targetCombo<0;
    int index=split ? traits.m_comboType : traits.m_targetCombo;
    if (unsigned(index)>=kNumCombinationArtifacts)
        return false;
    const TArtifactComboTraits& recipe=g_combinationArtifacts[index];
    if (unsigned(recipe.m_artifactId)>=kNumArtifactTypes || !recipe.m_components.any())
        return false;

    ArtifactWork e={0};
    e.slot=slot+(backpack ? kNumArtifactSlots : 0);
    e.product=recipe.m_artifactId;
    e.split=split;
    int i;
    for (i=0;i<kNumArtifactSlots;++i)
        e.items[i]=h.get_artifact(TArtifactSlot(i)).type;
    for (i=0;i<HERO_BACKPACK_CAPACITY;++i)
        e.items[kNumArtifactSlots+i]=h.get_backpack(i).type;
    for (i=0;i<kNumArtifactTypes;++i)
        e.parts[i]=recipe.m_components[i];
    ArtifactWorkResult r={0};
    if (!emit(e,r) || !r.complete || !r.selected[e.slot])
        return false;

    // Check a bijection to the real recipe before consuming anything.
    std::bitset<kNumArtifactTypes> need;
    if (split)
        need.set(e.product);
    else
        need=recipe.m_components;
    for (i=0;i<kNumArtifactSlots+HERO_BACKPACK_CAPACITY;++i) {
        if (!r.selected[i]) continue;
        int part=e.items[i];
        if (unsigned(part)>=kNumArtifactTypes || !need[part])
            return false;
        need.reset(part);
    }
    if (need.any())
        return false;
    hero updated=h;
    // The backpack compacts after a removal. Consume from the end.
    for (i=HERO_BACKPACK_CAPACITY-1;i>=0;--i)
        if (r.selected[kNumArtifactSlots+i])
            updated.remove_backpack_artifact(short(i));
    for (i=0;i<kNumArtifactSlots;++i)
        if (r.selected[i])
            updated.remove_artifact(TArtifactSlot(i));
    bool ok;
    if (split) {
        hero empty=updated;
        ok=splitParts(updated,recipe,r.packFirst!=0);
        if (!ok && r.packFirst) {
            // Reserve room for pieces that cannot be worn at all.
            updated=empty;
            ok=splitParts(updated,recipe,false);
        }
    } else {
        ok=place(updated,recipe.m_artifactId,r.packFirst!=0);
    }
    if (!ok) {
        if (ask)
            NormalDialog("There is not enough room for every artifact.",NORMAL_DIALOG_DEFAULT);
        return ask;
    }
    if (ask && (split ? h.showDisassembleArtifactDialog(id) :
                         h.showAssembleArtifactDialog(id))!=DIALOG_RETURN_ACCEPT)
        return true;
    h=updated;
    return true;
}

}
