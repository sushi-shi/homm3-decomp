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
#include "era_relics.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static void worn(const hero* h,int exclude,Ensemble& e)
{
    for (int i=0; i<kNumArtifactSlots; ++i) {
        int id=h->get_artifact(TArtifactSlot(i)).type;
        if (i!=exclude && unsigned(id)<kNumArtifactTypes)
            e.worn[id]=1;
    }
}

void ensemble(hero* h,int slot,int item,bool equip)
{
    if (!advancedClasses() || unsigned(item)>=kNumArtifactTypes || !handles(onEnsemble))
        return;
    // The slot has already changed. Exclude it to recover the same set of
    // other pieces for both transitions, including duplicate accessories.
    Ensemble e={{0}};
    worn(h,slot,e);
    e.item=item;
    e.equip=equip;
    EnsembleResult r={{0}};
    if (emit(e,r))
        for (int i=0; i<kNumPrimarySkills; ++i)
            if (r.stats[i])
                h->AdjustPrimarySkill(i,r.stats[i]);
}

bool showEnsemble(hero* h,int index,bool pack)
{
    if (!advancedClasses() || index<0 || index>=(pack ? HERO_BACKPACK_CAPACITY : kNumArtifactSlots))
        return false;
    Ensemble e={{0}};
    e.item=pack ? h->get_backpack(index).type : h->get_artifact(TArtifactSlot(index)).type;
    if (unsigned(e.item)>=kNumArtifactTypes)
        return false;
    worn(h,-1,e);
    e.inspect=1;
    EnsembleResult r={{0}};
    if (!emit(e,r) || !r.text[0])
        return false;
    std::string text=r.text;
    text+="\n";
    for (int i=0; i<6 && r.pieces[i]; ++i) {
        int id=r.pieces[i];
        const char* name=akArtifactTraits[id].m_name;
        text+=e.worn[id] ? "\n{+} " : "\n- ";
        if (!name || !name[0]) name="?";
        text.append(name,min(int(strlen(name)),55));
    }
    NormalDialog(text.c_str(),NORMAL_DIALOG_DEFAULT,-1,-1,RES_ARTIFACT,e.item,-1,0,-1,0,-1,0);
    return true;
}

bool eagleSet(const hero* h)
{
    return advancedClasses() && h && h->IsWieldingArtifact(eArtifactBirdOfPerception) &&
        h->IsWieldingArtifact(eArtifactStoicWatchman) && h->IsWieldingArtifact(eArtifactEmblemOfCognizance);
}

void relicReward(hero* h)
{
    if (!advancedClasses() || !handles(onRelicReward))
        return;
    RelicReward e={{0}};
    adventurer(h,e.leader);
    e.claimed=careerValue(h->id,RelicClaims)&511;
    int i;
    for (i=0; i<3; ++i)
        e.roll[i]=Random(0,99);
    RelicRewardResult r={0};
    r.relic=-1;
    if (!emit(e,r))
        return;
    for (i=0; i<3; ++i)
        setCareerValue(h->id,SetVictories+i,r.victories[i]);
    if (r.relic<161 || r.relic>169 || akArtifactTraits[r.relic].m_disabled ||
        !akArtifactTraits[r.relic].m_allowableSlotMask || (e.claimed & (1<<(r.relic-161))))
        return;
    if (h->GiveArtifact(type_artifact(TArtifact(r.relic)),false,false)) {
        setCareerValue(h->id,RelicClaims,e.claimed|(1<<(r.relic-161)));
        if (r.text[0] && gpGame->IsLocalHuman(h->playerOwner))
            NormalDialog(r.text,NORMAL_DIALOG_DEFAULT,-1,-1,RES_ARTIFACT,r.relic,-1,0,-1,0,-1,0);
    }
}
}
