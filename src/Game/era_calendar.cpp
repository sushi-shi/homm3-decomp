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
#include "era_hooks.h"
#include "era_store.h"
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

// What the rules add to creatures for the running week. The amounts lie on
// top of the creature table and are saved apart from it, so that lasting
// changes and those of the week never mix.
//
//   creatureTable[unit] = lasting value + s_boost[unit]
enum { WeekStats = 7, WeekGrowth = 6 };
static int s_boost[kNumCreatureAndSiegeWeaponTypes][WeekStats];
static const char* const s_boostColumns[WeekStats] = {
    "week.attack", "week.defense", "week.min_damage", "week.max_damage", "week.health", "week.speed", "week.growth"
};
static bool s_plainMonth;

static i32& weekStat(int unit, int stat)
{
    TCreatureTypeTraits& t = creatureTable[unit];
    i32* const cells[WeekStats] = { &t.attackSkill, &t.defenseSkill, &t.damageLowBound, &t.damageHighBound,
                                    &t.hitPoints, &t.speed, &t.growthRate };
    return *cells[stat];
}

bool weekBonus(int unit)
{
    if (unsigned(unit) < kNumCreatureAndSiegeWeaponTypes)
        for (int stat = 0; stat < WeekStats; ++stat)
            if (s_boost[unit][stat])
                return true;
    return false;
}

int weekGrowth(int unit)
{
    return unsigned(unit) < kNumCreatureAndSiegeWeaponTypes ? s_boost[unit][WeekGrowth] : 0;
}

bool boostCreature(int unit, int stat, int amount)
{
    if (!unitAvailable(unit) || unsigned(stat) >= WeekStats || amount < 0 || weekStat(unit, stat) > INT_MAX - amount ||
        !Store::set(s_boostColumns[stat], Store::ScopeRow, unit, s_boost[unit][stat] + amount))
        return false;
    s_boost[unit][stat] += amount;
    weekStat(unit, stat) += amount;
    return true;
}

void liftWeek(bool lift)
{
    for (int unit = 0; unit < kNumCreatureAndSiegeWeaponTypes; ++unit)
        for (int stat = 0; stat < WeekStats; ++stat)
            if (s_boost[unit][stat])
                weekStat(unit, stat) += lift ? -s_boost[unit][stat] : s_boost[unit][stat];
}

void clearWeek()
{
    liftWeek(true);
    memset(s_boost, 0, sizeof(s_boost));
    s_plainMonth = false;
}

void loadWeek()
{
    clearWeek();
    for (int unit = 0; unit < kNumCreatureAndSiegeWeaponTypes; ++unit)
        if (unitAvailable(unit))
            for (int stat = 0; stat < WeekStats; ++stat)
                s_boost[unit][stat] = max(0, Store::get(s_boostColumns[stat], Store::ScopeRow, unit));
    liftWeek(false);
}

int drawWeek(int creature)
{
    for (int unit = 0; unit < kNumCreatureAndSiegeWeaponTypes; ++unit)
        for (int stat = 0; stat < WeekStats; ++stat)
            if (s_boost[unit][stat])
                Store::set(s_boostColumns[stat], Store::ScopeRow, unit, 0);
    clearWeek();
    return weekDrawn(creature, s_plainMonth);
}

bool plainMonth()
{
    return s_plainMonth;
}

static int s_messageHeight = 200;

int messageHeight() { return s_messageHeight; }
TallMessage::TallMessage(int height) : m_before(s_messageHeight) { s_messageHeight = height; }
TallMessage::~TallMessage() { s_messageHeight = m_before; }

// The picture stands above the text, as large as on the map or in the town.
void announceWeek(const char* text)
{
    const WeekNews news = weekAnnounced(giCurPlayer, text);
    if (!news.art[0]) {
        NormalDialog(news.text.c_str(), NORMAL_DIALOG_DEFAULT);
        return;
    }
    const std::string picture = font::PictureText(news.art, 0, news.frame, "block");
    if (picture.empty())
        report("The picture of the week is missing");
    const TallMessage tall(300);
    NormalDialog((picture + "\n\n" + news.text).c_str(), NORMAL_DIALOG_DEFAULT);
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

int roamers()
{
    int count = 0;
    for (int i = 0; i < KnownWanderers; ++i)
        count += read(WanderingTroops,i) != 0;
    return count;
}

// More bands may appear than there were known places.
bool letRoam(const NewmapCell& band)
{
    const int slot = wanderSlot(Wanderers);
    if (slot < 0 || band.type != MONSTER || band.object_type_index < 0)
        return false;
    releaseBand(slot);
    store(WanderingTroops,slot,band.object_type_index+1);
    return true;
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
                showPictures(r.inspect.answer,pictures,false,EightPictures);
                if (!actor.current() || !activeListener(listener))
                    return true;
                pictures.clear();
            }
            addPicture(pictures,RES_SPELL,spell);
        }
    showPictures(r.inspect.answer,pictures,false,EightPictures);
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

} // namespace Era
