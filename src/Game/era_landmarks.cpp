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
#include "era_dialog.h"
#include "era_conversion.h"
#include "era_sorcery.h"
#include "era_cave.h"
#include "era_abyss.h"
#include "era_cells.h"
#include "era_site_battle.h"
#include "era_commanders.h"
#include "era_creatures.h"
#include "era_landmarks.h"
#include "era_rule_sites.h"
#include "era_visits.h"
#include "era_before_battle.h"
#include "module_memory.h"
#include "era_changes.h"
#include "era_generation.h"
#include "army.h"
#include "cmbtmgr.h"
#include "era_sites.h"
#include "era_sphinx.h"
#include "era_wog_text.h"
#include "era_skills.h"
#include "era_career.h"
#include "era_options.h"
#include "era_night.h"
#include "era_ranks.h"
#include "era_repairs.h"
#include "advmgr.h"
#include "adventuremapwindow.h"
#include "towngatewindow.h"
#include "spelldefs.h"
#include "objecttype.h"
#include "textresource.h"
#include "resourcemanager.h"
#include "expansion.h"
#include "philai.h"
#include "soundmgr.h"
#include "era_dialog.h"
#include "era_window.h"
#include "era_human_ai.h"
#include "era_inventory.h"
#include "era_relics.h"
#include "era_rule_orders.h"
#include "events.h"
#include "bridge.h"
#include <strstream>
#include <map>
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

void do_monster_join_dialog(hero* inHero, TCreatureType type, int amount);
void do_monster_join_dialog(hero* inHero, armyGroup& monsters, bool leaveGuards);

namespace Era {
// Authored Pyramid subtypes keep their original numbers. Ordinary services
// have a separate address space indexed by the game's map object type.
// Keep a full byte per object ID in the save layout as the catalog grows.
enum { FirstService = 100, ServiceSlots = 256, SiteCount = FirstService+MAX_EVENT_TYPE };
static LandmarkResult s_places[SiteCount];
static int s_attached[MAX_EVENT_TYPE];
static char s_services[MAX_EVENT_TYPE][65];
static int s_supplies[3], s_prayerSite, s_penaltySite;
static bool s_lendsMastery;

// These repeatable entrances remain in place after their normal visit.
// Never offer a guard, a pickup, a vehicle or a transport link here.
static int objectFor(int attach)
{
    switch (attach) {
    case SiteAttachMagicWell: return MAGIC_WELL;
    case SiteAttachFountainOfFortune: return FOUNTAIN_OF_FORTUNE;
    case SiteAttachMarketOfTime: return MARKET_OF_TIME;
    case SiteAttachArena: return ARENA;
    case SiteAttachBlackMarket: return BLACK_MARKET;
    case SiteAttachBuoy: return BUOY;
    case SiteAttachMarlettoTower: return DEFENSE_TOWER;
    case SiteAttachFaerieRing: return FAERIE_RING;
    case SiteAttachFountainOfYouth: return FOUNTAIN_OF_YOUTH;
    case SiteAttachGardenOfRevelation: return GARDEN_OF_REVELATION;
    case SiteAttachHillFort: return HILL_FORT;
    case SiteAttachHutOfMagi: return HUT_OF_MAGI;
    case SiteAttachIdolOfFortune: return IDOL_OF_FORTUNE;
    case SiteAttachLibrary: return LIBRARY;
    case SiteAttachSchoolOfMagic: return MAGIC_SCHOOL;
    case SiteAttachMagicSpring: return MAGIC_SPRING;
    case SiteAttachMercenaryCamp: return MERC_CAMP;
    case SiteAttachMermaid: return MERMAID;
    case SiteAttachMysticalGarden: return MYSTICAL_GARDEN;
    case SiteAttachOasis: return OASIS;
    case SiteAttachObservatory: return OBSERVATORY;
    case SiteAttachPillarOfFire: return PILLAR_OF_FIRE;
    case SiteAttachSchoolOfPower: return POWER_SCHOOL;
    case SiteAttachRallyFlag: return RALLY_FLAG;
    case SiteAttachStables: return STABLES;
    case SiteAttachTemple: return TEMPLE;
    case SiteAttachThievesDen: return THIEVES_DEN;
    case SiteAttachTradingPost: return TRADING_POST;
    case SiteAttachLearningStone: return TRAINING_GROUNDS;
    case SiteAttachTreeOfKnowledge: return TREE_OF_KNOWLEDGE;
    case SiteAttachUniversity: return UNIVERSITY;
    case SiteAttachSchoolOfWar: return WAR_SCHOOL;
    case SiteAttachWaterWheel: return WATER_WHEEL;
    case SiteAttachWateringHole: return WATERING_HOLE;
    case SiteAttachWindmill: return WINDMILL;
    }
    return NOTHING;
}

static int serviceSite(int object)
{
    return unsigned(object) < MAX_EVENT_TYPE && s_services[object][0] && plugins() ? FirstService+object : 0;
}

bool attachedLandmark(int object, bool replace)
{
    const int site = serviceSite(object);
    return site && (s_places[site].replace != 0) == replace;
}

bool ownsAttachment(int attach, const char* module)
{
    const int object = objectFor(attach);
    return object && !strcmp(module,s_services[object]);
}

static int visitSite(const Visit& e)
{
    return e.attach ? FirstService+objectFor(e.attach) : e.site;
}

static Field stateField(int site)
{
    return site < FirstService ? LandmarkState : AttachedState;
}

static Field rollField(int site)
{
    return site < FirstService ? LandmarkRoll : AttachedRoll;
}

static Field dayField(int site)
{
    return site < FirstService ? LandmarkDay : AttachedDay;
}

static int personal(int heroId, int site)
{
    if (site >= FirstService)
        return (heroId * ServiceSlots + site - FirstService) * 8;
    return (heroId * 100 + site) * 8;
}

// Most visits belong to a hero across all copies of the building.
// Player records instead belong to a player at a particular entrance.
// The first 100 LandmarkRoll keys are reserved for shared stock. The
// first LandmarkDay rows track the AI's free Town Portal destinations
// and the offers its heroes could not take today.
enum { ArrivalRows = kNumHeroes*MAX_TOWNS_ON_MAP, RouteRows = ArrivalRows+kNumHeroes*100 };

static int declinedOffer(int id, int site)
{
    if (site >= FirstService)
        return id*ServiceSlots + site - FirstService;
    return ArrivalRows+id*100+site;
}

static int localRecord(int heroId, int instance, bool service)
{
    return personal(kNumHeroes,service ? FirstService : 0) + instance * kNumHeroes + heroId;
}

void clearLandmarkHistory(int heroId)
{
    for (int i = 0; i < FirstService*8; ++i)
        store(PersonalState,personal(heroId,0)+i,0);
    bool local = false;
    for (int site = FirstService; site < SiteCount; ++site) {
        if (!s_places[site].name[0])
            continue;
        for (int slot = 0; slot < 8; ++slot)
            store(AttachedPersonal,personal(heroId,site)+slot,0);
        store(AttachedDay,declinedOffer(heroId,site),0);
        if (s_places[site].localSlot)
            local = true;
    }
    // The local rows follow the global hero records. Per-player history
    // and stock belong to the entrance and survive a hero replacement.
    if (local)
        for (int instance = 0; instance < gpGame->worldMap.Objects.size(); ++instance)
            store(AttachedPersonal,localRecord(heroId,instance,true),0);
}

struct VisitRecord {
    Field field;
    int index;
};

static VisitRecord visitRecord(int heroId, int player, int site, const type_point& point, int i)
{
    const bool service = site >= FirstService;
    VisitRecord record = {service ? AttachedPersonal : PersonalState, personal(heroId,site)+i};
    if (point.x < 0 || point.y < 0)
        return record;
    if (s_places[site].playerRecords && i<2) {
        record.field = i ? rollField(site) : dayField(site);
        const int base = service ? (i ? FirstService+ServiceSlots : kNumHeroes*ServiceSlots) : (i ? 100 : RouteRows);
        record.index = tile(point)*8 + player + base;
    } else if (s_places[site].localSlot == i + 1) {
        // The extra personal row belongs to this hero at this entrance.
        const int instance = gpGame->get_cell(point)->object_type_index;
        if (instance >= 0)
            record.index = localRecord(heroId,instance,service);
    }
    return record;
}

static VisitRecord visitRecord(const Visit& e, int i)
{
    return visitRecord(e.hero,e.player,visitSite(e),type_point(e.x,e.y,e.z),i);
}

// Older saves contain just the day and always penalize one point.
// Store only the loss above one in the adjacent cell. Equipment changes
// and level gains keep their full permanent values during recovery.
static int penaltyDay(int id)
{
    return personal(id,s_penaltySite) + s_places[s_penaltySite].penaltySlot - 1;
}

bool recordPowerLoss(const hero& who, int amount)
{
    if (!s_penaltySite || unsigned(who.id) >= kNumHeroes || amount < 1 || amount > 255)
        return false;
    const int key = penaltyDay(who.id);
    store(PersonalState,key,gpGame->get_current_turn());
    store(PersonalState,key+1,amount-1);
    return true;
}

int dailyPower(const hero* who, int base)
{
    if (s_penaltySite && who && base > 1 && gpGame && plugins() && unsigned(who->id) < kNumHeroes &&
        who == gpGame->GetHero(who->id)) {
        const int key = penaltyDay(who->id);
        const int day = read(PersonalState,key);
        if (day > 0 && day == gpGame->get_current_turn()) {
            const int extra = read(PersonalState,key+1);
            return max(1,base - 1 - (unsigned(extra) < 255 ? extra : 0));
        }
    }
    return base;
}

static int prayerOf(const hero* who)
{
    int spell = who && s_prayerSite ? read(PersonalState, personal(who->id,s_prayerSite)) : 0;
    return spell >= eSpellShield && spell <= eSpellCounterstroke ? spell : 0;
}

// The hero screen asks for this reminder before opening the curse cup.
void recallPrayer(const hero* who)
{
    PrayerRecall e = {prayerOf(who)};
    PrayerRecallResult r = {{0}};
    if (handles(onPrayerRecall) && e.spell && emit(e, r) && r.message[0])
        NormalDialog(r.message, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}

// These are keys in the map's existing personal state. The rules choose
// which fountain to offer, to whom, and in what order.
static int charges(int id, int site, bool spent)
{
    const int value = spent || !site ? 0 : read(PersonalState, personal(id, site));
    return max(0,value);
}

void BattlePreparation::describeBlessings(BattlePrepare& e) const
{
    for (int side = 0; side < 2; ++side) {
        const Blessing& d = m_blessing[side];
        BattleLeader& leader = e.leaders[side];
        leader.id = -1;
        if (d.id < 0 || d.restored)
            continue;
        hero* h = gpGame->GetHero(THeroID(d.id));
        if (!h || h->id != d.id || h->playerOwner != d.owner)
            continue;
        leader.id = d.id;
        leader.human = gpGame->IsHuman(d.owner);
        leader.female = h->get_sex() != eSexMale;
        strncpy(leader.hero, h->name, sizeof leader.hero - 1);
        leader.prayer = prayerOf(h);
        if (leader.prayer)
            strncpy(leader.spellName, akSpellTraits[leader.prayer].m_name, sizeof leader.spellName - 1);
        for (int slot = 0; slot < SupplySlots; ++slot)
            leader.supplies[slot] = charges(d.id,s_supplies[slot],d.spent[slot]);
    }
}

static bool blessingIcon(const Picture& icon)
{
    return (icon.kind <= 0 && icon.id == 0) ||
           ((icon.kind == RES_GOOD_LUCK || icon.kind == RES_GOOD_MORALE ||
            (icon.kind >= RES_PRIMARY_SKILL_ATTACK && icon.kind <= RES_MANA)) &&
            icon.id >= 0 && icon.id <= 32767);
}

bool BattlePreparation::offer(const Listener& listener, const BattlePrepare& e, const BattlePrepareResult& r)
{
    if (r.notice[0]) {
        const int left = e.leaders[0].prayer, right = e.leaders[1].prayer;
        if (!(e.leftHuman || e.rightHuman) || (!left && !right))
            return false;
        NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT, -1, -1, RES_SPELL, left ? left : right,
                     left && right ? RES_SPELL : -1, right, -1, 0, -1, 0);
        return true;
    }
    if (!r.fountain)
        return true;
    const BattleLeader& leader = e.leaders[r.recipient];
    const int index = s_places[r.fountain].supplySlot - 1;
    if (unsigned(index) >= SupplySlots || s_supplies[index] != r.fountain || leader.id < 0)
        return false;
    Blessing& d = m_blessing[r.recipient];
    const int count = leader.supplies[index];
    if (!count || d.id != leader.id || d.spent[index] || d.restored)
        return false;
    const Picture* p = r.pictures;
    if (!blessingIcon(p[0]) || !blessingIcon(p[1]) || !blessingIcon(p[2]))
        return false;
    const MemoryActor before = MemoryActor::forHero(d.id, d.owner);
    if (r.prompt[0]) {
        NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, p[0].kind ? p[0].kind : -1, p[0].id,
                     p[1].kind ? p[1].kind : -1, p[1].id, -1, 0, p[2].kind ? p[2].kind : -1, p[2].id);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return true;
    }
    if (!activeListener(listener) || !before.current() || s_current != this ||
        charges(d.id, r.fountain, d.spent[index]) != count)
        return false;
    hero* h = gpGame->GetHero(THeroID(d.id));
    if (!h || h->id != d.id || h->playerOwner != d.owner)
        return false;
    store(PersonalState, personal(d.id, r.fountain), count - 1);
    d.spent[index] = true;
    for (int i = 0; i < 4; ++i) {
        const int gain = min(r.change[i], max(0, primaryLimit() - h->GetStoredPrimarySkill(i)));
        d.stats[i] += gain;
        h->AdjustPrimarySkill(i, gain);
    }
    if (r.morale)
        h->moraleBonus = r.morale;
    if (r.luck)
        h->luckBonus = r.luck;
    if (r.sealMana && d.sealed < 0) {
        d.sealed = h->mana;
        h->mana = 0;
    }
    return true;
}

// Keep new levels and earned mana. Morale and luck use the game's ordinary
// adventure bonuses, which expire when the battle ends.
void BattlePreparation::restoreBlessing(int side)
{
    Blessing& d = m_blessing[side];
    if (d.id < 0 || d.restored)
        return;
    d.restored = true;
    hero* h = gpGame->GetHero(THeroID(d.id));
    if (!h || h->id != d.id || (h->playerOwner >= 0 && h->playerOwner != d.owner))
        return;
    for (int i = 0; i < 4; ++i)
        if (d.stats[i])
            h->AdjustPrimarySkill(i, -d.stats[i]);
    if (d.sealed >= 0)
        h->mana = short(min(SHRT_MAX, h->mana + d.sealed));
    if (handles(onChestCurse))
        store(ChestHex, d.id, 0);
    if (handles(onPrayer) && s_prayerSite)
        store(PersonalState, personal(d.id,s_prayerSite), 0);
}

void castPrayers(combatManager& battle)
{
    if (!handles(onPrayer))
        return;
    for (int side = 0; side < 2; ++side) {
        const hero* who = battle.Heroes[side];
        const int spell = prayerOf(who);
        if (!who || !spell)
            continue;
        // The old PrayerGroup save field stays reserved. A second attempt
        // can have different heroes, equipment and stack positions.
        Prayer e = {side, 0, spell, battle.m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND};
        e.recanter = who->IsWieldingArtifact(eArtifactRecantersCloak);
        e.inhibition = who->IsWieldingArtifact(eArtifactOrbOfInhibition) ||
            (battle.Heroes[1-side] && battle.Heroes[1-side]->IsWieldingArtifact(eArtifactOrbOfInhibition));
        e.dragons = who->IsWieldingArtifact(eArtifactPowerOfTheDragonFather);
        e.vulnerability = who->IsWieldingArtifact(eArtifactOrbOfVulnerability);
        for (e.stack = 0; e.stack < battle.numArmies[side]; ++e.stack) {
            army& team = battle.Armies[side][e.stack];
            if (team.numTroops <= 0 || unsigned(team.armyType) >= kNumCreatureAndSiegeWeaponTypes)
                continue;
            e.unit = team.armyType;
            PrayerResult r = {0};
            if (emit(e,r) && r.duration &&
                battle.ValidSpellTargetArmy(SpellID(spell), side, &team, true, combatManager::eCasterHero))
                team.SetSpellInfluence(e.spell, r.duration, TSkillMastery(r.mastery), NULL);
        }
    }
}


// A single module owns each ordinary service, including its initial
// state, quotes and all continuations. Listener priority breaks ties.
static void configureServices()
{
    for (int attach = SiteAttachMagicWell; attach <= SiteAttachWindmill; ++attach) {
        const int object = objectFor(attach);
        if (!object)
            continue;
        Landmark e = {0,object,0,handles(onMithrilFind),attach};
        Listener listener;
        for (bool more = firstListener(onLandmark,listener); more; more = nextListener(listener)) {
            LandmarkResult r = {{0}};
            if (!emitOne(listener,e,r) || r.attach != attach || !r.name[0])
                continue;
            if (!subscribed(onVisit,listener.module)) {
                rejectRequest(listener,"attached landmark needs a visit handler");
                continue;
            }
            if (r.weekly || r.monthly || r.lessons || r.riddles || r.species || r.artifactOrders ||
                r.prayer || r.penaltySlot || r.supplySlot || r.supply.size) {
                rejectRequest(listener,"this landmark service needs a WoG map subtype");
                continue;
            }
            s_places[FirstService+object] = r;
            strcpy(s_services[object],listener.module);
            if (r.lendsMastery)
                s_lendsMastery = true;
            break;
        }
    }
}

void configureLandmarks()
{
    memset(s_places, 0, sizeof(s_places));
    memset(s_attached, 0, sizeof(s_attached));
    memset(s_services, 0, sizeof(s_services));
    memset(s_supplies, 0, sizeof(s_supplies));
    s_prayerSite = s_penaltySite = 0;
    s_lendsMastery = false;
    configureJournal();
    configureAbyss();
    if (!handles(onLandmark))
        return;
    for (int i = 1; i < FirstService; ++i) {
        Landmark e = {i, PYRAMID, i, handles(onMithrilFind)};
        emit(e, s_places[i]);
        if (!s_places[i].name[0])
            continue;
        if (s_places[i].lendsMastery)
            s_lendsMastery = true;
        const LandmarkResult& place = s_places[i];
        if (!place.playerRecords && place.localSlot != 1) {
            if (place.prayer && !s_prayerSite)
                s_prayerSite = i;
            else if (place.supplySlot && !s_supplies[place.supplySlot-1])
                s_supplies[place.supplySlot-1] = i;
        }
        const int penalty = place.penaltySlot;
        if (penalty && !s_penaltySite && (!place.playerRecords || penalty > 2) &&
            (penalty > 1 || (!place.supplySlot && !place.prayer)) &&
            place.localSlot != penalty && place.localSlot != penalty + 1)
            s_penaltySite = i;
        const int attachment = objectFor(place.attach);
        if ((attachment == MAGIC_WELL || attachment == FOUNTAIN_OF_FORTUNE || attachment == MARKET_OF_TIME) &&
            !s_attached[attachment])
            s_attached[attachment] = i;
    }
    configureServices();
}

bool isSphinx(const NewmapCell* cell)
{
    return cell && cell->type == PYRAMID && unsigned(cell->objectIndex) < 100 &&
        s_places[cell->objectIndex].riddles != 0;
}

// These are the object types that the game and WoGify can initialize.
void readLandmarks(NewfullMap& map)
{
    TSpreadsheetResource* rows = ResourceManager::ExpansionSheet("zobjcts.txt");
    if (!rows)
        return;
    const std::string mirror = mirrorTemplate();
    for (int i = 1; i < rows->GetNumberOfRows(); ++i) {
        if (!rows->GetNumberOfColumns(i))
            continue;
        const char* line = rows->GetRow(i)[0];
        int kind, id;
        if (sscanf(line, "%*s %*s %*s %*s %*s %d %d", &kind, &id) != 2 ||
            !((kind == PYRAMID && id > 0 && id < 100) || (kind == GARRISON && (id == 2 || id == 3)) ||
              (kind == CREATURE_GENERATOR_1 && id>=80 && id<=100) ||
              (kind == CREATURE_BANK && id>=11 && id<=20) ||
              (kind == TREASURE_CHEST && id>=1 && id<=10) || (kind == RESOURCE && id == ABANDONED) ||
              // Complete starts with the Centaur's Axe. WoG also places the
              // spellbook (script 78), the Grail and war machines on the map.
              (kind == ARTIFACT && (id == eArtifactSpellbook ||
                  (id >= eArtifactHolyGrail && id <= eArtifactFirstAidTent) ||
                  (id >= 141 && id < kNumArtifactTypes))) ||
              (kind == MONSTER && id>=150 && id<kNumCreatureAndSiegeWeaponTypes)))
            continue;
        if (kind == PYRAMID && id == 66 && !mirror.empty())
            line = mirror.c_str();
        TObjectType object;
        std::istrstream input(line);
        input >> object;
        if (object.getType() == kind && object.getExtra() == id)
            map.m_objectTypeTemplates[kind].push_back(CObjectType(object));
    }
    delete rows;
}

static int subtype(const NewmapCell* cell)
{
    if (!cell)
        return 0;
    if (cell->type != PYRAMID)
        return unsigned(cell->type) < MAX_EVENT_TYPE ? s_attached[cell->type] : 0;
    const int id = cell->objectIndex;
    return id > 0 && id < FirstService && s_places[id].name[0] ? id : 0;
}

void describeLandmark(LandmarkView& e, const NewmapCell& cell, const hero* who, const type_point& point)
{
    const int service = serviceSite(cell.type);
    const int site = service ? service : subtype(&cell);
    e.site = service ? 0 : site;
    e.attach = service ? s_places[service].attach : SiteAttachNone;
    if (!site)
        return;
    e.randomMap = generatedMap();
    e.day = gpGame->get_current_turn();
    e.week = (e.day-1)/7+1;
    e.seen = cell.type == PYRAMID && cell.PlayerKnowsCell(gpGame->GetLocalPlayerGamePos());
    e.guarded = cell.type == PYRAMID && cell.pyramid_is_guarded();
    if (who) {
        e.backpack = who->get_number_in_backpack(true);
        for (int stat = 0; stat < 4; ++stat)
            e.base[stat] = innateSkill(who,stat);
        for (int skill = 0; skill < kNumSecSkills; ++skill)
            e.mastery[skill] = who->SSLevel[skill];
        e.freeSlots = max(0, maxSkills()-learnedSkills(who));
    }
    for (int i = 0; i < 8; ++i) {
        e.state[i] = point.x < 0 ? 0 : read(stateField(site), tile(point)*8 + i);
        if (who && unsigned(who->playerOwner) < kNumPlayers) {
            const VisitRecord record = visitRecord(who->id,who->playerOwner,site,point,i);
            e.personal[i] = read(record.field,record.index);
        }
    }
}

// Ordinary Pyramids keep their native valuation. An inactive extension
// refuses entry, so never plan a fight with imaginary Pyramid guards there.
bool landmarkValue(i32& value, const hero& visitor, const NewmapCell& cell, const type_point& point)
{
    const int service = serviceSite(cell.type);
    if (!service && (!plugins() || cell.type != PYRAMID || !cell.objectIndex || isSphinx(&cell)))
        return false;
    const int site = service ? service : subtype(&cell);
    if (!site || read(dayField(site),declinedOffer(visitor.id,site))==gpGame->get_current_turn()) {
        value = 0;
        return true;
    }
    AdventureQuery e = {{{0}}};
    AdventureQueryResult r = {0};
    if (s_places[site].portal) {
        TownChoice destination;
        e.landmark.canTravel = mirrorDestination(visitor,destination);
    }
    if (!queryAdventure(e,r,&visitor,cell,point)) {
        value = 0;
        return service && s_places[site].replace;
    }
    value = service ? max(0,r.value) : r.value;
    return true;
}

bool landmarkHint(char* buffer, const NewmapCell* cell, const hero* who, const char* separator)
{
    const int service = cell ? serviceSite(cell->type) : 0;
    if (!service && cell && Rules::siteName(buffer, *cell))
        return true;
    const int site = service ? service : subtype(cell);
    if (!site || s_places[site].nativeHint || !handles(onLandmark))
        return false;
    NewfullMap& map = gpGame->worldMap;
    type_point point(-1, -1, 0);
    if (unsigned(cell->object_type_index) < map.Objects.size())
        point = map.Objects[cell->object_type_index].get_trigger();
    AdventureQuery e = {{{0}}};
    AdventureQueryResult r = {0};
    e.purpose = separator[0] == '\n' ? 2 : 1;
    strcpy(e.hint,s_places[site].name);
    if (queryAdventure(e,r,who,*cell,point) && r.hint[0] && strlen(r.hint) < 300) {
        // The narrow status line uses a space between the title and the hint.
        const char* text = r.hint;
        const char* gap = strstr(text, "\n\n");
        buffer[0] = 0;
        if (gap) {
            strncat(buffer, text, gap - text);
            strcat(buffer, separator);
            text = gap + 2;
        }
        strcat(buffer, text);
        return true;
    }
    strcpy(buffer, s_places[site].name);
    if (s_places[site].hint[0]) {
        strcat(buffer, separator);
        strcat(buffer, s_places[site].hint);
    }
    return true;
}

int innateSkill(const hero* who, int skill)
{
    return who->GetStoredPrimarySkill(skill) - equippedBonus(*who,skill);
}

// Mushrooms change the mastery used when casting. Teaching, forgetting
// and equipment continue to operate on the hero's own skill slots.
int schoolMastery(const hero* who, int skill)
{
    const int rank = who->SSLevel[skill];
    if (rank>=eMasteryExpert || !s_lendsMastery || !gpGame || !plugins() || unsigned(who->id)>=kNumHeroes)
        return rank;
    const int until = read(BorrowedSkill,who->id*kNumSecSkills+skill);
    return until && until>gpGame->get_current_turn() ? eMasteryExpert : rank;
}

void expireSkills()
{
    if (!s_lendsMastery)
        return;
    const int day = gpGame->get_current_turn();
    for (int h = 0; h < kNumHeroes; ++h)
        for (int i = 0; i < 4; ++i) {
            const int key = h*kNumSecSkills+eSecSkillSchoolOfFireMagic+i;
            if (read(BorrowedSkill,key) <= day)
                store(BorrowedSkill,key,0);
        }
}

// HE:C with 14 numbers: the window of a garrison with these stacks on the other
// side. What the player leaves there is gone.
static void hireArmy(hero* who, const VisitResult& r)
{
    armyGroup troops;
    troops.Initialize();
    for (int i = 0; i < 7; ++i)
        if (r.hired[i] > 0) {
            troops.armies[i] = TCreatureType(r.hire[i]);
            troops.numTroops[i] = r.hired[i];
        }
    if (troops.HasCreatures())
        do_monster_join_dialog(who, troops, true);
}

// HE:C2 of the original. A stack that finds no room asks a human what to give
// up; a computer player gives up what it values least.
void joinArmy(hero* who, int type, int count, bool human)
{
    if (addStack(who->heroArmy, type, count, -1))
        return;
    if (human)
        do_monster_join_dialog(who, TCreatureType(type), count);
    else
        AI_join_decision(who, TCreatureType(type), short(count > SHRT_MAX ? SHRT_MAX : count));
}

static int troopsOf(const armyGroup& troops, int type)
{
    for (int i = 0; i < 7; ++i)
        if (troops.armies[i] == type)
            return i;
    return -1;
}

bool describeOrders(TownOrders& e, hero* who, town* city, bool human, bool garrison)
{
    if (!who || !city || unsigned(who->playerOwner) >= kNumPlayers ||
        city->playerOwner != who->playerOwner || unsigned(city->townType) >= kNumTownTypes)
        return false;
    armyGroup& source = city->defenders();
    armyGroup& target = who->heroArmy;
    if (garrison && (&source == &target || (city->garrisonHero >= 0 && source.GetNumArmies() <= 1)))
        return false;
    memset(&e, 0, sizeof(e));
    if (!snapshotWallet(e.wallet, who->playerOwner))
        return false;
    e.guard = garrison ? city->garrisonHero : -1;
    e.choice = -1;
    e.human = human;
    e.garrison = garrison;
    strncpy(e.town, city->cName.c_str(), sizeof(e.town) - 1);
    int i, k;
    for (i = 0; i < 7; ++i) {
        TownOrder& offer = e.offers[i];
        offer.unit = -1;
        int type, count;
        if (garrison) {
            type = source.armies[i];
            count = source.numTroops[i];
        } else {
            int slot = city->population[i+7] > 0 ? i+7 : i;
            type = gDwellingType[city->townType][slot];
            count = city->population[slot];
        }
        if (count < 1 || !unitAvailable(type) || !target.CanJoin(TCreatureType(type)))
            continue;
        const int slot = troopsOf(target, type);
        if (slot >= 0 && target.numTroops[slot] > INT_MAX - count)
            continue;
        offer.unit = type;
        offer.count = count;
        strncpy(offer.name, GetArmyName(TCreatureType(type), count), sizeof(offer.name) - 1);
        if (garrison) {
            int maximum;
            offer.experience = training(source, i, maximum);
            continue;
        }
        for (k = 0; k < 7; ++k) {
            int cost = akCreatureTypeTraits[type].cost[k];
            if (cost < 0 || cost > INT_MAX/count)
                return false;
            offer.unitCost[k] = cost;
        }
    }
    return true;
}

static bool sameOrder(const TownOrders& offered, const TownOrders& current, int i)
{
    const TownOrder& a = offered.offers[i];
    const TownOrder& b = current.offers[i];
    if (a.unit < 0 || a.unit != b.unit || a.count != b.count || a.experience != b.experience ||
        offered.guard != current.guard || offered.wallet.player != current.wallet.player)
        return false;
    for (int k = 0; k < NUM_RESOURCES; ++k)
        if (a.unitCost[k] != b.unitCost[k])
            return false;
    return true;
}

bool fulfillOrder(hero* who, town* city, const TownOrders& e, const TownOrdersResult& r)
{
    const int i = r.selected;
    TownOrders current;
    if (unsigned(i) >= 7 || (e.human && i != e.choice) ||
        !describeOrders(current, who, city, e.human, e.garrison) || !sameOrder(e, current, i) ||
        r.payment.change[NUM_RESOURCES] || !canAdjust(e.wallet, r.payment))
        return false;
    const TownOrder& order = e.offers[i];
    for (int k = 0; k < NUM_RESOURCES; ++k)
        if (r.payment.change[k] != -__int64(order.unitCost[k]) * order.count)
            return false;
    armyGroup& target = who->heroArmy;
    if (e.garrison)
        return city->defenders().Combine(i, target, -1);
    if (!addStack(target, order.unit, order.count, -1))
        return false;
    applyChange(e.wallet, r.payment);
    for (int line=i; line<14; line+=7)
        city->population[line] = short(max(0, int(city->population[line])-order.count));
    return true;
}

town* TownChoice::resolve() const
{
    if (unsigned(id) >= gpGame->townPool.size())
        return 0;
    town* city = gpGame->GetTown(id);
    return city && city->id == id && city->mapX == x && city->mapY == y && city->mapZ == z &&
           city->townType == type && city->playerOwner == owner ? city : 0;
}

bool TownChoice::before(const TownChoice& other) const
{
    if (z != other.z)
        return z < other.z;
    return y != other.y ? y < other.y : x < other.x;
}

// A free portal cannot improve a route to a town this hero already
// reached for free today. Prefer home towns with recruits available.
bool mirrorDestination(const hero& who, TownChoice& chosen)
{
    if (who.flags & hero::HERO_FLAG_IN_BOAT)
        return false;
    int best=-1;
    for (int i=0; i<gpGame->townPool.size(); ++i) {
        const town& t=gpGame->townPool[i];
        if (t.occupyingHero!=eHeroNone || !gpGame->OnSameTeam(who.playerOwner,t.playerOwner) ||
            read(LandmarkDay,who.id*MAX_TOWNS_ON_MAP+i)==gpGame->get_current_turn())
            continue;
        int score=0;
        if (who.playerOwner==t.playerOwner) {
            ++score;
            for (int tier=0; tier<7; ++tier)
                if (t.population[tier]>0 || t.population[tier+7]>0)
                    score+=tier+1;
        }
        if (score>best) {
            TownChoice offer={i,t.mapX,t.mapY,t.mapZ,t.townType,t.playerOwner};
            chosen=offer;
            best=score;
        }
    }
    return best>=0;
}

void mirrorArrival(const hero& who, int townId)
{
    store(LandmarkDay,who.id*MAX_TOWNS_ON_MAP+townId,gpGame->get_current_turn());
}

static void ownTowns(int player, std::vector<TownChoice>& towns)
{
    for (int i = 0; i < gpGame->townPool.size(); ++i) {
        town* city = gpGame->GetTown(i);
        if (city->playerOwner != player || city->id != i || unsigned(city->townType) >= kNumTownTypes)
            continue;
        TownChoice choice = {i, city->mapX, city->mapY, city->mapZ, city->townType, player};
        int at = towns.size();
        towns.push_back(choice);
        for (; at > 0 && choice.before(towns[at-1]); --at)
            towns[at] = towns[at-1];
        towns[at] = choice;
    }
}

static bool townListener(const Listener& owner, Event event, Listener& service)
{
    for (bool more = firstListener(event,service); more; more = nextListener(service))
        if (owner.generation == service.generation && !strcmp(owner.module,service.module))
            return true;
    rejectRequest(owner,"missing town service for this visit");
    return false;
}

static bool quoteOrder(const Listener& service, const TownOrders& e, TownOrdersResult& r)
{
    memset(&r, 0, sizeof(r));
    r.selected = -1;
    r.pictures[0].kind = r.pictures[1].kind = -1;
    return emitOne(service,e,r);
}

// A page retains each town's identity across the question. A computer
// uses the very same stock quotes, trying a transfer if it cannot recruit.
static int pickTown(const Listener& listener, hero* who, Visit& visit, TownChoice& selected)
{
    Listener service, orders;
    if (!townListener(listener,onTownList,service) || !townListener(listener,onTownOrders,orders))
        return VisitReplyRefuse;
    std::vector<TownChoice> owned, towns;
    ownTowns(visit.player, owned);
    for (int mode=visit.memo[1]; mode<=1; ++mode) {
        for (int i=0; i<owned.size(); ++i) {
            TownOrders stock;
            TownOrdersResult price;
            if (!describeOrders(stock,who,owned[i].resolve(),visit.human,mode!=0) ||
                !quoteOrder(orders,stock,price))
                continue;
            if (visit.human ? !price.message[0] : price.selected>=0)
                towns.push_back(owned[i]);
        }
        if (towns.size() || visit.human) {
            visit.memo[1]=mode;
            break;
        }
    }
    if (towns.empty()) {
        if (visit.human)
            NormalDialog("No town can send troops to this army.",NORMAL_DIALOG_DEFAULT);
        return VisitReplyRefuse;
    }
    int start=0;
    for (;;) {
        TownList e = {0};
        const int page=9;
        e.human=visit.human;
        e.count=e.human ? min(page,int(towns.size())-start) : int(towns.size());
        int i;
        for (i=0; e.human && i<e.count; ++i) {
            town* city=towns[start+i].resolve();
            if (!city)
                return VisitReplyRefuse;
            e.towns[i]=city->townType;
            strncpy(e.names[i],city->cName.c_str(),sizeof(e.names[i])-1);
        }
        TownListResult r={{0}};
        r.selected=-1;
        if (!activeListener(service) || !emitOne(service,e,r))
            return VisitReplyRefuse;
        int row=r.selected;
        if (e.human) {
            const char* labels[12];
            for (i=0; i<e.count; ++i)
                labels[i]=r.labels[i];
            const int previous=start ? i : -1;
            if (start)
                labels[i++]="Previous page";
            const int more=start+e.count<towns.size() ? i : -1;
            if (more>=0)
                labels[i++]="Next page";
            labels[i]=r.labels[e.count];
            row=askRadio(r.title,labels,i+1,i);
            if (row<0 || row==i)
                return VisitReplyCancel;
            if (row==previous || row==more) {
                start+=row==more ? page : -page;
                continue;
            }
        }
        if (!activeListener(service) || unsigned(row)>=unsigned(e.count) || !towns[start+row].resolve())
            return VisitReplyRefuse;
        selected=towns[start+row];
        return VisitReplyClaim;
    }
}

static int orderFromTown(const Listener& listener, AdventureVisit& activation, const TownChoice& selected,
                         const Visit& visit)
{
    const bool human = visit.human!=0, garrison = visit.memo[1]!=0;
    Listener service;
    hero* who;
    NewmapCell* cell;
    TownOrders e;
    if (!townListener(listener,onTownOrders,service) || !activation.refresh(who,cell) ||
        !describeOrders(e, who, selected.resolve(), human, garrison))
        return VisitReplyRefuse;
    TownOrdersResult r;
    if (!quoteOrder(service,e,r))
        return VisitReplyRefuse;
    if (human && !r.message[0]) {
        const char* labels[8];
        int indices[8], count = 0;
        for (int i = 0; i < 8; ++i)
            if (r.labels[i][0]) {
                labels[count] = r.labels[i];
                indices[count++] = i;
            }
        if (!count || indices[count-1] != 7) {
            rejectRequest(service,"missing stock cancellation row");
            return VisitReplyRefuse;
        }
        const int row = askRadio(r.title, labels, count, count - 1);
        if (row < 0 || row >= count || indices[row] == 7)
            return VisitReplyCancel;
        const int slot = indices[row];
        TownOrders current;
        if (!activation.refresh(who,cell) || !activeListener(service))
            return VisitReplyRefuse;
        if (!describeOrders(current, who, selected.resolve(), human, garrison) || !sameOrder(e,current,slot)) {
            rejectRequest(service,"town stock changed during selection");
            return VisitReplyRefuse;
        }
        current.choice = slot;
        if (!quoteOrder(service,current,r))
            return VisitReplyRefuse;
        e.choice = slot;
    }
    if (r.selected < 0) {
        if (human && r.message[0])
            NormalDialog(r.message, NORMAL_DIALOG_DEFAULT, -1, -1, r.pictures[0].kind, r.pictures[0].id,
                         r.pictures[1].kind, r.pictures[1].id, -1, 0, -1, 0);
        return VisitReplyRefuse;
    }
    if (!activation.refresh(who,cell) || !activeListener(service))
        return VisitReplyRefuse;
    const int location = tile(type_point(visit.x,visit.y,visit.z))*8;
    const Field state = stateField(visitSite(visit));
    if (gpGame->get_current_turn()!=visit.day || visit.state[0]==visit.day ||
        read(state,location)!=visit.state[0])
        return VisitReplyRefuse;
    if (!fulfillOrder(who, selected.resolve(), e, r)) {
        rejectRequest(service,"invalid order or changed recipient, stock or price");
        return VisitReplyRefuse;
    }
    store(state,location,visit.day);
    if (human)
        refreshMapLocators();
    return VisitReplyClaim;
}

int cachedMithril(const NewmapCell* cell)
{
    if (!cell || cell->object_type_index < 0)
        return 0;
    if (cell->type != CAMPFIRE &&
        (cell->type != RESOURCE || (cell->objectIndex != CRYSTAL && cell->objectIndex != 7)))
        return 0;
    return read(MithrilCache, cell->object_type_index);
}

// A hand-placed 79/7 keeps its original quantity and custom guardians
// if option 170 did not replace it. The disabled branch at 0x705F7F
// draws mercury through gems, exchanging an ore result for sulfur.
bool prepareResourcePile(NewmapCell* cell)
{
    if (cell->objectIndex != 7 || !plugins())
        return unsigned(cell->objectIndex) < NUM_RESOURCES;
    if (!handles(onMithrilFind)) {
        // The Living Skull can leave bars even when this option is off.
        // On a crystal roll the old cache must not turn them back into bars.
        if (cachedMithril(cell))
            store(MithrilCache, cell->object_type_index, 0);
        const int resource = Random(MERCURY, GEMS);
        cell->objectIndex = resource == ORE ? SULFUR : resource;
        return true;
    }
    if (cell->object_type_index < 0)
        return false;
    if (!cachedMithril(cell))
        store(MithrilCache, cell->object_type_index, cell->custom_resource_info.qty);
    return cachedMithril(cell) > 0;
}

// A converted pile has a cache entry. The pickup and its replay expose the
// native subtype after the cache has been paid out. Neither should use
// subtype 7 as an index into Complete's seven resource names or icons.
bool isMithrilPile(const NewmapCell* cell)
{
    return cell && cell->type == RESOURCE && ((cell->objectIndex == 7 && plugins()) || cachedMithril(cell));
}

// The reference observer still supplies a historical map base with "cells".
i32 g_mapInMemory = 0;

// Use the scenario's price and leave room for the route search's percentage multipliers.
i32 mithrilWorth(const NewmapCell* cell, const double* weights, i32 fight)
{
    int bars = cachedMithril(cell);
    double price = mithrilValue() * weights[GOLD];
    if (cell->type == RESOURCE && cell->objectIndex == 7) {
        if (!bars)
            bars = cell->custom_resource_info.qty;
        if (!handles(onMithrilFind)) {
            // The visit draws one of five resources and turns ore into sulfur.
            price = (weights[MERCURY] + 2 * weights[SULFUR] + weights[CRYSTAL] + weights[GEMS]) / 5;
        }
    }
    const int gold = cell->type == CAMPFIRE ? cell->GetCampfireSize() * CAMPFIRE_GOLD_PER_RESOURCE : 0;
    const double value = fight + bars * price + gold * weights[GOLD];
    return value > INT_MAX / 100 ? INT_MAX / 100 : i32(value);
}

// Returns the bars the hero found, zero for a pile or a fire without Mithril.
int takeMithril(hero* who, NewmapCell* cell)
{
    int amount = cachedMithril(cell);
    if (amount <= 0 || !who || unsigned(who->playerOwner) >= kNumPlayers)
        return 0;
    int balance = read(Mithril,who->playerOwner);
    store(Mithril,who->playerOwner,balance > INT_MAX-amount ? INT_MAX : balance+amount);
    store(MithrilCache,cell->object_type_index,0);
    // EraseObj records the original kind for the replay before clearing
    // the square. A fire packs the kind below its quantity. A second
    // object uncovered by the pickup will supply its own subtype.
    if (cell->type == RESOURCE)
        cell->objectIndex = 7;
    else if (cell->type == CAMPFIRE)
        cell->extraInfo = (cell->extraInfo & ~15) | 7;
    return amount;
}

static int lookupType(int search)
{
    switch (search) {
    case LookupArtifact: return ARTIFACT;
    case LookupScroll: return SPELL_SCROLL;
    case LookupBox: return BLACK_BOX;
    case LookupWell: return MAGIC_WELL;
    case LookupObelisk: return OBELISK;
    }
    return -1;
}

static int matchValue(const MapTarget& target)
{
    if (target.kind == SPELL_SCROLL)
        return target.spell;
    if (target.kind == ARTIFACT)
        return target.subtype;
    return target.kind == MAGIC_WELL ? target.visible : 0;
}

// Keep one result while counting the candidates. The rule decides when to draw,
// whether the entrance is a candidate, and whether to wrap an index.
void locate(Visit& e, const VisitResult& r)
{
    e.found = false;
    e.targetCovered = false;
    e.hits = 0;
    e.match = e.targetInstance = e.targetSubtype = -1;
    e.targetX = e.targetY = e.targetZ = -1;
    e.search = r.search;
    const int kind = lookupType(r.search);
    if (kind < 0)
        return;
    const int key = kind == ARTIFACT || kind == SPELL_SCROLL ? r.target : -1;
    const type_point here(e.x,e.y,e.z);
    const type_point* omit = r.includeSelf ? NULL : &here;
    MapTarget target;
    e.hits = findTarget(kind,key,omit,r.underVisitors,r.pick,target);
    if (r.wrapPick && e.hits && r.pick >= e.hits)
        findTarget(kind,key,omit,r.underVisitors,r.pick % e.hits,target);
    if (target.kind < 0)
        return;
    e.targetX = target.x;
    e.targetY = target.y;
    e.targetZ = target.z;
    e.targetInstance = target.instance;
    e.targetSubtype = target.subtype;
    e.targetCovered = target.visible != target.kind;
    e.match = matchValue(target);
    e.found = true;
}

bool matchesTarget(const Visit& e)
{
    MapTarget target;
    return e.found && targetAt(type_point(e.targetX,e.targetY,e.targetZ),target) &&
        target.x == e.targetX && target.y == e.targetY && target.z == e.targetZ &&
        target.kind == lookupType(e.search) && target.occupant < 0 &&
        target.instance == e.targetInstance && target.subtype == e.targetSubtype &&
        matchValue(target) == e.match;
}

static bool noRoom(const hero* who, bool human, int item)
{
    if (human)
        NormalDialog(who->get_backpack_error(TArtifact(item)).c_str(), NORMAL_DIALOG_DEFAULT,
                     -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    return false;
}

// Only occupancy changes on this copy. Equipping or removing a real
// combination can change other slots and must wait until the trade fits.
static bool fitsExchange(const hero* who, const Visit& e, const VisitResult& r)
{
    if (r.doff < 0 && r.artifact < 0 && r.scroll < 0)
        return true;
    hero after = *who;
    int i;
    for (i = 0; i < kNumArtifactSlots; ++i)
        if (r.consume[i])
            after.setPlace(TArtifactSlot(i), type_artifact());
    for (i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
        if (r.discard[i] || (r.remove == i && r.stow))
            after.clearBackpackSlot(i);
    if (r.doff >= 0) {
        const TArtifactSlot slot = TArtifactSlot(r.doff);
        if (!after.add_to_backpack(after.get_artifact(slot)))
            return noRoom(who, e.human, e.worn[r.doff]);
        after.setPlace(slot, type_artifact());
    }
    const int prize = r.scroll >= 0 ? eArtifactSpellScroll : r.artifact;
    return prize < 0 || canReceiveArtifact(&after, prize, r.stow != 0) || noRoom(who, e.human, prize);
}

static bool deliver(hero* who, const Visit& e, const VisitResult& r)
{
    if (e.search > LookupScroll || !matchesTarget(e) || r.payment.change[7] != -r.bring ||
        r.artifact >= 0 || r.scroll >= 0 || !hasTemplate(RESOURCE,7))
        return false;
    type_point p(e.targetX,e.targetY,e.targetZ);
    NewmapCell* source = gpGame->get_cell(p);
    if (source->object_type_index < 0 ||
        source->object_type_index >= gpGame->worldMap.Objects.size())
        return false;
    type_artifact prize = e.search == 1 ? type_artifact(SpellID(e.match)) : type_artifact(TArtifact(e.match));
    if (!canReceiveArtifact(who, prize.type, false))
        return noRoom(who, e.human, prize.type);
    // A delivery also needs a legal home for the promised Mithril.
    // A full setup list or missing entrance leaves the original item alone.
    if (!placeMithril(source,p,r.bring))
        return false;
    store(MithrilCache,gpGame->get_cell(p)->object_type_index,r.bring);
    // UN:O and UN:I refresh the side panels before HE:A equips the prize.
    refreshMapLocators();
    return who->GiveArtifact(prize,true,false);
}

// The base price of an artifact, or -1 for one that is out of the game.
static int shopPrice(int id)
{
    const TArtifactTraits& t = akArtifactTraits[id];
    return !t.m_name || t.m_disabled || (id < kNumArtifacts && gpGame->reservedArtifactInfo[id]) ? -1 : t.m_cost;
}

// The map has 144 bans. Above that the reference accidentally reads
// player knowledge flags. Only explicit extra bans survive save and load.
bool visitArtifactBan(int id)
{
    if (unsigned(id) >= kNumArtifactTypes)
        return false;
    if (id < kNumArtifacts)
        return gpGame->reservedArtifactInfo[id];
    const unsigned kind = unsigned(id) - FirstExtraBan;
    return kind < ExtraBanCount && (unsigned(read(ArtifactBans, 0)) & (1u << kind)) != 0;
}

static bool samePackItem(const hero& who, const Visit& e, int slot)
{
    const type_artifact item = who.get_backpack(slot);
    return item.type != eArtifactNone && item.type == e.items[slot].id &&
        (item.type != eArtifactSpellScroll || item.spell == e.items[slot].scroll);
}

// Two different rings can both be improved into the same artifact.
// Refreshing a catalog after selection must not substitute a different
// ingredient in the same slot or from elsewhere in the inventory.
static bool sameWorkshopStock(const hero& who, const Visit& e)
{
    int i;
    for (i = 0; i < kNumArtifactSlots; ++i)
        if (who.get_artifact(TArtifactSlot(i)).type != e.worn[i])
            return false;
    for (i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
        if (e.items[i].id < 0 ? who.get_backpack(i).type != eArtifactNone : !samePackItem(who,e,i))
            return false;
    return true;
}

// A book and its first lesson can be one purchase. Check the original
// scroll before handing out either, even when a second copy still exists.
static bool canCopyScroll(const hero& who, const Visit& e, const VisitResult& r)
{
    if (r.spell < 0 || who.is_in_spellbook(SpellID(r.spell)) ||
        (r.artifact >= 0 && r.artifact != eArtifactSpellbook) ||
        (!who.IsWieldingArtifact(eArtifactSpellbook) && r.artifact != eArtifactSpellbook))
        return false;
    const int slot = r.tear.slot;
    if (r.tear.worn) {
        if (unsigned(slot) >= kNumArtifactSlots || r.doff == slot || r.consume[slot] ||
            e.wornSpells[slot] != r.spell)
            return false;
        const type_artifact& item = who.get_artifact(TArtifactSlot(slot));
        return item.type == eArtifactSpellScroll && item.spell == r.spell;
    }
    return unsigned(slot) < HERO_BACKPACK_CAPACITY && r.remove != slot && !r.discard[slot] &&
        e.items[slot].id == eArtifactSpellScroll && e.items[slot].scroll == r.spell &&
        samePackItem(who,e,slot);
}

// GiveArtifact can equip an award, pack a duplicate or assemble a
// combination. Only an identifiable new copy can be given back.
static void rememberPrize(VisitPrize& prize, int id, const Visit& before, const hero& who)
{
    prize.id = -1;
    for (int gear = 0; gear < kNumArtifactSlots; ++gear)
        if (before.worn[gear] != id && who.get_artifact(TArtifactSlot(gear)).type == id) {
            prize.id = id;
            prize.slot = gear;
            prize.worn = true;
            return;
        }
    for (int slot = 0; slot < HERO_BACKPACK_CAPACITY; ++slot)
        if (before.items[slot].id != id && who.get_backpack(slot).type == id) {
            prize.id = id;
            prize.slot = slot;
            prize.worn = false;
            return;
        }
}

static bool canReturnPrize(const VisitPrize* prize, const hero& who, const VisitResult& r)
{
    if (!prize || prize->id < 7 || r.artifact >= 0 || r.tear.slot >= 0 || r.bring || r.scroll >= 0)
        return false;
    const int slot = prize->slot;
    if (prize->worn)
        return unsigned(slot) < kNumArtifactSlots && !r.consume[slot] && r.doff != slot &&
            who.get_artifact(TArtifactSlot(slot)).type == prize->id;
    return unsigned(slot) < HERO_BACKPACK_CAPACITY && !r.discard[slot] && r.remove != slot &&
        who.get_backpack(slot).type == prize->id;
}

// Once the visitor has picked the exact ingredients, quote that selection
// through the same day, price and state rules as ordinary map purchases.
struct LandmarkInvoice {
    Rules::Decision decision;
    ResourceDelta base;

    static bool required(const Visit& e, const VisitResult& r)
    {
        return (s_places[visitSite(e)].artifactOrders && r.artifact >= eArtifactCentaursAxe) || r.improve.slot >= 0;
    }

    bool quote(const hero& h, const Visit& e, const char* choice,
               std::vector<Rules::Call>& calls) const
    {
        const Rules::Api* api = Rules::active();
        const Rules::Controller controller = e.human ? Rules::HumanController : Rules::ComputerController;
        const NewmapCell& entrance = *gpGame->get_cell(type_point(e.x,e.y,e.z));
        Rules::Facts facts = {0};
        Wallet live;
        if (!api || entrance.get_map_object() != PYRAMID || entrance.objectIndex != e.site ||
            !Rules::snapshotHero(h, facts) || !Rules::snapshotDay(e.player, live, facts.day))
            return false;
        for (unsigned i = 0; i < api->triggerCount; ++i) {
            const Rules::Trigger& t = api->triggers[i];
            if (t.source != Rules::Visit || !t.staged || t.object != PYRAMID || t.subtype != e.site ||
                (t.controller != Rules::EitherController && t.controller != controller) || !Rules::eligible(t,facts))
                continue;
            Rules::Call call = Rules::invoice(i, h, tile(type_point(e.x,e.y,e.z)), facts);
            Rules::DayView& view = call.view.day;
            view.quantity = 1;
            if (t.choiceCount) {
                while (view.choice < t.choiceCount && strcmp(t.choices[view.choice], choice))
                    ++view.choice;
                if (view.choice == t.choiceCount)
                    return false;
            } else if (choice[0])
                return false;
            for (int j = 0; j < Rules::Resources; ++j) {
                if (base.change[j] > 0 || base.change[j] < view.price[j] - INT_MAX)
                    return false;
                if (base.change[j] < 0)
                    view.price[j] += Rules::heroValue(h, Rules::Price, -base.change[j],
                                                     0, INT_MAX - view.price[j], PYRAMID, e.site, j);
            }
            calls.push_back(call);
            return true;
        }
        return false;
    }

    bool prepare(const hero& h, const Visit& e, VisitResult& r)
    {
        base = r.payment;
        std::vector<Rules::Call> calls;
        if (!quote(h,e,r.command,calls) || !decision.prepare(calls) || decision.count() != 1)
            return false;
        const Rules::Branch& bill = decision.branch(0);
        for (unsigned i = 0; i < bill.count; ++i)
            if (bill.effects[i].op != Rules::Resource)
                return false;
        return Rules::payment(e.wallet, bill, calls[0].view.day.price, r.payment);
    }

    bool accept(const hero& h, const Visit& e, const VisitResult& r)
    {
        // Recreate the inputs after confirmation. The decision checks
        // them against the quote that the player actually accepted.
        std::vector<Rules::Call> live;
        return decision.current() && quote(h,e,r.command,live) && decision.accept(live) != NULL;
    }
};

static bool commitVisit(hero* who, const Visit& e, const VisitResult& r, VisitPrize* prize,
                        LandmarkInvoice* invoice)
{
    if ((r.requireTarget || r.expose || r.look) && !matchesTarget(e))
        return false;
    if (!who || who->id != e.hero || who->playerOwner != e.player || e.wallet.player != e.player ||
        (r.mana != e.mana && r.mana < 0) || r.mana > SHRT_MAX || r.movement < 0 || who->experience > INT_MAX-r.experience ||
        (r.mana != e.mana && who->mana != e.mana) ||
        (r.movement != e.movement && who->currMobility != e.movement) ||
        !canAdjust(e.wallet, r.payment))
        return false;
    const int site = visitSite(e);
    const int location = tile(type_point(e.x,e.y,e.z)) * 8;
    int i;
    for (i = 0; i < 8; ++i) {
        const VisitRecord record = visitRecord(e,i);
        if ((r.state[i] != e.state[i] && read(stateField(site),location+i) != e.state[i]) ||
            (r.personal[i] != e.personal[i] && read(record.field,record.index) != e.personal[i]))
            return false;
    }
    if (r.daily != e.daily && read(rollField(site),site) != e.daily)
        return false;
    for (i = 0; i < 4; ++i)
        // The game shows 0 or 1 to 99 and keeps what lies outside.
        if ((r.power[i] && innateSkill(who,i) != e.base[i]) ||
            who->GetStoredPrimarySkill(i)+r.power[i] > primaryLimit() ||
            who->GetStoredPrimarySkill(i)+r.power[i] < (archRepairs() ? 0 : SCHAR_MIN))
            return false;
    if (r.improve.slot >= 0) {
        if (!invoice || !s_places[site].species || e.speciesCount < 0 || !r.command[0])
            return false;
        for (i=0; i<7; ++i)
            if (r.stacks[i].kind != VisitUnitUnchanged)
                return false;
    }
    const bool hazard = e.human && e.hazard && e.choice == 1 && r.action == VisitFinish && !invoice;
    PendingArmy stacks;
    if (!stacks.prepare(e.hero,e.player,e.troops,r.stacks,hazard) ||
        (r.improve.slot >= 0 && !canImproveSpecies(*who,e,r.improve)) ||
        (r.remove >= 0 && !samePackItem(*who,e,r.remove)) ||
        (r.artifact > 0 && !akArtifactTraits[r.artifact].m_name) ||
        (r.spell >= 0 && int(who->is_in_spellbook(SpellID(r.spell))) != e.learned[r.spell]) ||
        (r.skill >= 0 && who->SSLevel[r.skill] != e.mastery[r.skill]) ||
        (r.tear.slot >= 0 && !canCopyScroll(*who,e,r)) ||
        (r.returnPrize && !canReturnPrize(prize,*who,r)) ||
        (r.masteryUntil && (!s_places[site].lendsMastery || r.masteryUntil <= e.day ||
            unsigned(r.skill-eSecSkillSchoolOfFireMagic)>=4 || r.rank!=eMasteryExpert)) ||
        (r.skill >= 0 && !r.masteryUntil && r.rank && !who->SSLevel[r.skill] && learnedSkills(who) >= maxSkills()))
        return false;
    int taken=0;
    for (i=0; i<kNumArtifactSlots; ++i) {
        if (!r.consume[i])
            continue;
        if ((e.worn[i]<7 && !(e.contracts && e.worn[i]==eArtifactFirstAidTent)) ||
            (i>=13 && i<18 && !e.contracts) || (r.artifact<7 && !e.contracts) ||
            r.remove>=0 || r.bring || r.scroll>=0 ||
            who->get_artifact(TArtifactSlot(i)).type!=e.worn[i])
            return false;
        ++taken;
    }
    for (i=0; i<HERO_BACKPACK_CAPACITY; ++i)
        if (r.discard[i] && !samePackItem(*who,e,i))
            return false;
    if (r.doff >= 0 && (e.worn[r.doff] < 7 || r.consume[r.doff] ||
                        who->get_artifact(TArtifactSlot(r.doff)).type != e.worn[r.doff]))
        return false;
    if ((r.artifact >= 0 && r.scroll >= 0) || (r.expose && !e.found) ||
        (invoice && s_places[site].artifactOrders && !sameWorkshopStock(*who,e)) ||
        !fitsExchange(who,e,r) || (r.bring && !deliver(who,e,r)))
        return false;
    if (!caveJob(who,e,r))
        return false;
    if (invoice && !invoice->accept(*who,e,r))
        return false;
    if (r.scroll >= 0 && !who->GiveArtifact(type_artifact(SpellID(r.scroll)),true,false))
        return false;
    if (taken)
        for (i=0; i<kNumArtifactSlots; ++i)
            if (r.consume[i])
                who->remove_artifact(TArtifactSlot(i));
    for (i=0; i<HERO_BACKPACK_CAPACITY; ++i)
        if (r.discard[i])
            who->clearBackpackSlot(i);
    if (r.doff >= 0) {
        const TArtifactSlot slot = TArtifactSlot(r.doff);
        if (!who->add_to_backpack(who->get_artifact(slot)))
            return false;
        who->remove_artifact(slot);
    }
    // What the hero gives away leaves its place before the new artifact comes (70 wog 65).
    if (r.remove >= 0 && r.stow)
        who->clearBackpackSlot(r.remove);
    if (r.artifact >= 0 && r.stow) {
        if (!who->add_to_backpack(type_artifact(TArtifact(r.artifact))))
            return false;
    } else if (r.artifact >= 0 &&
        !who->GiveArtifact(TArtifact(r.artifact), s_places[site].artifactOrders || (!taken && r.remove < 0), false)) {
        for (i=0; i<kNumArtifactSlots; ++i)
            if (r.consume[i])
                who->equip_artifact(TArtifact(e.worn[i]),TArtifactSlot(i));
        return false;
    }
    if (r.remove >= 0 && !r.stow)
        who->clearBackpackSlot(r.remove);
    if (prize && r.artifact >= 0)
        rememberPrize(*prize,r.artifact,e,*who);
    if (r.returnPrize) {
        if (prize->worn)
            who->remove_artifact(TArtifactSlot(prize->slot));
        else
            who->clearBackpackSlot(prize->slot);
        prize->id = -1;
    }
    if (r.tear.slot >= 0) {
        if (r.tear.worn)
            who->remove_artifact(TArtifactSlot(r.tear.slot));
        else
            who->clearBackpackSlot(r.tear.slot);
    }
    if (r.spell >= 0)
        who->AddSpell(r.spell);
    if (r.expose)
        gpGame->SetVisibility(e.targetX, e.targetY, e.targetZ, e.player, r.expose, false);
    if (r.reveal)
        gpGame->SetVisibility(e.x, e.y, e.z, e.player, r.reveal, false);
    stacks.apply();
    if (r.improve.slot >= 0)
        improveSpecies(*who,e,r.improve);
    if (r.skill >= 0) {
        if (r.masteryUntil)
            store(BorrowedSkill, e.hero*kNumSecSkills+r.skill, r.masteryUntil);
        else if (!r.rank)
            setRank(who, r.skill, 0);
        else
            who->SetSS(r.skill, r.rank);
    }
    applyChange(e.wallet,r.payment);
    for (i = 0; i < 8; ++i) {
        if (r.state[i] != e.state[i])
            store(stateField(site),location+i,r.state[i]);
        if (r.personal[i] != e.personal[i]) {
            const VisitRecord record = visitRecord(e,i);
            store(record.field,record.index,r.personal[i]);
        }
    }
    if (r.daily != e.daily)
        store(rollField(site), site, r.daily);
    for (i = 0; i < 4; ++i)
        if (r.power[i])
            who->AdjustPrimarySkill(i, r.power[i]);
    if (r.morale && r.moraleLimit)
        who->moraleBonus = max(-r.moraleLimit, min(r.moraleLimit, int(who->moraleBonus) + r.morale));
    else
        who->moraleBonus += r.morale;
    who->luckBonus += r.luck;
    if (r.mana != e.mana)
        who->mana = short(r.mana);
    if (r.movement != e.movement)
        who->currMobility = r.movement;
    if (r.experience)
        who->GiveExperience(r.experience, true, e.human != 0);
    if (e.human) {
        if (r.refreshFunds)
            refreshMapResources();
        if (r.refresh == VisitRefreshLocators)
            refreshMapLocators();
        else if (r.refresh == VisitRefreshDialog)
            refreshDialog();
    }
    return true;
}

// Artifacts and skills lend their pictures, and for the time of the message
// their names and descriptions. A creature only has another name.
static void showMessage(const VisitResult& r, int buttons)
{
    extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];
    TArtifactTraits items[3];
    TSSkillTraits skills[3];
    const Picture* p = r.pictures;
    PictureWords words;
    int i;
    for (i = 0; i < 3; ++i) {
        if (!r.choices[i][0]) {
            // A space reserves an extra line. A blank caption suppresses it.
            if (r.hideArtifactNames && p[i].kind == RES_ARTIFACT && unsigned(p[i].id) < kNumArtifactTypes)
                words.add(RES_ARTIFACT, p[i].id, r.choices[i], r.choices[i+3]);
            continue;
        }
        if (p[i].kind == RES_ARTIFACT) {
            TArtifactTraits& t = artifactTable[p[i].id];
            items[i] = t;
            t.m_name = r.choices[i];
            if (r.choices[i+3][0])
                t.m_description = r.choices[i+3];
        } else if (p[i].kind == RES_SECONDARY_SKILL) {
            TSSkillTraits& t = const_cast<TSSkillTraits&>(akSSkillTraits[p[i].id/kNumMasteries - 1]);
            skills[i] = t;
            t.m_name = r.choices[i];
            if (r.choices[i+3][0])
                t.m_levelDescriptions[p[i].id%kNumMasteries] = r.choices[i+3];
        } else if (p[i].kind == RES_MONSTER)
            words.add(RES_MONSTER, p[i].id, r.choices[i]);
    }
    NormalDialog(r.prompt, buttons, -1, -1, p[0].kind, p[0].id, p[1].kind, p[1].id, -1, 0,
                 p[2].kind, p[2].id);
    while (--i >= 0) {
        if (!r.choices[i][0])
            continue;
        if (p[i].kind == RES_ARTIFACT)
            artifactTable[p[i].id] = items[i];
        else if (p[i].kind == RES_SECONDARY_SKILL)
            const_cast<TSSkillTraits&>(akSSkillTraits[p[i].id/kNumMasteries - 1]) = skills[i];
    }
}

bool applyVisit(hero* who, const Visit& e, const VisitResult& r, VisitPrize* prize)
{
    if (LandmarkInvoice::required(e,r)) {
        LandmarkInvoice invoice;
        VisitResult offer = r;
        return who && invoice.prepare(*who,e,offer) && commitVisit(who,e,offer,prize,&invoice);
    }
    return commitVisit(who,e,r,prize,NULL);
}

static int choosePicture(const VisitResult& r)
{
    showMessage(r, r.action == VisitPick ? NORMAL_DIALOG_CHOOSE_OPTIONAL : NORMAL_DIALOG_CHOOSE);
    int answer = gpWindowManager->dialogReturn;
    return answer == DIALOG_RETURN_CHOICE_2 ? 1 : r.action == VisitChoose || answer == DIALOG_RETURN_CHOICE_1 ? 0 : -1;
}

// Re-read mutable hero and site state after each choice in the visit.
static bool snapshotStep(hero* who, Visit& e, VisitResult& r)
{
    const int site = visitSite(e);
    const type_point point(e.x,e.y,e.z);
    r.tear.slot = r.target = r.scroll = r.enemy = r.skill = r.spell = r.remove = r.artifact = r.doff = -1;
    r.joiner = r.improve.slot = -1;
    beginBox(r.box, BoxNone, "");
    e.daily = r.daily = read(rollField(site), site);
    memcpy(r.memo, e.memo, sizeof(r.memo));
    for (int icon = 0; icon < 3; ++icon)
        r.pictures[icon].kind = -1;
    strncpy(e.heroName, who->name, sizeof(e.heroName) - 1);
    e.female = who->get_sex() != eSexMale;
    e.spellbook = who->IsWieldingArtifact(eArtifactSpellbook);
    for (int gear = 0; gear < kNumArtifactSlots; ++gear) {
        const type_artifact& item = who->get_artifact(TArtifactSlot(gear));
        e.worn[gear] = item.type;
        e.wornSpells[gear] = item.type == eArtifactSpellScroll && unsigned(item.spell) < kNumSpells ?
            item.spell : -1;
    }
    int slot;
    if (!snapshotWallet(e.wallet,e.player) || !snapshotArmy(e.troops,*who))
        return false;
    e.speciesCount = -1;
    if (s_places[site].species)
        describeSpecies(e,*who);
    // A trade can return to the same shop. Recheck prices and bans before
    // accepting the previous quote or showing the next offer.
    for (int id = 0; id < kNumArtifactTypes; ++id) {
        e.prices[id] = shopPrice(id);
        e.banned[id] = visitArtifactBan(id);
    }
    for (slot = 0; slot < HERO_BACKPACK_CAPACITY; ++slot) {
        type_artifact item = who->get_backpack(slot);
        e.items[slot].id = item.type;
        e.items[slot].scroll = item.type == eArtifactSpellScroll ? item.spell : -1;
    }
    for (int spell = 0; spell < kNumSpells; ++spell) {
        e.learned[spell] = who->is_in_spellbook(SpellID(spell));
        e.allowed[spell] = !gpGame->m_spellDisabledInfo[spell] &&
            (!s_places[site].filterSpells || !optionBan(spell));
    }
    r.mana = e.mana = who->mana;
    e.luck = who->luckBonus;
    r.movement = e.movement = who->currMobility;
    e.maxMana = who->GetMaxMana();
    e.level = who->Level;
    e.experience = who->experience;
    e.freeSlots = max(0, maxSkills() - learnedSkills(who));
    e.warfare = warfareIcon(who);
    int i;
    for (i = 0; i < 4; ++i) {
        e.power[i] = who->GetPrimarySkill(i);
        e.base[i] = innateSkill(who, i);
    }
    for (i = 0; i < kNumSecSkills; ++i)
        e.mastery[i] = who->SSLevel[i];
    for (i = 0; i < 8; ++i) {
        const VisitRecord record = visitRecord(e,i);
        r.state[i] = e.state[i] = read(stateField(site), tile(point)*8+i);
        r.personal[i] = e.personal[i] = read(record.field,record.index);
    }
    return true;
}

// A passing listener cannot change the defaults handed to the next one.
// Once an offer is visible only its author can interpret the answer.
static bool proposeStep(Listener& listener, hero* who, Visit& e, VisitResult& r)
{
    if (!snapshotStep(who,e,r))
        return false;
    if (listener.generation) {
        caveJournal(listener,e,r);
        if (!activeListener(listener) || !emitOne(listener,e,r))
            return false;
        if (r.reply == VisitReplyPass) {
            rejectRequest(listener,"a claimed visit cannot pass its next step");
            return false;
        }
        return true;
    }
    for (bool more = firstListener(onVisit,listener); more; more = nextListener(listener)) {
        if (e.attach && !ownsAttachment(e.attach,listener.module))
            continue;
        VisitResult next = r;
        caveJournal(listener,e,next);
        if (emitOne(listener,e,next) && next.reply != VisitReplyPass) {
            r = next;
            return true;
        }
    }
    return false;
}

bool visitStep(hero* who, Visit& e, VisitResult& r)
{
    Listener listener = {onVisit};
    return proposeStep(listener,who,e,r);
}

// Each school has its own catalog for the day. An occupied entrance
// receives a new lesson too. The purchase limit follows the hero.
static void stockLessons(int site)
{
    if (!handles(onLessons) || !s_places[site].name[0])
        return;
    Lessons e = {gpGame->get_current_turn(), site};
    int i;
    for (i = 0; i < kNumSpells; ++i)
        if (!gpGame->m_spellDisabledInfo[i] && !optionBan(i))
            e.level[i] = akSpellTraits[i].m_level;
    for (i = 0; i < kNumArtifactTypes; ++i)
        e.prices[i] = visitArtifactBan(i) ? -1 : shopPrice(i);
    type_point p(-1,0,0);
    while (nextObject(PYRAMID,site,p)) {
        const int base=tile(p)*8;
        if (read(LandmarkState,base)==e.day)
            continue;
        LessonsResult r={0};
        if (emit(e,r)) {
            store(LandmarkState,base,e.day);
            store(LandmarkState,base+1,r.today);
        }
    }
}

void prepareLessons(int period)
{
    for (int site = 1; site < 100; ++site)
        if (s_places[site].lessons == period)
            stockLessons(site);
}

static void startSite(int site, NewmapCell* cell, const type_point& p)
{
    SiteStart e = {site < FirstService ? site : 0};
    e.attach = site < FirstService ? SiteAttachNone : s_places[site].attach;
    e.x = p.x;
    e.y = p.y;
    e.z = p.z;
    SiteStartResult r = {{0}};
    int i;
    for (i = 0; i < kNumSpells; ++i)
        if (!gpGame->m_spellDisabledInfo[i] && !optionBan(i))
            e.level[i] = akSpellTraits[i].m_level;
    for (i = 0; i < kNumArtifactTypes; ++i)
        e.prices[i] = shopPrice(i);
    if (e.attach) {
        Listener listener;
        bool more = firstListener(onSiteStart,listener);
        while (more && !ownsAttachment(e.attach,listener.module))
            more = nextListener(listener);
        if (!more || !emitOne(listener,e,r))
            return;
    } else if (!emit(e, r))
        return;
    if (cell->type == PYRAMID && r.guard != SiteGuardKeep)
        cell->set_pyramid(r.guard == SiteGuardSet, cell->get_pyramid_spell());
    for (i = 0; i < 8; ++i)
        if (r.state[i])
            store(stateField(site), tile(p) * 8 + i, r.state[i]);
}

static void startEntrance(NewmapCell* cell, const type_point& point, bool early)
{
    const int service = serviceSite(cell->type);
    const int site = subtype(cell);
    if (site && (!service || !s_places[service].replace) && (s_places[site].early != 0) == early)
        startSite(site,cell,point);
    if (service && (s_places[service].early != 0) == early)
        startSite(service,cell,point);
}

// Conversion visits the last cell first. Other sites draw at day one.
void seedEarlySites()
{
    if (!handles(onSiteStart))
        return;
    int first = 1;
    while (first < SiteCount && !s_places[first].early)
        ++first;
    if (first == SiteCount)
        return;
    for (int z = gpGame->GetNumMapLevels(); z-- > 0;)
        for (int y = MAP_HEIGHT; y-- > 0;)
            for (int x = MAP_WIDTH; x-- > 0;) {
                NewmapCell* cell = gpGame->worldMap.cell(x, y, z);
                if (cell->is_trigger)
                    startEntrance(cell,type_point(x,y,z),true);
            }
}

// The host retains all engine objects. Each choice gets a fresh snapshot.
// Only a finished decision commits changes to the hero and the world.
// The first day fills the landmarks.
void startSites()
{
    if (!handles(onSiteStart))
        return;
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                NewmapCell* cell = gpGame->worldMap.cell(x, y, z);
                if (cell->is_trigger)
                    startEntrance(cell,type_point(x,y,z),false);
            }
}

void reopenLandmarks()
{
    if (!plugins())
        return;
    // Every accepted power loss expires at dawn, whoever proposed it.
    const int today = gpGame->get_current_turn();
    for (int id = 0; s_penaltySite && id < kNumHeroes; ++id) {
        const int key = penaltyDay(id);
        const int day = read(PersonalState, key);
        if (day && day != today) {
            store(PersonalState, key, 0);
            store(PersonalState, key+1, 0);
        }
    }
    // Every Monday after the first, or only the first one of a month.
    if (!handles(onLandmark) || gpGame->day != 1 || gpGame->get_current_turn() < 2)
        return;
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                NewmapCell* cell = gpGame->worldMap.cell(x, y, z);
                if (!cell->is_trigger || cell->type != PYRAMID)
                    continue;
                const LandmarkResult& place = s_places[subtype(cell)];
                if (place.weekly || (place.monthly && gpGame->week == 1))
                    cell->set_pyramid(true, cell->get_pyramid_spell());
            }
}

bool isMarketOfTime(const NewmapCell* cell)
{
    const int site = subtype(cell);
    return site && s_attached[MARKET_OF_TIME] == site;
}

static void markSite(NewmapCell* cell, int owner, const VisitResult& r)
{
    if (cell->type != PYRAMID)
        return;
    if (r.seen)
        cell->item_id.visited_bits |= 1 << owner;
    if (r.closed)
        cell->set_pyramid(false, cell->get_pyramid_spell());
}

static int refuseStep(const Listener& listener, const char* reason)
{
    if (activeListener(listener))
        rejectRequest(listener, reason);
    return VisitReplyRefuse;
}

static void presentBox(Visit& e, const VisitResult& r)
{
    BoxResult answer;
    e.choice = showBox(r.box, answer);
    if (r.box.kind == BoxRadio || r.box.kind == BoxChoose || r.box.kind == BoxChooseOrCancel)
        --e.choice;
    strcpy(e.query, answer.line);
}

struct CommittedChoice {
    int id, mode;

    void remember(int chosen, const VisitResult& r)
    {
        if (r.settleChoice != VisitSettlementNone) {
            id = chosen;
            mode = r.settleChoice;
        }
    }

    bool applies(int reply) const
    {
        return id >= 0 && (reply == VisitReplyCancel ||
            (mode == VisitSettlementRefuse && reply == VisitReplyRefuse));
    }
};

static int conductVisit(AdventureVisit& activation, hero* who, NewmapCell* cell,
                        const type_point& point, bool human, int site, int& chosen, CommittedChoice& settled)
{
    Visit e = {0};
    bool answered = false;
    int questionRow = -1;
    unsigned answerColumn = 1;
    e.enhanced = handles(onGearPower);
    e.site = site < FirstService ? site : 0;
    e.attach = site < FirstService ? SiteAttachNone : s_places[site].attach;
    e.x = point.x;
    e.y = point.y;
    e.z = point.z;
    e.terrain = cell->GroundSet;
    e.hero = who->id;
    e.player = who->playerOwner;
    e.human = human;
    // Keep the entrance guard observed on arrival through the victory
    // step. Combat itself may already have cleared the live guard.
    e.guarded = cell->type == PYRAMID && cell->pyramid_is_guarded();
    if (isSphinx(cell))
        describeQuestions(e);
    e.difficulty = gpGame->sSetup.difficulty;
    e.randomMap = generatedMap();
    e.day = gpGame->get_current_turn();
    e.week = (e.day-1)/7+1;
    e.expanded = unitAvailable(eCreatureDracolich);
    e.mithril = mithrilEnhancements();
    e.choice = -1;
    e.town = who->hero_class / 2;
    TownChoice selected = {-1};
    VisitPrize prize = {-1};
    for (int index = 0; index < gpGame->townPool.size(); ++index)
        if (gpGame->GetTown(index)->playerOwner == e.player)
            ++e.towns;
    int j;
    e.seed = scriptSeed();
    e.daily = read(rollField(site), site);
    for (j = 0; j < 14; ++j)
        e.roster[j] = unsigned(e.town) < kNumTownTypes ? gDwellingType[e.town][j] : -1;
    for (j = 0; j < kNumCreatureAndSiegeWeaponTypes; ++j) {
        e.faction[j] = unitAvailable(j) ? akCreatureTypeTraits[j].townType : -1;
        e.fight[j] = unitAvailable(j) ? akCreatureTypeTraits[j].baseFightValue : 0;
        e.costs[j] = unitAvailable(j) ? akCreatureTypeTraits[j].cost[GOLD] : -1;
        e.health[j] = unitAvailable(j) ? akCreatureTypeTraits[j].hitPoints : 0;
    }
    for (j = 0; j < kNumTownTypes * 7; ++j)
        e.basic[j] = gDwellingType[j / 7][j % 7];
    for (j = 0; j < kNumArtifactTypes; ++j) {
        e.rarity[j] = akArtifactTraits[j].m_class;
        e.worth[j] = akArtifactTraits[j].m_cost;
        e.places[j] = akArtifactTraits[j].m_allowableSlotMask;
    }
    Listener listener = {onVisit};
    int automatic = 0;
    for (;;) {
        if (!activation.refresh(who,cell) || gpGame->get_current_turn() != e.day)
            return listener.generation ?
                refuseStep(listener,"landmark visitor, turn or entrance changed") : VisitReplyRefuse;
        VisitResult r = {0};
        const bool bound = listener.generation != 0;
        if (!proposeStep(listener,who,e,r))
            return bound ? VisitReplyRefuse : VisitReplyPass;
        if (r.reply == VisitReplyEnterTavern) {
            if (site != eTavernSite)
                return refuseStep(listener,"only a tavern may open the tavern window");
            return r.reply;
        }
        if (r.reply == VisitReplyCancel)
            return r.reply;
        // The dialog borrows entries from the game's live name tables.
        for (int picture = 0; picture < 3; ++picture) {
            const Picture& icon = r.pictures[picture];
            if ((icon.kind == RES_ARTIFACT || icon.kind == RES_SECONDARY_SKILL || icon.kind == RES_MONSTER) &&
                !validDialogPicture(icon.kind,icon.id))
                return refuseStep(listener,"invalid landmark picture");
        }
        if (r.reply == VisitReplyRefuse) {
            // A refused visitor may remember the entrance. The guard,
            // payment and any proposed reward still belong to a live offer.
            if (r.seen && cell->type == PYRAMID)
                cell->item_id.visited_bits |= 1 << e.player;
            if (human && r.prompt[0])
                showMessage(r, NORMAL_DIALOG_DEFAULT);
            return r.reply;
        }
        // Only a decision resets the limit. A script that emits "again"
        // indefinitely cannot spin forever or freeze the adventure map.
        const bool question = r.action == VisitMenu || r.action == VisitOffer || r.action == VisitBox ||
            r.action == VisitAsk || r.action == VisitAmount || r.action == VisitInput ||
            r.action == VisitChoose || r.action == VisitPick || r.box.kind == BoxQuestion ||
            r.box.kind == BoxRadio || r.box.kind == BoxChoose || r.box.kind == BoxChooseOrCancel;
        if (question && !human)
            return refuseStep(listener,"a computer cannot answer a dialog");
        if ((r.action == VisitMenu || r.action == VisitOffer) && !r.choices[0][0])
            return refuseStep(listener,"empty landmark menu");
        if (r.action == VisitBox && r.box.kind == BoxNone)
            return refuseStep(listener,"empty landmark dialog");
        if (r.hazard && (r.action != VisitAsk || !r.prompt[0]))
            return refuseStep(listener,"a hazard requires a confirmation prompt");
        if (r.action == VisitBattle && (!gpAdvManager || !unitAvailable(r.enemy) || !r.quantity))
            return refuseStep(listener,"invalid landmark encounter");
        const bool staged = r.action == VisitStage || r.action == VisitInspect;
        if ((staged && !r.command[0]) || (r.action == VisitInspect && r.settleChoice) ||
            (!staged && r.action != VisitBattle && r.command[0] && !LandmarkInvoice::required(e,r)) ||
            (r.improve.slot >= 0 && (!r.command[0] || e.speciesCount < 0 ||
                (r.action != VisitFinish && r.action != VisitAgain))))
            return refuseStep(listener,"invalid staged choice");
        if (question)
            automatic = 0;
        else if (++automatic > 256)
            return refuseStep(listener,"too many automatic steps without a choice");
        // A victory belongs to one continuation.
        e.victory = false;
        e.helped = false;
        memcpy(e.memo, r.memo, sizeof(e.memo));
        if (staged) {
            // Staged rules own their saves, payments and effects. A quote
            // alone cannot consume a draw or mark the entrance visited.
            const bool accepted = Rules::stage(*who,point,human,r.command,r.action == VisitInspect);
            e.hazard = false;
            if (accepted)
                settled.remember(chosen,r);
            e.phase = accepted ? r.phase : r.otherwise;
            continue;
        }
        if (r.action != VisitFinish && r.action != VisitAgain && r.action != VisitChoose && r.action != VisitPick)
            markSite(cell,e.player,r);
        if (r.action == VisitMenu || r.action == VisitOffer) {
            const char* choices[11];
            int count = 0;
            while (count < 11 && r.choices[count][0]) {
                choices[count] = r.choices[count];
                ++count;
            }
            e.choice = choose(r.prompt, choices, count);
            if (e.choice < 0 && r.action == VisitMenu)
                return VisitReplyCancel;
        } else if (r.action == VisitBox) {
            presentBox(e,r);
        } else if (r.action == VisitAsk) {
            showMessage(r, NORMAL_DIALOG_YESNO);
            e.choice = gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
        } else if (r.action == VisitAmount) {
            e.value = numberInput(s_places[site].name, r.prompt, r.maximum);
            if (!e.value)
                return VisitReplyCancel;
        } else if (r.action == VisitRiddle) {
            if (answered || (!r.prompt[0] && r.riddle >= e.riddles) || r.movement < 0 || r.movement > e.movement ||
                who->currMobility != e.movement)
                return refuseStep(listener,"invalid question or movement cost");
            if (!r.prompt[0]) {
                questionRow = r.riddle;
                if (!readAnswers(e.question,questionRow,answerColumn))
                    return refuseStep(listener,"missing question row");
            }
            who->currMobility = r.movement;
            e.choice = askRiddle(e,r);
            answered = true;
        } else if (r.action == VisitAnswers) {
            if (!answered || !e.question.more || !readAnswers(e.question,questionRow,answerColumn))
                return refuseStep(listener,"no further answers to this question");
        } else if (r.action == VisitFate) {
            if (!answered || !awardFate(who,r.fate))
                return refuseStep(listener,"invalid fate or missing answer");
            if (human && r.prompt[0] && activeListener(listener) && activation.refresh(who,cell))
                NormalDialog(r.prompt, NORMAL_DIALOG_DEFAULT);
            if (gpAdvManager && activeListener(listener) && activation.refresh(who,cell))
                gpAdvManager->CompleteDraw(true);
            return VisitReplyClaim;
        } else if (r.action == VisitPortal) {
            if (!gpAdvManager)
                return VisitReplyRefuse;
            if (human)
                setMapWait(false);
            const advManager::GateResult gate = gpAdvManager->TownGate(eMasteryExpert, &activation);
            if (gate == advManager::GateCancelled)
                return VisitReplyCancel;
            return gate == advManager::GateArrived ? VisitReplyClaim : VisitReplyRefuse;
        } else if (r.action == VisitBattle) {
            if (!siteFight(who, point, e, r)) {
                if (human && r.prompt[0] && activeListener(listener))
                    showMessage(r, NORMAL_DIALOG_DEFAULT);
                return VisitReplyRefuse;
            }
            if (!activation.resume(who,cell))
                return VisitReplyRefuse;
            e.victory = true;
            settled.remember(chosen,r);
        } else if (r.action == VisitTown) {
            const int reply = pickTown(listener,who,e,selected);
            if (reply != VisitReplyClaim)
                return reply;
            e.choice = selected.id;
        } else if (r.action == VisitOrder) {
            if (selected.id < 0 || selected.id != r.memo[0] || unsigned(r.memo[1]) > 1)
                return refuseStep(listener,"order requires a selected town");
            if (r.state[0]!=e.day)
                return refuseStep(listener,"missing daily order reservation");
            return orderFromTown(listener,activation,selected,e);
        } else if (r.action == VisitInput) {
            if (!textInput(s_places[site].name, r.prompt, e.query, sizeof(e.query)))
                return VisitReplyCancel;
        } else if (r.action == VisitFind) {
            locate(e, r);
        } else if (r.action == VisitTravel) {
            if (e.search != LookupWell || e.targetCovered || !gpAdvManager || !matchesTarget(e) ||
                (e.x == e.targetX && e.y == e.targetY && e.z == e.targetZ))
                return VisitReplyRefuse;
            type_point pointTo(e.targetX,e.targetY,e.targetZ);
            gpAdvManager->TeleportTo(who,pointTo,akSpellTraits[eSpellPortal].m_sample,
                                     false,human,false);
            if (human && r.prompt[0] && activeListener(listener))
                showMessage(r, NORMAL_DIALOG_DEFAULT);
            return VisitReplyClaim;
        } else {
            if (human && LandmarkInvoice::required(e,r)) {
                LandmarkInvoice invoice;
                if (!invoice.prepare(*who,e,r)) {
                    NormalDialog("The order is unavailable. Check your resources and previous orders.",
                                 NORMAL_DIALOG_DEFAULT);
                    return VisitReplyRefuse;
                }
                if (!Rules::confirm(std::string(r.prompt) + "\n" +
                        Rules::amountList(r.payment.change, true) + "\n\nContinue?"))
                    return VisitReplyCancel;
                r.prompt[0] = 0;
                if (!activeListener(listener) || !activation.refresh(who,cell) ||
                    gpGame->get_current_turn() != e.day || !commitVisit(who,e,r,&prize,&invoice))
                    return VisitReplyRefuse;
            } else if (!applyVisit(who, e, r, &prize))
                return VisitReplyRefuse;
            settled.remember(chosen,r);
            if (!activation.refresh(who,cell) || !activeListener(listener))
                return VisitReplyRefuse;
            markSite(cell,e.player,r);
            if (r.look && e.found && gpAdvManager) {
                if (r.waitForView)
                    setMapWait(true);
                gpAdvManager->showPlace(type_point(e.targetX, e.targetY, e.targetZ), r.look);
                if (r.waitForView)
                    setMapWait(false);
                if (r.returnView)
                    gpAdvManager->showPlace(point, 0);
            }
            if (human && r.sound[0])
                launch_sample(r.sound);
            if (r.action == VisitChoose || r.action == VisitPick)
                e.choice = choosePicture(r);
            else if (human && r.box.kind != BoxNone)
                presentBox(e,r);
            else if (human && r.prompt[0])
                showMessage(r, NORMAL_DIALOG_DEFAULT);
            if (!activation.refresh(who,cell) || !activeListener(listener))
                return VisitReplyRefuse;
            if (human && r.refresh == VisitRefreshAfterMessage)
                refreshMapLocators();
            if (r.bring && gpAdvManager)
                gpAdvManager->showPlace(who->get_location(), 0);
            if (human)
                hireArmy(who, r);
            if (r.joiner >= 0 && r.joining && activation.refresh(who,cell))
                joinArmy(who, r.joiner, r.joining, human);
            if (r.action == VisitFinish)
                return VisitReplyClaim;
        }
        e.phase = r.phase;
        e.hazard = r.hazard && e.choice == 1;
        if (question && (r.requireArmy || r.hazard) &&
            (!activation.refresh(who,cell) || !matchesArmy(e.troops,who->heroArmy)))
            return VisitReplyRefuse;
        if (question && s_places[site].artifactOrders && (!activation.refresh(who,cell) || !sameWorkshopStock(*who,e)))
            return VisitReplyRefuse;
        if (question && e.choice >= 0 && e.choice < 255) {
            // An unkeyed confirmation still refers to the displayed offer.
            if (e.choice < 12 && r.keys[e.choice].id)
                e.selection = r.keys[e.choice];
            chosen = e.selection.id ? e.selection.id : e.choice + 1;
        }
    }
}

// This visit keeps the original outcome and receipt. Resolve the service
// only if the visitor, turn and entrance survived that entire visit.
void AdventureVisit::extraService()
{
    hero* visitor;
    NewmapCell* cell;
    if (!resume(visitor,cell) || !cell->is_trigger || gpGame->get_current_turn() != m_day)
        return;
    const int site = serviceSite(m_kind);
    if (!site || s_places[site].replace)
        return;
    CommittedChoice settled = {-1,VisitSettlementNone};
    int choice = 0;
    const int result = conductVisit(*this,visitor,cell,type_point(m_x,m_y,m_z),m_human,site,choice,settled);
    if (!m_human && result != VisitReplyClaim && !settled.applies(result) &&
        m_actor.current() && gpGame->get_current_turn() == m_day)
        store(dayField(site),declinedOffer(m_id,site),m_day);
}

bool AdventureVisit::landmark()
{
    if (!m_active)
        return true;
    if (m_phase == Finished || m_outcome != OutcomeNormal)
        return false;
    hero* visitor;
    NewmapCell* cell;
    if (!refresh(visitor,cell))
        return false;
    const type_point point(m_x,m_y,m_z);
    // A well has already offered the ordinary refill. Optional services
    // are a second decision and cannot prevent that native visit.
    const bool replace = cell->is_trigger && attachedLandmark(m_kind,true);
    if (!replace && m_kind == MAGIC_WELL && Rules::visit(*visitor, *cell, point, m_human))
        return false;
    const int site = replace ? serviceSite(m_kind) :
        m_kind == TAVERN ? eTavernSite : isSphinx(cell) ? m_subtype : subtype(cell);
    if (!site) {
        if (m_kind != PYRAMID || !m_subtype)
            return true;
        // An inactive extension never becomes an ordinary Pyramid.
        refuse();
        return false;
    }
    CommittedChoice settled = {-1,VisitSettlementNone};
    int result = conductVisit(*this,visitor,cell,point,m_human,site,m_choice,settled);
    // Backing out of a second order or leaving an open fork affects
    // that offer alone. Report the earlier settled choice at visit end.
    if (settled.applies(result)) {
        m_choice = settled.id;
        result = VisitReplyClaim;
    }
    // A failed purchase or transfer must not immediately attract the
    // same computer hero back to the same unavailable offer.
    if (!m_human && ((m_kind == PYRAMID && result == VisitReplyRefuse) ||
        (replace && result != VisitReplyClaim)) &&
        m_actor.current() && gpGame->get_current_turn()==m_day)
        store(dayField(site),declinedOffer(m_id,site),m_day);
    if (result == VisitReplyPass && m_kind == TAVERN)
        return true;
    m_outcome = result == VisitReplyCancel ? OutcomeCancelled :
        result == VisitReplyPass || result == VisitReplyRefuse ? OutcomeRefused : OutcomeAccepted;
    return (!replace && m_kind == FOUNTAIN_OF_FORTUNE) || result == VisitReplyEnterTavern;
}
}
