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
#include "font.h"
#include "era.h"
#include "era_research.h"
#include "era_creatures.h"
#include "era_sites.h"
#include "era_calendar.h"
#include "era_input.h"
#include "era_actor.h"
#include "era_dialog.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "advmgr.h"
#include "mousemgr.h"
#include "era_bank.h"
#include "era_creature_bank.h"
#include "era_bank_rewards.h"
#include "creature_bank.h"
#include <bitset>
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include <memory>

namespace Era {
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];

// "Seer" is the hero whose prediction the End Turn button repeats, with the
// week that hero has seen: hero + 1, kind << 8, subject << 12.
enum Schedule { Current, Subject, Next, Predicted, PlayerLastWeek, Seer = PlayerLastWeek + 8 };
static CalendarResult s_effect;
static int s_kind, s_subject;

bool weekBonus(int unit)
{
    return s_kind!=CalendarKindOrdinary && s_kind!=CalendarKindResource && unit>=0 &&
           (s_subject==unit || s_effect.companion==unit);
}

bool weekly()
{
    return handles(onCalendarPlan) && handles(onCalendar);
}

static bool grail()
{
    for (int i = 0; i < gpGame->townPool.size(); ++i) {
        town& city = gpGame->townPool[i];
        if (city.townType == eTownInferno && city.HasBuilding(HOLY_GRAIL_ID,false))
            return true;
    }
    return false;
}

static bool validWeek(int kind, int subject)
{
    if (kind==CalendarKindResource)
        return unsigned(subject)<NUM_RESOURCES;
    return kind>CalendarKindOrdinary && kind<=CalendarKindInferno && unitAvailable(subject);
}

// The roster preserves hero and stack indices. A draw never grants
// access to the live hero or army.
static void candidates(CalendarPlan& e)
{
    for (int id=0; id<kNumCreatureAndSiegeWeaponTypes; ++id) {
        if (!unitAvailable(id)) {
            e.values[id]=-1;
            continue;
        }
        const TCreatureTypeTraits& t=akCreatureTypeTraits[id];
        e.values[id]=t.baseFightValue;
        e.levels[id]=t.level;
        e.wandering[id]=t.wanderingHigh;
        e.ordinary[id]=ordinaryUnit(id);
    }
    memset(e.owners,-1,sizeof(e.owners));
    memset(e.troops,-1,sizeof(e.troops));
    e.grail=grail();
    for (int p=0; p<kNumPlayers; ++p)
        e.alive[p]=!gpGame->playerDead[p];
    for (int h=0; h<kNumHeroes; ++h) {
        const hero& who=*gpGame->GetHero(THeroID(h));
        if (who.id!=h || unsigned(who.playerOwner)>=kNumPlayers)
            continue;
        e.owners[h]=who.playerOwner;
        const armyGroup& group=who.heroArmy;
        for (int slot=0; slot<armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot)
            if (unitAvailable(group.armies[slot]) && group.numTroops[slot]>0)
                e.troops[h*armyGroup::ARMY_GROUP_SLOT_COUNT+slot]=group.armies[slot];
    }
}

// One accepted decision per draw. Refresh can keep the existing subject
// without advancing the random stream.
static int forecast(CalendarDrawNames phase,int current=CalendarKindOrdinary,int subject=-1,
                    int previous=CalendarKindOrdinary,int preceding=-1)
{
    Listener listener;
    if (!firstListener(onCalendarPlan,listener))
        return -1;
    std::auto_ptr<CalendarPlan> snapshot(new CalendarPlan);
    CalendarPlan& e=*snapshot;
    memset(&e,0,sizeof(e));
    e.phase=phase;
    e.current=current;
    e.subject=subject;
    e.previous=previous;
    e.preceding=preceding;
    e.pending=phase==CalendarDrawRefresh ? read(WeekSchedule,Next) : CalendarKindOrdinary;
    candidates(e);
    do {
        CalendarPlanResult r={0};
        if (!emitOne(listener,e,r) || !activeListener(listener) || r.decision==CalendarDecisionPass)
            continue;
        if (r.decision==CalendarDecisionKeep) {
            if (phase==CalendarDrawRefresh && validWeek(e.pending,read(WeekSchedule,Predicted)))
                return read(WeekSchedule,Predicted);
            rejectRequest(listener,"only a refresh can keep a valid saved forecast");
            continue;
        }
        if (!validWeek(r.kind,r.subtype)) {
            rejectRequest(listener,"the selected subject is unavailable for this draw");
            continue;
        }
        store(WeekSchedule,Next,r.kind);
        store(WeekSchedule,Predicted,r.subtype);
        return r.subtype;
    } while (nextListener(listener));
    return -1;
}

static void bonus(int id, int sign)
{
    if (!unitAvailable(id))
        return;
    TCreatureTypeTraits& t = creatureTable[id];
    t.attackSkill += sign*s_effect.extra[0];
    t.defenseSkill += sign*s_effect.extra[1];
    t.damageLowBound += sign*s_effect.extra[2];
    t.damageHighBound += sign*s_effect.extra[3];
    t.hitPoints += sign*s_effect.extra[4];
    t.speed += sign*s_effect.extra[5];
    t.growthRate += sign*s_effect.extra[6];
}

void liftWeek(bool lift)
{
    const int sign = lift ? -1 : 1;
    if (s_kind!=CalendarKindOrdinary && s_kind!=CalendarKindResource) {
        bonus(s_subject,sign);
        if (s_effect.companion>=0)
            bonus(s_effect.companion,sign);
    }
}

int weekGrowth(int unit)
{
    return weekBonus(unit) ? s_effect.extra[6] : 0;
}

void clearWeek()
{
    liftWeek(true);
    memset(&s_effect,0,sizeof(s_effect));
    s_effect.companion=-1;
    s_kind=CalendarKindOrdinary;
    s_subject=-1;
}

static bool canBoost(int unit,const CalendarResult& r)
{
    if (!unitAvailable(unit))
        return false;
    const TCreatureTypeTraits& t=akCreatureTypeTraits[unit];
    const int stats[]={t.attackSkill,t.defenseSkill,t.damageLowBound,t.damageHighBound,t.hitPoints,t.speed,t.growthRate};
    for (int i=0; i<7; ++i)
        if (stats[i]>INT_MAX-r.extra[i])
            return false;
    return true;
}

static bool describe(int kind, int subject, int elapsed, CalendarResult& result)
{
    if (!validWeek(kind,subject))
        return false;
    Calendar e = {kind,subject,MAP_WIDTH,elapsed};
    e.phase=CalendarPhaseDescribe;
    if (kind != CalendarKindResource) {
        const TCreatureTypeTraits& t = akCreatureTypeTraits[subject];
        e.stats[0] = t.attackSkill;
        e.stats[1] = t.defenseSkill;
        e.stats[2] = t.damageLowBound;
        e.stats[3] = t.damageHighBound;
        e.stats[4] = t.hitPoints;
        e.stats[5] = t.speed;
        e.stats[6] = t.growthRate;
        e.value = t.baseFightValue;
        e.dragon = unitAvailable(eCreatureBloodDragon) ? akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue : -1;
        const TArtifactTraits& banner = akArtifactTraits[eArtifactWarlordsBanner];
        e.banner = banner.m_name && !banner.m_disabled;
        strncpy(e.single,GetArmyName(TCreatureType(subject),1),sizeof(e.single)-1);
        strncpy(e.plural,GetArmyName(TCreatureType(subject),2),sizeof(e.plural)-1);
        strncpy(e.familiars,GetArmyName(eCreatureFamiliar,2),sizeof(e.familiars)-1);
    }
    CalendarResult r={{0}};
    r.companion=-1;
    if (!emit(e,r))
        return false;
    if ((r.placements && (!r.minimum || r.maximum<r.minimum || r.ceiling<r.hostility)) ||
        (kind==CalendarKindResource && (r.companion>=0 || r.wandering || r.refugees || r.bannerOdds)) ||
        (kind!=CalendarKindResource && (r.production || !canBoost(subject,r) || (r.bannerOdds && !e.banner) ||
         (r.companion>=0 && (r.companion==subject || !canBoost(r.companion,r)))))) {
        report("Invalid weekly benefits or placement bounds.");
        return false;
    }
    result=r;
    return true;
}

static void applyWeek(int elapsed)
{
    int kind = read(WeekSchedule,Current), subject = read(WeekSchedule,Subject);
    if (!describe(kind,subject,elapsed,s_effect))
        return;
    s_kind = kind;
    s_subject = subject;
    liftWeek(false);
}

void startCalendar()
{
    clearWeek();
    if (weekly() && !read(WeekSchedule,Next))
        forecast(CalendarDrawSchedule);
}

static bool refreshForecast()
{
    return forecast(CalendarDrawRefresh,read(WeekSchedule,Current),read(WeekSchedule,Subject))>=0;
}

void loadWeek()
{
    clearWeek();
    if (weekly())
        applyWeek((gpGame->get_current_turn()-1)/7);
}

static void populateWeek();

// Runs before the engine counts the new week, lets towns grow and visits every
// object of the map, so the placed monsters grow once on their first day.
int advanceWeek()
{
    if (!weekly())
        return -1;
    clearWeek();
    if (!refreshForecast())
        return -1;
    const int kind = read(WeekSchedule,Next), subject = read(WeekSchedule,Predicted);
    const int previous = read(WeekSchedule,Current), preceding = read(WeekSchedule,Subject);
    store(WeekSchedule,Current,kind);
    store(WeekSchedule,Subject,subject);
    if (forecast(CalendarDrawSchedule,kind,subject,previous,preceding)<0)
        store(WeekSchedule,Next,CalendarKindOrdinary);
    for (int p = 0; p < kNumPlayers; ++p)
        store(WeekSchedule,Seer+p,0);
    applyWeek((gpGame->get_current_turn()-1)/7+1);
    populateWeek();
    return s_kind == CalendarKindResource ? eCreatureNone : s_subject;
}

int refugee(int fallback)
{
    return weekly() && s_effect.refugees && unitAvailable(s_subject) ? s_subject : fallback;
}

int production(int resource, int amount)
{
    if (!weekly() || !s_effect.production || resource!=s_subject)
        return amount;
    const __int64 value=__int64(amount)*s_effect.production;
    return value>INT_MAX ? INT_MAX : value<INT_MIN ? INT_MIN : int(value);
}

bool weekMessage(char* text)
{
    if (!weekly() || !s_effect.report[0])
        return false;
    strcpy(text,s_effect.report);
    return true;
}

static void weekPicture(int& kind, int& number)
{
    kind = s_kind == CalendarKindInferno ? RES_BUILDING_TT_0+eTownInferno : s_kind == CalendarKindResource ? s_subject : RES_MONSTER;
    number = s_kind == CalendarKindInferno ? HOLY_GRAIL_ID :
        s_kind == CalendarKindResource ? -production(s_subject,gMineCharacteristics[s_subject]) : s_subject;
}

static int s_messageHeight = 200;

int messageHeight() { return s_messageHeight; }
TallMessage::TallMessage(int height) : m_before(s_messageHeight) { s_messageHeight = height; }
TallMessage::~TallMessage() { s_messageHeight = m_before; }

// The picture stands above the text, as large as on the map or in the town.
bool showWeek(const char* text)
{
    static const char* const s_piles[NUM_RESOURCES] = {
        "AVMsawr0.def", "AVMalch0.def", "AVMORDR0.def", "AVMsulf0.def", "AVMCRGR0.def", "AVMGESW0.def", "avmgogr0.def"
    };
    if (!weekly() || !s_effect.report[0])
        return false;
    const std::string picture = s_kind == CalendarKindResource ? font::PictureText(s_piles[s_subject],0,0,"block")
        : s_kind == CalendarKindInferno ? font::PictureText("HALLINFR.def",0,HOLY_GRAIL_ID,"block")
        : font::PictureText("twcrport.def",0,s_subject+2,"block");
    if (picture.empty())
        report("The picture of the week is missing");
    const TallMessage tall(300);
    NormalDialog((picture+"\n\n"+text).c_str(),NORMAL_DIALOG_DEFAULT);
    return true;
}

// A right click on End Turn repeats the week and what Mysticism predicted.
bool weekPopup()
{
    if (!weekly() || !gpCurPlayer)
        return false;
    Calendar e = {0};
    e.phase=CalendarPhaseNotice;
    e.first=gpGame->get_current_turn()<=7;
    int kind = RES_NEUTRAL_LUCK, number = -1;
    if (!e.first) {
        if (!s_effect.report[0])
            return false;
        e.kind=s_kind;
        e.subtype=s_subject;
        strcpy(e.report,s_effect.report);
        weekPicture(kind,number);
    }
    int local = gpGame->GetLocalPlayerGamePos();
    int seen = unsigned(local) < kNumPlayers ? read(WeekSchedule,Seer+local) : 0;
    if (seen && unsigned((seen&255)-1)<kNumHeroes) {
        CalendarResult next = {{0}};
        strncpy(e.seer,gpGame->GetHero(THeroID((seen&255)-1))->name,sizeof(e.seer)-1);
        if (describe(seen>>8&15,seen>>12,0,next))
            strcpy(e.next,next.forecast);
    }
    CalendarResult r = {{0}};
    if (!emit(e,r) || !r.text[0])
        return false;
    NormalDialog(r.text,NORMAL_DIALOG_POPUP,-1,-1,kind,number,-1,0,-1,0,-1,0);
    return true;
}

static bool openGround(const NewmapCell& c)
{
    return c.GroundSet < eTerrainWater && c.Passable && !c.IsBlocked && !c.is_trigger && c.type == NOTHING;
}

// Wandering groups retain their original adventure object and rewards.
int wanderSlot(int places)
{
    for (int i = 0; i < places; ++i)
        if (!read(WanderingTroops,i))
            return i;
    return -1;
}

// Only cells immediately adjacent to the old and new anchor can
// change their monster interception mask.
//    ...   ...       ...   ...
//    .M. > ...   ->  ...   .M.
//    ...   ...       ...   ...
void updateGuarded(const type_point& point)
{
    if (!gpAdvManager)
        return;
    type_point excluded(255,255,255), monster;
    for (int dy=-1; dy<=1; ++dy)
        for (int dx=-1; dx<=1; ++dx) {
            type_point p(point.x+dx,point.y+dy,point.z);
            if (p.x<0 || p.x>=MAP_WIDTH || p.y<0 || p.y>=MAP_HEIGHT)
                continue;
            unsigned short& bits = *GetMapExtraPtr(p.x,p.y,p.z);
            if (gpAdvManager->FindAdjacentMonster(p,monster,excluded))
                bits |= MAP_EXTRA_MONSTER;
            else
                bits &= ~MAP_EXTRA_MONSTER;
        }
}

int bandKey(int band)
{
    // Older saves keep other numbers below this.
    return 1000+band*8;
}

void releaseBand(int i)
{
    store(WanderingTroops,i,0);
    for (int j=0; j<8; ++j)
        store(HiredBand,bandKey(i)+j,0);
}

static int freeSlots()
{
    int count = 0;
    for (int i = 0; i < KnownWanderers; ++i)
        count += !read(WanderingTroops,i);
    return count;
}

static void populateWeek()
{
    if (!s_effect.placements)
        return;
    TAdventureObjectType kind = s_kind == CalendarKindResource ? RESOURCE : MONSTER;
    if (!hasTemplate(kind,s_subject)) {
        report("Week of Monsters has no map object for the week's subject.");
        return;
    }
    int levels = gpGame->GetNumMapLevels();
    int number = s_effect.placements;
    if (s_effect.wandering)
        number = min(number,freeSlots());
    if (!number)
        return;
    int chance = MAP_WIDTH*MAP_WIDTH/2*levels/number;
    for (int z = 0; z < levels; ++z)
        for (int y = 0; y < MAP_WIDTH; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                type_point p(x,y,z);
                NewmapCell* cell = gpGame->get_cell(p);
                if (!openGround(*cell) || Random(1,chance) < chance)
                    continue;
                ExtraInfoUnion info;
                info.extraInfo = 0;
                // Script 58:607-626. UN:I places the default pile or band
                // first. Its animation frame (0x4C958F) uses the same stream
                // as the subsequent VR:R draws for AR:V and MO:R/A.
                if (kind == RESOURCE)
                    info.custom_resource_info.qty = 5;
                else {
                    info.monster_info.qty = 5;
                    info.monster_info.disposition = 10;
                    info.monster_info.never_flee = 1;
                }
                if (!setUpPlaced(kind,info)) {
                    gpGame->SetupAdjacentMons();
                    return;
                }
                gpGame->InsertObject(x,y,z,kind,s_subject,info.extraInfo);
                int id = cell->object_type_index;
                if (cell->type != kind || id < 0) {
                    report("Week of Monsters could not place an object.");
                    continue;
                }
                if (kind == RESOURCE) {
                    cell->custom_resource_info.qty = Random(s_effect.minimum,s_effect.maximum);
                    continue;
                }
                MonsterInfo& band = cell->monster_info;
                band.disposition = Random(s_effect.hostility,s_effect.ceiling);
                band.never_flee = 0;
                band.qty = s_effect.minimum;
                if (s_effect.bannerOdds && !Random(0,s_effect.bannerOdds-1))
                    gpGame->worldMap.CustomMonsterList[band.index].Artifact = eArtifactWarlordsBanner;
                // More bands may appear than there were known places.
                int slot = s_effect.wandering ? wanderSlot(Wanderers) : -1;
                if (slot >= 0) {
                    releaseBand(slot);
                    store(WanderingTroops,slot,id+1);
                }
            }
    gpGame->SetupAdjacentMons();
}

// UN:I stores a setup index in the map tile. When the list fills up,
// only a slot no longer referenced by the live map can be reused.
enum SetupKind { BandSetup, PickupSetup, BankSetup };
typedef std::bitset<SiteSetupCount> SetupSlots;

static void rememberSetup(SetupKind pool, int type, const ExtraInfoUnion& info, SetupSlots& used)
{
    switch (type) {
    case MONSTER: case RANDOM_MONSTER:
    case RANDOM_MONSTER_1: case RANDOM_MONSTER_2: case RANDOM_MONSTER_3:
    case RANDOM_MONSTER_4: case RANDOM_MONSTER_5: case RANDOM_MONSTER_6: case RANDOM_MONSTER_7:
        if (pool == BandSetup && info.monster_info.custom)
            used.set(info.monster_info.index);
        break;
    case ARTIFACT: case SPELL_SCROLL: case RESOURCE: case RANDOM_RESOURCE:
    case RANDOM_ARTIFACT: case RANDOM_ARTIFACT_1: case RANDOM_ARTIFACT_2:
    case RANDOM_ARTIFACT_3: case RANDOM_ARTIFACT_4:
        if (pool == PickupSetup && info.IsCustomized())
            used.set(info.get_custom_index());
        break;
    case CREATURE_BANK: case DERELICT_SHIP: case DRAGON_CITY: case SEPULCHER: case SHIPWRECK:
        if (pool == BankSetup)
            used.set(info.creature_bank_info.index);
        break;
    }
}

static void coveredSetup(SetupKind pool, const type_obscuring_object& occupant, SetupSlots& used)
{
    if (occupant.is_on_map() && occupant.obscured_is_trigger()) {
        ExtraInfoUnion data;
        data.extraInfo = occupant.get_obscured_extra_info();
        rememberSetup(pool, occupant.get_obscured_object(), data, used);
    }
}

static int nextSetup(SetupKind pool)
{
    NewfullMap& map = gpGame->worldMap;
    const unsigned size = pool == BandSetup ? map.CustomMonsterList.size() :
        pool == PickupSetup ? map.CustomTreasureList.size() : gpGame->creature_banks.size();
    const int limit = pool == BandSetup ? MonsterSetupCount : SiteSetupCount;
    if (size < limit)
        return size;

    SetupSlots used;
    const int side = map.GetMapSize();
    if (!NewfullMap::canPlaySize(side))
        return -1;
    for (int z = 0; z < map.GetNumLevels(); ++z)
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x) {
                const NewmapCell& cell = *map.cell(x,y,z);
                if (cell.is_trigger)
                    rememberSetup(pool, cell.type, cell, used);
                // Removing a covering object can expose the one below it.
                // Erased objects kept for replay have no remaining footprint.
                for (unsigned j = 0; j < cell.ObjectCellList.size(); ++j) {
                    const unsigned id = cell.ObjectCellList[j].ObjectIndex;
                    if (id >= map.Objects.size())
                        continue;
                    const CObject& object = map.Objects[id];
                    if (object.TypeID < map.ObjectTypes.size())
                        rememberSetup(pool, map.ObjectTypes[object.TypeID].Type, object, used);
                }
            }
    for (int heroId = 0; heroId < kNumHeroes; ++heroId)
        coveredSetup(pool, *gpGame->GetHero(THeroID(heroId)), used);
    for (unsigned boatId = 0; boatId < gpGame->boatPool.size(); ++boatId)
        coveredSetup(pool, gpGame->boatPool[boatId], used);
    for (int slot = 0; slot < limit; ++slot)
        if (!used[slot])
            return slot;
    return -1;
}

bool canPlaceBand()
{
    return nextSetup(BandSetup) >= 0;
}

bool setUpBand(ExtraInfoUnion& info, const char* message, int artifact)
{
    const int index = nextSetup(BandSetup);
    if (index < 0)
        return false;
    std::vector<MonsterData>& list = gpGame->worldMap.CustomMonsterList;
    MonsterData words;
    memset(words.ResQty,0,sizeof(words.ResQty));
    words.Message = message;
    words.Artifact = TArtifact(artifact);
    if (index == list.size())
        list.push_back(words);
    else
        list[index] = words;
    info.monster_info.index = index;
    info.monster_info.custom = 1;
    return true;
}

static bool setUpPile(ExtraInfoUnion& info)
{
    const int index = nextSetup(PickupSetup);
    if (index < 0)
        return false;
    std::vector<TreasureData>& list = gpGame->worldMap.CustomTreasureList;
    if (index == list.size())
        list.push_back(TreasureData());
    else
        list[index] = TreasureData();
    info.custom_resource_info.index = index;
    info.custom_resource_info.custom = 1;
    return true;
}

bool setUpPlaced(int kind, ExtraInfoUnion& info)
{
    if (kind == CREATURE_BANK) {
        const int index = nextSetup(BankSetup);
        if (index < 0)
            return false;
        // Only the entrance receives the new index. The remaining bits
        // match the empty square used by AddStrObject.
        info.extraInfo = 0xffffffffUL;
        info.creature_bank_info.visited_bits = 0;
        info.creature_bank_info.index = index;
        info.creature_bank_info.empty = 0;
    } else if (!info.IsCustomized()) {
        if (kind == MONSTER)
            return setUpBand(info,"",eArtifactNone);
        if (kind == ARTIFACT || kind == RESOURCE || kind == SPELL_SCROLL)
            return setUpPile(info);
    }
    return true;
}

// Roll after placing the picture and use this very index for saved prizes.
void fillPlacedBank(NewmapCell& entrance, int row)
{
    const int index = entrance.creature_bank_info.index;
    if (index > gpGame->creature_banks.size()) {
        report("The placed bank entrance has no matching reward slot.");
        return;
    }
    type_creature_bank next;
    initialize_creature_bank(next, row, index);
    if (index == gpGame->creature_banks.size())
        gpGame->creature_banks.push_back(next);
    else
        gpGame->creature_banks[index] = next;
    updateBankPicture(entrance);
}

bool plainPickup(const ExtraInfoUnion& info)
{
    const std::vector<TreasureData>& list = gpGame->worldMap.CustomTreasureList;
    const unsigned index = info.get_custom_index();
    return !info.IsCustomized() || index >= list.size() ||
           (list[index].Message.empty() && !list[index].HasCustomGuardians);
}

// Answer a guild question or report the already committed forecast
// without sampling a new creature or exposing other players' rosters.
static bool prediction(const hero& who, const char* next, CalendarPlanResult& answer)
{
    std::auto_ptr<CalendarPlan> snapshot(new CalendarPlan);
    CalendarPlan& plan = *snapshot;
    memset(&plan, 0, sizeof(plan));
    plan.phase = CalendarDrawSample;
    CalendarStory& story = plan.story;
    story.requested = true;
    story.female = who.get_sex() == eSexFemale;
    strncpy(story.hero,who.name,sizeof(story.hero)-1);
    if (next)
        strncpy(story.forecast,next,sizeof(story.forecast)-1);
    Listener listener;
    for (bool more = firstListener(onCalendarPlan,listener); more; more = nextListener(listener)) {
        memset(&answer,0,sizeof(answer));
        if (emitOne(listener,plan,answer) && activeListener(listener) && answer.message[0])
            return true;
    }
    return false;
}

static bool inspect(hero& who, const char* subject, ScreenCommand& e, ScreenCommandResult& r, Listener& listener)
{
    e.device = InputRight;
    e.down = true;
    e.slot = e.digit = -1;
    e.actor = -1;
    e.player = who.playerOwner;
    e.hero = who.id;
    e.sight.rank = who.SSLevel[eSecSkillMysticism];
    e.sight.mana = who.mana;
    e.sight.radius = who.GetVisibility();
    e.sight.female = who.get_sex() == eSexFemale;
    strncpy(e.sight.hero,who.name,sizeof(e.sight.hero)-1);
    strncpy(e.sight.subject,subject,sizeof(e.sight.subject)-1);
    screenModifiers(e,0);
    return screenCommand(e,r,listener);
}

static int skillPicture(const hero* who)
{
    return 3*eSecSkillMysticism+2+who->SSLevel[eSecSkillMysticism];
}

// Declining the question still consumes the guild click.
bool inspectGuild(town& city)
{
    if (!handles(onScreenCommand) || city.playerOwner != gpGame->GetLocalPlayerGamePos())
        return false;
    hero* who = gpGame->GetHero(city.occupyingHero >= 0 ? city.occupyingHero : city.garrisonHero);
    if (!who || unsigned(who->id) >= kNumHeroes || who->playerOwner != city.playerOwner)
        return false;
    ScreenCommand e = {0};
    e.screen = TownScreen;
    e.role = TargetGuild;
    e.sight.guild = city.mageLevel;
    e.sight.town = city.townType;
    ScreenCommandResult r = {0};
    Listener listener;
    if (!inspect(*who,city.cName.c_str(),e,r,listener))
        return false;
    if (r.action != RequestInspect)
        return r.action == RequestConsume;
    const MemoryActor actor = MemoryActor::forHero(who->id,who->playerOwner);
    std::vector<type_dialog_resource> pictures;
    addPicture(pictures,RES_SECONDARY_SKILL,skillPicture(who));
    addPicture(pictures,RES_BUILDING_TT_0+city.townType,r.inspect.levels-1);
    addPicture(pictures,RES_MANA,-r.inspect.mana);
    if (!showPictures(r.notice,pictures,true))
        return true;
    if (!actor.current() || !activeListener(listener) || who->mana != e.sight.mana ||
        who->SSLevel[eSecSkillMysticism] != e.sight.rank || gpGame->GetLocalPlayerGamePos() != e.player ||
        city.townType != e.sight.town ||
        city.playerOwner != e.player || city.mageLevel != e.sight.guild ||
        (city.occupyingHero >= 0 ? city.occupyingHero : city.garrisonHero) != e.hero)
        return true;
    CalendarPlanResult answer = {0};
    if (!prediction(*who,NULL,answer))
        return true;
    const int levels = r.inspect.levels;
    who->mana -= r.inspect.mana;
    if (r.inspect.movement)
        who->currMobility = 0;
    pictures.clear();
    for (int level = 0; level < levels; ++level)
        for (int j = 0; j < 5-level+(city.townType == eTownTower); ++j) {
            int spell = city.townSpells[level][j];
            if (pendingResearch(city,level,j) || unsigned(spell) >= kNumSpells)
                continue;
            if (pictures.size() == 8) {
                showPictures(answer.message,pictures,false,EightPictures);
                if (!actor.current() || !activeListener(listener))
                    return true;
                pictures.clear();
            }
            addPicture(pictures,RES_SPELL,spell);
        }
    showPictures(answer.message,pictures,false,EightPictures);
    return true;
}

bool inspectEnemy(hero* who, int target)
{
    if (!handles(onScreenCommand) || !who || unsigned(who->id) >= kNumHeroes || unsigned(target) >= kNumHeroes ||
        who->playerOwner != gpGame->GetLocalPlayerGamePos())
        return false;
    hero* enemy = gpGame->GetHero(THeroID(target));
    if (!enemy || unsigned(enemy->playerOwner) >= kNumPlayers || gpGame->OnSameTeam(enemy->playerOwner,who->playerOwner))
        return false;
    if (who->mapZ != enemy->mapZ)
        return false;
    const int x = who->mapX-enemy->mapX, y = who->mapY-enemy->mapY;
    ScreenCommand e = {0};
    e.screen = AdventureScreen;
    e.role = TargetEnemyHero;
    e.sight.dist2 = x*x+y*y;
    e.sight.subjectFemale = enemy->get_sex() == eSexFemale;
    ScreenCommandResult r = {0};
    Listener listener;
    if (!inspect(*who,enemy->name,e,r,listener))
        return false;
    if (r.action != RequestInspect)
        return r.action == RequestConsume;
    const MemoryActor actor = MemoryActor::forHero(who->id,who->playerOwner);
    const MemoryActor viewer = MemoryActor::forHero(target,enemy->playerOwner);
    std::vector<type_dialog_resource> pictures;
    addPicture(pictures,RES_SECONDARY_SKILL,skillPicture(who));
    addPicture(pictures,RES_MANA,-r.inspect.mana);
    if (!showPictures(r.notice,pictures,true))
        return false;
    if (!actor.current() || !viewer.current() || !activeListener(listener) || who->mana != e.sight.mana ||
        who->SSLevel[eSecSkillMysticism] != e.sight.rank || who->GetVisibility() != e.sight.radius ||
        gpGame->GetLocalPlayerGamePos() != e.player || gpGame->OnSameTeam(enemy->playerOwner,e.player) ||
        who->mapZ != enemy->mapZ || who->mapX-enemy->mapX != x || who->mapY-enemy->mapY != y)
        return true;
    who->mana -= r.inspect.mana;
    if (gpMouseManager)
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    viewHero(enemy);
    return true;
}

static void page(std::string& list)
{
    if (list.size())
        NormalDialog(list.c_str(),NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
    list = "";
}

static void line(std::string& list, const char* name)
{
    if (!name || !name[0])
        return;
    if (list.size()+strlen(name)+1 > 480)
        page(list);
    list += name;
    list += "\n";
}

void inspectHero(hero* enemy)
{
    // Inspect from the current hero's perspective. No equipment or
    // troop controls are exposed for another player's hero.
    char row[320];
    sprintf(row,"{%s}\nLevel %d   Experience %d\nAttack %d   Defense %d   Power %d   Knowledge %d\nMana %d/%d   Luck %d   Morale %d",
        enemy->name,enemy->Level,enemy->experience,enemy->GetPrimarySkill(0),enemy->GetPrimarySkill(1),
        enemy->GetPrimarySkill(2),enemy->GetPrimarySkill(3),enemy->mana,enemy->GetMaxMana(),
        enemy->GetLuck(NULL,false,true),enemy->GetMorale(NULL,false,true));
    std::string list;
    line(list,row);
    line(list,"{Army}");
    int i;
    for (i = 0; i < 7; ++i) {
        int unit = enemy->heroArmy.armies[i], count = enemy->heroArmy.numTroops[i];
        if (unitAvailable(unit) && count > 0) {
            sprintf(row,"%d %.240s",count,GetArmyName(TCreatureType(unit),count));
            line(list,row);
        }
    }
    line(list,"{Skills}");
    for (i = 0; i < kNumSecSkills; ++i)
        if (enemy->SSLevel[i]) {
            sprintf(row,"%.240s %d",akSSkillTraits[i].m_name,enemy->SSLevel[i]);
            line(list,row);
        }
    line(list,"{Equipment}");
    for (i = 0; i < kNumArtifactSlots; ++i) {
        int id = enemy->get_artifact(TArtifactSlot(i)).type;
        if (unsigned(id) < kNumArtifactTypes)
            line(list,akArtifactTraits[id].m_name);
    }
    line(list,"{Spells}");
    for (i = 0; i < kNumSpells; ++i)
        if (enemy->SpellIsAvailable(i))
            line(list,akSpellTraits[i].m_name);
    page(list);
}

// On the second day of a week the first hero with Mysticism tells what the next
// one brings.
void revealWeek(int player)
{
    if (!weekly() || !gpGame->IsLocalHuman(player))
        return;
    const int week = (gpGame->get_current_turn()-1)/7+1;
    if (read(WeekSchedule,PlayerLastWeek+player) == week)
        return;
    const playerData& p = gpGame->player[player];
    if (unsigned(p.numHeroes) > playerData::HERO_SLOT_COUNT)
        return;
    std::auto_ptr<CalendarPlan> snapshot(new CalendarPlan);
    CalendarPlan& e = *snapshot;
    memset(&e,0,sizeof(e));
    e.phase = CalendarDrawSeer;
    e.weekday = gpGame->day;
    for (int i = 0; i < p.numHeroes; ++i)
        if (unsigned(p.heroes[i]) < kNumHeroes)
            e.ranks[i] = gpGame->GetHero(p.heroes[i])->SSLevel[eSecSkillMysticism];
    CalendarPlanResult choice = {0};
    Listener listener;
    for (bool more = firstListener(onCalendarPlan,listener); more; more = nextListener(listener)) {
        memset(&choice,0,sizeof(choice));
        if (emitOne(listener,e,choice) && choice.reader && activeListener(listener))
            break;
    }
    // Zero defers the reading to another day. A negative answer records
    // an empty search so recruiting a hero later cannot repeat the draw.
    if (!choice.reader)
        return;
    store(WeekSchedule,PlayerLastWeek+player,week);
    if (choice.reader < 0 || choice.reader > p.numHeroes || !e.ranks[choice.reader-1])
        return;
    hero* who = gpGame->GetHero(p.heroes[choice.reader-1]);
    if (!refreshForecast())
        return;
    int kind = read(WeekSchedule,Next), subject = read(WeekSchedule,Predicted);
    CalendarResult next = {{0}};
    if (!describe(kind,subject,week,next))
        return;
    store(WeekSchedule,Seer+player,who->id+1 | kind<<8 | subject<<12);
    CalendarPlanResult answer = {0};
    if (prediction(*who,next.forecast,answer)) {
        std::vector<type_dialog_resource> pictures;
        addPicture(pictures,RES_SECONDARY_SKILL,skillPicture(who));
        if (kind == CalendarKindResource)
            addPicture(pictures,subject,0);
        else
            addPicture(pictures,RES_MONSTER,subject);
        showPictures(answer.message,pictures,false);
    }
}

} // namespace Era
