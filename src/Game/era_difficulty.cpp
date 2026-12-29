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
#include "ai_profile.h"
#include "kbwin.h"
#include "era_start_options.h"
#include "era_window.h"
#include "era_neutral.h"
#include "era_mixed.h"
#include "era_setup.h"
#include "remote.h"
#include "advmgr.h"
#include "philai.h"
#include "era_bank.h"
#include "era_ranks.h"
#include "spelldefs.h"
#include "era_creatures.h"
#include "era_sites.h"
#include "era_skills.h"
#include "era_repairs.h"
#include "creature_bank.h"
#include "resourcemanager.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <string.h>

namespace Era {

// Zero denotes an unset option. The map stores its choices and delivery dates.
enum Choice { ChosenAI, ChosenGuards, RedoDay, PaidDay, ChosenNeutrals=11, DoubledStart=13,
              LastDay, ChosenReward, QuietBattle, NoticeDay, PendingAI };

void challenge(Challenge& options)
{
    options.day=max(1,int(gpGame->get_current_turn()));
    const int pending=read(ChallengeChoice,PendingAI);
    options.ai=pending && options.day>read(ChallengeChoice,RedoDay) ?
               pending-1 : read(ChallengeChoice,ChosenAI)-1;
    options.guards=read(ChallengeChoice,ChosenGuards)-1;
    options.neutrals=read(ChallengeChoice,ChosenNeutrals)-1;
    options.reward=read(ChallengeChoice,ChosenReward)-1;
    options.doubled=read(ChallengeChoice,DoubledStart)!=0;
}

void bankGrowth(armyGroup& group)
{
    if (!handles(onBankGrowth))
        return;
    BankGrowth e={{0}};
    challenge(e.options);
    int i;
    for (i=0;i<7;++i) {
        int type=group.armies[i];
        e.tiers[i]=-1;
        if (!unitAvailable(type) || group.numTroops[i]<1 || (type>=174 && type<=191))
            continue;
        const TCreatureTypeTraits& t=akCreatureTypeTraits[type];
        int blood=unitAvailable(eCreatureBloodDragon) ? akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue : 10000;
        e.tiers[i]=t.level==6 && t.baseFightValue>=blood ? 7 : t.level;
    }
    BankGrowthResult r={0};
    if (emit(e,r))
        for (i=0;i<7;++i)
            if (e.tiers[i]>=0 && group.numTroops[i]<=INT_MAX-r.extra[i])
                group.numTroops[i]+=r.extra[i];
}

static void placedMonsters(std::vector<type_point>& found)
{
    for (int z=0;z<gpGame->GetNumMapLevels();++z)
        for (int y=0;y<MAP_HEIGHT;++y)
            for (int x=0;x<MAP_WIDTH;++x) {
                const NewmapCell* c=gpGame->worldMap.cell(x,y,z);
                if (c->is_trigger && c->type==MONSTER)
                    found.push_back(type_point(x,y,z));
            }
}

// Keep the encounter's disposition and fractional growth through a promotion.
static bool replaceMonster(NewmapCell* cell,const type_point& p,int type,int count)
{
    if (!unitAvailable(type) || !hasTemplate(MONSTER,type))
        return false;
    const CObjectType* shape=gpGame->worldMap.get_type(TAdventureObjectType(MONSTER),type);
    if (!shape || (shape->m_mapTypeId<0 && !ResourceManager::PointToSpriteResource(shape->ImageName.c_str())))
        return false;
    MonsterInfo fresh=cell->monster_info;
    fresh.qty=count;
    int extra;
    memcpy(&extra,&fresh,sizeof(extra));
    return replaceSite(cell,p,MONSTER,type,extra,EraseAndPlace);
}

// Diff_Funtion_87 raises an eligible stack one tier. Both creatures
// from a dwelling advance to the basic creature at the next dwelling.
// MA:U describes alternate upgrades and cannot identify the tier.
int higherTier(int type)
{
    if (unsigned(type)>=120)
        return -1;
    const TCreatureTypeTraits& t=akCreatureTypeTraits[type];
    const int level=t.level;
    if (unsigned(level)>=5 || (originalDwelling(t.townType,level)!=type &&
        originalDwelling(t.townType,level+kNumCreatureTypesPerTown)!=type))
        return -1;
    const int next=originalDwelling(t.townType,level+1);
    return unitAvailable(next) ? next : -1;
}

static void promoteAll(const std::vector<type_point>& monsters)
{
    for (int i=0;i<monsters.size();++i) {
        NewmapCell* c=gpGame->get_cell(monsters[i]);
        const MonsterInfo& m=c->monster_info;
        if (m.custom || (m.qty==1 && m.dont_grow) || !monsterMood(*c) || m.disposition==10)
            continue;
        int next=higherTier(c->objectIndex);
        if (next>=0)
            replaceMonster(c,monsters[i],next,m.qty);
    }
    refreshQuests();
}

// Town pairs need not be adjacent in the creature table.
static int weeklyUpgrade(int unit, int tier)
{
    const int town = akCreatureTypeTraits[unit].townType;
    if (unsigned(town) >= kNumTownTypes || unsigned(tier) >= kNumCreatureTypesPerTown ||
        originalDwelling(town, tier) != unit)
        return -1;
    const int next = originalDwelling(town, tier + kNumCreatureTypesPerTown);
    return next != unit && unitAvailable(next) && akCreatureTypeTraits[next].level == tier ? next : -1;
}

void turnMonster(Turn& e, const NewmapCell& c, const type_point& p, bool upgrades)
{
    const int unit = c.objectIndex;
    if (!c.is_trigger || !unitAvailable(unit))
        return;
    const TCreatureTypeTraits& t = akCreatureTypeTraits[unit];
    TurnMonster& m = e.monster;
    m.count = c.monster_info.qty;
    m.noGrowth = c.monster_info.dont_grow;
    m.custom = c.IsCustomized();
    m.fight = t.baseFightValue;
    m.target = -1;
    m.mood = monsterMood(c);
    m.tier = t.level;
    m.growth = t.growthRate;
    m.capDay = max(0,read(NeutralCapDay,tile(p)));
    m.upgrade = upgrades ? weeklyUpgrade(unit, t.level) : -1;
    if (m.upgrade >= 0) {
        armyGroup roster;
        if (bandRoster(c,p,roster) && !roster.IsMember(TCreatureType(unit)))
            m.upgrade = -1;
    }
}

bool monsterEdits(const TurnResult& r)
{
    return r.monster.count || r.monster.upgrade || r.monster.recordCap ||
           r.monster.action || r.monster.keepLoot;
}

bool applyMonster(const Listener& listener, const Turn& e, const TurnResult& r,
                  NewmapCell& c, const type_point& p, int& replacements)
{
    const TurnMonster& before = e.monster;
    const TurnMonsterChange& change = r.monster;
    if (before.tier < 0 || c.type != MONSTER || !c.is_trigger ||
        c.objectIndex != e.site.subtype || c.monster_info.qty != before.count) {
        rejectRequest(listener, "a count change requires the current monster stack");
        return false;
    }
    if (change.action == MonsterChangeReplace) {
        if (change.upgrade || change.recordCap || c.monster_info.custom ||
            !unitAvailable(before.target) || before.target == e.site.subtype) {
            rejectRequest(listener, "a replacement requires one available, quoted creature");
            return false;
        }
        // A new object normally loses the previous occupant's state.
        // A promotion may carry the prize earned for this very square.
        const int loot = change.keepLoot ? read(MonsterLoot, tile(p)) : 0;
        if (replaceMonster(&c, p, before.target, change.count)) {
            ++replacements;
            if (loot)
                store(MonsterLoot, tile(p), loot);
        }
        return true;
    }
    if (change.action || change.keepLoot || change.count > 4000) {
        rejectRequest(listener, "ordinary growth can set only a count through 4000");
        return false;
    }
    const int count = change.count ? change.count : before.count;
    if (change.upgrade && (!unitAvailable(before.upgrade) || before.upgrade != weeklyUpgrade(e.site.subtype, before.tier) ||
        akCreatureTypeTraits[before.upgrade].level != before.tier || count > 4000)) {
        rejectRequest(listener, "a conversion requires the offered upgrade at this tier");
        return false;
    }
    if (change.recordCap && (before.capDay || read(NeutralCapDay,tile(p)) || e.day < 1 ||
        (before.count != 4000 && count != 4000))) {
        rejectRequest(listener, "a growth date requires a newly full stack");
        return false;
    }
    // A missing upgrade template still permits growth of the original
    // stack. Only successful replacements count toward this pass's limit.
    armyGroup roster;
    const bool saved = change.upgrade && bandRoster(c,p,roster);
    const int loot = change.upgrade ? read(MonsterLoot, tile(p)) : 0;
    if (change.upgrade && replaceMonster(&c, p, before.upgrade, count)) {
        ++replacements;
        if (loot)
            store(MonsterLoot, tile(p), loot);
        if (saved) {
            for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot)
                if (roster.armies[slot] == e.site.subtype)
                    roster.armies[slot] = TCreatureType(before.upgrade);
            NewmapCell* upgraded = gpGame->get_cell(p);
            upgraded->monster_info.qty = rememberBand(*upgraded,p,roster);
        }
    } else if (change.count)
        c.monster_info.qty = count;
    if (change.recordCap)
        store(NeutralCapDay,tile(p),e.day);
    return true;
}

static int selectedGuards(const Listener& listener, const Turn& e)
{
    return e.options.guards >= 0 ? e.options.guards : moduleSetting(listener.module);
}

bool objectWalkReady(const Listener& listener, const Turn& e, const TurnResult& r)
{
    const TurnObjects& request = r.objects;
    const TurnSelection& s = request.rows[0];
    const bool monsters = request.count == 1 && s.kind == MONSTER && s.subtype == -1 && s.exposedOnly;
    if (request.replace && (!monsters || request.upgrades || request.consumeDoubled || r.claimWeek)) {
        rejectRequest(listener, "a replacement pass needs a separate walk of exposed monster stacks");
        return false;
    }
    if (r.claimWeek && (e.phase != TurnPhaseBegin || !e.first || e.weekday != 1 ||
                        e.week <= 1 || e.handicapWeek == e.week || !monsters ||
                        request.upgrades || request.consumeDoubled)) {
        rejectRequest(listener, "a weekly receipt requires the opening monster pass");
        return false;
    }
    if ((request.upgrades || request.consumeDoubled) && (!monsters || e.phase != TurnPhaseBegin ||
        !e.first || e.weekday != 1 || e.day <= 1)) {
        rejectRequest(listener, "weekly upgrades require the opening monster pass");
        return false;
    }
    if (request.consumeDoubled) {
        const int flags = selectedGuards(listener, e);
        if (!subscribed(onChallengeWeek, listener.module) || flags < 0 || !(flags & 8) ||
            (e.options.reward >= 0 && request.reward)) {
            rejectRequest(listener, "only an unused doubling choice can be consumed");
            return false;
        }
    } else if (request.reward) {
        rejectRequest(listener, "the reward must accompany a consumed choice");
        return false;
    }
    return true;
}

void objectWalkDone(const Listener& listener, const Turn& e, const TurnResult& r)
{
    if (r.objects.replace)
        refreshQuests();
    if (r.claimWeek)
        store(AIGrowthWeek, 0, e.week);
    if (r.objects.consumeDoubled) {
        store(ChallengeChoice, ChosenGuards, (selectedGuards(listener, e) & ~8) + 1);
        if (e.options.reward < 0)
            store(ChallengeChoice, ChosenReward, r.objects.reward + 1);
    }
}

// Diff_Funtion_86 for each stack that grows and does not simply join.
static void growAll(const std::vector<type_point>& monsters,const Challenge& options)
{
    StackGrowth e={{0}};
    e.options=options;
    e.monsters=min(1000000,int(monsters.size()));
    for (int i=0;i<monsters.size();++i) {
        const type_point& p=monsters[i];
        NewmapCell* c=gpGame->get_cell(p);
        int unit=c->objectIndex;
        if (!unitAvailable(unit) || c->monster_info.dont_grow || !monsterMood(*c) ||
            unsigned(akCreatureTypeTraits[unit].level)>7)
            continue;
        e.unit=unit;
        e.tier=akCreatureTypeTraits[unit].level;
        e.count=c->monster_info.qty;
        e.capDay=max(0,read(NeutralCapDay,tile(p)));
        e.upgrade=weeklyUpgrade(unit,e.tier);
        StackGrowthResult r={unit,e.count,e.capDay};
        if (!emit(e,r))
            return;
        if (r.unit!=unit && r.unit==e.upgrade && replaceMonster(c,p,r.unit,r.count)) {
            ++e.upgrades;
            c=gpGame->get_cell(p);
        }
        c->monster_info.qty=r.count;
        if (r.capDay!=e.capDay)
            store(NeutralCapDay,tile(p),r.capDay);
    }
}

void challengeDay()
{
    if (!handles(onChallengeWeek) || gpGame->get_current_turn()!=1)
        return;
    ChallengeWeek e={{0}};
    challenge(e.options);
    ChallengeWeekResult r={0};
    r.guards=-1;
    if (!emit(e,r))
        return;
    std::vector<type_point> monsters;
    if (r.promote || r.armies)
        placedMonsters(monsters);
    if (r.promote)
        promoteAll(monsters);
    if (r.armies)
        growAll(monsters,e.options);
    if (e.options.day==1)
        store(ChallengeChoice,DoubledStart,r.doubled);
    if (r.guards>=0) {
        store(ChallengeChoice,ChosenGuards,r.guards+1);
        store(ChallengeChoice,ChosenReward,r.reward+1);
    }
    if (!r.banks)
        return;
    for (int z=0;z<gpGame->GetNumMapLevels();++z)
        for (int y=0;y<MAP_HEIGHT;++y)
            for (int x=0;x<MAP_WIDTH;++x) {
                NewmapCell* c=gpGame->worldMap.cell(x,y,z);
                if (c->is_trigger && (c->type==CREATURE_BANK || c->type==DRAGON_CITY || c->type==SEPULCHER ||
                    c->type==DERELICT_SHIP || c->type==SHIPWRECK) && !c->creature_bank_info.empty &&
                    c->creature_bank_info.index<gpGame->creature_banks.size())
                    bankGrowth(c->get_creature_bank().guards);
            }
}

// ------------------------------------------------------- beyond 4000 creatures

// Only map stacks have a tile and a recorded growth date. Other army
// estimates, including bank hints, use the normal army size categories.
const char* legionName(const type_point& p)
{
    static char s_name[80];
    if (!handles(onLegion) || !gpGame || !p.is_valid() || unsigned(p.x)>=MAP_WIDTH ||
        unsigned(p.y)>=MAP_HEIGHT || unsigned(p.z)>=gpGame->GetNumMapLevels())
        return NULL;
    const NewmapCell* c=gpGame->get_cell(p);
    if (c->type!=MONSTER || c->monster_info.qty!=4000 || !unitAvailable(c->objectIndex))
        return NULL;
    Legion e={{0}};
    challenge(e.options);
    e.tier=akCreatureTypeTraits[c->objectIndex].level;
    e.count=c->monster_info.qty;
    e.capDay=max(0,read(NeutralCapDay,tile(p)));
    LegionResult r={0};
    if (!emit(e,r) || !*r.name)
        return NULL;
    strcpy(s_name,r.name);
    return s_name;
}

// More creatures than the map can count join their stacks for one battle.
bool raiseLegion(const type_point& p,armyGroup& group)
{
    if (!handles(onLegion) || !p.is_valid())
        return false;
    const NewmapCell* c=gpGame->get_cell(p);
    if (c->type!=MONSTER || !unitAvailable(c->objectIndex))
        return false;
    Legion e={{0}};
    challenge(e.options);
    e.tier=-1;
    e.count=c->monster_info.qty;
    e.capDay=max(0,read(NeutralCapDay,tile(p)));
    int i;
    for (i=6;i>=0;--i)
        if (unitAvailable(group.armies[i]) && group.numTroops[i]>0) {
            ++e.slots;
            e.tier=akCreatureTypeTraits[group.armies[i]].level;
        }
    LegionResult r={0};
    if (!e.slots || !emit(e,r) || !r.grown || r.each<=0)
        return false;
    for (i=0;i<7;++i)
        if (unitAvailable(group.armies[i]) && group.numTroops[i]>0)
            group.numTroops[i]+=r.each;
    return true;
}

int legionSize(const NewmapCell* c,const type_point& p)
{
    if (!handles(onLegion) || c->type!=MONSTER || !unitAvailable(c->objectIndex))
        return 0;
    Legion e={{0}};
    challenge(e.options);
    e.tier=akCreatureTypeTraits[c->objectIndex].level;
    e.count=c->monster_info.qty;
    e.capDay=max(0,read(NeutralCapDay,tile(p)));
    e.slots=-1;
    LegionResult r={0};
    return emit(e,r) ? r.total : 0;
}

// The enlarged stack won. Line 2617 protects it on retreat. Otherwise
// retain casualties and cap the result before the 12-bit map write.
void settleLegion(const type_point& point,armyGroup& group,bool retreated,bool surrendered)
{
    const NewmapCell* cell=gpGame->get_cell(point);
    if (cell->type!=MONSTER || !unitAvailable(cell->objectIndex))
        return;
    const TCreatureType base=cell->GetCreatureType();
    const TCreatureType upgraded=UpgradedCreatureType(base);
    int left=group.get_creature_total(base);
    if (upgraded!=eCreatureNone && upgraded!=base)
        left+=group.get_creature_total(upgraded);
    if ((retreated && !surrendered) || left>4000) {
        group.Initialize();
        group.Add(base,4000,0);
    }
}

// ---------------------------------------------------------------- the options

static void noteOptions()
{
    if (!handles(onDifficultyMenu))
        return;
    DifficultyMenu e={{0}};
    challenge(e.options);
    e.note=true;
    DifficultyMenuResult r={{0}};
    if (emit(e,r))
        chatMan.AddChat("%s",r.text);
}

static int editAid(int current, bool opening)
{
    const char* rows[6];
    int i;
    for (i=0;i<6;++i)
        rows[i]=Rivals::allowance(i).name;
    const int tier=askRadio("Computer aid for this map",rows,6,Rivals::level(current));
    if (tier<0) return current;
    if (!tier) return Rivals::schedule(0,0,1,0);
    const int choices[]={Rivals::Recovery,Rivals::Lessons,Rivals::RestrictDoor,Rivals::Opening};
    Box box;
    beginBox(box,BoxCheck,"Computer aid options");
    strcpy(box.rows[0],"Return half of surviving stacks' losses after an attack");
    strcpy(box.rows[1],"Provide a spell book and four basic spells");
    strcpy(box.rows[2],"Replace Dimension Door with Fly");
    strcpy(box.rows[3],"Give starting troops and stock the first three dwellings");
    box.count=opening ? 4 : 3;
    for (i=0;i<box.count;++i)
        box.marks[i]=(current&choices[i])!=0;
    BoxResult result;
    showBox(box,result);
    int flags=0;
    for (i=0;i<box.count;++i)
        if (result.marks[i]) flags|=choices[i];
    int days[2]={Rivals::payday(current),Rivals::rise(current)};
    if (!opening && days[1]<=gpGame->get_current_turn())
        days[1]=0;
    if (!enterRates("When should daily aid start and when should it rise one level? Use map days from 1 to 999. Enter 0 for no rise.",
                    "Start day   Rise day",days,2,999) ||
        !days[0] || (days[1] && (days[1]<days[0] || (!opening && days[1]<=gpGame->get_current_turn())))) {
        NormalDialog("Aid unchanged. Choose a start day and an optional rise on or after it.", NORMAL_DIALOG_DEFAULT);
        return current;
    }
    return Rivals::schedule(tier,flags,days[0],days[1]);
}

void startOptions()
{
    if (!handles(onDifficultyMenu))
        return;
    int plan=Rivals::schedule(1+max(0,min(4,int(gpGame->sSetup.difficulty))),
                              Rivals::Recovery|Rivals::Opening|Rivals::Lessons,1,0);
    for (int player=0;!gbRemoteOn && player<kNumPlayers;++player)
        if (gpGame->IsLocalHuman(player)) {
            plan=editAid(plan,true);
            break;
        }
    store(ChallengeChoice,ChosenAI,plan+1);
    noteOptions();
}

bool difficultyMenu()
{
    if (gbRemoteOn || unsigned(giCurPlayer)>=kNumPlayers || !gpGame->IsLocalHuman(giCurPlayer))
        return false;
    if (handles(onTrainingMenu)) {
        int choice=1;
        if (handles(onDifficultyMenu)) {
            const char* rows[]={"Computer aid","Troop training","Keep settings"};
            choice=askRadio("Map settings",rows,3,0);
        }
        if (choice==1)
            chooseTrainingRates();
        if (choice!=0)
            return true;
    }
    if (!handles(onDifficultyMenu))
        return false;
    DifficultyMenu e={{0}};
    challenge(e.options);
    // The options are closed on the first day as well.
    e.locked=e.options.day==1 || read(ChallengeChoice,RedoDay)==e.options.day;
    DifficultyMenuResult r={{0}};
    if (!emit(e,r))
        return true;
    NormalDialog(r.text,e.locked ? NORMAL_DIALOG_DEFAULT : NORMAL_DIALOG_YESNO);
    if (e.locked || gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT)
        return true;
    // Never switch the active rate halfway through the player order.
    store(ChallengeChoice,RedoDay,e.options.day);
    store(ChallengeChoice,PendingAI,editAid(e.options.ai,false)+1);
    return true;
}

// ----------------------------------------------------------- computer players

// The effect of Dimension Door is gone while a computer player moves.
static void closeDoors(bool closed)
{
    static int s_effect[4];
    static bool s_closed;
    if (closed==s_closed)
        return;
    int* effect=const_cast<TSpellTraits&>(akSpellTraits[eSpellDimensionWalk]).m_mastery_bonus;
    for (int i=0;i<4;++i) {
        if (closed)
            s_effect[i]=effect[i];
        effect[i]=closed ? 0 : s_effect[i];
    }
    s_closed=closed;
}

void restoreDimensionDoor()
{
    closeDoors(false);
}

// The map already owns every choice. Only the temporary spell effect
// depends on which player's turn was saved.
void loadOptions()
{
    if (!handles(onDifficultyMenu))
        return;
    Challenge current={0};
    challenge(current);
    closeDoors(current.ai>=0 && (current.ai&Rivals::RestrictDoor) &&
               unsigned(giCurPlayer)<kNumPlayers && !gpGame->IsHuman(giCurPlayer));
}

// Record the day and the chosen level before experience can enter HeroLevel.
bool beginActorOrder(const Listener& listener, const Turn& e, const TurnActors& plan)
{
    const int current = e.options.ai >= 0 ? e.options.ai : moduleSetting(listener.module);
    if (((plan.claim || plan.publish || plan.doors) &&
         (plan.scope != TurnScopeComputers || !subscribed(onDifficultyMenu,listener.module))) ||
        (plan.doors == DoorOrderClosed && e.players[e.player].human) ||
        (plan.claim && read(ChallengeChoice,LastDay) == e.options.day) ||
        (!plan.publish && plan.ai) ||
        (plan.publish && (!plan.claim || plan.ai < 0 || plan.ai == INT_MAX ||
         ((plan.ai ^ current) & ~7) || (plan.ai & 7) > 5))) {
        rejectRequest(listener, "invalid or repeated daily difficulty request");
        return false;
    }
    if (plan.claim) {
        store(ChallengeChoice,LastDay,e.options.day);
        if (read(ChallengeChoice,PendingAI) && e.options.day>read(ChallengeChoice,RedoDay)) {
            store(ChallengeChoice,ChosenAI,e.options.ai+1);
            store(ChallengeChoice,PendingAI,0);
        }
    }
    if (plan.publish)
        store(ChallengeChoice,ChosenAI,plan.ai+1);
    return true;
}

void finishActorOrder(const TurnActors& plan)
{
    if (plan.doors != DoorOrderUnchanged)
        closeDoors(plan.doors == DoorOrderClosed);
}

void rivalReceipts(Turn& e)
{
    if (e.phase != TurnPhaseBegin || unsigned(e.player) >= kNumPlayers)
        return;
    e.receipts.assisted = max(0,read(ChallengeChoice,LastDay));
    e.receipts.paid = max(0,read(ChallengeChoice,PaidDay+e.player));
    e.receipts.notice = max(0,read(ChallengeChoice,NoticeDay));
}

// Payday and a rise can fall on the same day. Record their shared
// delivery before entering the dialog, and post the chat line first.
bool postTurnNotice(const Listener& listener, const Turn& e, const TurnResult& r)
{
    if (r.dailyNotice) {
        if (!subscribed(onDifficultyMenu,listener.module) || read(ChallengeChoice,NoticeDay)==e.day ||
            (!*r.chat && r.prompt.kind!=PromptNotice)) {
            rejectRequest(listener,"a daily notice needs an undelivered rival announcement");
            return false;
        }
        store(ChallengeChoice,NoticeDay,e.day);
    }
    if (*r.chat)
        chatMan.AddChat("%s",r.chat);
    return true;
}
}
