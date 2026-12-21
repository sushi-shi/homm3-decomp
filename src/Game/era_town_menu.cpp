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
#include "era_classes.h"
#include "era_engineering.h"
#include "era_enhancement.h"
#include "era_research.h"
#include "era_town_menu.h"
#include "recruit.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static bool localOwner(const town& city)
{
    return unsigned(giCurPlayer)<kNumPlayers && city.playerOwner==giCurPlayer &&
           gpGame->IsLocalHuman(giCurPlayer) && !gpGame->IsMultiplayer();
}

bool upgradeUnits(town& city,int widget,bool all,bool ask,char* hint)
{
    if (!handles(onUpgradeSelection) || !localOwner(city))
        return false;
    hero* owners[2]={city.garrisonHero>=0 ? gpGame->GetHero(city.garrisonHero) : NULL,
                     city.occupyingHero>=0 ? gpGame->GetHero(city.occupyingHero) : NULL};
    armyGroup* groups[2]={&city.get_army(),owners[1] ? &owners[1]->heroArmy : NULL};
    playerData& p=gpGame->player[giCurPlayer];
    UpgradeSelection e={enhancements(),widget,all};
    UpgradeSelectionResult r={{0}};
    r.focus=r.missing=-1;
    int i,j;
    for (j=0; j<NUM_RESOURCES; ++j)
        e.wallet[j]=p.resources[j];
    for (i=0; i<14; ++i) {
        UpgradeOffer& offer=e.units[i];
        offer.source=offer.target=-1;
        armyGroup* group=groups[i/7];
        if (!group || (owners[i/7] && owners[i/7]->playerOwner!=giCurPlayer))
            continue;
        int n=group->numTroops[i%7];
        TCreatureType from=group->armies[i%7];
        if (n<=0 || !unitAvailable(from))
            continue;
        offer.source=from;
        int to=upgradeTarget(&city,owners[i/7],from);
        if (!unitAvailable(to) || to==from)
            continue;
        long cost[NUM_RESOURCES];
        get_upgrade_cost(from,TCreatureType(to),1,cost);
        for (j=0; j<NUM_RESOURCES; ++j) {
            if (cost[j]<0 || cost[j]>INT_MAX/n)
                return false;
            offer.price[j]=cost[j]*n;
        }
        offer.target=to;
        offer.count=n;
    }
    if (!emit(e,r))
        return false;

    // Price the entire selection against the offers created by the game.
    // The script chooses slots, never an arbitrary creature or price.
    int total[NUM_RESOURCES]={0};
    int stacks=0;
    for (i=0; i<14; ++i) {
        if (!r.selected[i]) continue;
        UpgradeOffer& offer=e.units[i];
        if (offer.count<=0 || offer.target<0)
            return false;
        ++stacks;
        for (j=0; j<NUM_RESOURCES; ++j) {
            if (offer.price[j]>INT_MAX-total[j])
                return false;
            total[j]+=offer.price[j];
        }
    }
    if (!stacks) {
        if (ask && !hint)
            NormalDialog("No troops can be upgraded here.",NORMAL_DIALOG_DEFAULT);
        return ask;
    }
    if (hint || ask) {
        std::string info=r.title;
        if (r.focus>=0 && r.selected[r.focus]) {
            const UpgradeOffer& offer=e.units[r.focus];
            info+=" ";
            info+=GetArmyName(TCreatureType(offer.target),offer.count);
        }
        for (j=0; j<NUM_RESOURCES; ++j) {
            if (total[j]==0) continue;
            char amount[32];
            sprintf(amount," %d ",total[j]);
            info+=amount;
            info+=gResourceNames[j];
        }
        if (hint) {
            strncpy(hint,info.c_str(),79);
            hint[79]=0;
            return true;
        }
        NormalDialog(info.c_str(),r.allowed ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT);
        if (!r.allowed || gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT)
            return true;
    }
    if (!r.allowed || !localOwner(city))
        return true;
    for (j=0; j<NUM_RESOURCES; ++j)
        if (total[j]>p.resources[j])
            return true;
    for (i=0; i<14; ++i)
        if (r.selected[i] && (groups[i/7]->armies[i%7]!=e.units[i].source ||
                              groups[i/7]->numTroops[i%7]!=e.units[i].count))
            return true;
    for (j=0; j<NUM_RESOURCES; ++j)
        p.resources[j]-=total[j];
    for (i=0; i<14; ++i)
        if (r.selected[i])
            groups[i/7]->armies[i%7]=TCreatureType(e.units[i].target);
    return true;
}

bool townMenu(town& city)
{
    if (!handles(onTownMenu) || !localOwner(city))
        return false;
    TownMenu e={0};
    e.city.town=city.id;
    e.city.faction=city.townType;
    e.city.visiting=city.occupyingHero;
    e.city.garrison=city.garrisonHero;
    e.city.options=enhancements();
    e.city.guild=city.mageLevel>0 && researchEnabled(city);
    TownMenuResult r={0};
    if (!emit(e,r) || !r.count)
        return false;
    int start=0;
    for (;;) {
        const char* labels[8];
        const char* tips[8];
        int n=0;
        for (; n<6 && n+start<r.count; ++n) {
            const TownMenuItem& item=r.items[start+n];
            labels[n]=item.title;
            tips[n]=item.details;
        }
        int count=n;
        if (start>0) {
            labels[count]="Previous page";
            tips[count++]="Show the previous six commands.";
        }
        if (start+n<r.count) {
            labels[count]="Next page";
            tips[count++]="Show the next six commands.";
        }
        int choice=chooseDetails("Town commands",labels,count,tips);
        if (choice<0)
            return true;
        if (choice>=n) {
            start+=start && choice==n ? -6 : 6;
            continue;
        }
        const TownMenuItem& selected=r.items[start+choice];
        TownCommand cmd={{0}};
        cmd.city=e.city;
        strcpy(cmd.key,selected.key);
        memcpy(cmd.parameters,selected.parameters,sizeof(cmd.parameters));
        TownCommandResult result={0};
        if (!emit(cmd,result) || !localOwner(city))
            return true;
        switch (result.action) {
        case 1: workshopMenu(city,false); break;
        case 2: workshopMenu(city,true); break;
        case 3: timeMarket(city); break;
        case 4: upgradeUnits(city,-1,true,true); break;
        case 5: if (e.city.guild) researchHelp(city,true); break;
        case 6: enhancementMenu(); break;
        }
        if (result.notice[0])
            NormalDialog(result.notice,NORMAL_DIALOG_DEFAULT);
        return true;
    }
}
}
