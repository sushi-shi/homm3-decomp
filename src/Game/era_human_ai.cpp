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
#include "era_human_ai.h"
#include "era_options.h"
#include "era_factions.h"
#include "era_ranks.h"
#include "era_skills.h"
#include "advmgr.h"
#include "spelldefs.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static bool plan(int owner,AIPlanResult& r)
{
    if (!handles(onAIPlan) || unsigned(owner)>=kNumPlayers || gpGame->IsHuman(owner) ||
        gpGame->playerDead[owner])
        return false;
    AIPlan e={owner,generatedMap(),gpGame->get_current_turn(),read(TyrantPlayer,0)==owner+1,maxHeroes()};
    return emit(e,r) && r.enabled;
}

static AIHeroResult evaluate(const hero* h)
{
    AIHeroResult r={-1,100};
    if (!h || unsigned(h->id)>=kNumHeroes) return r;
    const THeroSpecificAbility& a=akHeroSpecificAbilities[h->id];
    AIHero e={h->id,h->Level,a.m_type,a.m_subject};
    for (int i=0;i<4;++i)
        e.primary[i]=h->GetStoredPrimarySkill(i);
    emit(e,r);
    return r;
}

// The original insertion sort puts the later hero first on equal scores.
// Rebuild the short list after recruitment, dismissal or a battle.
struct Roster {
    int count, scores[8];
    hero* leaders[8];

    void rank(int owner)
    {
        const playerData& p=gpGame->player[owner];
        count=0;
        for (int i=0;i<p.numHeroes && i<8;++i) {
            if (unsigned(p.heroes[i])>=kNumHeroes) continue;
            hero* h=gpGame->GetHero(p.heroes[i]);
            if (h->playerOwner!=owner) continue;
            int value=evaluate(h).worth;
            int at=count++;
            while (at && scores[at-1]<=value) {
                leaders[at]=leaders[at-1];
                scores[at]=scores[at-1];
                --at;
            }
            leaders[at]=h;
            scores[at]=value;
        }
    }

    int position(const hero* h) const
    {
        for (int i=0;i<count;++i)
            if (leaders[i]==h) return i+1;
        return 0;
    }
};

static void replaceStarting(int owner)
{
    if (!gpAdvManager || !gpAdvManager->advWindow) return;
    Roster list;
    list.rank(owner);
    for (int i=0;i<list.count;++i) {
        hero* h=list.leaders[i];
        if (evaluate(h).specialty>=100 || h->mapX<0 || (h->flags&hero::HERO_FLAG_IN_BOAT))
            continue;
        int first=h->hero_class/2*16;
        for (int id=first;id<first+16 && id<=eHeroGrindan;++id) {
            if (gpGame->heroAllocInfo[id]!=-1 || availableHero(id,id)<0)
                continue;
            hero* other=gpGame->GetHero(THeroID(id));
            if (evaluate(other).specialty<100)
                continue;
            type_point spot=h->get_location();
            int townId=gpGame->GetTownId(spot.x,spot.y,spot.z);
            h->Deallocate(true,false);
            if (!other->heroArmy.HasCreatures())
                gpGame->SetRandomHeroArmies(THeroID(id),false,false);
            placeHero(other,owner,spot);
            if (townId>=0) gpGame->GetTown(townId)->occupyingHero=other->id;
            break;
        }
    }
}

static void distributeGear(Roster& list,int donor,bool release,const AIPlanResult& cfg);
static void outfit(hero* h,int phase,int refill);

static void draft(int owner,const AIPlanResult& cfg,Roster& list)
{
    if (!cfg.hires || !handles(onAIRecruit) || !gpAdvManager || !gpAdvManager->advWindow ||
        gpGame->get_current_turn()<=1)
        return;
    playerData& p=gpGame->player[owner];
    town* home=NULL;
    int i;
    for (i=0;i<p.numTowns;++i) {
        town* t=gpGame->GetTown(p.towns[i]);
        if (t->playerOwner==owner && t->occupyingHero<0 && t->HasBuilding(TAVERN_ID,false) &&
            gpGame->get_cell(t->get_location())->type==TOWN) {
            home=t;
            break;
        }
    }
    if (!home) return;
    AIRecruit e={gpGame->get_current_turn(),cfg.hires,list.count,list.count ? list.scores[list.count-1] : -1};
    for (i=0;i<2;++i)
        e.tavern[i]=unsigned(p.recruits[i])<kNumHeroes ? evaluate(gpGame->GetHero(p.recruits[i])).worth : -1;
    AIRecruitResult r={-1};
    if (!emit(e,r) || r.slot<0 || unsigned(p.recruits[r.slot])>=kNumHeroes)
        return;
    hero* h=gpGame->GetHero(p.recruits[r.slot]);
    if (h->playerOwner>=0 || h->mapX>=0 || !h->heroArmy.HasCreatures()) return;
    if (r.release && list.count) {
        hero* last=list.leaders[list.count-1];
        if (last->mapX<0 || last->flags&hero::HERO_FLAG_IN_BOAT)
            return;
        if (cfg.equipment)
            distributeGear(list,list.count-1,true,cfg);
        last->Deallocate(true,false);
    }
    if (p.numHeroes>=maxHeroes() || p.numHeroes>=8) return;
    placeHero(h,owner,home->get_location());
    home->occupyingHero=h->id;
    home->GiveSpells(NULL);
    gpGame->replace_recruit(owner,r.slot);
    list.rank(owner);
}

void aiPromotion(hero* h)
{
    rivalLevel(h);
    AIPlanResult cfg={0};
    if (!handles(onAIPromotion) || unsigned(h->id)>=kNumHeroes || !plan(h->playerOwner,cfg))
        return;
    Roster list;
    list.rank(h->playerOwner);
    const THeroSpecificAbility& a=akHeroSpecificAbilities[h->id];
    AIPromotion e={h->playerOwner,h->id,list.position(h),h->hero_class/2,h->Level,a.m_type,a.m_subject};
    if (a.m_type==eHeroAbilitySpell && unsigned(a.m_subject)<kNumSpells)
        e.schools=akSpellTraits[a.m_subject].m_school;
    AIPromotionResult r={{0}};
    int i;
    for (i=0;i<kNumSecSkills;++i) {
        r.skills[i]=e.skills[i]=h->SSLevel[i];
        e.banned[i]=gpGame->m_ssDisabled[i];
    }
    if (!emit(e,r)) return;
    if (cfg.skills) {
        for (i=0;i<kNumSecSkills;++i)
            if (e.skills[i] && !r.skills[i]) h->SetSS(i,0);
        for (i=0;i<kNumSecSkills;++i)
            if (r.skills[i] && e.skills[i]!=r.skills[i] && !e.banned[i] &&
                (h->SSLevel[i] || h->numSSs<maxSkills())) h->SetSS(i,r.skills[i]);
    }
    if (r.portal) h->SetSpellAccess(eSpellPortal,true,true);
    if (r.fly) h->SetSpellAccess(eSpellFlight,true,true);
}

void aiPassage(hero* h)
{
    AIPlanResult cfg={0};
    if (!handles(onAIPassage) || !h || !plan(h->playerOwner,cfg)) return;
    int index=h->playerOwner*2;
    AIPassage e={read(AILith,index)-1,h->currMobility,read(AILith,index+1)};
    AIPassageResult r={0};
    if (!emit(e,r)) return;
    store(AILith,index,h->currMobility+1);
    store(AILith,index+1,r.visits);
    if (r.stop) h->currMobility=0;
}

static bool visible(const hero* h)
{
    if (!mapExtra || h->mapX<0 || h->mapY<0 || h->mapZ<0 ||
        h->mapX>=MAP_WIDTH || h->mapY>=MAP_HEIGHT || h->mapZ>=gpGame->GetNumMapLevels())
        return true;
    unsigned bits=*GetMapExtraPtr(h->mapX,h->mapY,h->mapZ);
    for (int i=0;i<kNumPlayers;++i)
        if ((bits&(1<<i)) && !gpGame->playerDead[i] && gpGame->IsHuman(i))
            return true;
    return false;
}

static int upgrade(int unit)
{
    if (!unitAvailable(unit)) return -1;
    int target=gpGame->get_upgraded_creature_type(TCreatureType(unit));
    return target!=unit && unitAvailable(target) ? target : -1;
}

static bool pay(playerData& p,int original,int target,int quantity)
{
    if (quantity<=0 || original==target) return true;
    if (!unitAvailable(original) || !unitAvailable(target)) return false;
    int cost[7];
    int i;
    for (i=0;i<7;++i) {
        int delta=akCreatureTypeTraits[target].cost[i]-akCreatureTypeTraits[original].cost[i];
        if (delta>0 && p.resources[i]/delta<quantity) return false;
        cost[i]=delta>0 ? delta*quantity : 0;
    }
    for (i=0;i<7;++i) p.resources[i]-=cost[i];
    return true;
}

static void sendTroops(armyGroup& src,hero* dest,bool donorHero,int grades)
{
    armyGroup& target=dest->heroArmy;
    if (&src==&target) return;
    for (int i=0;i<7;++i) {
        int id=src.armies[i];
        if (!unitAvailable(id) || src.numTroops[i]<=0) continue;
        AILink e={id,src.numTroops[i],akCreatureTypeTraits[id].level,upgrade(id),
                  id>0 && upgrade(id-1)==id ? id-1 : -1,grades,donorHero,src.GetNumArmies()==1};
        for (int j=0;j<7;++j) {
            e.targets[j]=target.armies[j];
            e.size[j]=target.numTroops[j];
        }
        AILinkResult order={-1,0,-1};
        if (!emit(e,order) || order.slot<0 || !unitAvailable(order.unit) ||
            order.count<=0 || order.count>e.count || (e.hero && e.last && order.count==e.count))
            continue;
        int to=order.slot;
        int other=target.armies[to];
        if (e.size[to]>INT_MAX-order.count ||
            (order.unit!=id && order.unit!=e.upgrade) ||
            (other>=0 && order.unit!=other && order.unit!=upgrade(other))) continue;
        if (order.pay) {
            playerData& p=gpGame->player[dest->playerOwner];
            if (id!=order.unit && !pay(p,id,order.unit,order.count)) continue;
            if (other>=0 && other!=order.unit && !pay(p,other,order.unit,e.size[to])) continue;
        }
        int count=e.size[to]+order.count;
        splitRanks(src,i,target,to,count);
        src.numTroops[i]-=order.count;
        if (!src.numTroops[i]) src.armies[i]=eCreatureNone;
        target.armies[to]=TCreatureType(order.unit);
        target.numTroops[to]=count;
    }
}

void aiVisit(hero* h,town* t)
{
    AIPlanResult cfg={0};
    if (!h || !t || h->playerOwner!=t->playerOwner || !plan(h->playerOwner,cfg) || !cfg.troops)
        return;
    Roster list;
    list.rank(h->playerOwner);
    int index=list.position(h);
    if (index>0 && index<=2) store(AITownVisit,t->id,h->id+1);
}

static void funnel(int owner,const Roster& list,const AIPlanResult& cfg,bool end)
{
    if (!cfg.troops || !handles(onAILink)) return;
    int day=gpGame->get_current_turn();
    if (!end) {
        if (day<5 || list.count<2) return;
        for (int i=1;i<list.count;++i) {
            hero* donor=list.leaders[i];
            if (!cfg.open && visible(donor)) continue;
            for (int j=0;j<2 && j<i;++j)
                if (cfg.open || !visible(list.leaders[j]))
                    sendTroops(donor->heroArmy,list.leaders[j],true,cfg.upgrades);
        }
        return;
    }
    for (int i=0;i<gpGame->townPool.size();++i) {
        town& city=gpGame->townPool[i];
        int id=read(AITownVisit,city.id)-1;
        if (unsigned(id)>=kNumHeroes || city.playerOwner!=owner) continue;
        store(AITownVisit,city.id,0);
        if (city.threatening_heroes>0)
            store(AIUnsafe,city.id,day);
        int last=read(AIUnsafe,city.id);
        hero* dest=gpGame->GetHero(THeroID(id));
        if ((last && day-last<=7) || dest->playerOwner!=owner || dest->id==city.garrisonHero)
            continue;
        sendTroops(city.get_army(),dest,city.garrisonHero>=0,cfg.upgrades);
    }
}

static void describe(AITroop& t,const armyGroup& group,int i)
{
    t.unit=t.upgrade=-1;
    int id=group.armies[i];
    if (!unitAvailable(id) || group.numTroops[i]<=0) return;
    const TCreatureTypeTraits& info=akCreatureTypeTraits[id];
    t.unit=id;
    t.count=group.numTroops[i];
    t.hp=info.hitPoints;
    t.tier=info.level;
    t.faction=info.townType;
    t.alive=(info.attributes&creatureAlive)!=0;
    t.upgrade=upgrade(id);
}

void aiRecovery(hero* h,const armyGroup& before,const armyGroup& enemy,int mana)
{
    AIPlanResult cfg={0};
    if (!h || !plan(h->playerOwner,cfg)) return;
    if (mana>=0 && cfg.mana) h->mana=short(mana);
    if (!handles(onAIRecovery)) return;
    const THeroSpecificAbility& a=akHeroSpecificAbilities[h->id];
    int protectedUnit=(a.m_type==eHeroAbilityCreature ||
        a.m_type==eHeroAbilityCreatureUniversal) ? a.m_subject : -1;
    AIRecovery e={cfg.recover,cfg.demons,protectedUnit,
        akCreatureTypeTraits[eCreatureSingleHornedDemon].hitPoints,cfg.necromancy};
    e.raised=-1;
    int level=h->SSLevel[eSecSkillNecromancy];
    if (level && cfg.necromancy) {
        e.percent=int(h->GetNecromancyFactor(true)*1000000+0.5);
        const int cloak[]={-1,eCreatureZombie,eCreatureWight,eCreatureLich};
        e.raised=h->IsWieldingArtifact(eArtifactCloakOfTheUndeadKing) ? cloak[min(level,3)] : eCreatureSkeleton;
        e.raisedHP=akCreatureTypeTraits[e.raised].hitPoints;
    }
    AIRecoveryResult r={{0}};
    armyGroup& army=h->heroArmy;
    int i;
    for (i=0;i<7;++i) {
        describe(e.original[i],before,i);
        describe(e.survivors[i],army,i);
        describe(e.enemies[i],enemy,i);
        r.units[i]=e.survivors[i].unit;
        r.counts[i]=e.survivors[i].count;
    }
    if (!emit(e,r)) return;
    for (i=0;i<7;++i)
        if ((r.counts[i]>0)!=unitAvailable(r.units[i])) return;
    for (i=0;i<7;++i) {
        if (army.armies[i]!=r.units[i]) clearRank(army,i);
        army.armies[i]=TCreatureType(r.units[i]);
        army.numTroops[i]=r.counts[i];
    }
    syncRanks(army);
}

static void growNeutrals(int owner,int percent)
{
    int day=gpGame->get_current_turn();
    if (!percent || day<=7 || gpGame->day!=1) return;
    for (int player=0;player<owner;++player) {
        AIPlanResult cfg={0};
        if (plan(player,cfg) && cfg.growth) return;
    }
    int week=(day+6)/7;
    for (int z=0;z<gpGame->GetNumMapLevels();++z)
        for (int y=0;y<MAP_HEIGHT;++y)
            for (int x=0;x<MAP_WIDTH;++x) {
                NewmapCell* cell=gpGame->worldMap.cell(x,y,z);
                if (cell->type!=MONSTER || !cell->is_trigger || !unitAvailable(cell->objectIndex)) continue;
                const TCreatureTypeTraits& t=akCreatureTypeTraits[cell->objectIndex];
                if (week<(t.level+1)/2) continue;
                int add=int(min(4000.0,double(t.growthRate)*percent/100));
                if (!add && week>4) add=1;
                cell->monster_info.qty=min(4000,int(cell->monster_info.qty)+add);
            }
}

void aiTurn(int owner,bool end)
{
    AIPlanResult cfg={0};
    if (!plan(owner,cfg)) return;
    playerData& p=gpGame->player[owner];
    if (handles(onAITreasury) && (!end || cfg.trade)) {
        AITreasury e={{0}};
        e.phase=end;
        AITreasuryResult r={0};
        int i;
        for (i=0;i<7;++i) e.funds[i]=r.funds[i]=p.resources[i];
        if (emit(e,r))
            for (i=0;i<7;++i)
                if (r.funds[i]>=0) p.resources[i]=r.funds[i];
    }
    if (!end) {
        if (cfg.replace) replaceStarting(owner);
        growNeutrals(owner,cfg.growth);
    }
    Roster list;
    list.rank(owner);
    if (!end)
        draft(owner,cfg,list);
    funnel(owner,list,cfg,end);
    for (int i=list.count-1;i>=0;--i) {
        hero* h=list.leaders[i];
        if (!end && cfg.experience && h->Level<70 && h->experience>0) {
            double gain=double(h->experience)*cfg.experience/100;
            h->GiveExperience(int(min(gain,double(INT_MAX-h->experience))),true,false);
        }
        if (end && cfg.mana==1 && h->mana<h->GetMaxMana())
            h->mana=short(min(SHRT_MAX,h->GetMaxMana()));
        if (cfg.equipment) {
            if (!end) distributeGear(list,i,false,cfg);
            outfit(h,end ? 1 : 0,cfg.mana);
        }
    }
    if (end) {
        store(AILith,owner*2,0);
        store(AILith,owner*2+1,0);
    }
}

void aiGear(hero* h)
{
    AIPlanResult cfg={0};
    if (h && plan(h->playerOwner,cfg) && cfg.equipment)
        outfit(h,2,cfg.mana);
}

static type_artifact gear(const hero* h,int slot)
{
    return slot<kNumArtifactSlots ? h->get_artifact(TArtifactSlot(slot)) :
                                    h->get_backpack(slot-kNumArtifactSlots);
}

static void take(hero* h,int slot)
{
    if (slot<kNumArtifactSlots) h->remove_artifact(TArtifactSlot(slot));
    else h->remove_backpack_artifact(short(slot-kNumArtifactSlots));
}

static int copies(const hero* h,const type_artifact& item,int first,int end)
{
    int n=0;
    for (int i=first;i<end;++i) {
        type_artifact entry=gear(h,i);
        if (entry.type==item.type && (entry.type!=eArtifactSpellScroll || entry.spell==item.spell)) ++n;
    }
    return n;
}

static AIItemResult value(const hero* h,const type_artifact& item,int phase,int refill)
{
    AIItemResult r={-1};
    if (unsigned(item.type)>=kNumArtifactTypes || (item.type<7 && item.type!=eArtifactSpellScroll))
        return r;
    const TArtifactTraits& t=akArtifactTraits[item.type];
    AIItem e={h->id,h->hero_class/2,gpGame->get_current_turn(),phase,
              item.type,item.spell,t.m_cost,t.m_comboType,t.m_targetCombo};
    e.copies=copies(h,item,0,kNumArtifactSlots+h->get_last_backpack_index()+1);
    int i;
    for (i=0;i<kNumSecSkills;++i) e.skills[i]=h->SSLevel[i];
    for (i=0;i<kNumArtifactSlots;++i) e.worn[i]=h->get_artifact(TArtifactSlot(i)).type;
    e.mana=h->mana;
    e.maximum=h->GetMaxMana();
    e.knows=item.type==eArtifactSpellScroll && unsigned(item.spell)<kNumSpells && h->is_in_spellbook(item.spell);
    e.armageddon=h->SpellIsAvailable(eSpellFirestorm);
    e.refill=refill;
    for (i=0;i<7;++i) {
        int id=h->heroArmy.armies[i];
        if (unitAvailable(id) && akCreatureTypeTraits[id].attributes&creatureDragon)
            e.dragons=1;
    }
    emit(e,r);
    return r;
}

static int slotFor(hero* h,const type_artifact& item,const AIItemResult& candidate,int phase,int refill)
{
    if (!candidate.trade || (candidate.worth<=0 && !candidate.priority) ||
        copies(h,item,0,kNumArtifactSlots))
        return -1;
    int slot=-1;
    AIItemResult worst=candidate;
    for (int i=0;i<kNumArtifactSlots;++i) {
        if (i>=eArtifactSlotWarMachine1 && i<=eArtifactSlotSpellbook) continue;
        if (!artifactAllowedInSlot(item.type,TArtifactSlot(i))) continue;
        type_artifact old=gear(h,i);
        if (old.type==eArtifactNone) {
            if (h->can_equip_artifact(item.type,TArtifactSlot(i))) return i;
            continue;
        }
        AIItemResult other=value(h,old,phase,refill);
        if (other.priority>worst.priority || (other.priority==worst.priority && other.worth>=worst.worth))
            continue;
        if (!h->canReplaceArtifactInSlot(item.type,i)) continue;
        worst=other;
        slot=i;
    }
    return slot;
}

static bool equip(hero* h,int from,int to)
{
    const type_artifact old=gear(h,to), item=h->get_backpack(from);
    h->remove_backpack_artifact(short(from));
    if (old.type!=eArtifactNone) take(h,to);
    if (!h->equip_artifact(item,TArtifactSlot(to))) {
        if (old.type!=eArtifactNone) h->equip_artifact(old,TArtifactSlot(to));
        h->add_to_backpack(item,-1);
        return false;
    }
    if (old.type!=eArtifactNone) h->add_to_backpack(old,-1);
    return true;
}

void rivalEquipment(hero* h,const int* priority)
{
    for (int i=h->get_last_backpack_index();i>=0;--i) {
        type_artifact item=h->get_backpack(i);
        if (unsigned(item.type)>=kNumArtifactTypes || !priority[item.type] ||
            copies(h,item,0,kNumArtifactSlots))
            continue;
        int lowest=priority[item.type], dest=-1;
        for (int j=0;j<kNumArtifactSlots;++j) {
            if (j>=eArtifactSlotWarMachine1 && j<=eArtifactSlotSpellbook)
                continue;
            if (!artifactAllowedInSlot(item.type,TArtifactSlot(j)))
                continue;
            int id=gear(h,j).type;
            if (id==eArtifactNone && h->can_equip_artifact(item.type,TArtifactSlot(j))) {
                dest=j;
                break;
            }
            if (unsigned(id)<kNumArtifactTypes && priority[id] && priority[id]<lowest &&
                h->canReplaceArtifactInSlot(item.type,j)) {
                lowest=priority[id];
                dest=j;
            }
        }
        if (dest>=0)
            equip(h,i,dest);
    }
}

static void sell(hero* h,int slot,int amount)
{
    if (!amount || h->playerOwner<0) return;
    long& gold=gpGame->player[h->playerOwner].resources[GOLD];
    if (gold>INT_MAX-amount) return;
    take(h,slot);
    gold+=amount;
}

static void distributeGear(Roster& list,int donor,bool release,const AIPlanResult& cfg)
{
    hero* src=list.leaders[donor];
    for (int i=0;i<donor;++i) {
        hero* dst=list.leaders[i];
        for (int slot=kNumArtifactSlots+src->get_last_backpack_index();slot>=0;--slot) {
            if (dst->get_number_in_backpack(true)>=HERO_BACKPACK_CAPACITY) break;
            type_artifact item=gear(src,slot);
            AIItemResult v=value(dst,item,0,cfg.mana);
            if (!v.trade) continue;
            int to=slotFor(dst,item,v,0,cfg.mana);
            bool retain=v.keep && !copies(dst,item,0,kNumArtifactSlots+dst->get_last_backpack_index()+1);
            if (to>=0 || retain) {
                if (!dst->add_to_backpack(item,-1)) continue;
                take(src,slot);
                if (to>=0) {
                    int last=dst->get_last_backpack_index();
                    for (int j=last;j>=0;--j) {
                        type_artifact here=dst->get_backpack(j);
                        if (here.type==item.type && here.spell==item.spell) {
                            equip(dst,j,to);
                            break;
                        }
                    }
                }
            } else if (release && i==donor-1)
                sell(src,slot,v.sale);
        }
    }
}

static void assemble(hero* h)
{
    if (!g_combinationArtifacts) return;
    for (int i=0;i<kNumCombinationArtifacts;++i) {
        if (i==6 || i==7 || i==10) continue;
        const TArtifactComboTraits& recipe=g_combinationArtifacts[i];
        if (unsigned(recipe.m_artifactId)>=kNumArtifactTypes || !recipe.m_components.any() ||
            akArtifactTraits[recipe.m_artifactId].m_comboType!=i) continue;
        std::bitset<kNumArtifactTypes> missing=recipe.m_components;
        bool inBag=false;
        int j;
        for (j=0;j<=kNumArtifactSlots+h->get_last_backpack_index();++j) {
            int id=gear(h,j).type;
            if (unsigned(id)<kNumArtifactTypes && recipe.m_components[id]) {
                missing[id]=false;
                if (j>=kNumArtifactSlots) inBag=true;
            }
        }
        if (missing.any() || (!inBag && h->get_number_in_backpack(true)>=HERO_BACKPACK_CAPACITY))
            continue;
        for (j=7;j<kNumArtifactTypes;++j)
            if (recipe.m_components[j]) h->remove_artifact(TArtifact(j));
        h->add_to_backpack(type_artifact(recipe.m_artifactId),-1);
    }
}

static void outfit(hero* h,int phase,int refill)
{
    if (phase!=2) assemble(h);
    // Free space before bidding for a multi-slot combination. A full
    // backpack is handled in place by swapping one legal slot at a time.
    for (int slot=0;slot<kNumArtifactSlots;++slot) {
        if (slot>=eArtifactSlotWarMachine1 && slot<=eArtifactSlotSpellbook) continue;
        type_artifact item=gear(h,slot);
        AIItemResult offer=value(h,item,phase,refill);
        if (offer.trade && h->add_to_backpack(item,-1)) take(h,slot);
    }
    for (int pass=0;pass<2;++pass) {
        for (int i=h->get_last_backpack_index();i>=0;--i) {
            type_artifact item=h->get_backpack(i);
            AIItemResult v=value(h,item,phase,refill);
            if (!v.trade || (v.priority!=0)!=(pass==0)) continue;
            int dest=slotFor(h,item,v,phase,refill);
            if (dest>=0) equip(h,i,dest);
        }
    }
    if (phase==2 || h->playerOwner!=giCurPlayer) return;
    for (int i=h->get_last_backpack_index();i>=0;--i) {
        type_artifact item=h->get_backpack(i);
        AIItemResult v=value(h,item,phase,refill);
        if (v.trade && v.sale && (!v.keep || copies(h,item,0,kNumArtifactSlots+i)))
            sell(h,kNumArtifactSlots+i,v.sale);
    }
}

} // namespace Era
