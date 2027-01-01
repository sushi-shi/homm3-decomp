#include "era_forest.h"
#include "era_world_impl.h"
#include "era_roamers.h"
#include "era_factions.h"
#include "adventureobjecttype.h"
#include "adventuremapwindow.h"
#include "advmgr.h"
#include "artifact.h"
#include "cmbtmgr.h"
#include "creature_bank.h"
#include "era_bank_rewards.h"
#include "era_cells.h"
#include "era_creature_bank.h"
#include "era_creatures.h"
#include "era_calendar.h"
#include "era_dialog.h"
#include "era_dwelling_types.h"
#include "era_garrison.h"
#include "era_mixed.h"
#include "era_sites.h"
#include "era_landmarks.h"
#include "era_sorcery.h"
#include "events.h"
#include "resourcemanager.h"
#include "seerhut.h"
#include "winmgr.h"
#include "state.h"

#include <limits.h>
#include <set>
#include <stdio.h>
#include <string.h>
#include <vector>

// What a map object holds, and the commands that put one object in the
// place of another. The game packs the contents of each kind into its own
// layout of one word. A rule sees the same few names for all of them.
namespace Era {
namespace World {

enum { MaxTowns = playerData::TOWN_SLOT_COUNT };
static bool s_changed, s_bandsChanged;

// The saved object keeps its own copy of the word.
static int keep(NewmapCell& self)
{
    std::vector<CObject>& objects = gpGame->worldMap.Objects;
    if (unsigned(self.object_type_index) < objects.size())
        objects[self.object_type_index].extraInfo = self.extraInfo;
    return Done;
}

static void changed(bool band)
{
    s_changed = true;
    s_bandsChanged = s_bandsChanged || band;
}

void changedMap() { changed(false); }

// Guard zones and quests follow a changed band, and the view any change.
// Once after a handler is enough, whatever it has touched.
void settle()
{
    if (!s_changed || !gpGame)
        return;
    if (s_bandsChanged) {
        gpGame->SetupAdjacentMons();
        refreshQuests();
    }
    s_changed = s_bandsChanged = false;
    if (gpAdvManager && gpAdvManager->advWindow && gpWindowManager &&
        gpWindowManager->TopWindow() == gpAdvManager->advWindow) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }
}

// ----------------------------------------------------- the word of a kind

// A pile counts its gold in hundreds and a chest in five hundreds. The number
// of a pile that a map's author has changed has PileBits.
enum { PileGold = 100, ChestGold = 500, PileBits = 19 };

int objectAmount(NewmapCell& self, Call& c)
{
    switch (self.type) {
    case RESOURCE: {
        const int count = self.IsCustomized() ? int(self.custom_resource_info.qty) : int(self.extraInfo);
        return number(c, self.objectIndex == GOLD ? count * PileGold : count);
    }
    case CAMPFIRE: return number(c, int(self.extraInfo) >> CampfireBits);
    case TREASURE_CHEST: return number(c, self.treasure_info.is_artifact ? 0 : self.treasure_info.gold_amount * ChestGold);
    case MONSTER: return number(c, bandSize(self, squarePoint(c.id)));
    default: {
        int resource, amount;
        return number(c, siteStock(self, resource, amount) ? amount : 0);
    }
    }
}

int objectAmountSet(NewmapCell& self, Call& c)
{
    const int amount = c.args[0];
    if (amount < 0)
        return fault(c, "an amount cannot be negative");
    switch (self.type) {
    case RESOURCE: {
        const int unit = self.objectIndex == GOLD ? PileGold : 1;
        if (amount % unit || amount / unit >= 1 << PileBits)
            return refuse(c, "a pile of gold holds hundreds, and no pile more than 524287 units");
        self.custom_resource_info.qty = amount / unit;
        // Bars of mithril are also counted beside the map, see takeMithril.
        if (self.objectIndex == ABANDONED && self.object_type_index >= 0)
            store(MithrilCache, self.object_type_index, amount);
        return keep(self);
    }
    case CAMPFIRE:
        if (amount > 0xffff)
            return refuse(c, "too much for a campfire");
        self.extraInfo = unsigned(amount) << CampfireBits | (self.extraInfo & CampfireGoods);
        return keep(self);
    case WINDMILL:
        if (amount > 15)
            return refuse(c, "a windmill gives up to 15");
        self.wind_mill_info.amount = amount;
        return keep(self);
    case TREASURE_CHEST:
        if (amount % ChestGold || amount > 7500)
            return refuse(c, "a chest holds up to 7500 gold in steps of 500");
        self.treasure_info.is_artifact = false;
        self.treasure_info.gold_amount = amount / ChestGold;
        return keep(self);
    case MONSTER:
        if (!amount)
            return refuse(c, "a band needs at least one creature");
        setBandSize(self, squarePoint(c.id), amount);
        return keep(self);
    default:
        return refuse(c, "this object holds no amount");
    }
}

int objectResource(NewmapCell& self, Call& c)
{
    switch (self.type) {
    case RESOURCE: return number(c, self.objectIndex);
    case CAMPFIRE: return number(c, self.extraInfo & CampfireGoods);
    default: {
        const mine* source = mineAt(c);
        int resource, amount;
        return number(c, source ? source->type : siteStock(self, resource, amount) ? resource : const_no_resource);
    }
    }
}

int objectResourceSet(NewmapCell& self, Call& c)
{
    if (unsigned(c.args[0]) > GOLD || (c.args[0] == GOLD && self.type != MINE))
        return fault(c, "one of the six goods, or gold for a mine");
    switch (self.type) {
    case MINE:
        if (self.extraInfo >= gpGame->minePool.size())
            return refuse(c, "this mine has no record");
        reassignMine(self.extraInfo, c.args[0]);
        return Done;
    case CAMPFIRE:
        self.extraInfo = (self.extraInfo & ~unsigned(CampfireGoods)) | unsigned(c.args[0]);
        return keep(self);
    case WINDMILL:
        self.set_windmill(EGameResource(c.args[0]), short(self.wind_mill_info.amount));
        return keep(self);
    default:
        return refuse(c, "this object has no choice of goods");
    }
}

int objectHolds(NewmapCell& self, Call& c)
{
    const int goods = c.args[0];
    if (unsigned(goods) > NUM_RESOURCES)
        return fault(c, "unknown resource");
    const Uncovered below(&self);
    int kind = WOOD, amount = 0, gold = 0;
    switch (self.type) {
    case RESOURCE:
        kind = cachedMithril(&self) ? int(NUM_RESOURCES) : int(self.objectIndex);
        amount = pileSize(&self) * (kind == GOLD ? PileGold : 1);
        break;
    case CAMPFIRE:
        kind = cachedMithril(&self) ? int(NUM_RESOURCES) : int(self.GetCampfireResource());
        amount = pileSize(&self);
        gold = PileGold * amount;
        break;
    case TREASURE_CHEST:
        gold = self.objectIndex || self.TreasureIsArtifact() ? 0 : int(self.GetTreasureSize());
        break;
    case FLOTSAM:
        amount = self.extraInfo == FLOTSAM_LARGE ? 10 : self.extraInfo == FLOTSAM_NOTHING ? 0 : 5;
        gold = self.extraInfo == FLOTSAM_LARGE ? 500 : self.extraInfo == FLOTSAM_WOOD_AND_GOLD ? 200 : 0;
        break;
    case SEA_CHEST:
        gold = self.GetSeaChestReward() == const_sea_chest_artifact ? 1000 :
            self.GetSeaChestReward() == const_sea_chest_gold ? 1500 : 0;
        break;
    case WAGON:
        if (self.WagonIsFull() && !self.WagonHasArtifact()) {
            kind = self.GetWagonResource();
            amount = self.GetWagonAmount();
        }
        break;
    case LEAN_TO:
        kind = self.GetLeanToResource();
        amount = self.GetLeanToAmount();
        break;
    default:
        if (!siteStock(self, kind, amount))
            amount = 0;
        break;
    }
    return number(c, (goods == kind ? amount : 0) + (goods == GOLD ? gold : 0));
}

int objectArtifact(NewmapCell& self, Call& c)
{
    const Uncovered below(&self);
    switch (self.type) {
    case ARTIFACT: return number(c, self.objectIndex);
    case TREASURE_CHEST: return number(c, self.TreasureIsArtifact() ? int(self.treasure_info.artifact) : eArtifactNone);
    case SEA_CHEST:
        return number(c, self.GetSeaChestReward() == const_sea_chest_artifact ? int(self.sea_chest_info.artifact) : eArtifactNone);
    case DEAD_GUY: return number(c, self.SkeletonHasTreasure() ? int(self.GetSkeletonArtifact()) : eArtifactNone);
    case SHIPWRECK_SURVIVOR: return number(c, int(self.extraInfo));
    case WAGON: return number(c, self.WagonIsFull() && self.WagonHasArtifact() ? int(self.GetWagonArtifact()) : eArtifactNone);
    case WARRIOR_TOMB: return number(c, self.tomb_is_full() ? int(self.get_tomb_artifact()) : eArtifactNone);
    case MONSTER: return number(c, read(MonsterLoot, tile(squarePoint(c.id))) - 1);
    default: return number(c, eArtifactNone);
    }
}

int objectArtifactSet(NewmapCell& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumArtifactTypes)
        return fault(c, "unknown artifact");
    if (self.type == MONSTER) {
        store(MonsterLoot, tile(squarePoint(c.id)), c.args[0] + 1);
        return Done;
    }
    if (self.type == DEAD_GUY) {
        self.SetSkeleton(self.GetItemId(), true, TArtifact(c.args[0]));
        return keep(self);
    }
    if (self.type != TREASURE_CHEST)
        return refuse(c, "only a chest, a skeleton or a band can hide an artifact");
    self.treasure_info.is_artifact = true;
    self.treasure_info.artifact = TArtifact(c.args[0]);
    return keep(self);
}

int objectSpell(NewmapCell& self, Call& c)
{
    const Uncovered below(&self);
    if (Catalog::objectShrine(self.type))
        return number(c, self.GetShrineSpell());
    if (self.type == SCHOLAR && self.GetScholarAward() == const_scholar_spell)
        return number(c, unsigned(self.GetScholarSpell()) < kNumSpells ? int(self.GetScholarSpell()) : eSpellNone);
    if (self.type == PYRAMID)
        return number(c, !self.objectIndex && self.pyramid_is_guarded() ? int(self.get_pyramid_spell()) : eSpellNone);
    if (self.type != SPELL_SCROLL)
        return number(c, eSpellNone);
    // A scroll whose author's record is missing has no known spell.
    if (self.IsCustomized() && unsigned(self.get_custom_index()) >= gpGame->worldMap.CustomTreasureList.size())
        return number(c, eSpellNone);
    const int spell = self.IsCustomized() ? int(self.custom_spell_scroll_info.spell) : int(self.extraInfo);
    return number(c, unsigned(spell) < kNumSpells ? spell : eSpellNone);
}

int objectSpellSet(NewmapCell& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumSpells)
        return fault(c, "unknown spell");
    const Uncovered below(&self);
    if (self.type == SPELL_SCROLL && !self.IsCustomized())
        self.custom_spell_scroll_info.spell = SpellID(c.args[0]);
    else if (Catalog::objectShrine(self.type))
        self.shrine_info.spell = SpellID(c.args[0]);
    else
        return refuse(c, "only a shrine or a scroll can have another spell");
    return keep(self);
}

int objectLesson(NewmapCell& self, Call& c)
{
    const Uncovered below(&self);
    const int skill = self.type == WITCH_HUT ? int(self.witch_hut_info.skill) :
        self.type == SCHOLAR && self.GetScholarAward() == const_scholar_secondary_skill ?
        int(self.GetScholarSecondarySkill()) : -1;
    return number(c, unsigned(skill) < kNumSecSkills ? skill : eSecSkillNone);
}

int objectTalent(NewmapCell& self, Call& c)
{
    const Uncovered below(&self);
    const int skill = self.type == SCHOLAR && self.GetScholarAward() == const_scholar_primary_skill ?
        int(self.GetScholarPrimarySkill()) : -1;
    return number(c, unsigned(skill) < kNumPrimarySkills ? skill : -1);
}

int objectTalentSet(NewmapCell& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumPrimarySkills)
        return fault(c, "unknown primary skill");
    const Uncovered below(&self);
    if (self.type != SCHOLAR)
        return refuse(c, "only a scholar teaches a primary skill");
    self.SetScholar(const_scholar_primary_skill, TPrimarySkill(c.args[0]), TSecondarySkill(0), SpellID(0));
    return keep(self);
}

int objectLessonSet(NewmapCell& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumSecSkills)
        return fault(c, "unknown secondary skill");
    const Uncovered below(&self);
    if (self.type == SCHOLAR) {
        self.SetScholar(const_scholar_secondary_skill, TPrimarySkill(0), TSecondarySkill(c.args[0]), SpellID(0));
        return keep(self);
    }
    if (self.type != WITCH_HUT)
        return refuse(c, "only a Witch Hut or a scholar teaches a skill of its own");
    self.set_witch_skill(TSecondarySkill(c.args[0]));
    return keep(self);
}

// ------------------------------------------------------------ bands

int objectMood(NewmapCell& self, Call& c) { return number(c, self.type == MONSTER ? monsterMood(self) : 0); }

int objectMoodSet(NewmapCell& self, Call& c)
{
    if (unsigned(c.args[0]) > CatalogMoodFights)
        return fault(c, "a mood is 0 to 10");
    if (self.type != MONSTER)
        return refuse(c, "only a band has a mood");
    self.monster_info.disposition = c.args[0];
    return keep(self);
}

int objectSteadfast(NewmapCell& self, Call& c) { return number(c, self.type == MONSTER && self.monster_info.never_flee); }

int objectSteadfastSet(NewmapCell& self, Call& c)
{
    if (self.type != MONSTER)
        return refuse(c, "only a band can flee");
    self.monster_info.never_flee = c.args[0];
    return keep(self);
}

int objectGrows(NewmapCell& self, Call& c) { return number(c, self.type == MONSTER && !self.monster_info.dont_grow); }

int objectGrowsSet(NewmapCell& self, Call& c)
{
    if (self.type != MONSTER)
        return refuse(c, "only a band grows");
    self.monster_info.dont_grow = !c.args[0];
    return keep(self);
}

// The band keeps everything but its kind. Companions of other kinds stay,
// and the promoted creature takes the places of the old one.
int objectBecome(NewmapCell& self, Call& c)
{
    const int unit = c.args[0], before = self.objectIndex;
    const type_point at = squarePoint(c.id);
    if (self.type != MONSTER || !self.is_trigger || !unitAvailable(before))
        return refuse(c, "only a band can change its kind");
    if (!ordinaryUnit(unit) || !hasTemplate(MONSTER, unit) || unit == before)
        return refuse(c, "this game lacks the creature");
    armyGroup roster;
    const bool formed = bandRoster(self, at, roster);
    const int treasure = read(MonsterLoot, tile(at));
    if (!replaceSite(&self, at, MONSTER, unit, int(self.extraInfo), EraseAndPlace))
        return refuse(c, "the band does not fit here");
    NewmapCell& cell = *gpGame->get_cell(at);
    if (treasure)
        store(MonsterLoot, tile(at), treasure);
    if (formed) {
        for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
            if (roster.armies[i] == before)
                roster.armies[i] = TCreatureType(unit);
        cell.monster_info.qty = rememberBand(cell, at, roster);
    }
    changed(true);
    return keep(cell);
}

// ------------------------------------------------- what the map asks for

typedef std::bitset<kNumArtifactTypes> Items;

static void need(Items& wanted, int id)
{
    if (unsigned(id) >= kNumArtifactTypes)
        return;
    wanted.set(id);
    const int recipe = akArtifactTraits[id].m_comboType;
    if (unsigned(recipe) < kNumCombinationArtifacts)
        wanted |= g_combinationArtifacts[recipe].m_components;
}

// The victory condition and the quests, with the parts of a wanted set.
bool wantedArtifact(int id)
{
    Items wanted;
    const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
    if (win.Type == eVCAquireArtifact || win.Type == eVCTransportArtifact)
        need(wanted, win.ArtifactNum);
    const std::vector<type_quest*>& quests = gpGame->worldMap.m_quests;
    for (int i = 0; i < int(quests.size()); ++i) {
        if (quests[i]->get_type() != eQuestBringArtifacts)
            continue;
        const std::vector<TArtifact>& items = static_cast<const type_artifact_quest*>(quests[i])->m_artifacts;
        for (int j = 0; j < int(items.size()); ++j)
            need(wanted, items[j]);
    }
    return unsigned(id) < kNumArtifactTypes && wanted[id];
}

static bool wantedBand(const type_point& at)
{
    const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
    if (win.Type == eVCDefeatMonster && win.MonsterX == at.x && win.MonsterY == at.y && win.MonsterZ == at.z)
        return true;
    const std::vector<type_quest*>& quests = gpGame->worldMap.m_quests;
    for (int i = 0; i < int(quests.size()); ++i)
        if (quests[i]->get_type() == eQuestDefeatMonster &&
            static_cast<const type_monster_quest*>(quests[i])->m_position == at)
            return true;
    return false;
}

int objectGoal(NewmapCell& self, Call& c)
{
    const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
    switch (self.type) {
    case ARTIFACT: return number(c, wantedArtifact(self.objectIndex));
    case MONSTER: return number(c, wantedBand(squarePoint(c.id)));
    case RESOURCE: return number(c, win.Type == eVCAccumulateResource && win.ResourceType == self.objectIndex);
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4: return number(c, win.Type == eVCFlagAllCreatureGenerators);
    case MINE: return number(c, win.Type == eVCFlagAllMines);
    case TOWN: {
        MapTarget it;
        if (targetAt(squarePoint(c.id), it) && findTown(it.pool))
            return townGoal(gpGame->townPool[it.pool], c);
        return number(c, false);
    }
    default: return number(c, false);
    }
}

int objectCustom(NewmapCell& self, Call& c)
{
    switch (self.type) {
    case RESOURCE:
    case SPELL_SCROLL:
        return number(c, self.IsCustomized() &&
            (unsigned(self.get_custom_index()) >= gpGame->worldMap.CustomTreasureList.size() || !plainPickup(self)));
    case ARTIFACT: return number(c, self.IsCustomized() || self.GetArtifactPrice() != const_free_artifact);
    case MONSTER: return number(c, self.IsCustomized());
    default: return number(c, false);
    }
}

// ---------------------------------------------------------------- banks

static type_creature_bank* bank(NewmapCell& self)
{
    if (bankOf(self.type, self.objectIndex) < 0 || unsigned(self.creature_bank_info.index) >= gpGame->creature_banks.size())
        return NULL;
    return &gpGame->creature_banks[self.creature_bank_info.index];
}

int objectQuest(NewmapCell& self, Call& c)
{
    const NewfullMap& map = gpGame->worldMap;
    const unsigned at = self.get_map_extraInfo();
    const int kind = self.get_map_object();
    if (kind == SEER && at < map.SeerHutList.size())
        return number(c, map.SeerHutList[at].get_quest() != NULL);
    return number(c, kind == QUEST_GUARD && at < map.m_questGuardList.size() &&
                     map.m_questGuardList[at].get_quest() != NULL);
}

int objectEmptied(NewmapCell& self, Call& c) { return number(c, bank(self) && self.creature_bank_info.empty); }

int objectEmptiedSet(NewmapCell& self, Call& c)
{
    if (!bank(self))
        return refuse(c, "no bank stands here");
    if (c.args[0])
        return self.creature_bank_info.empty ? Done : refuse(c, "only a fight empties a bank");
    self.creature_bank_info.empty = false;
    self.creature_bank_info.visited_bits = 0;
    updateBankPicture(self);
    return keep(self);
}

int objectPrize(NewmapCell& self, Call& c)
{
    const type_creature_bank* store = bank(self);
    if (unsigned(c.args[0]) >= NUM_RESOURCES)
        return fault(c, "unknown resource");
    return number(c, store ? max(0, int(store->resources[c.args[0]])) : 0);
}

int objectAmbush(NewmapCell& self, Call& c)
{
    const int row = bank(self) ? bankOf(self.type, self.objectIndex) : -1;
    return number(c, row >= 0 && bankFormation(row).isBank);
}

int objectGrade(NewmapCell& self, Call& c)
{
    const type_creature_bank* store = bank(self);
    const int row = bankOf(self.type, self.objectIndex);
    const int grade = store ? drawnBankGrade(self.creature_bank_info.index, row) : 0;
    if (grade) {
        const int* goods = bankTraits(row).m_levels[grade - 1].m_resources;
        return number(c, memcmp(store->resources, goods, sizeof(store->resources)) ? 0 : grade);
    }
    // Older saves and banks outside the reward-state table have no draw recorded.
    for (int i = 0; store && row >= 0 && i < CREATURE_BANK_LEVEL_COUNT; ++i)
        if (!memcmp(store->resources, bankTraits(row).m_levels[i].m_resources, sizeof(store->resources)))
            return number(c, i + 1);
    return number(c, 0);
}

int objectSetPrize(NewmapCell& self, Call& c)
{
    type_creature_bank* store = bank(self);
    if (unsigned(c.args[0]) >= NUM_RESOURCES || c.args[1] < 0)
        return fault(c, "expected a resource and an amount");
    if (!store)
        return refuse(c, "no bank stands here");
    store->resources[c.args[0]] = c.args[1];
    return Done;
}

int objectPrizeCreature(NewmapCell& self, Call& c)
{
    const type_creature_bank* store = bank(self);
    return number(c, store && store->reward_creatures > 0 ? int(store->reward_creature) : eCreatureNone);
}

int objectPrizeCount(NewmapCell& self, Call& c)
{
    const type_creature_bank* store = bank(self);
    return number(c, store ? max(0, int(store->reward_creatures)) : 0);
}

int objectPrizeCountSet(NewmapCell& self, Call& c)
{
    type_creature_bank* store = bank(self);
    if (unsigned(c.args[0]) > 127)
        return fault(c, "a bank rewards up to 127 creatures");
    if (!store || !unitAvailable(store->reward_creature))
        return refuse(c, "no creature waits in this bank");
    store->reward_creatures = char(c.args[0]);
    return Done;
}

int objectClearPrize(NewmapCell& self, Call& c)
{
    type_creature_bank* store = bank(self);
    if (!store)
        return refuse(c, "no bank stands here");
    memset(store->resources, 0, sizeof(store->resources));
    store->reward_creature = eCreatureNone;
    store->reward_creatures = 0;
    store->artifacts.clear();
    return Done;
}

int objectPosted(NewmapCell& self, Call& c)
{
    return number(c, self.type == ARTIFACT && !self.IsCustomized() &&
                     self.artifact_info.price == const_artifact_defended ? int(self.artifact_info.guard_qty) : 0);
}

int objectPost(NewmapCell& self, Call& c)
{
    if (!unitAvailable(c.args[0]) || c.args[1] < 1 || c.args[1] > 16383)
        return fault(c, "a post needs a creature of this game and 1 to 16383 of them");
    if (self.type != ARTIFACT || self.IsCustomized())
        return refuse(c, "nothing here can be guarded, or the map's author has chosen the guards");
    self.artifact_info.price = const_artifact_defended;
    self.artifact_info.guard = TCreatureType(c.args[0]);
    self.artifact_info.guard_qty = c.args[1];
    return keep(self);
}

// One of the game's own banks, or one that a mod has filled in.
static bool knownBank(int row)
{
    return row >= 0 && (row < const_creature_bank_types || !bankTraits(row).m_name.empty());
}

int objectRestock(NewmapCell& self, Call& c)
{
    type_creature_bank* store = bank(self);
    const int row = bankOf(self.type, self.objectIndex);
    if (!store || !knownBank(row))
        return refuse(c, "no bank stands here");
    store->artifacts.clear();
    initialize_creature_bank(*store, row, self.creature_bank_info.index);
    return Done;
}

int objectPrizeArtifacts(NewmapCell& self, Call& c)
{
    const type_creature_bank* store = bank(self);
    for (int i = 0; store && i < int(store->artifacts.size()); ++i)
        append(c, store->artifacts[i]);
    return Done;
}

int objectAddArtifact(NewmapCell& self, Call& c)
{
    type_creature_bank* store = bank(self);
    if (unsigned(c.args[0]) >= kNumArtifactTypes)
        return fault(c, "unknown artifact");
    if (!store || self.creature_bank_info.empty)
        return refuse(c, "no bank with a treasure stands here");
    store->artifacts.push_back(TArtifact(c.args[0]));
    return Done;
}

// ---------------------------------------------------------- replacements

// Kinds that need nothing but their own word, and may start with an empty
// one. A mine, a town, a garrison, a seer's hut and many others have a
// record in a list of the game. Without it they would use another's.
static bool selfContained(int kind)
{
    switch (kind) {
    case ARTIFACT:
    case CAMPFIRE:
    case COVER_OF_DARKNESS:
    case DEAD_GUY:
    case MONSTER:
    case PYRAMID:
    case RESOURCE:
    case SANCTUARY:
    case SCHOLAR:
    case SPELL_SCROLL:
    case TAVERN:
    case TREASURE_CHEST:
    case WINDMILL:
    case WITCH_HUT:
    case FREELANCERS_GUILD:
    // Magical ground.
    case CURSED_GROUND:
    case CURSED_GROUND_2:
    case MAGIC_PLAINS:
    case MAGIC_PLAINS_2:
    case CLOVER_FIELD:
    case CLOVER_FIELD_2:
    case EVIL_FOG:
    case FAVORABLE_WINDS:
    case FIERY_FIELDS:
    case HOLY_GROUND:
    case LUCID_POOLS:
    case MAGIC_CLOUDS:
    case ROCKLANDS:
        return true;
    default:
        return scenery(kind);
    }
}

// Whether this game can fill an object of this kind.
static bool supplied(int kind, int subtype)
{
    if (kind == CREATURE_GENERATOR_1) {
        const TCreatureType* types = dwellingCreatures(kind, subtype);
        return types && unitAvailable(types[0]);
    }
    if (kind == CREATURE_BANK) {
        const int row = bankOf(kind, subtype);
        return knownBank(row);
    }
    if (kind == MONSTER)
        return unitAvailable(subtype);
    return selfContained(kind);
}

int objectFits(NewmapCell& self, Call& c)
{
    type_point corner;
    return number(c, self.type != HERO && self.type != BOAT && supplied(c.args[0], c.args[1]) &&
        fitsSite(self, squarePoint(c.id), c.args[0], c.args[1], self.GroundSet, corner));
}

// The new object keeps the entrance E of the old one. It starts empty: a
// rule fills in what the kind needs. Dwellings and banks are stocked here,
// because their contents live in lists of the game.
int objectReplace(NewmapCell& self, Call& c)
{
    const int kind = c.args[0], subtype = c.args[1], ground = self.GroundSet;
    const bool band = self.type == MONSTER || kind == MONSTER;
    const type_point gate = squarePoint(c.id);
    type_point corner;
    if (self.type == HERO || self.type == BOAT || !supplied(kind, subtype) ||
        !fitsSite(self, gate, kind, subtype, ground, corner))
        return refuse(c, "the object does not fit here");
    // Every obelisk but the last can go, as long as nobody has read it. Above
    // the limit some share the mark of their readers and must all stay.
    const bool obelisk = self.type == OBELISK;
    const unsigned stone = self.extraInfo;
    if (obelisk && (gpGame->numObelisks <= 1 || gpGame->numObelisks >= MAX_OBELISKS_ON_MAP ||
                    stone >= MAX_OBELISKS_ON_MAP || gpGame->obeliskPool[stone]))
        return refuse(c, "the puzzle needs this obelisk");
    if (kind == CREATURE_GENERATOR_1) {
        generator next;
        next.genClass = CREATURE_GENERATOR_1;
        next.genType = short(subtype);
        next.mapX = gate.x;
        next.mapY = gate.y;
        next.mapZ = gate.z;
        next.Initialize(NO_PLAYER);
        if (!placeSite(&self, corner, kind, subtype, ground, gpGame->generatorPool.size(), EraseAndPlace))
            return refuse(c, "the map is full");
        gpGame->generatorPool.push_back(next);
    } else {
        if (!placeSite(&self, corner, kind, subtype, ground, 0, EraseAndPlace))
            return refuse(c, "the map is full");
        NewmapCell& cell = *gpGame->get_cell(gate);
        if (kind == CREATURE_BANK)
            fillPlacedBank(cell, bankOf(kind, subtype));
        else
            keep(cell);
    }
    if (obelisk)
        --gpGame->numObelisks;
    changed(band);
    return Done;
}

int objectResettle(NewmapCell& self, Call& c)
{
    const int kind = c.args[0], unit = c.args[1];
    const type_point gate = squarePoint(c.id);
    if (!unitAvailable(unit) || !dwellingCreatures(CREATURE_GENERATOR_1, kind))
        return fault(c, "expected a kind of dwelling and a creature of this game");
    Uncovered bare(&self);
    if (self.type != CREATURE_GENERATOR_1 || self.extraInfo >= gpGame->generatorPool.size())
        return refuse(c, "only a dwelling for one creature can change");
    generator& home = gpGame->generatorPool[self.extraInfo];
    if (!fitsSettlement(self, gate, CREATURE_GENERATOR_1, kind) ||
        !replaceSite(&self, gate, CREATURE_GENERATOR_1, kind, self.extraInfo))
        return refuse(c, "the other dwelling does not fit here");
    home.remove_bonus();
    home.genType = short(kind);
    for (int slot = 1; slot < GENERATOR_CREATURE_SLOTS; ++slot)
        home.type[slot] = eCreatureNone;
    home.type[0] = TCreatureType(unit);
    home.Grow(true);
    home.update_bonus();
    changed(false);
    return Done;
}

// The gate G of a new town prefers the square to the west of the old
// entrance E, then E itself, then the one to the east.
//
//     G E .     . G .     . E G
static bool townGate(const NewmapCell& site, const type_point& at, int faction, type_point& gate)
{
    gate = at;
    for (int i = -1; i <= 1; ++i) {
        gate.x = at.x + i;
        if (fitsSettlement(site, gate, TOWN, faction))
            return true;
    }
    return false;
}

int objectRoomForTown(NewmapCell& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumTownTypes)
        return fault(c, "a faction is 0 Castle to 8 Conflux");
    type_point gate;
    return number(c, self.is_trigger && self.type != HERO && self.type != BOAT &&
        townGate(self, squarePoint(c.id), c.args[0], gate));
}

int objectFoundTown(NewmapCell& self, Call& c)
{
    const int color = c.args[0], faction = c.args[1], guild = c.args[3], fort = c.args[4];
    const int id = gpGame->townPool.size();
    if (unsigned(color) >= kNumPlayers || unsigned(faction) >= kNumTownTypes || !c.text || !*c.text ||
        strlen(c.text) > 31 || unsigned(guild) > MAGE_GUILD_LEVELS || unsigned(fort) > eFortificationCastle)
        return fault(c, "a town needs an owner, a faction, a name, a guild of 0 to 5 floors and a fort of 0 to 3");
    type_point gate;
    if (id >= MaxTowns || gpGame->player[color].numTowns >= MaxTowns || !self.is_trigger ||
        self.type == HERO || self.type == BOAT || self.type == TOWN || !townGate(self, squarePoint(c.id), faction, gate))
        return refuse(c, "no room for a town");
    if (!replaceSite(&self, gate, TOWN, faction, id))
        return refuse(c, "the map is full");
    addTown(gate, faction, color, c.text, guild, fort);
    gpGame->ConvertObject(gpGame->get_cell(gate));
    refreshMapResources();
    changed(true);
    return handle(c, id);
}

int objectRemove(NewmapCell& self, Call& c)
{
    if (!gpAdvManager || self.type == HERO || self.type == BOAT || self.type == TOWN || !self.is_trigger)
        return refuse(c, "only an object with an entrance can go, and no hero, boat or town");
    const int band = roamerOf(self);
    if (band >= 0)
        releaseBand(band);
    changed(self.type == MONSTER);
    if (c.args[0])
        gpAdvManager->EraseAndFizzle(&self, squarePoint(c.id), advManager::FIZZLE_SOUND_PICKUP);
    else
        gpAdvManager->EraseObj(&self, squarePoint(c.id), true);
    return Done;
}

// --------------------------------------------------------------- Square

int squareTerrain(NewmapCell& self, Call& c) { return number(c, self.GroundSet); }
int squareTile(NewmapCell& self, Call& c) { return number(c, self.GroundIndex & 255); }
int squareWater(NewmapCell& self, Call& c) { return number(c, self.GroundSet == eTerrainWater); }
int squareMagic(NewmapCell& self, Call& c) { return number(c, self.get_special_terrain()); }
int squareBlocked(NewmapCell& self, Call& c) { return number(c, self.IsBlocked || !self.Passable); }
int squareEntrance(NewmapCell& self, Call& c) { return number(c, self.is_trigger); }
int squareId(NewmapCell&, Call& c) { return number(c, c.id); }
int squareX(NewmapCell&, Call& c) { return number(c, c.id & SquareMask); }
int squareY(NewmapCell&, Call& c) { return number(c, (c.id >> SquareBits) & SquareMask); }
int squareZ(NewmapCell&, Call& c) { return number(c, (c.id >> LayerShift) & LayerMask); }

// A hero covers the entrance below and remembers whether there was one.
int squareOpen(NewmapCell& self, Call& c)
{
    if (self.type == HERO) {
        const hero* who = findHero(self.extraInfo);
        return number(c, who && !who->obscured_is_trigger());
    }
    return number(c, !self.is_trigger && !self.IsBlocked);
}

int squareClear(NewmapCell& self, Call& c) { return number(c, clearLand(self)); }
int squareObject(NewmapCell& self, Call& c) { return handle(c, self.type != NOTHING ? c.id : -1); }

static bool open(const NewmapCell& cell, bool water)
{
    return !cell.IsBlocked && !cell.is_trigger && cell.type != EVENT && cell.type != HERO && cell.type != BOAT &&
        (cell.GroundSet == eTerrainWater) == water;
}

// Say once what the installation lacks. A rule may try for every square.
static bool pictured(int kind, int subtype)
{
    const CObjectType* shape = hasTemplate(kind, subtype) ?
        gpGame->worldMap.get_type(TAdventureObjectType(kind), subtype) : NULL;
    if (shape && (shape->m_mapTypeId >= 0 || ResourceManager::PointToSpriteResource(shape->ImageName.c_str())))
        return true;
    static std::set<int> known;
    if (known.insert(kind * 65536 + subtype).second) {
        char text[100];
        sprintf(text, "Object %d/%d cannot be placed: its template or picture is missing", kind, subtype);
        report(text);
    }
    return false;
}

int squareGate(NewmapCell& self, Call& c)
{
    if (!open(self, false))
        return refuse(c, "a gate needs open land");
    if (!buildGate(squarePoint(c.id), c.args[0] != 0, c.args[1] != 0))
        return refuse(c, "this game lacks the picture of the gate");
    changed(false);
    return Done;
}

int squareIgnite(NewmapCell&, Call& c)
{
    setFire(squarePoint(c.id));
    return Done;
}

// A band, a pile or an artifact fills the square of its entrance alone. Its
// picture may stand before a building or a tree. X is the entrance:
//
//     band   . .      building  # # #
//            . X                # X #
static bool fillsOneSquare(const CObjectType& shape)
{
    for (int dy = 0; dy < shape.Height; ++dy)
        for (int dx = 0; dx < shape.Width; ++dx) {
            const unsigned bit = CObjectType::_getBitPos(dx, dy);
            if (dx || dy ? !shape.PassableMask[bit] || shape.TriggerMask[bit] : !shape.TriggerMask[bit])
                return false;
        }
    return true;
}

// The square takes the lower right corner C of the object. Every square the
// object enters or closes must be open ground of the same sort, and those its
// picture covers as well if it needs `room`.
//
//     . # #
//     . E C
static int put(const NewmapCell& self, Call& c, bool room)
{
    const int kind = c.args[0], subtype = c.args[1];
    const type_point at = squarePoint(c.id);
    if (kind <= NOTHING || kind >= ADVENTURE_OBJECT_TRAIT_COUNT || subtype < 0)
        return fault(c, "unknown kind of map object");
    const bool bank = kind == CREATURE_BANK && room && knownBank(bankOf(kind, subtype));
    if (!bank && !selfContained(kind))
        return refuse(c, "the game keeps a record for this kind, so it cannot start on open ground");
    if (!pictured(kind, subtype))
        return refuse(c, "this game has no such object or lacks its picture");
    const CObjectType* shape = gpGame->worldMap.get_type(TAdventureObjectType(kind), subtype);
    const bool water = self.GroundSet == eTerrainWater, spread = room && !fillsOneSquare(*shape);
    NewmapCell* gate = NULL;
    for (int dy = 0; dy < shape->Height; ++dy)
        for (int dx = 0; dx < shape->Width; ++dx) {
            const unsigned bit = CObjectType::_getBitPos(dx, dy);
            if ((dx || dy) && shape->PassableMask[bit] && !shape->TriggerMask[bit] &&
                !(spread && shape->PlacementMask[bit]))
                continue;
            NewmapCell* cell = findObject(squareOf(at.x - dx, at.y - dy, at.z));
            if (!cell || !open(*cell, water))
                return refuse(c, "something is in the way");
            if (shape->TriggerMask[bit])
                gate = cell;
        }
    if (bank) {
        NewfullMap& map = gpGame->worldMap;
        ExtraInfoUnion data;
        // Reserve storage before changing the board. Only a successful
        // placement draws the level, guards and rewards.
        if (!gate || shape->TriggerMask.count() != 1 || map.Objects.size() >= TMapObjectIndex::absent ||
            !setUpPlaced(CREATURE_BANK, data))
            return refuse(c, "the bank needs one entrance and a free record");
        const unsigned count = map.Objects.size();
        gpGame->InsertObject(at.x, at.y, at.z, CREATURE_BANK, subtype, int(data.extraInfo));
        if (map.Objects.size() == count)
            return refuse(c, "the map cannot hold another bank");
        fillPlacedBank(*gate, bankOf(kind, subtype));
        changed(false);
        return Done;
    }
    gpGame->InsertObject(at.x, at.y, at.z, TAdventureObjectType(kind), subtype, 0);
    changed(kind == MONSTER);
    return Done;
}

int squarePlace(NewmapCell& self, Call& c) { return put(self, c, true); }
int squareLay(NewmapCell& self, Call& c) { return put(self, c, false); }

}
}
