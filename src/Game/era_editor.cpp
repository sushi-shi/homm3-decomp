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
#include "era_input.h"
#include "era_editor.h"
#include "era_bank.h"
#include "era_ranks.h"
#include "advmgr.h"
#include "adventuremapwindow.h"
#include "castle.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdlib.h>
#include <ctype.h>
#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

enum EditMode { AddValue, SetValue, RemoveValue };

static const char* const colors[8]={"Red","Blue","Tan","Green","Orange","Purple","Teal","Pink"};

static const char* label(int op,town* city,int id,bool plural)
{
    switch (op) {
    case EditTroops:
        if (!unitAvailable(id))
            return NULL;
        return plural ? akCreatureTypeTraits[id].m_plural_name : akCreatureTypeTraits[id].m_name;
    case EditScroll: case EditSpells:
        return id<70 ? akSpellTraits[id].m_name : NULL;
    case EditGear:
        return id<kNumArtifactTypes && id!=144 && id!=145 ? akArtifactTraits[id].m_name : NULL;
    case EditSkills:
        return id<kNumSecSkills ? akSSkillTraits[id].m_name : NULL;
    case EditOwner:
        return id<8 ? colors[id] : NULL;
    case EditBuilding:
        if (city && id<MAX_BUILDING_TYPE && (gTownEligibleBuildMask[city->townType]&bitNumber[id]))
            return GetBuildingName(city->townType,id);
    }
    return NULL;
}

static bool contains(const char* label,const char* fragment)
{
    int n=strlen(fragment);
    for (;*label;++label)
        if (!strnicmp(label,fragment,n))
            return true;
    return false;
}

static int resolve(const EditDialogResult& change,town* site)
{
    const char* text=change.target;
    if (!text[0])
        return -1;
    char* end;
    long id=strtol(text,&end,10);
    if (!*end && id>=0 && id<kNumCreatureAndSiegeWeaponTypes) {
        const char* entry=label(change.command,site,id,false);
        return entry && *entry ? id : -1;
    }
    int match=-1;
    for (id=0;id<kNumCreatureAndSiegeWeaponTypes;++id) {
        for (int p=0;p<=(change.command==EditTroops);++p) {
            const char* entry=label(change.command,site,id,p!=0);
            if (!entry || !entry[0])
                continue;
            if (!stricmp(entry,text))
                return id;
            if (match<0 && contains(entry,text))
                match=id;
        }
    }
    return match;
}

static int amount(const EditDialogResult& change,int current,int maximum,int minimum=0)
{
    __int64 value=change.value;
    if (change.mode!=SetValue)
        value=current+(change.mode==RemoveValue ? -value : value);
    return value<minimum ? minimum : value>maximum ? maximum : int(value);
}

static bool townBuilding(town* site,const EditDialogResult& r)
{
    if (!site)
        return false;
    bool all=!stricmp(r.target,"all");
    int id=all ? -1 : resolve(r,site);
    if (!all && id<0)
        return false;
    __int64 mask=0;
    for (int i=0;i<MAX_BUILDING_TYPE;++i) {
        if (site->HasBuilding(i,false))
            mask|=bitNumber[i];
        if ((i!=id && !all) || i==DOCK_WITH_BOAT_ID ||
            !(gTownEligibleBuildMask[site->townType]&bitNumber[i]))
            continue;
        if (r.mode==RemoveValue)
            mask&=~bitNumber[i];
        else if (!site->HasBuilding(i,false))
            site->BuildBuilding(i,false,true);
    }
    if (r.mode==RemoveValue) {
        site->set_mask(mask|bitNumber[HALL_VILLAGE_ID]);
        while (site->mageLevel>0 && !site->HasBuilding(site->mageLevel-1,false))
            --site->mageLevel;
        site->set_spells_available();
    }
    site->destroy_extra_capitol();
    return true;
}

static bool troops(hero* who,int slot,const EditDialogResult& r,bool ask)
{
    armyGroup& group=who->heroArmy;
    int id=slot>=0 && slot<7 && !r.target[0] ? int(group.armies[slot]) : resolve(r,NULL);
    if (!unitAvailable(id))
        return false;
    EditDialogResult change=r;
    if (change.value<0 && ask)
        change.value=boundedInput(akCreatureTypeTraits[id].m_plural_name,"Number of creatures",0,1000000);
    if (change.value<0 || change.value>1000000)
        return false;
    if (slot<0 && change.mode==AddValue) {
        for (int i=0;i<7;++i)
            if (group.armies[i]==id && group.numTroops[i]>INT_MAX-change.value)
                return false;
        return change.value>0 && group.Add(TCreatureType(id),change.value,-1)!=0;
    }
    if (slot<0)
        for (int j=0;j<7;++j)
            if (group.armies[j]==id) {
                slot=j;
                break;
            }
    if (unsigned(slot)>=7)
        return false;
    bool same=group.armies[slot]==id;
    if (!same && change.mode==RemoveValue)
        return false;
    int count=amount(change,same ? group.numTroops[slot] : 0,1000000);
    if (!count) {
        if (group.GetNumArmies()<=1 || group.armies[slot]==eCreatureNone)
            return false;
        group.Dismiss(slot);
        return true;
    }
    if (!same && group.numTroops[slot]>0) {
        if (!releaseBanners(who,slot))
            return false;
        clearRank(group,slot);
    }
    group.armies[slot]=TCreatureType(id);
    group.numTroops[slot]=count;
    syncRanks(group);
    return true;
}

static bool scroll(hero* who,int spell,bool remove)
{
    if (!remove)
        return who->GiveArtifact(type_artifact(SpellID(spell)),false,false);
    for (int i=0;i<HERO_BACKPACK_CAPACITY;++i) {
        const type_artifact& item=who->get_backpack(i);
        if (item.type==eArtifactSpellScroll && item.spell==spell) {
            who->remove_backpack_artifact(short(i));
            return true;
        }
    }
    for (i=0;i<kNumArtifactSlots;++i) {
        const type_artifact& item=who->get_artifact(TArtifactSlot(i));
        if (item.type==eArtifactSpellScroll && item.spell==spell) {
            who->remove_artifact(TArtifactSlot(i));
            return true;
        }
    }
    return false;
}

bool applyEdit(hero* who,town* site,int slot,const EditDialogResult& r,bool ask)
{
    if (!gpGame || gpGame->IsMultiplayer())
        return false;
    int owner=site ? site->playerOwner : who ? who->playerOwner : giCurPlayer;
    int id=r.index;
    bool remove=r.mode==RemoveValue;
    switch (r.command) {
    case EditToggle:
        store(CheatMode,0,id==1 ? -1 : 1);
        return true;
    case EditReveal: case EditHide: {
        if (unsigned(giCurPlayer)>=8)
            return false;
        for (int z=0;z<gpGame->GetNumMapLevels();++z) {
            if (r.command==EditReveal)
                gpGame->SetVisibility(MAP_WIDTH/2,MAP_HEIGHT/2,z,giCurPlayer,MAP_WIDTH,false);
            else
                gpGame->ResetVisibility(MAP_WIDTH/2,MAP_HEIGHT/2,z,giCurPlayer,MAP_WIDTH);
        }
        return true;
    }
    case EditReport:
        return exportState();
    case EditOwner:
        if (!stricmp(r.target,"none") || !stricmp(r.target,"neutral") || !strcmp(r.target,"8"))
            return editOwner(who,site,-1);
        id=resolve(r,site);
        return id>=0 && editOwner(who,site,id);
    case EditBuilding:
        return townBuilding(site,r);
    case EditResources:
        if (unsigned(owner)>=8 || unsigned(id)>=8)
            return false;
        if (id==7)
            store(Mithril,owner,amount(r,read(Mithril,owner),INT_MAX));
        else {
            int value=gpGame->player[owner].resources[id];
            gpGame->player[owner].resources[id]=amount(r,value,INT_MAX);
        }
        return true;
    }
    if (!who)
        return false;
    switch (r.command) {
    case EditTroops:
        return troops(who,slot,r,ask);
    case EditTraining: case EditRanks:
        return unsigned(r.value)<=161700 &&
            editTraining(who,slot,remove ? -r.value : r.value,r.command==EditRanks,r.mode==SetValue);
    case EditGear:
        id=resolve(r,NULL);
        if (id<0 || id==eArtifactSpellScroll)
            return false;
        if (remove)
            return who->remove_artifact(TArtifact(id));
        return who->GiveArtifact(type_artifact(TArtifact(id)),false,false);
    case EditScroll:
        id=resolve(r,NULL);
        return id>=0 && scroll(who,id,remove);
    case EditExperience: case EditLevels: {
        int goal=r.command==EditLevels ? hero::GetExperience(amount(r,who->Level,74,1)) :
            amount(r,who->experience,hero::GetExperience(74));
        if (goal<who->experience) {
            who->experience=goal;
            who->Level=short(hero::GetLevel(goal));
        } else
            who->GiveExperience(goal-who->experience,ask,false);
        return true;
    }
    case EditLuck:
        who->luckBonus=char(amount(r,who->luckBonus,127,-127));
        return true;
    case EditMorale:
        who->moraleBonus=char(amount(r,who->moraleBonus,127,-127));
        return true;
    case EditMovement:
        who->currMobility=amount(r,who->currMobility,1000000);
        return true;
    case EditMana:
        who->mana=short(amount(r,who->mana,32767));
        return true;
    case EditSpells:
        id=resolve(r,NULL);
        if (id<0 || (!remove && !who->IsWieldingArtifact(eArtifactSpellbook) &&
                !who->GiveArtifact(type_artifact(eArtifactSpellbook),false,false)))
            return false;
        if (remove)
            who->ForgetSpell(SpellID(id));
        else
            who->AddSpell(id);
        return true;
    case EditPrimary:
        if (unsigned(id)>=4)
            return false;
        who->SetPrimarySkill(id,amount(r,who->GetStoredPrimarySkill(id),127));
        return true;
    case EditSkills: {
        id=resolve(r,NULL);
        if (id<0)
            return false;
        int mastery=r.value;
        if (mastery<0 && ask) {
            const char* choices[]={"Remove","Basic","Advanced","Expert"};
            mastery=choose(akSSkillTraits[id].m_name,choices,4);
        }
        if (unsigned(mastery)>3 || (!who->SSLevel[id] && mastery && who->numSSs>=maxSkills()))
            return false;
        who->SetSS(id,mastery);
        return true;
    }
    }
    return false;
}

static void notifyEditor(const char* text)
{
    NormalDialog(text,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
}

bool edit(bool trainer,hero* selected,const type_point* pointer,int entry,int selection)
{
    if (!handles(onEditDialog) || gpGame->IsMultiplayer())
        return false;
    hero* who=selected;
    town* city=NULL;
    int slot=-1,index=selection;
    if (entry==EditSlot)
        slot=selection;
    if (entry==EditHero || entry==EditTown) {
        int h=-1,t=-1;
        if (selection>=0 && selection<5 && gpAdvManager && gpAdvManager->advWindow) {
            TAdventureMapWindow& view=*gpAdvManager->advWindow;
            if (entry==EditHero && selection+view.topHero<gpCurPlayer->numHeroes)
                h=gpCurPlayer->heroes[view.topHero+selection];
            if (entry==EditTown && selection+view.topTown<gpCurPlayer->numTowns)
                t=gpCurPlayer->towns[view.topTown+selection];
        } else if (pointer && pointer->is_valid()) {
            NewmapCell* tile=gpGame->get_cell(*pointer);
            NewmapCell* gate=tile->get_trigger_cell();
            if (gate)
                tile=gate;
            if (tile->type==HERO)
                h=tile->extraInfo;
            else if (tile->type==TOWN)
                t=tile->get_map_extraInfo();
        }
        who=unsigned(h)<kNumHeroes ? gpGame->GetHero(h) : NULL;
        if (unsigned(t)<gpGame->townPool.size()) {
            city=gpGame->GetTown(t);
            entry=EditTown;
        }
        if (!city && (!who || unsigned(who->playerOwner)>=8))
            return false;
        index=-1;
    }

    EditDialog e={0};
    e.trainer=trainer;
    e.command=entry;
    e.slot=slot;
    e.index=index;
    e.hero=who ? who->id : -1;
    e.owner=city ? city->playerOwner : who ? who->playerOwner : giCurPlayer;
    e.town=city ? city->id : -1;
    e.active=read(CheatMode,0)>0;
    e.uses=read(EditorUses,0);
    e.level=who ? who->Level : 0;
    strncpy(e.subject,city ? city->cName.c_str() : who ? who->name : "",sizeof(e.subject)-1);
    e.choice=-1;
    while (e.command!=EditClose) {
        EditDialogResult r={0};
        if (!emit(e,r))
            break;
        if (r.action==1) {
            const char* choices[8];
            int count=0;
            while (count<8 && r.labels[count][0]) {
                choices[count]=r.labels[count];
                ++count;
            }
            if (!count)
                break;
            int item=choose(r.title,choices,count);
            if (item<0)
                break;
            e.choice=item;
            e.command=r.options[item];
            e.index=r.ids[item];
            e.answer[0]=0;
        } else if (r.action==2) {
            if (!textInput(r.title,r.prompt,e.answer,sizeof(e.answer)))
                break;
        } else if (r.action==3) {
            if (!applyEdit(who,city,e.slot,r,true))
                notifyEditor("Could not apply that change. Check the name, amount and available slots.");
            else if (r.command==EditReport)
                notifyEditor("Script state saved to era-state.tsv.");
            else if (r.command!=EditToggle) {
                gpGame->bIsCheater=true;
                store(EditorUses,0,e.uses==INT_MAX ? INT_MAX : e.uses+1);
            }
            break;
        } else {
            if (r.title[0])
                notifyEditor(r.title);
            break;
        }
    }
    return true;
}

} // namespace Era
