#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "kb.h"
#include "misc.h"
#include "era.h"
#include "era_buildings.h"
#include "era_career.h"
#include "era_editor.h"
#include "era_actor.h"
#include "era_options.h"
#include "era_trainer.h"
#include "era_creatures.h"
#include "era_mithril.h"
#include "advmgr_objects.h"
#include "cmbtmgr.h"
#include "puzzlewindow.h"
#include "customcampaign.h"
#include "development.h"
#include "era_dialog.h"
#include "era_troop_view.h"
#include "era_skills.h"
#include "era_inventory.h"
#include "era_window.h"
#include "advmgr.h"
#include "adventuremapwindow.h"
#include "castle.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

namespace Era {
bool localDevelopment()
{
    if (!gpGame || !running() || network() || gpGame->IsMultiplayer() || giNumHumanPlayers!=1 ||
        gbInReplay || gbGoSolo || cheatsDisabled())
        return false;
    const int player=gpGame->GetLocalPlayerGamePos();
    return unsigned(player)<kNumPlayers && gpGame->IsLocalHuman(player) && !gpGame->playerDead[player];
}

void markDevelopmentEdit()
{
    gpGame->bIsCheater=true;
    if (gbInCampaign)
        gpGame->sCampaign.set_cheated(true);
}

// Removing a single upgrade leaves the buildings it replaced. The inclusion
// table also contains their ancestors, so keep only the immediate predecessors.
static void removeBuilding(town& city,int id)
{
    if (id==HALL_VILLAGE_ID || !city.HasBuilding(id,false))
        return;
    city.demolish(type_building_id(id));
    const i64* included=town::included_buildings[city.townType];
    i64 previous=included[id];
    // An upgraded horde contains both the horde and the improved dwelling.
    // Removing the extra growth keeps the improved dwelling.
    if (id==HORDE_UPG_ID || id==HORDE_2_UPG_ID)
        previous&=~bitNumber[id-1];
    for (int i=0;i<MAX_BUILDING_TYPE;++i)
        if (previous & bitNumber[i])
            previous&=~included[i];
    for (int j=0;j<MAX_BUILDING_TYPE;++j)
        if (previous & bitNumber[j])
            city.mark(type_building_id(j));
    if (housesCreatures(id)) {
        const int slot=id-DWELLING_0_ID;
        if (housesUpgraded(id))
            city.population[slot-kNumCreatureTypesPerTown]=city.population[slot];
        city.population[slot]=0;
    }
    city.update_full_building_mask();
    if (guildFloor(id) || (city.townType==eTownTower && id==LIBRARY_ID)) {
        int level=MAGE_GUILD_LEVELS;
        while (level && !city.HasBuilding(level-1,false))
            --level;
        city.mageLevel=static_cast<signed char>(level);
        city.set_spells_available();
    }
}

static void editBuilding(town& city,int id,bool build)
{
    const int kind=city.townType;
    if (unsigned(kind)>=kNumTownTypes || unsigned(id)>=MAX_BUILDING_TYPE)
        return;
    if (!build) {
        removeBuilding(city,id);
        return;
    }
    if (city.HasBuilding(id,true) ||
        (!(gTownEligibleBuildMask[kind] & bitNumber[id]) && id!=HALL_VILLAGE_ID) ||
        (id==DOCK_ID && !city.CanBuildDock()) ||
        (kind==eTownCastle && id==LIGHTHOUSE_ID && !city.HasBuilding(DOCK_ID,true)))
        return;
    city.BuildBuilding(id,false,false);
}

// Both editors use the game's faction masks. Slot 23 holds a special
// building or an automatic hall decoration. Only Rampart and Inferno have
// a second horde (24/25). Upgrading a dwelling upgrades its horde as well.
void editBuildings(town& city,bool build)
{
    if (unsigned(city.townType)>=kNumTownTypes)
        return;
    if (build) {
        // Set up the population before a horde absorbs its dwelling.
        int id;
        for (id=DWELLING_0_ID;id<MAX_BUILDING_TYPE;++id)
            editBuilding(city,id,true);
        for (id=0;id<DWELLING_0_ID;++id)
            if (id!=HORDE_UPG_ID && id!=HORDE_2_UPG_ID)
                editBuilding(city,id,true);
    } else {
        city.clearBuildings();
        memset(city.population,0,sizeof(city.population));
        city.mageLevel=0;
        city.set_spells_available();
        city.BuildBuilding(HALL_VILLAGE_ID,false,false);
    }
    // Both scripts end with CA:I0, even when the last building already
    // updated the town's appearance.
    gpGame->ConvertObject(gpGame->worldMap.cell(city.mapX,city.mapY,city.mapZ));
}

namespace {
// Editing a mobile hero needs the same temporary map placement as a
// quick save. Leave the user's ordinary save filename alone.
bool checkpoint()
{
    char name[sizeof(gpGame->cGameFilename)];
    memcpy(name,gpGame->cGameFilename,sizeof(name));
    type_cell_adjuster heroOnMap;
    if (gpAdvManager->bCurHeroMobile)
        heroOnMap.place_mobile_hero();
    const bool saved=gpGame->SaveGame("Development undo",true,true,true,false);
    memcpy(gpGame->cGameFilename,name,sizeof(name));
    return saved;
}

bool visible(const type_point& p,int player)
{
    return mapExtra && p.is_valid() && unsigned(p.z)<gpGame->GetNumMapLevels() &&
           (GetMapExtra(p) & (1<<player));
}

bool combatSeat(int local)
{
    return gpCombatManager && !gpCombatManager->bBattleOver &&
        unsigned(gpCombatManager->currControl)<2 &&
        gpCombatManager->IsLocalHuman[gpCombatManager->currControl] &&
        gpCombatManager->iPlayer[gpCombatManager->currControl]==local &&
        !gpCombatManager->IsHuman[1-gpCombatManager->currControl];
}

bool roster(int entry,int slot,hero*& who,town*& city)
{
    if (!gpAdvManager->advWindow)
        return false;
    TAdventureMapWindow& view=*gpAdvManager->advWindow;
    if (slot<0 || slot>=(entry==EditHero ? view.HeroSlots() : view.TownSlots()))
        return false;
    if (entry==EditHero) {
        const int row=view.topHero+slot;
        if (unsigned(row)>=gpCurPlayer->numHeroes || unsigned(listedHero(gpCurPlayer,row))>=kNumHeroes)
            return false;
        who=gpGame->GetHero(listedHero(gpCurPlayer,row));
    } else {
        const int row=view.topTown+slot;
        if (unsigned(row)>=gpCurPlayer->numTowns || unsigned(listedTown(gpCurPlayer,row))>=gpGame->townPool.size())
            return false;
        city=gpGame->GetTown(listedTown(gpCurPlayer,row));
    }
    return true;
}

bool ownedTile(const type_point& point,hero*& who,town*& city)
{
    NewmapCell* tile=gpGame->get_cell(point);
    who=NULL;
    city=NULL;
    if (tile->type==HERO)
        who=gpGame->GetHero(tile->GetHeroId());
    else if (gpGame->GetCurrHero() && gpGame->GetCurrHero()->get_location()==point)
        who=gpGame->GetCurrHero();
    if (tile->get_map_object()==TOWN) {
        NewmapCell* gate=tile->cell_is_trigger() ? tile : tile->get_trigger_cell();
        if (gate && gate->get_map_object()==TOWN && gate->get_map_extraInfo()<gpGame->townPool.size())
            city=gpGame->GetTown(gate->get_map_extraInfo());
    }
    return who || city;
}

bool creatureAllowed(int creature)
{
    return ordinaryUnit(creature) && akCreatureTypeTraits[creature].hitPoints>0 &&
           akCreatureTypeTraits[creature].m_name && *akCreatureTypeTraits[creature].m_name;
}

type_artifact itemOf(const EditDialogResult& r)
{
    return r.command==EditScroll ? type_artifact(SpellID(r.index)) : type_artifact(TArtifact(r.index));
}

bool hasItem(const hero& h,const type_artifact& item)
{
    int i;
    for (i=0;i<kNumArtifactSlots;++i) {
        const type_artifact& one=h.get_artifact(TArtifactSlot(i));
        if (one.type==item.type && one.spell==item.spell)
            return true;
    }
    for (i=0;i<HERO_BACKPACK_CAPACITY;++i) {
        const type_artifact& one=h.get_backpack(i);
        if (one.type==item.type && one.spell==item.spell)
            return true;
    }
    return false;
}

// Validate against the live stack, inventory, terrain and building tables.
// The parser has already resolved names, quantities and slot numbers.
bool feasible(const EditDialogResult& r,hero* who,town* city,const type_point* pointer,bool battle)
{
    if (battle)
        return r.command==EditMulticast || r.command==EditDamage ||
               (r.command==EditSpellsAll && r.value==CatalogFlagYes && who);
    switch (r.command) {
    case EditBuilding:
        if (!city || unsigned(city->townType)>=kNumTownTypes)
            return false;
        if (r.index==AllBuildings)
            return true;
        if (unsigned(r.index)>=MAX_BUILDING_TYPE || r.index==HALL_VILLAGE_ID)
            return false;
        if (!r.value)
            return city->HasBuilding(r.index,false);
        return !city->HasBuilding(r.index,true) && (gTownEligibleBuildMask[city->townType] & bitNumber[r.index]) &&
               (r.index!=DOCK_ID || city->CanBuildDock()) &&
               (r.index!=LIGHTHOUSE_ID || city->townType!=eTownCastle || city->HasBuilding(DOCK_ID,true));
    case EditReveal: case EditHide: return mapExtra!=NULL;
    case EditMap:
        return pointer && canEditTile(*pointer,r) && (r.index!=JumpHere || (who && who==gpGame->GetCurrHero()));
    case EditResources: case EditDay: case EditFastBuild: case EditEvent: case EditPassability:
    case Development::Supplies: case Development::Puzzle:
    case Development::Victory: case Development::Defeat: case Development::Autoplay:
        return true;
    }
    if (!who)
        return false;
    int i;
    const armyGroup& group=who->heroArmy;
    switch (r.command) {
    case EditPrimary:
        return r.value<=primaryCap();
    case EditTroops:
        if (!creatureAllowed(r.index))
            return false;
        for (i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i)
            if (group.armies[i]==r.index)
                return group.numTroops[i]<=INT_MAX-r.value;
        // A full army never opens a second, unquoted exchange.
        for (i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i)
            if (group.armies[i]==eCreatureNone)
                return true;
        return false;
    case EditStack:
        if (!creatureAllowed(r.object))
            return false;
        if (r.value)
            return true;
        for (i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i)
            if (i!=r.index && group.armies[i]!=eCreatureNone && group.numTroops[i]>0)
                return true;
        return false;
    case EditHenchUnit:
        return creatureAllowed(r.value);
    case EditTraining: case EditRanks: {
        int count=0;
        for (i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i)
            if ((r.index<0 || r.index==i) && group.armies[i]!=eCreatureNone) {
                int maximum=0;
                training(group,i,maximum);
                if (maximum<=0 || (r.command==EditTraining && r.value>maximum))
                    return false;
                ++count;
            }
        return count>0;
    }
    case EditGear: case EditScroll: {
        const type_artifact item=itemOf(r);
        if (item.type==eArtifactCatapult)
            return false;
        if (r.mode==EditDialogResultModeRemove)
            return hasItem(*who,item);
        return canReceiveArtifact(who,item.type,false) &&
               (item.type!=eArtifactSpellbook || !hasItem(*who,item));
    }
    case Development::FillSlots:
        for (i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i)
            if (group.armies[i]==eCreatureNone)
                return true;
        return false;
    case EditLuck: case EditMorale: case EditExperience: case EditLevels: case EditClearSkills:
    case EditSkills: case EditMovement: case EditMana: case EditCommander: case EditCommandClass:
    case EditCommandLevel: case EditCommandPower: case EditCommandGear: case EditHenchman:
    case EditMaxMachines: case EditSpells: case EditSpellsAll:
        return true;
    }
    return false;
}

bool commit(const EditDialog& e,const EditDialogResult& r,hero* who,town* city,const type_point* point)
{
    int i;
    switch (r.command) {
    case EditExperience:
        who->experience=r.value;
        who->CheckLevel();
        return true;
    case EditLevels: {
        const int target=hero::GetExperience(min(r.level,HighestLevel+1));
        who->experience=target;
        who->CheckLevel();
        if (who->experience==target)
            who->Level=short(r.level);
        return true;
    }
    case EditLuck: who->luckBonus=char(r.value); return true;
    case EditMorale: who->moraleBonus=char(r.value); return true;
    case EditStack: {
        armyGroup& group=who->heroArmy;
        if ((!r.value || group.armies[r.index]!=r.object) && !dismissing(group,r.index))
            return false;
        Troops::put(group,r.index,r.object,r.value);
        return group.numTroops[r.index]==r.value;
    }
    case EditRanks: case EditTraining: {
        bool changed;
        return editTraining(who,r.index,r.value,r.command==EditRanks,true,changed);
    }
    case Development::FillSlots:
        for (i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i)
            if (who->heroArmy.armies[i]==eCreatureNone)
                who->heroArmy.Add(TCreatureType(r.index),r.value,i);
        return true;
    case EditGear: case EditScroll: {
        const type_artifact item=itemOf(r);
        if (r.mode==EditDialogResultModeRemove)
            return takeArtifact(who,item,false);
        who->GiveArtifact(item,false,false);
        return true;
    }
    case EditSpellsAll:
        if (!trainerAction(who,NULL,NULL,r,false,e.owner))
            return false;
        if (r.value)
            who->mana=1000;
        return true;
    case EditBuilding:
        if (r.index<0)
            editBuildings(*city,r.value!=0);
        else {
            editBuilding(*city,r.index,r.value!=0);
            gpGame->ConvertObject(gpGame->worldMap.cell(city->mapX,city->mapY,city->mapZ));
        }
        city->destroy_extra_capitol();
        return true;
    case EditResources:
        for (i=0;i<NUM_RESOURCES;++i)
            if (r.index==AllResources || r.index==i)
                gpGame->player[e.owner].resources[i]=r.value;
        if (e.mithril && (r.index==CatalogResourceMithril || r.index==AllResources))
            store(Mithril,e.owner,r.value);
        return true;
    case Development::Supplies: cheatResources(e.owner); return true;
    case Development::Puzzle:
        gpCurPlayer->extraPuzzlePieces=TPuzzleWindow::PUZZLE_PIECE_COUNT;
        gpAdvManager->ViewPuzzle();
        return true;
    case Development::Victory: CheckEndGame(END_GAME_FORCE_VICTORY); return true;
    case Development::Defeat: CheckEndGame(END_GAME_FORCE_DEFEAT); return true;
    case Development::Autoplay: enterSolo(); return true;
    default:
        return trainerAction(who,city,point,r,true,e.owner);
    }
}
}

// The entire editor interaction is local to this gesture. The selection,
// cursor and proposed command are never retained by the next invocation.
bool edit(hero* selected,const type_point* pointer,int entry,int selection)
{
    if (!subscribed(onEditDialog,"development_editor") || !localDevelopment() || !gpAdvManager || !gpCurPlayer)
        return false;
    const int player=gpGame->GetLocalPlayerGamePos();
    const bool battle=entry==EditBattle;
    if (battle ? !combatSeat(player) : giCurPlayer!=player || !gpCurPlayer->IsLocalHuman())
        return false;
    const MemoryActor seat=MemoryActor::forPlayer(player);
    type_point position=pointer ? *pointer : type_point(-1,-1,-1);
    pointer=!battle && visible(position,player) ? &position : NULL;
    hero* who=battle ? gpCombatManager->Heroes[gpCombatManager->currControl] : selected;
    town* city=!battle && unsigned(gpCurPlayer->currTown)<gpGame->townPool.size() ?
        gpGame->GetTown(gpCurPlayer->currTown) : NULL;
    if (entry==EditHero || entry==EditTown) {
        if (selection>=0) {
            if (!roster(entry,selection,who,city))
                return false;
        } else if (!pointer || !ownedTile(position,who,city))
            return false;
    }
    if ((who && who->playerOwner!=player) || (city && city->playerOwner!=player))
        return false;
    const int townId=city ? city->id : -1;
    const int heroId=who ? who->id : eHeroNone;
    EditDialog e={0};
    e.trainer=true;
    e.command=entry;
    e.choice=entry==EditRoster ? Development::Console : Development::Menu;
    describeEditor(e,who,city,pointer);
    if (entry==EditScanner) {
        strcpy(e.answer,"tile");
        e.asked=true;
    }
    EditDialogResult r;
    for (;;) {
        if (!seat.current() || !localDevelopment())
            return true;
        memset(&r,0,sizeof(r));
        if (!emit(e,r))
            return true;
        if (r.action==Development::Categories) {
            const char* rows[10];
            int count=0;
            while (count<10 && r.labels[count][0]) {
                rows[count]=r.labels[count];
                ++count;
            }
            int page=count ? askRadio(r.title,rows,count,0) : -1;
            if (page<0 || page>=count)
                return true;
            e.choice=page ? page : Development::Console;
            e.asked=false;
        } else if (r.action==Development::Input) {
            if (!askLine("Development editor",r.title,e.answer,sizeof(e.answer)) || !*e.answer)
                return true;
            e.asked=true;
        } else break;
    }
    if (!seat.current() || !localDevelopment())
        return true;
    if (r.action!=Development::Proposal) {
        std::string text=r.title;
        if (r.command==EditTown && city) {
            text+="\nBuildings";
            for (int n=0;n<MAX_BUILDING_TYPE;++n)
                if (city->HasBuilding(n,false)) {
                    char number[16];
                    sprintf(number," %d",n);
                    text+=number;
                }
        }
        if (!text.empty())
            NormalDialog(text.c_str(),NORMAL_DIALOG_DEFAULT);
        return true;
    }
    if (!feasible(r,who,city,pointer,battle)) {
        NormalDialog("This change is unavailable for the current target or exceeds its limits.",NORMAL_DIALOG_DEFAULT);
        return true;
    }
    std::string question=r.title;
    if (!battle)
        question+="\n\nReplace the Development undo save and apply this change?";
    else
        question+="\n\nApply this battle change?";
    Box confirm;
    beginBox(confirm,BoxQuestion,question.c_str());
    if (showBox(confirm)<=0 || !seat.current() || !localDevelopment() ||
        (battle ? !combatSeat(player) : giCurPlayer!=player) ||
        (who && (who!=gpGame->GetHero(THeroID(heroId)) || who->playerOwner!=player)) ||
        (city && (unsigned(townId)>=gpGame->townPool.size() || city!=gpGame->GetTown(townId) ||
                  city->playerOwner!=player)) || !feasible(r,who,city,pointer,battle))
        return true;
    EditDialog now=e;
    describeEditor(now,who,city,pointer);
    if (memcmp(&now,&e,sizeof(e)) || (!battle && !checkpoint()))
        return true;
    markDevelopmentEdit();
    if (!commit(e,r,who,city,pointer)) {
        NormalDialog("The game could not make this change.",NORMAL_DIALOG_DEFAULT);
        return true;
    }
    if (!battle && seat.current() && gpAdvManager && !gbGameOver) {
        if (who && who->playerOwner==player)
            who->maxMobility=who->GetMobility();
        refreshMapResources();
        refreshMapLocators();
        gpAdvManager->Reseed(0,0);
    }
    return true;
}

} // namespace Era
