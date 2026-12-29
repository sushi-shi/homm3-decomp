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

// Native orders act on current game objects. The shared planner supplies
// the same decisions to the dawn, battle and meeting paths.
enum { BAG=kNumArtifactSlots, ALL_SLOTS=kNumArtifactSlots+HERO_BACKPACK_CAPACITY, ROSTER=20 };

static bool plan(int owner,AIActivityNames activity,AIPlanResult& r,
                 int rank=0,const town* city=NULL,int crossings=0)
{
    if (!handles(onAIPlan) || unsigned(owner)>=kNumPlayers || gpGame->IsHuman(owner) ||
        gpGame->playerDead[owner])
        return false;
    AIPlan e={owner,generatedMap(),activity,gpGame->get_current_turn(),rank};
    if (city) {
        e.danger=city->threatening_heroes!=0;
        e.lastThreat=max(0,read(AIUnsafe,city->id));
    }
    e.crossings=crossings;
    return emit(e,r);
}

// Use the same values for active heroes and prospective recruits.
void heroCandidate(TurnCandidate& out,int id)
{
    hero* h=gpGame->GetHero(THeroID(id));
    const THeroSpecificAbility& a=akHeroSpecificAbilities[id];
    out.id=id;
    out.level=h->Level;
    out.ability=a.m_type;
    out.subject=a.m_subject;
    Undressed bare(h);
    for (int i=0;i<4;++i)
        out.primary[i]=h->GetStoredPrimarySkill(i);
}

// i^huAI_currentHero_N^ and its worth, best first, counted from 1. The list
// is built once in the morning. Recheck ownership when reading it after a
// battle, an exchange of heroes or a load.
struct Roster {
    int color, count, id[ROSTER+1], value[ROSTER+1];

    explicit Roster(int owner=-1) : color(-1), count(0)
    {
        const int stored=read(AIRoster,1);
        if (stored>=1 && stored<=kNumPlayers) color=stored-1;
        const int size=min(int(ROSTER),read(AIRoster,0));
        for (int i=1;i<=size;++i) {
            const int who=read(AIRoster,i*2+1);
            if (unsigned(who)>=kNumHeroes) continue;
            const int current=gpGame->GetHero(THeroID(who))->playerOwner;
            // Older saves have no recorded color. The first hero still
            // in play identifies the roster on those maps.
            if (color<0 && current>=0) color=current;
            if (owner>=0 && (owner!=color || current!=owner)) continue;
            id[++count]=who;
            value[count]=read(AIRoster,i*2+2);
        }
    }

    // Keep the original one-based layout, including the gap at index 2.
    int saved(int index) const
    {
        if (index==0) return count;
        if (index==1) return count ? 1+color : 0;
        const int position=(index-1)/2;
        if (position>count) return 0;
        return index%2 ? id[position] : value[position];
    }

    int rowChange() const
    {
        int delta=0;
        for (int i=0;i<=ROSTER*2+2;++i)
            if (i!=2) delta+=int(saved(i)!=0)-int(read(AIRoster,i)!=0);
        return delta;
    }

    void save() const
    {
        for (int i=0;i<=ROSTER*2+2;++i)
            if (i!=2) store(AIRoster,i,saved(i));
    }

    hero* at(int i) const { return i>=1 && i<=count ? gpGame->GetHero(THeroID(id[i])) : NULL; }

    // huAI_InsertCurrentHero
    void insert(int who,int points,int index)
    {
        if (count>=ROSTER) return;
        for (int i=count;i>=index;--i) {
            id[i+1]=id[i];
            value[i+1]=value[i];
        }
        id[index]=who;
        value[index]=points;
        ++count;
    }

    // huAI_RemoveCurrentHero
    void remove(int index)
    {
        for (int i=index+1;i<=count;++i) {
            id[i-1]=id[i];
            value[i-1]=value[i];
        }
        --count;
    }

    int position(int who) const
    {
        for (int i=1;i<=count;++i)
            if (id[i]==who) return i;
        return 0;
    }
};

// Only a complete permutation of the current view, or an explicit
// empty list, can replace the active computer player's ranking.
void saveHeroRanking(const Listener& listener,const MemoryActor& actor,
                     const Turn& e,const TurnResult& r)
{
    const TurnRanking& next=r.ranking;
    if (!next.write || (next.count && next.count!=e.candidates.count)) {
        rejectRequest(listener,"a ranking must order the entire hero list or clear it");
        return;
    }
    bool seen[ROSTER]={false};
    Roster list;
    list.color=e.player;
    list.count=next.count;
    for (int i=0;i<ROSTER;++i) {
        const TurnRank& rank=next.heroes[i];
        if (i>=next.count) {
            if (rank.slot || rank.value) {
                rejectRequest(listener,"unused ranking entries must stay empty");
                return;
            }
            continue;
        }
        if (unsigned(rank.slot)>=unsigned(e.candidates.count) || seen[rank.slot]) {
            rejectRequest(listener,"each ranked hero must occur exactly once");
            return;
        }
        seen[rank.slot]=true;
        const int id=e.candidates.heroes[rank.slot].id;
        if (!MemoryActor::forHero(id,e.player).current()) {
            rejectRequest(listener,"the ranked hero no longer belongs to this player");
            return;
        }
        list.id[i+1]=id;
        list.value[i+1]=rank.value;
    }
    PendingMemory pending;
    if (prepareMemory(listener,actor,e.memory,r.memory,pending,list.rowChange()))
        list.save();
}

// ---------------------------------------------------------------- artifacts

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

// huAI_RemoveArtiFromhero for one item: the backpack first.
static bool takeOne(hero* h,const type_artifact& item)
{
    if (takeFromBag(h,item)) return true;
    for (int i=0;i<BAG;i=nextSlot(i)) {
        type_artifact entry=itemAt(h,i);
        if (entry.type==item.type && entry.spell==item.spell) {
            h->remove_artifact(TArtifactSlot(i));
            return true;
        }
    }
    return false;
}

// huAI_UnequipArt
static bool unequip(hero* h,int slot,const type_artifact& item)
{
    if (item.type==eArtifactNone) return true;
    if (!stow(h,item)) return false;
    h->remove_artifact(TArtifactSlot(slot));
    return true;
}

// huAI_SendArti
static bool sendItem(hero* from,hero* to,const type_artifact& item)
{
    if (from==to || from->playerOwner!=to->playerOwner || !copies(from,item,false)) return false;
    if (!to->GiveArtifact(item,true,true)) return false;
    return takeOne(from,item);
}

// Use the game's Intelligence calculation for both equipment and refill.
static int fullMana(const hero* h)
{
    return max(0,min(int(SHRT_MAX),h->GetMaxMana()));
}

struct Outfit {
    int refill;
    bool night, battle;

    explicit Outfit(int mana): refill(mana), night(read(AIOutfit,0)!=0), battle(read(AIOutfit,1)!=0) {}

    void describe(const hero* h,AIItem& e,const type_artifact* item) const
    {
        e.hero=h->id;
        e.town=h->hero_class/2;
        e.day=gpGame->get_current_turn();
        e.weekday=gpGame->day;
        e.night=night;
        e.battle=battle;
        e.id=e.mod=e.combination=e.piece=-1;
        if (item) {
            const TArtifactTraits& t=akArtifactTraits[item->type];
            e.id=item->type;
            e.mod=item->spell;
            e.cost=t.m_cost;
            e.combination=t.m_comboType;
            e.piece=t.m_targetCombo;
            e.equipped=copies(h,*item,true);
            e.knows=item->type==eArtifactSpellScroll && unsigned(item->spell)<kNumSpells &&
                    h->is_in_spellbook(item->spell);
        }
        int i;
        for (i=0;i<kNumSecSkills;++i) e.skills[i]=min(3,int(h->SSLevel[i]));
        for (i=0;i<kNumArtifactSlots;++i) e.worn[i]=h->get_artifact(TArtifactSlot(i)).type;
        e.mana=h->mana;
        e.maximum=fullMana(h);
        e.armageddon=h->SpellIsAvailable(eSpellFirestorm);
        e.refill=refill;
        for (i=0;i<7;++i) {
            int id=h->heroArmy.armies[i];
            if (unitAvailable(id) && akCreatureTypeTraits[id].attributes&creatureDragon)
                e.dragons=1;
        }
    }

    AIItemResult value(const hero* h,const type_artifact& item) const
    {
        AIItemResult r={-1};
        if (unsigned(item.type)>=kNumArtifactTypes) return r;
        AIItem e={0};
        describe(h,e,&item);
        e.stage=ItemStageAppraise;
        emit(e,r);
        return r;
    }
};

// huAI_isSlotLocked. Rings and miscellaneous slots share one count, which
// covers the free slots from the last one down.
static bool lockedSlot(const hero* h,int slot)
{
    int group=slot;
    if (slot>=eArtifactSlotMisc1) {
        if (slot!=eArtifactSlotMisc5 && slot>=eArtifactSlotWarMachine1) return false;
        group=8;
    } else if (slot==eArtifactSlotRightRing || slot==eArtifactSlotLeftRing)
        group=6;
    else if (slot==eArtifactSlotFeet)
        group=7;
    int locks=reservedSlots(h,group);
    if (!locks) return false;
    if (group!=8 && group!=6) return true;
    if (itemAt(h,slot).type!=eArtifactNone) return false;
    int last=group==8 ? eArtifactSlotMisc5 : eArtifactSlotLeftRing;
    int first=group==8 ? eArtifactSlotMisc1 : eArtifactSlotRightRing;
    for (int i=last;i>=first;--i) {
        if (i==eArtifactSlotSpellbook) i=eArtifactSlotMisc4;
        if (locks<=0) return false;
        if (itemAt(h,i).type==eArtifactNone) {
            if (i==slot) break;
            --locks;
        }
    }
    return true;
}

// huAI_IsArtiBetter_DetermineSlot: the only slot, or the ring or
// miscellaneous slot with the least valuable item. A free one is worth -1.
static int candidateSlot(const hero* h,const type_artifact& item,const Outfit& outfit)
{
    int best=-1, lowest=0;
    for (int i=0;i<BAG;i=nextSlot(i)) {
        if (!artifactAllowedInSlot(item.type,TArtifactSlot(i)) || lockedSlot(h,i)) continue;
        if (i!=eArtifactSlotRightRing && i!=eArtifactSlotLeftRing && i<eArtifactSlotMisc1) return i;
        int points=outfit.value(h,itemAt(h,i)).worth;
        if (best<0 || points<lowest) {
            best=i;
            lowest=points;
        }
    }
    return best;
}

struct Offer {
    bool better, swap;
    int slot;
    type_artifact worn;
};

// huAI_IsArtiBetterThanEquipped
static Offer compare(const hero* h,const type_artifact& item,const Outfit& outfit)
{
    Offer r;
    r.better=r.swap=false;
    r.slot=candidateSlot(h,item,outfit);
    if (r.slot<0) {
        // Kept in the backpack: banners, and resource items in Backpack Artifacts.
        r.swap=true;
        return r;
    }
    r.worn=itemAt(h,r.slot);
    const AIItemResult own=outfit.value(h,item);
    r.swap=own.swap;
    if (own.worth>0 && copies(h,item,true)==0 &&
        (r.worn.type==eArtifactNone || own.worth>outfit.value(h,r.worn).worth))
        r.better=true;
    return r;
}

// Offer surplus gear and set pieces to the strongest heroes first.
static void distribute(const Roster& list,hero* donor,const Outfit& outfit)
{
    for (int i=1;i<=list.count;++i) {
        hero* to=list.at(i);
        if (to==donor) break;
        if (to->get_number_in_backpack(true)>=HERO_BACKPACK_CAPACITY) continue;
        int bag=donor->get_number_in_backpack(true), seen=0;
        for (int j=0;j<ALL_SLOTS;j=nextSlot(j)) {
            if (j>=BAG && seen>=bag) break;
            type_artifact item=itemAt(donor,j);
            if (j>=BAG && item.type!=eArtifactNone) ++seen;
            if (item.type<7 && item.type!=eArtifactSpellScroll) continue;
            const AIItemResult use=outfit.value(to,item);
            if (j<BAG && !use.collect && outfit.value(donor,item).worth>use.worth) continue;
            Offer offer=compare(to,item,outfit);
            if (offer.better) {
                if (!unequip(to,offer.slot,offer.worn)) continue;
            } else {
                if (copies(to,item,false)) continue;
                if (!use.collect && !offer.swap) continue;
            }
            sendItem(donor,to,item);
            if (to->get_number_in_backpack(true)>=HERO_BACKPACK_CAPACITY) break;
        }
    }
}

// huAI_AssembleCombos
static void assemble(hero* h,const Outfit& outfit)
{
    if (!g_combinationArtifacts) return;
    std::bitset<kNumArtifactTypes> found;
    int bag=h->get_number_in_backpack(true), seen=0;
    for (int i=0;i<ALL_SLOTS;++i) {
        if (i>=BAG && seen>=bag) break;
        type_artifact item=itemAt(h,i);
        if (unsigned(item.type)>=kNumArtifactTypes) continue;
        if (i>=BAG) ++seen;
        int recipe=akArtifactTraits[item.type].m_targetCombo;
        if (recipe<0 || !outfit.value(h,item).collect || found[item.type]) continue;
        found[item.type]=true;
        bool complete=true;
        int j;
        for (j=7;j<kNumArtifactTypes;++j)
            if (akArtifactTraits[j].m_targetCombo==recipe && !found[j]) complete=false;
        if (!complete) continue;
        for (j=7;j<kNumArtifactTypes;++j)
            if (akArtifactTraits[j].m_targetCombo==recipe) takeOne(h,type_artifact(TArtifact(j)));
        for (j=7;j<kNumArtifactTypes;++j)
            if (akArtifactTraits[j].m_comboType==recipe) h->GiveArtifact(type_artifact(TArtifact(j)),true,true);
    }
}

// huAI_TryEquipFinishedCombo
static bool wearSet(hero* h,TArtifact which,bool undress,const Outfit& outfit)
{
    type_artifact item(which);
    if (!copies(h,item,false)) return false;
    if (copies(h,item,true)) return true;
    int i;
    if (undress) {
        int worn=0;
        for (i=0;i<BAG;i=nextSlot(i))
            if (itemAt(h,i).type!=eArtifactNone) ++worn;
        if (HERO_BACKPACK_CAPACITY-h->get_number_in_backpack(true)<worn) return false;
        for (i=0;i<BAG;i=nextSlot(i))
            if (!unequip(h,i,itemAt(h,i))) return false;
    }
    int slot=candidateSlot(h,item,outfit);
    if (slot<0 || !takeFromBag(h,item)) return false;
    if (h->equip_artifact(item,TArtifactSlot(slot))) return true;
    stow(h,item);
    return false;
}

// huAI_SwapArt
static void swapItem(hero* h,const Offer& offer,const type_artifact& item)
{
    TArtifactSlot slot=TArtifactSlot(offer.slot);
    bool worn=offer.worn.type!=eArtifactNone;
    // The incoming item frees room for the old one even in a full bag.
    if (!takeFromBag(h,item)) return;
    if (worn) h->remove_artifact(slot);
    if (h->equip_artifact(item,slot)) {
        if (worn) stow(h,offer.worn);
    } else {
        if (worn) h->equip_artifact(offer.worn,slot);
        stow(h,item);
    }
}

// huAI_RecalcEquipment
static void dress(const Roster& list,hero* h,const Outfit& outfit)
{
    // A successful set may change mana capacity and lock more slots.
    // Query the next choice against the actual result of each attempt.
    bool undress=true;
    AIItem order={0};
    order.stage=ItemStageDress;
    for (order.step=0;order.step<16;++order.step) {
        outfit.describe(h,order,NULL);
        AIItemResult choice={0};
        choice.wear=-1;
        if (!emit(order,choice)) break;
        if (choice.wear>=7 && choice.wear<kNumArtifactTypes &&
            wearSet(h,TArtifact(choice.wear),undress,outfit)) {
            order.success[order.step]=true;
            undress=false;
        }
        if (choice.finish) break;
    }

    int occurrences[kNumArtifactTypes]={0};
    int seen=0, bag=h->get_number_in_backpack(true);
    for (int i=BAG;i<ALL_SLOTS && seen<bag;++i) {
        type_artifact item=itemAt(h,i);
        if (item.type!=eArtifactNone) ++seen;
        if ((item.type<7 && item.type!=eArtifactSpellScroll) || item.type>=kNumArtifactTypes) continue;
        ++occurrences[item.type];
        if (akArtifactTraits[item.type].m_comboType>=0) continue;
        Offer offer=compare(h,item,outfit);
        if (offer.better) {
            swapItem(h,offer,item);
            continue;
        }
        if (h->playerOwner!=giCurPlayer || !gpCurPlayer) continue;
        AIItem e={0};
        outfit.describe(h,e,&item);
        e.stage=ItemStageSurplus;
        e.seen=occurrences[item.type];
        e.copies=copies(h,item,false);
        e.rank=list.position(h->id);
        e.allies=list.count;
        e.useful=outfit.value(h,item).collect || offer.swap;
        AIItemResult r={0};
        if (!emit(e,r)) continue;
        if (r.recipient) {
            hero* to=list.at(r.recipient);
            if (!to || to==h || to->playerOwner!=h->playerOwner) continue;
            offer=compare(to,item,outfit);
            if (offer.better && !unequip(to,offer.slot,offer.worn)) continue;
            if (offer.better || offer.swap) {
                sendItem(h,to,item);
                continue;
            }
        }
        if (r.sale>0 && gpCurPlayer->resources[GOLD]<=INT_MAX-r.sale && takeOne(h,item))
            gpCurPlayer->resources[GOLD]+=r.sale;
    }
}

// --------------------------------------------------------------- tavern walk

// A retreat can leave old coordinates on an unowned offer. The actual
// placement flag and allocation record decide whether it is still free.
static hero* standby(int player,int slot)
{
    const playerData& p=gpGame->player[player];
    const int id=p.recruits[slot];
    if (unsigned(id)>=kNumHeroes || p.recruits[1-slot]==id ||
        gpGame->heroAllocInfo[id]==hero::HERO_AVAILABILITY_PRISON)
        return NULL;
    hero* h=gpGame->GetHero(THeroID(id));
    return h->id==id && h->playerOwner==NO_PLAYER && !h->is_on_map() &&
           p.FindHero(h->id)<0 ? h : NULL;
}

static bool validDraft(const TavernOrder& e,const TavernOrderResult& r)
{
    const bool gate=e.stage==TavernStageGate;
    const bool offers=e.stage==TavernStageOffers;
    if ((r.visit && (!gate || e.owner!=e.player || e.visitor>=0 || !e.tavern)) ||
        (r.stop && (!offers || r.hire || r.release)) ||
        ((r.hire || r.release) && (!offers || e.town<0)) ||
        ((r.slot || r.insert || r.value || r.price>=0) && !r.hire) ||
        (r.preference && !r.visit) ||
        ((r.drop || r.distribute) && !r.release) ||
        (r.hire && (r.insert>e.count || e.offers[r.slot].id<0)) ||
        (r.release && r.drop>=e.count))
        return false;
    for (int cell=0;cell<16;++cell)
        if (r.memory[cell].write && !r.hire)
            return false;
    for (int i=0;i<2;++i)
        if (r.strip[i] && (e.stage!=TavernStageSpares || e.offers[i].id<0))
            return false;
    return true;
}

static bool tavernRequest(const Listener& listener,const TavernOrder& e,TavernOrderResult& r)
{
    r.price=-1; // Use the ordinary hire operation unless the offer specifies a price.
    if (!emitOne(listener,e,r) || !activeListener(listener))
        return false;
    if (validDraft(e,r))
        return true;
    rejectRequest(listener,"invalid tavern choice or roster position");
    return false;
}

static void describeGate(TavernOrder& e,int id)
{
    const town& city=gpGame->townPool[id];
    e.town=id;
    e.owner=city.playerOwner;
    e.visitor=city.occupyingHero;
    e.tavern=city.HasBuilding(TAVERN_ID,false);
    e.danger=city.threatening_heroes!=0;
    e.dwellings=0;
    for (int tier=0;tier<7;++tier) {
        if (city.HasBuilding(DWELLING_0_ID+tier,true)) ++e.dwellings;
        if (city.HasBuilding(DWELLING_0_UPG_ID+tier,true)) ++e.dwellings;
    }
}

// Offers are shared by all eligible towns. Equal preferences retain
// the first gate in town order.
static bool chooseGate(const Listener& listener,TavernOrder& e)
{
    e.stage=TavernStageGate;
    int best=-1, choice=-1;
    for (int id=0;id<gpGame->townPool.size();++id) {
        town& city=gpGame->townPool[id];
        if (city.playerOwner!=e.player || city.occupyingHero>=0) continue;
        const type_point p=city.get_location();
        const NewmapCell* cell=gpGame->get_cell(p);
        if (cell->type!=TOWN || !cell->is_trigger || gpGame->GetTownId(p.x,p.y,p.z)!=id)
            continue;
        describeGate(e,id);
        TavernOrderResult r={0};
        if (!tavernRequest(listener,e,r)) return false;
        if (!r.visit) continue;
        if (r.preference>best) {
            best=r.preference;
            choice=id;
        }
    }
    if (choice>=0) describeGate(e,choice);
    return choice>=0;
}

static bool describeOffers(TavernOrder& e,const Roster& list)
{
    const playerData& p=gpGame->player[e.player];
    if (unsigned(p.numHeroes)>playerData::HERO_SLOT_COUNT) return false;
    e.stage=TavernStageOffers;
    e.mobile=p.numHeroes;
    e.capacity=playerData::HERO_SLOT_COUNT;
    e.limit=maxHeroes();
    e.count=list.count;
    int i;
    for (i=0;i<e.count;++i) {
        RankedHero& rank=e.ranked[i];
        rank.id=list.id[i+1];
        rank.value=list.value[i+1];
        const hero* h=gpGame->GetHero(THeroID(rank.id));
        rank.mobile=p.FindHero(h->id)>=0 && h->is_on_map() && h->m_mapIdentifier<=0 &&
                    !(h->flags&hero::HERO_FLAG_IN_BOAT);
    }
    for (i=0;i<2;++i) {
        const hero* h=standby(e.player,i);
        e.offers[i].id=h ? h->id : -1;
        if (h) heroCandidate(e.offers[i],h->id);
    }
    return true;
}

// Retain the equipment of retired heroes, including scroll spells. Test
// the entire transfer on a copy before touching the offered hero. A war
// machine cannot enter a pack, and a standard must stay with its troop.
static bool retainEquipment(hero& from,hero& to)
{
    TroopSlot stacks[7];
    if (!snapshotArmy(stacks,from)) return false;
    int slot;
    for (slot=0;slot<7;++slot)
        if (stacks[slot].banners) return false;
    hero preview=to;
    for (slot=0;slot<ALL_SLOTS;++slot) {
        const type_artifact item=itemAt(&from,slot);
        if (item.type==eArtifactNone || item.type==eArtifactSpellbook || item.type==eArtifactCatapult)
            continue;
        if (!stow(&preview,item)) return false;
    }
    for (slot=ALL_SLOTS-1;slot>=0;--slot) {
        const type_artifact item=itemAt(&from,slot);
        if (item.type==eArtifactNone || item.type==eArtifactSpellbook || item.type==eArtifactCatapult)
            continue;
        stow(&to,item);
        if (slot>=BAG) from.clearBackpackSlot(slot-BAG);
        else from.remove_artifact(TArtifactSlot(slot));
    }
    return true;
}

// Check every condition of HE:P and HE:O, including the slot in which
// the game will put the hero. An invalid offer never consumes equipment.
static bool canDraft(const TavernOrder& e,const TavernOrderResult& r)
{
    const playerData& p=gpGame->player[e.player];
    if (!r.hire || unsigned(e.town)>=gpGame->townPool.size() || p.numHeroes!=e.mobile ||
        (e.count==ROSTER && !r.release) || (r.release && (gbRetreatWin || gbSurrenderWin)))
        return false;
    town* home=gpGame->GetTown(e.town);
    const type_point spot=home->get_location();
    const NewmapCell* cell=gpGame->get_cell(spot);
    if (home->playerOwner!=e.player || home->occupyingHero>=0 || !home->HasBuilding(TAVERN_ID,false) ||
        cell->type!=TOWN || !cell->is_trigger || gpGame->GetTownId(spot.x,spot.y,spot.z)!=e.town)
        return false;
    for (int i=0;i<2;++i) {
        const hero* h=standby(e.player,i);
        if ((h ? h->id : -1)!=e.offers[i].id || (!h && p.recruits[i]!=eHeroNone))
            return false;
    }
    if (r.release) {
        const RankedHero& rank=e.ranked[r.drop];
        const hero* old=gpGame->GetHero(THeroID(rank.id));
        if (old->id!=rank.id || old->playerOwner!=e.player || !rank.mobile ||
            p.FindHero(old->id)<0 || old->m_mapIdentifier>0 || old->flags&hero::HERO_FLAG_IN_BOAT)
            return false;
    }
    return p.numHeroes<min(e.limit,e.capacity) || (r.release && e.ranked[r.drop].mobile);
}

void TurnOrder::tavern(const Turn& turn,const TurnResult&)
{
    Listener handler;
    if (m_phase!=TurnPhaseBegin || !turn.players[m_player].alive || turn.players[m_player].human ||
        !handlerFor(onTavernOrder,handler)) {
        rejectRequest(m_listener,"a tavern walk requires a computer's opening turn and its own handler");
        return;
    }
    TavernOrder e={0};
    e.player=m_player;
    e.generated=turn.generated;
    e.difficulty=turn.difficulty;
    e.cost=gHeroGoldCost;
    e.gold=gpGame->player[m_player].resources[GOLD];
    e.day=turn.day;
    memcpy(e.memory,turn.memory,sizeof(e.memory));
    e.offers[0].id=e.offers[1].id=-1;
    if (!chooseGate(handler,e) || !current())
        return;
    Roster list(m_player);
    list.color=m_player;
    TavernOrderResult r={0};
    if (!describeOffers(e,list) || !tavernRequest(handler,e,r) || !current() || !r.hire || !canDraft(e,r))
        return;
    const int price=r.price<0 ? gHeroGoldCost : r.price;
    if (price<0 || (price && gpGame->player[m_player].resources[GOLD]<price))
        return;
    hero* last=r.release ? list.at(r.drop+1) : NULL;
    hero* recruit=standby(m_player,r.slot);
    if (!recruit || (r.release && !last)) return;
    if (last) list.remove(r.drop+1);
    list.insert(recruit->id,r.value,r.insert+1-int(last && r.drop<r.insert));
    PendingMemory pending;
    if (!prepareMemory(m_listener,m_actor,turn.memory,r.memory,pending,list.rowChange()) ||
        (last && !retainEquipment(*last,*recruit))) return;
    commitMemory(pending);
    if (last) last->Deallocate(true,false);
    town* home=gpGame->GetTown(e.town);
    if (r.price>=0) {
        gpGame->player[m_player].resources[GOLD]-=price;
        home->PlaceInMap(recruit->id,m_player,true);
        home->GiveSpells(NULL);
        gpGame->replace_recruit(m_player,r.slot);
    } else {
        home->hire(recruit,m_player);
    }
    list.save();
}

// ------------------------------------------------------------------- skills

// Ranks are one-based. Zero means this hero has no position today.
void describeRival(const hero& h,HeroLevel& e)
{
    if (!e.started || e.human || !e.owned || gpGame->playerDead[e.owner])
        return;
    LevelRival& rival=e.rival;
    rival.active=true;
    rival.tyrant=read(TyrantPlayer,0)==e.owner+1;
    challenge(rival.options);
    if (e.phase!=HeroLevelPhaseLearned)
        return;
    rival.rank=Roster(e.owner).position(e.hero);
    const THeroSpecificAbility& a=akHeroSpecificAbilities[h.id];
    rival.ability=a.m_type;
    rival.subject=a.m_subject;
    if (a.m_type==eHeroAbilitySpell && unsigned(a.m_subject)<kNumSpells)
        rival.schools=akSpellTraits[a.m_subject].m_school;
}


// Count consecutive crossings of one pair of endpoints by this hero
// today. A cheap step through an unrelated monolith is never a loop.
void aiPassage(hero* h,const type_point& entrance)
{
    const int first=4*h->id;
    const int day=gpGame->get_current_turn();
    const int from=tile(entrance), to=tile(h->get_location());
    const int a=min(from,to), b=max(from,to);
    const bool repeat=read(AILith,first)==day && read(AILith,first+1)==a && read(AILith,first+2)==b;
    const int visits=repeat ? min(INT_MAX-1,max(0,read(AILith,first+3)))+1 : 1;
    store(AILith,first,day);
    store(AILith,first+1,a);
    store(AILith,first+2,b);
    store(AILith,first+3,visits);
    AIPlanResult cfg={0};
    if (plan(h->playerOwner,AIActivityPassage,cfg,0,NULL,visits) && cfg.halt)
        h->currMobility=0;
}

// ------------------------------------------------------------------- troops

static int upgrade(int unit)
{
    if (!unitAvailable(unit)) return -1;
    int target=gpGame->get_upgraded_creature_type(TCreatureType(unit));
    return target!=unit && unitAvailable(target) ? target : -1;
}

// huAI_SendTroops_CanPayForUpgrade. Check the complete price before
// paying the difference in each resource, including an exact balance.
static bool priceTroops(const playerData& p,int original,int target,int quantity,i32* cost)
{
    for (int i=0;i<NUM_RESOURCES;++i) {
        const __int64 difference=__int64(akCreatureTypeTraits[target].cost[i])-akCreatureTypeTraits[original].cost[i];
        const __int64 price=difference>0 ? difference*quantity : 0;
        if (price>0 && price>p.resources[i]) return false;
        cost[i]=i32(price);
    }
    return true;
}

static bool moveTroops(armyGroup& src,int slot,int count,armyGroup& target,int to,int type)
{
    const int size=target.numTroops[to]+count;
    if (!splitRanks(src,slot,target,to,size,type))
        return false;
    src.numTroops[slot]-=count;
    if (!src.numTroops[slot]) src.armies[slot]=eCreatureNone;
    target.armies[to]=TCreatureType(type);
    target.numTroops[to]=size;
    return true;
}

// huAI_SendTroops_Internal. Look up both upgrade paths rather than
// assuming the basic creature is adjacent in the creature table.
static bool joinTroops(armyGroup& src,int slot,int count,hero* dest,int upgrades)
{
    armyGroup& target=dest->heroArmy;
    const int unit=src.armies[slot], next=upgrade(unit);
    // An exact stack costs nothing, even when an upgraded stack is earlier.
    for (int pass=0;pass<2;++pass)
    for (int i=0;i<7;++i) {
        const int other=target.armies[i], size=target.numTroops[i];
        if ((other!=unit)!=bool(pass)) continue;
        if (!unitAvailable(other) || size<=0 || size>INT_MAX-count) continue;
        AILink e={unit,next,upgrade(other)==unit ? other : -1,other,upgrades};
        AILinkResult r={0};
        if (!emit(e,r) || !r.join) continue;
        playerData& player=gpGame->player[dest->playerOwner];
        i32 cost[NUM_RESOURCES]={0};
        if (other!=unit) {
            if (r.improve ? other!=e.base : other!=next) continue;
            if (r.pay && !priceTroops(player,r.improve ? other : unit,r.improve ? unit : other,
                                      r.improve ? size : count,cost))
                continue;
        }
        if (!moveTroops(src,slot,count,target,i,r.improve ? unit : other))
            continue;
        for (int j=0;j<NUM_RESOURCES;++j)
            player.resources[j]-=cost[j];
        return true;
    }
    return false;
}

static bool hasTroops(const armyGroup& army)
{
    for (int i=0;i<7;++i)
        if (army.armies[i]!=eCreatureNone && army.numTroops[i]>0) return true;
    return false;
}

// A donor retains a low-tier reserve and never loses its last soldier.
// Only a matching troop or its promotion can leave during an exchange.
static void sendTroops(armyGroup& src,hero* dest,const AIPlanResult& cfg)
{
    if (&src==&dest->heroArmy) return;
    int groups=0, i;
    for (i=0;i<7;++i)
        if (unitAvailable(src.armies[i]) && src.numTroops[i]>0) ++groups;
    for (i=0;i<7;++i) {
        const TCreatureType unit=src.armies[i];
        if (!unitAvailable(unit) || src.numTroops[i]<=0) continue;
        const int leave=groups==1 || akCreatureTypeTraits[unit].level<=cfg.reserve ? 1 : 0;
        const int count=src.numTroops[i]-leave;
        if (count>0 && joinTroops(src,i,count,dest,cfg.upgrades) && !leave) --groups;
    }
}

void aiMeeting(hero* first,hero* second)
{
    AIPlanResult cfg={0};
    if (!first || !second || first==second || first->playerOwner!=second->playerOwner ||
        !plan(first->playerOwner,AIActivityMeeting,cfg) || !cfg.troops) return;
    Roster list(first->playerOwner);
    for (int i=1;i<=list.count;++i) {
        hero* best=list.at(i);
        if (best==first || best==second) {
            sendTroops((best==first ? second : first)->heroArmy,best,cfg);
            return;
        }
    }
}

void aiVisit(hero* h,town* t)
{
    AIPlanResult cfg={0};
    if (!h || !t || h->playerOwner!=t->playerOwner || !handles(onAIPlan)) return;
    const int rank=Roster(h->playerOwner).position(h->id);
    if (!plan(h->playerOwner,AIActivityTown,cfg,rank,t) || !cfg.troops) return;
    if (t->threatening_heroes)
        store(AIUnsafe,t->id,gpGame->get_current_turn());
    else if (cfg.clearThreat)
        store(AIUnsafe,t->id,0);
    if (cfg.open) sendTroops(t->ownTroops(),h,cfg);
}

// ------------------------------------------------------------------ battles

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

static int slotOf(const armyGroup& army,int unit,int other)
{
    for (int i=0;i<7;++i)
        if (army.armies[i]==unit || (other>=0 && army.armies[i]==other)) return i;
    return -1;
}

// Commit both halves of a troop conversion together. A partial payment
// cannot evict an unrelated stack to make room.
static void exchangeStack(hero* h,const AISacrifice& e,const AISacrificeResult& r)
{
    armyGroup& army=h->heroArmy;
    const int source=r.slot;
    if (unsigned(source)>=7 || r.gain<=0 || r.count<=0 ||
        !ordinaryUnit(r.product) || e.health[r.product]<=0) return;
    const AITroop& victim=e.army[source];
    if (victim.unit!=army.armies[source] || victim.count!=army.numTroops[source] ||
        victim.count<r.count || __int64(victim.hp)*r.count<__int64(e.health[r.product])*r.gain)
        return;
    int slot=slotOf(army,r.product,upgrade(r.product));
    if (slot==source || (slot>=0 && army.numTroops[slot]>INT_MAX-r.gain)) return;
    if (slot<0) slot=slotOf(army,eCreatureNone,eCreatureNone);
    if (r.count==victim.count) {
        if (!releaseBanners(h,source)) return;
        removeStack(army,source);
        if (slot<0) slot=source;
    } else {
        if (slot<0) return;
        army.numTroops[source]-=r.count;
    }
    if (army.armies[slot]==eCreatureNone)
        setStack(army,slot,TCreatureType(r.product),r.gain);
    else
        army.numTroops[slot]+=r.gain;
}

static void recoveryStack(RecoveryStack& dst,const armyGroup& group,int slot)
{
    const int unit=group.armies[slot];
    dst.unit=dst.tier=-1;
    // A surviving transformation still occupies its slot when its
    // extra creature table has no entry in the active profile.
    if (unsigned(unit)<kNumCreatureAndSiegeWeaponTypes && group.numTroops[slot]>0) {
        dst.unit=unit;
        dst.count=group.numTroops[slot];
        if (unitAvailable(unit))
            dst.tier=akCreatureTypeTraits[unit].level;
    }
}

static bool validRecovery(const ArmyRecovery& e,const ArmyRecoveryResult& r,const armyGroup& army)
{
    const bool early=e.phase==RecoveryPhaseRecover;
    if (r.returnMana && (!early || !e.attacker || e.beforeMana<0))
        return false;
    for (int i=0;i<7;++i) {
        if (!r.restore[i])
            continue;
        const RecoveryStack& old=e.original[i];
        const RecoveryStack& now=e.survivors[i];
        if (!unitAvailable(old.unit) || r.restore[i]>old.count-now.count)
            return false;
        // Behavior.erm 110-118 permits empty slots and the temporary
        // Werewolf form. A summon or other replacement keeps its slot.
        if (now.unit!=old.unit && (!early || (now.unit>=0 && now.unit!=eCreatureWerewolf)))
            return false;
        if (now.unit>=0) {
            if (army.armies[i]!=now.unit || army.numTroops[i]!=now.count)
                return false;
        } else if (army.armies[i]!=eCreatureNone && army.numTroops[i]>0) {
            return false;
        }
    }
    return true;
}

static void recoverArmy(hero* who,const armyGroup& before,bool attacker,int mana,RecoveryPhaseNames phase)
{
    Listener listener;
    if (!firstListener(onArmyRecovery,listener))
        return;
    do {
        ArmyRecovery e={0};
        e.phase=phase;
        e.player=who->playerOwner;
        e.hero=who->id;
        e.attacker=attacker;
        e.beforeMana=max(-1,mana);
        challenge(e.options);
        armyGroup& army=who->heroArmy;
        int i;
        for (i=0;i<7;++i) {
            recoveryStack(e.original[i],before,i);
            recoveryStack(e.survivors[i],army,i);
        }
        ArmyRecoveryResult r={{0}};
        if (!emitOne(listener,e,r))
            continue;
        if (!activeListener(listener) || who->id!=e.hero || who->playerOwner!=e.player)
            return;
        if (!validRecovery(e,r,army)) {
            rejectRequest(listener,"army recovery exceeds the losses in this battle");
            continue;
        }
        if (r.returnMana)
            who->mana=short(mana);
        for (i=0;i<7;++i)
            if (r.restore[i])
                setStack(army,i,e.original[i].unit,e.survivors[i].count+r.restore[i]);
    } while (nextListener(listener));
}

// The normal combat aftermath already raises the dead from the losing
// army. Settle the winner's own losses once, then consider sacrifices.
void ComputerBattle::begin(const hero* left,const armyGroup* attack,const hero* right,const armyGroup* defense)
{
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

void ComputerBattle::recover(hero* h,int side) const
{
    if (!noted || !h || unsigned(side)>=2 || h->id!=id[side] || h->playerOwner!=owner[side] ||
        unsigned(owner[side])>=kNumPlayers || gpGame->playerDead[owner[side]] || gpGame->IsHuman(owner[side]))
        return;
    recoverArmy(h,army[side],side==0,side ? -1 : mana,RecoveryPhaseRecover);
    if (handles(onAISacrifice)) {
        const THeroSpecificAbility& a=akHeroSpecificAbilities[h->id];
        AISacrifice e={a.m_type==eHeroAbilityCreature || a.m_type==eHeroAbilityCreatureUniversal ? a.m_subject : -1};
        e.specialtyUpgrade=upgrade(e.specialty);
        for (int i=0;i<7;++i) describe(e.army[i],h->heroArmy,i);
        for (int unit=0;unit<kNumCreatureAndSiegeWeaponTypes;++unit)
            if (ordinaryUnit(unit)) e.health[unit]=max(0,int(akCreatureTypeTraits[unit].hitPoints));
        AISacrificeResult r={0,-1,0,-1};
        if (emit(e,r)) exchangeStack(h,e,r);
    }
    syncRanks(h->heroArmy);
}

// An attacker who lost leaves the morning's list.
void aiBattleOver(const hero* attacker,bool lost)
{
    if (!handles(onAIPlan)) return;
    store(AIOutfit,1,0);
    if (!lost || !attacker) return;
    Roster list;
    for (int i=1;i<=list.count;++i)
        if (list.id[i]==attacker->id) {
            list.remove(i);
            list.save();
            return;
        }
}

// OnBeforeBattle with a human on the other side
void aiGear(hero* h)
{
    AIPlanResult cfg={0};
    if (!h || !plan(h->playerOwner,AIActivityCombat,cfg) || !cfg.equipment) return;
    store(AIOutfit,1,1);
    dress(Roster(h->playerOwner),h,Outfit(cfg.mana));
}

// -------------------------------------------------------------------- turns

// huAI_HeroInTavern
static bool inTavern(int id)
{
    for (int i=0;i<kNumPlayers;++i) {
        const playerData& p=gpGame->player[i];
        if (!gpGame->playerDead[i] && (p.recruits[0]==id || p.recruits[1]==id)) return true;
    }
    return false;
}

// A boat or garrison has its own occupant. Only a hero standing on
// the adventure map can be replaced at the same entrance.
static bool startingPlace(const hero& h, int owner)
{
    const playerData& p=gpGame->player[owner];
    if (h.playerOwner!=owner || !h.is_on_map() || (h.flags & hero::HERO_FLAG_IN_BOAT) ||
        unsigned(h.hero_class)>=2*kNumTownTypes || unsigned(p.numHeroes)>playerData::HERO_SLOT_COUNT ||
        p.FindHero(h.id)<0)
        return false;
    const NewmapCell* cell=gpGame->get_cell(h.get_location());
    return cell->type==HERO && cell->GetHeroId()==h.id;
}

// Heroes.erm 44 and 50-52 explicitly retired the global hiring ban.
// Preserve the player's allocation mask, prison and current tavern offers.
static bool freeStarter(int id, int owner)
{
    if (unsigned(id)>=kNumHeroes || gpGame->heroAllocInfo[id]!=hero::HERO_AVAILABILITY_FREE ||
        !gpGame->m_heroPoolMap[id][owner] || inTavern(id))
        return false;
    const hero* h=gpGame->GetHero(THeroID(id));
    return h->id==id && h->mapX<0 && !h->is_on_map() && h->playerOwner==NO_PLAYER && hasTroops(h->heroArmy);
}

static void specialty(TurnSpecialty& out,int id)
{
    const THeroSpecificAbility& a=akHeroSpecificAbilities[id];
    out.id=id;
    out.ability=a.m_type;
    out.subject=a.m_subject;
}

bool describeFounders(const hero& h, TurnActor& e)
{
    if (!generatedMap() || h.m_mapIdentifier>0 || !startingPlace(h,e.player))
        return false;
    TurnFounders& f=e.founders;
    f.active=true;
    f.tyrant=read(TyrantPlayer,0)==e.player+1;
    specialty(f.current,h.id);
    // The candidates of the two classes share a single faction pool.
    const int first=h.hero_class/2*16;
    for (int id=first;id<first+16 && id<kNumHeroes;++id)
        if (freeStarter(id,e.player))
            specialty(f.choices[f.count++],id);
    return true;
}

bool replaceFounder(hero& h, const TurnActor& e, int choice)
{
    const TurnFounders& f=e.founders;
    if (!f.active || choice>=f.count || h.id!=f.current.id || !startingPlace(h,e.player))
        return false;
    const int id=f.choices[choice].id;
    if (id/16!=h.hero_class/2 || !freeStarter(id,e.player))
        return false;
    const type_point spot=h.get_location();
    playerData& p=gpGame->player[e.player];
    const bool selected=p.currHero==h.id;
    hero* next=gpGame->GetHero(THeroID(id));
    if (!retainEquipment(h,*next)) return true;
    if (gpGame->sSetup.startingHero[e.player]==h.id)
        gpGame->sSetup.startingHero[e.player]=next->id;
    h.Deallocate(true,false);
    // GetHeroId also looks up coordinates outside the map cell.
    h.mapX=h.mapY=h.mapZ=-1;
    placeUnownedHero(*next,e.player,spot);
    if (selected) p.currHero=next->id;
    return true;
}

void aiTurn(int owner,bool end)
{
    AIPlanResult cfg={0};
    if (!plan(owner,end ? AIActivityEvening : AIActivityMorning,cfg)) return;
    if (!end || cfg.equipment) store(AIOutfit,0,end ? 1 : 0);
    if (!cfg.equipment) return;
    Outfit outfit(cfg.mana);
    Roster list(owner);
    for (int step=0;step<list.count;++step) {
        hero* h=list.at(cfg.leadersFirst ? step+1 : list.count-step);
        if (cfg.share) distribute(list,h,outfit);
        if (cfg.assemble) assemble(h,outfit);
        dress(list,h,outfit);
    }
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
        Offer offer;
        offer.better = true;
        offer.swap = false;
        offer.slot = i;
        offer.worn = worn;
        swapItem(h,offer,item);
        return;
    }
}

void stowArtifact(hero* h,int id)
{
    stow(h,type_artifact(TArtifact(id)));
}

} // namespace Era
