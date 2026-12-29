// Play the supplied map starts in separate groups, one chapter per process.
// The other chronicles group uses its own small surface to exercise broken
// files and hand-picked crossover conditions independently of the real maps.
#include <algorithm>

#include "events.h"
#include "seerhut.h"

int GetEnemyCount();

namespace ChronicleChecks {

static const char playModules[] = "chronicles\nwog_commanders\nes_custom_primary\n";

// Check the live party, object trigger and assigned list. A default hero
// placed as a fallback for an empty carryover pool must fail this check.
static bool returnedAtTrigger(THeroID id, int owner)
{
    const hero* traveler = gpGame->GetHero(id);
    const playerData& p = gpGame->player[owner];
    int i;
    for (i = 0; i < p.numHeroes && p.heroes[i] != id; ++i) {}
    if (i == p.numHeroes || traveler->playerOwner != owner)
        return false;
    const std::vector<THeroID>& assigned = gpGame->sCampaign.assigned_carryover;
    for (i = 0; i < assigned.size() && assigned[i] != id; ++i) {}
    if (i == assigned.size())
        return false;
    NewfullMap& world = gpGame->worldMap;
    for (i = 0; i < world.m_heroPlaceholders.size(); ++i) {
        const t_hero_placeholder& target = world.m_heroPlaceholders[i];
        if (target.m_heroId != id || target.m_owner != owner)
            continue;
        int x, y;
        target.m_object->FindTrigger(x, y);
        const int z = target.m_object->z;
        NewmapCell* tile = world.cell(x, y, z);
        return traveler->mapX == x && traveler->mapY == y && traveler->mapZ == z &&
               tile->type == HERO && tile->GetHeroId() == id;
    }
    return false;
}

// HC4.3 names two heroes in its header and gives player 3 one further
// place by rank. AHplace.def triggers one column west of the object.
static bool dragonMothersSlots()
{
    const NewSMapHeader& header = gpGame->sMapHeader;
    const std::vector<t_hero_placeholder>& slots = gpGame->worldMap.m_heroPlaceholders;
    if (header.m_placeholders.size() != 2 || header.m_placeholders[0] != 18 ||
        header.m_placeholders[1] != 148 || header.PlayerSlotAttributes[3].m_numPlaceholders != 1 ||
        slots.size() != 3)
        return false;
    // The compressed member stores the objects in a different order
    // from the named reservations. Only the last has a power byte.
    static const int expected[3][3] = { {148, 36, 33}, {18, 26, 26}, {eHeroNone, 50, 35} };
    for (int i = 0; i < 3; ++i) {
        const t_hero_placeholder& slot = slots[i];
        if (slot.m_owner != 3 || slot.m_heroId != expected[i][0] || !slot.m_object || slot.m_object->z != 0)
            return false;
        int x, y;
        slot.m_object->FindTrigger(x, y);
        if (x != expected[i][1] || y != expected[i][2])
            return false;
    }
    return slots[2].m_powerRating == 1;
}

// Read the pool before ResetGame. A named hero may be missing, and a
// chapter can keep more survivors for a later scenario than this one seats.
static std::vector<THeroID> savedHeroes(const t_campaign_state& state)
{
    std::vector<THeroID> heroes;
    const int pool = state.get_last_hero_pool_id();
    if (pool >= 0) {
        const std::vector<hero>& survivors = state.get_hero_pool(pool);
        for (unsigned i = 0; i < survivors.size(); ++i)
            heroes.push_back(survivors[i].id);
    }
    return heroes;
}

static bool slotMismatch(const char* label, int slot, const char* field, int expected, int actual)
{
    printf("    %s slot %d %s expected %d, got %d\n", label, slot, field, expected, actual);
    return false;
}

static bool validArrivals(int number, int scenario, int choice, t_scenario& map,
                          const std::vector<THeroID>& before)
{
    // One digit per unnamed AHplace.def in object order. These 88 slots
    // are in addition to the 51 IDs in the campaign's map headers.
    static const char* const ranks[8][8] = {
        { "", "2",  "2",  "23",  "32",  "32",  "32",  ""    },
        { "", "21", "11", "11",  "11",  "11",  "11",  ""    },
        { "", "11", "12", "321", "123", "111", "123", "123" },
        { "", "",   "1",  "12",  "11",  "11",  "11",  "11"  },
        { "", "11", "11", "11",  "11" },
        { "", "",   "1",  "11",  "11" },
        { "", "11", "11", "11",  "11",  "11",  "11",  "11"  },
        { "", "",   "",   "1",   "11",  "12",  "11",  "11"  }
    };
    char label[64];
    sprintf(label, "HC%d scenario %d choice %d", number, scenario + 1, choice + 1);
    const int owner = chapters[number - 1].player;
    const std::string order = ranks[number - 1][scenario];
    const int quota = order.size();
    const NewSMapHeader& h = gpGame->sMapHeader;
    const int named = number == 4 && scenario == 2 ? 2 : 1;
    if (h.m_placeholders.size() != named)
        return slotMismatch(label, 0, "named reservations", named, h.m_placeholders.size());
    if (h.PlayerSlotAttributes[owner].m_numPlaceholders != quota)
        return slotMismatch(label, 0, "player quota", quota, h.PlayerSlotAttributes[owner].m_numPlaceholders);
    if (map.getMaxCrossoverHeroes() != quota)
        return slotMismatch(label, 0, "campaign quota", quota, map.getMaxCrossoverHeroes());
    NewfullMap& world = gpGame->worldMap;
    if (world.m_heroPlaceholders.size() != named + quota)
        return slotMismatch(label, 0, "map placeholders", named + quota, world.m_heroPlaceholders.size());

    // The pool is strongest first. Remove named survivors before ranking
    // the rest. Heroes with equally rated places may exchange positions.
    std::vector<THeroID> ranked;
    unsigned i;
    for (i = 0; i < before.size(); ++i)
        if (std::find(h.m_placeholders.begin(), h.m_placeholders.end(), before[i]) == h.m_placeholders.end())
            ranked.push_back(before[i]);
    std::string priority(order);
    std::sort(priority.begin(), priority.end());
    std::vector<THeroID> assigned = gpGame->sCampaign.assigned_carryover;
    std::vector<THeroID> requested = h.m_placeholders;
    const int needed = before.size() - ranked.size() + (ranked.size() < quota ? ranked.size() : quota);
    if (assigned.size() != needed)
        return slotMismatch(label, 0, "available transfers", needed, assigned.size());

    int nextRank = 0;
    for (i = 0; i < world.m_heroPlaceholders.size(); ++i) {
        const t_hero_placeholder& slot = world.m_heroPlaceholders[i];
        if (slot.m_owner != owner)
            return slotMismatch(label, i + 1, "owner", owner, slot.m_owner);
        if (!slot.m_object)
            return slotMismatch(label, i + 1, "map object", 1, 0);
        int x, y;
        slot.m_object->FindTrigger(x, y);
        const int z = slot.m_object->z;
        if (x < 0 || y < 0 || x >= MAP_WIDTH || y >= MAP_HEIGHT || z < 0 || z >= world.GetNumLevels())
            return slotMismatch(label, i + 1, "valid map trigger", 1, 0);
        const NewmapCell* tile = world.cell(x, y, z);
        const THeroID id = tile->type == HERO ? tile->GetHeroId() : eHeroNone;
        if (slot.m_heroId != eHeroNone) {
            std::vector<THeroID>::iterator hit = std::find(requested.begin(), requested.end(), slot.m_heroId);
            if (hit == requested.end())
                return slotMismatch(label, i + 1, "unexpected named ID", eHeroNone, slot.m_heroId);
            requested.erase(hit);
            const bool available = std::find(before.begin(), before.end(), slot.m_heroId) != before.end();
            const THeroID expected = available ? slot.m_heroId : eHeroNone;
            if (id != expected)
                return slotMismatch(label, i + 1, "named occupant", expected, id);
        } else {
            if (nextRank >= quota || order[nextRank] - '0' != slot.m_powerRating)
                return slotMismatch(label, i + 1, "rank", nextRank < quota ? order[nextRank] - '0' : 0,
                                    slot.m_powerRating);
            ++nextRank;
            if (id != eHeroNone) {
                unsigned pos = std::find(ranked.begin(), ranked.end(), id) - ranked.begin();
                if (pos == ranked.size() || pos >= quota)
                    return slotMismatch(label, i + 1, "ineligible ranked occupant", eHeroNone, id);
                if (priority[quota - 1 - pos] - '0' != slot.m_powerRating)
                    return slotMismatch(label, i + 1, "occupied rank", priority[quota - 1 - pos] - '0',
                                        slot.m_powerRating);
            }
        }
        if (id == eHeroNone)
            continue;
        std::vector<THeroID>::iterator transfer = std::find(assigned.begin(), assigned.end(), id);
        if (transfer == assigned.end())
            return slotMismatch(label, i + 1, "unexpected occupant", eHeroNone, id);
        assigned.erase(transfer);
        const playerData& p = gpGame->player[owner];
        const hero* traveler = gpGame->GetHero(id);
        if (traveler->playerOwner != owner || traveler->mapX != x || traveler->mapY != y ||
            traveler->mapZ != z || std::find(p.heroes, p.heroes + p.numHeroes, id) == p.heroes + p.numHeroes)
            return slotMismatch(label, i + 1, "hero on roster at trigger", id, eHeroNone);
    }
    if (!assigned.empty())
        return slotMismatch(label, 0, "transferred hero missing from its trigger", assigned[0], eHeroNone);
    return true;
}

// A victory save contains the world and the state used to set up the next
// map. Use the same writer and reader as the campaign save picker.
static bool reloadVictory(const Chapter& chapter)
{
    t_campaign_state& state = gpGame->sCampaign;
    const char* file = "Victory.CGM";
    char path[MAX_PATH];
    if (!Era::savePath(path, file))
        return false;
    const bool saved = gpGame->SaveGame(file, false, true, true, false) && completeSaveStream(file);
    if (saved) {
        Era::clearState();
        state.m_mapScores.clear();
    }
    const bool loaded = saved && gpGame->LoadGame(file, 0, 0) && gbInCampaign &&
        state.get_file_name() == chapter.file && state.get_scenario_id() == 0 &&
        state.m_mapScores.size() == chapter.count && state.get_scenario().m_completed &&
        state.find_hero(THeroID(chapter.hero)) != NULL;
    DeleteFileA(path);
    return loaded;
}


// Model recruiting the optional hero before beating HC4's second map.
// The first pass leaves the opening roster alone. The second must exercise
// both named placeholders in the real third map even without a rescue.
static bool recruitCompanion(playerData& p, int owner)
{
    const THeroID id = THeroID(18);
    for (int i = 0; i < p.numHeroes; ++i)
        if (p.heroes[i] == id)
            return true;
    if (p.numHeroes >= kMaxHeroesPerPlayer)
        return false;
    hero* companion = gpGame->GetHero(id);
    companion->initialize(id);
    companion->playerOwner = owner;
    p.heroes[p.numHeroes++] = id;
    return true;
}

// Selected heroes are usually named. Four options ask for the strongest
// party member instead, with ties going to the first in the active roster.
static hero* recipient(int selector, int owner)
{
    if (selector >= 0) {
        hero* h = gpGame->GetHero(THeroID(selector));
        return h->playerOwner == owner ? h : NULL;
    }
    playerData& p = gpGame->player[owner];
    hero* best = NULL;
    int highest = 0;
    for (int i = 0; selector == kMostPowerfulHero && i < p.numHeroes; ++i) {
        hero* candidate = gpGame->GetHero(p.heroes[i]);
        int power = candidate->get_primary_skill_total();
        for (int skill = 0; skill < kNumSecSkills; ++skill)
            power += candidate->SSLevel[skill];
        if (!best || power > highest) {
            best = candidate;
            highest = power;
        }
    }
    return best;
}

static int copies(const hero& h, type_artifact item)
{
    int found = 0;
    for (int i = 0; i < kNumArtifactSlots + HERO_BACKPACK_CAPACITY; ++i) {
        const type_artifact& held = i < kNumArtifactSlots ?
            h.get_artifact(TArtifactSlot(i)) : h.get_backpack(i - kNumArtifactSlots);
        if (held.type == item.type && (item.type != eArtifactSpellScroll || held.spell == item.spell))
            ++found;
    }
    return found;
}

// Observe the selected grant at its actual point in map setup. Inherited
// gear, armies and map resources already exist then. Delegate exactly once
// and restore the original pointer before the briefing owns its list again.
class CheckedBonus : public t_start_bonus {
public:
    CheckedBonus(t_start_bonus*& slot, const Chapter& chapter, bool allison)
        : m_slot(slot), m_bonus(*slot), m_chapter(chapter), m_allison(allison), m_calls(0)
    {
        m_slot = this;
    }
    ~CheckedBonus() { m_slot = &m_bonus; }
    bool delivered() const { return m_calls == 1; }
    virtual bool bonus_is_bitmap() const { return m_bonus.bonus_is_bitmap(); }
    virtual const char* get_bonus_image_name() const { return m_bonus.get_bonus_image_name(); }
    virtual int get_bonus_frame() const { return m_bonus.get_bonus_frame(); }
    virtual std::string get_right_click_text() const { return m_bonus.get_right_click_text(); }
    virtual void read(TAbstractFile* file, bool verify) { m_bonus.read(file, verify); }
    virtual void update(TTownType type) { m_bonus.update(type); }

    virtual void give_bonus(int owner)
    {
        ++m_calls;
        check(owner == m_chapter.player, "the selected reward goes to the starting player");
        playerData& p = gpGame->player[owner];
        if (bonus_is_bitmap()) {
            const int building = static_cast<t_start_building_bonus&>(m_bonus).m_building;
            const CMapHeaderData::TPlayerSlotAttributes& slot = gpGame->sMapHeader.PlayerSlotAttributes[owner];
            const int townId = slot.m_hasMainTown ?
                gpGame->GetTownId(slot.CastleLoc.x, slot.CastleLoc.y, slot.CastleLoc.z) : -1;
            m_bonus.give_bonus(owner);
            check(p.numTowns && gpGame->GetTown(townId < 0 ? p.towns[0] : townId)->HasBuilding(building, false),
                  "the selected building is present in the starting town");
            return;
        }

        // All the supplied lists have distinct icons for the seven grant
        // types used here. Both SpellBon choices are spell scrolls.
        const char* icon = get_bonus_image_name();
        if (m_allison)
            check(!strcmp(icon, "SSkilBon.def"), "the second Queen's Command bonus teaches a skill");
        if (!strcmp(icon, "BoRes.def")) {
            const t_start_resource_bonus& b = static_cast<t_start_resource_bonus&>(m_bonus);
            i32 expected[NUM_RESOURCES];
            for (int r = 0; r < NUM_RESOURCES; ++r) {
                const bool grant = b.m_resource == r ||
                    (b.m_resource == kWoodAndOre && (r == WOOD || r == ORE)) ||
                    (b.m_resource == kRareResources && (r == MERCURY || r == SULFUR || r == CRYSTAL || r == GEMS));
                expected[r] = p.resources[r] + (grant ? b.m_amount : 0);
            }
            m_bonus.give_bonus(owner);
            check(!memcmp(expected, p.resources, sizeof(expected)), "exact starting resource amounts");
        } else if (!strcmp(icon, "twcrport.def")) {
            const t_start_creature_bonus& b = static_cast<t_start_creature_bonus&>(m_bonus);
            hero* target = recipient(b.m_hero, owner);
            const int before = target ? target->heroArmy.get_creature_total(b.m_creature) : 0;
            m_bonus.give_bonus(owner);
            check(target && target->heroArmy.get_creature_total(b.m_creature) == before + b.m_count,
                  "the selected troop count joins the intended hero");
        } else if (!strcmp(icon, "PSkilBon.def")) {
            const t_start_primary_skill_bonus& b = static_cast<t_start_primary_skill_bonus&>(m_bonus);
            hero* target = recipient(b.m_hero, owner);
            int expected[kNumPrimarySkills];
            int stat;
            for (stat = 0; stat < kNumPrimarySkills; ++stat)
                expected[stat] = (target ? target->GetPrimarySkill(stat) : 0) + b.m_skills[stat];
            m_bonus.give_bonus(owner);
            for (stat = 0; stat < kNumPrimarySkills; ++stat)
                check(target && target->GetPrimarySkill(stat) == expected[stat], "exact primary skill award");
        } else if (!strcmp(icon, "SSkilBon.def")) {
            const t_start_secondary_skill_bonus& b = static_cast<t_start_secondary_skill_bonus&>(m_bonus);
            hero* target = recipient(b.m_hero, owner);
            hero* tarnum = gpGame->GetHero(THeroID(m_chapter.hero));
            const int before = target ? target->SSLevel[b.m_skill] : 0;
            const int oldEstates = tarnum->SSLevel[eSecSkillEstates];
            m_bonus.give_bonus(owner);
            check(target && target->SSLevel[b.m_skill] == (before > b.m_level ? before : b.m_level),
                  "the named hero receives the listed mastery");
            // HC2.7 places Allison as hero 146 in red's party. The second
            // bonus explicitly gives her Expert Estates, leaving Tarnum alone.
            if (m_allison)
                check(b.m_hero == 146 && b.m_skill == eSecSkillEstates && b.m_level == eMasteryExpert &&
                      target && !strcmp(target->name, "Allison") && before < eMasteryExpert &&
                      target->SSLevel[eSecSkillEstates] == eMasteryExpert &&
                      tarnum->SSLevel[eSecSkillEstates] == oldEstates,
                      "Allison gains Expert Estates in The Queen's Command");
        } else if (!strcmp(icon, "ArtifBon.def") || !strcmp(icon, "SpellBon.def")) {
            const bool scroll = !strcmp(icon, "SpellBon.def");
            const int selector = scroll ? static_cast<t_start_spell_bonus&>(m_bonus).m_hero :
                                          static_cast<t_start_artifact_bonus&>(m_bonus).m_hero;
            const int frame = get_bonus_frame();
            const type_artifact item = scroll ? type_artifact(SpellID(frame)) : type_artifact(TArtifact(frame));
            hero* target = recipient(selector, owner);
            const int before = target ? copies(*target, item) : 0;
            m_bonus.give_bonus(owner);
            check(target && copies(*target, item) == before + 1, "the hero receives the exact item or scroll");
        } else {
            check(false, "unexpected starting bonus type");
            m_bonus.give_bonus(owner);
        }
    }

private:
    t_start_bonus*& m_slot;
    t_start_bonus& m_bonus;
    const Chapter& m_chapter;
    bool m_allison;
    int m_calls;
};

// Independent of the briefing and map readers. The other 29 maps use
// ordinary conquest. The location column records the actual target or
// artifact source. A troop count and the all-dwellings goal have no site.
struct Objective {
    int chapter, scenario;
    TVictoryConditionType kind;
    int x, y, z;
    int target, owner, quantity;
};

static const Objective* objectiveFor(int chapter, int scenario)
{
    static const Objective goals[] = {
        {1, 3, eVCCaptureTown,     4,  5, 0, eTownTower,                  1, 0},
        {1, 6, eVCCaptureTown,    60,  4, 0, eTownStronghold,     NO_PLAYER, 0},
        {1, 8, eVCCaptureTown,    61, 63, 0, eTownCastle,                 1, 0},
        {2, 1, eVCDefeatMonster,   6, 11, 1, eCreatureArchDevil,  NO_PLAYER, 7},
        {2, 2, eVCAquireArtifact, 70, 57, 0, eArtifactOrbOfInhibition,    NO_PLAYER, 1},
        {2, 3, eVCDefeatHero,     65, 47, 1, 74,                          1, 0},
        {2, 5, eVCAquireArtifact, 33,  1, 1, eArtifactSpiritOfOppression, NO_PLAYER, 1},
        {2, 6, eVCAquireArtifact, 75, 30, 0, eArtifactPendantOfSecondSight, NO_PLAYER, 1},
        {2, 7, eVCDefeatHero,     28, 34, 0, 155,                         4, 0},
        {2, 8, eVCDefeatHero,     33, 36, 1, 49,                          4, 0},
        {3, 5, eVCFlagAllCreatureGenerators, 0, 0, 0, eCreatureFireElemental, NO_PLAYER, 13},
        {3, 6, eVCAccumulateCreature, 0, 0, 0, eCreatureMagicElemental, NO_PLAYER, 3},
        {3, 7, eVCCaptureTown,    11, 19, 0, eTownConflux,                0, 0},
        {4, 1, eVCAccumulateCreature, 0, 0, 0, eCreatureWarUnicorn, NO_PLAYER, 20},
        {4, 2, eVCAquireArtifact,  6,  0, 0, eArtifactVialOfDragonBlood, NO_PLAYER, 1},
        {4, 3, eVCAccumulateCreature, 0, 0, 0, eCreatureGoldDragon, NO_PLAYER, 10},
        {4, 6, eVCAccumulateCreature, 0, 0, 0, eCreatureFaerieDragon, NO_PLAYER, 12},
        {5, 4, eVCDefeatHero,      3,  5, 1, 154,                         1, 0},
        {6, 1, eVCCaptureTown,    29,  5, 0, eTownInferno,                0, 0},
        {6, 2, eVCCaptureTown,    31,  4, 0, eTownInferno,                0, 0},
        {6, 3, eVCAquireArtifact, 32,  6, 0, eArtifactRingOfTheWayfarer, NO_PLAYER, 1},
        {6, 4, eVCDefeatHero,     29, 35, 0, 57,                          0, 0},
        {6, 5, eVCDefeatHero,     34, 33, 0, 51,                          0, 0},
        {7, 8, eVCDefeatHero,     63, 50, 0, 152,                         0, 0},
        {8, 3, eVCCaptureTown,    22, 10, 0, eTownRampart,                1, 0},
        {8, 4, eVCAccumulateCreature, 0, 0, 0, eCreatureAzureDragon, NO_PLAYER, 6},
        {8, 5, eVCDefeatHero,     33, 35, 0, 17,                          1, 0},
        {8, 7, eVCAquireArtifact, 18, 16, 1, eArtifactRingOfInfiniteGems, NO_PLAYER, 1},
        {8, 8, eVCCaptureTown,    48, 61, 0, eTownRampart,                1, 0}
    };
    for (unsigned i = 0; i < sizeof(goals) / sizeof(goals[0]); ++i)
        if (goals[i].chapter == chapter && goals[i].scenario == scenario)
            return goals + i;
    return NULL;
}

// The HC8.7 seer offers the Ring of Infinite Gems to Tarnum. Inspect the
// hut's serialized reward without completing its quest or changing the map.
class HutRecord : public TAbstractFile {
public:
    virtual unsigned read(void*, unsigned) { return 0; }
    virtual unsigned write(const void* data, unsigned size)
    {
        if (size)
            bytes.append(static_cast<const char*>(data), size);
        return size;
    }
    std::string bytes;
};

static bool ringQuest(const NewmapCell& tile, const hero* tarnum)
{
    NewfullMap& world = gpGame->worldMap;
    if (tile.type != SEER || !tile.is_trigger || tile.extraInfo >= world.SeerHutList.size())
        return false;
    TSeerHut& hut = world.SeerHutList[tile.extraInfo];
    type_quest* quest = hut.get_quest();
    if (!quest || quest->get_type() != eQuestBeASpecificHero || !quest->can_complete_quest(tarnum))
        return false;
    HutRecord saved;
    hut.save(&saved);
    // Three bytes for completion, visits and name follow the reward.
    TSeerData reward;
    if (saved.bytes.size() < sizeof(reward) + 3)
        return false;
    memcpy(&reward, saved.bytes.c_str() + saved.bytes.size() - sizeof(reward) - 3, sizeof(reward));
    return reward.RewardType == eRewardArtifact && reward.ArtifactReward == eArtifactRingOfInfiniteGems;
}

static bool targorGate()
{
    NewfullMap& world = gpGame->worldMap;
    if (world.GetNumLevels() < 2)
        return false;
    const NewmapCell* pendant = world.cell(30, 4, 0);
    const NewmapCell* gate = world.cell(9, 10, 1);
    if (pendant->type != ARTIFACT || !pendant->is_trigger ||
        pendant->GetArtifactIndex() != eArtifactPendantOfTotalRecall ||
        gate->type != QUEST_GUARD || !gate->is_trigger || gate->extraInfo >= world.m_questGuardList.size())
        return false;
    type_quest* quest = world.m_questGuardList[gate->extraInfo].get_quest();
    if (!quest || quest->get_type() != eQuestBringArtifacts)
        return false;
    const type_artifact_quest* requirement = static_cast<type_artifact_quest*>(quest);
    return requirement->m_artifacts.size() == 1 && requirement->m_artifacts[0] == eArtifactPendantOfTotalRecall;
}

// The engine's condition methods read the current player and map. Revert
// each temporary input before campaign scoring or the next carryover.
template<class T> class TemporaryValue {
public:
    TemporaryValue(T& field, const T& value) : m_field(field), m_saved(field) { m_field = value; }
    ~TemporaryValue() { m_field = m_saved; }

private:
    TemporaryValue(const TemporaryValue&);
    void operator=(const TemporaryValue&);
    T& m_field;
    T m_saved;
};

static bool deadlineBoundary(LossConditionStruct& loss)
{
    TemporaryValue<unsigned short> month(gpGame->month, 3);
    TemporaryValue<unsigned short> week(gpGame->week, 4);
    TemporaryValue<unsigned short> day(gpGame->day, 7);
    if (loss.CheckForTimeLimitExpired() || loss.GameLost || loss.playerLoser != NO_PLAYER)
        return false;
    gpGame->month = 4;
    gpGame->week = gpGame->day = 1;
    return loss.CheckForTimeLimitExpired() && loss.GameLost && loss.playerLoser == giCurPlayer;
}

static bool wonByCurrentPlayer(const VictoryConditionStruct& win)
{
    return win.GameWon && win.playerWinner == giCurPlayer;
}

static bool townCapture(VictoryConditionStruct& win, town* city)
{
    VictoryConditionStruct adjacent = win;
    --adjacent.TownX;
    if (adjacent.IsTownCaptureTarget(city) || adjacent.CheckForTownCaptureWin())
        return false;
    // ClaimTown has already transferred ownership when it checks the winner.
    TemporaryValue<signed char> owner(city->playerOwner, static_cast<signed char>(giCurPlayer));
    return win.CheckForTownCaptureWin() && wonByCurrentPlayer(win);
}

static bool artifactAcquired(VictoryConditionStruct& win, hero* tarnum)
{
    // Use a completely empty backpack slot so no equipment effects, shifts
    // or spell data can survive the probe.
    for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
        const type_artifact& slot = tarnum->get_backpack(i);
        if (slot.type != eArtifactNone || slot.spell != eSpellNone)
            continue;
        if (!tarnum->add_to_backpack(type_artifact(win.ArtifactNum), i))
            return false;
        const bool won = win.CheckForArtifactWin() && wonByCurrentPlayer(win);
        tarnum->clearBackpackSlot(i);
        return won && !tarnum->HasArtifact(win.ArtifactNum);
    }
    return false;
}

static bool creatureThreshold(VictoryConditionStruct& win)
{
    if (gpCurPlayer->numHeroes <= 0)
        return false;
    // Isolate one army so a companion or garrison cannot affect the total.
    TemporaryValue<signed char> heroes(gpCurPlayer->numHeroes, 1);
    TemporaryValue<signed char> towns(gpCurPlayer->numTowns, 0);
    armyGroup& troops = gpGame->GetHero(gpCurPlayer->heroes[0])->heroArmy;
    TemporaryValue<armyGroup> army(troops, armyGroup());
    troops.Add(win.CreatureType, win.NumCreatures - 1, 0);
    if (win.CheckForTotalCreatures() || win.GameWon || win.playerWinner != NO_PLAYER)
        return false;
    troops.Add(win.CreatureType, 1, 1);
    return win.CheckForTotalCreatures() && wonByCurrentPlayer(win);
}

static bool lastDwelling(VictoryConditionStruct& win)
{
    // The originals are all neutral. Assign the copies with no towns in
    // view so set_owner cannot adjust any weekly recruitment bonuses.
    TemporaryValue<signed char> towns(gpCurPlayer->numTowns, 0);
    std::vector<generator> sites = gpGame->generatorPool;
    unsigned i;
    for (i = 0; i < sites.size(); ++i)
        sites[i].set_owner(giCurPlayer);
    sites.swap(gpGame->generatorPool);
    // Both surface and underground variants must count. Leave each one
    // unclaimed in turn before testing the full set.
    bool pending = true;
    for (i = 0; i < gpGame->generatorPool.size(); ++i) {
        generator& site = gpGame->generatorPool[i];
        site.set_owner(NO_PLAYER);
        if (win.CheckForFlaggedGeneratorWin() || win.GameWon || win.playerWinner != NO_PLAYER)
            pending = false;
        site.set_owner(giCurPlayer);
    }
    const bool won = win.CheckForFlaggedGeneratorWin() && wonByCurrentPlayer(win);
    sites.swap(gpGame->generatorPool);
    return pending && won;
}

// CheckEndGame uses this count for normal victory. Do not actually eliminate
// players, open dialogs or advance the campaign here.
static bool lastEnemy()
{
    signed char saved[kNumPlayers];
    memcpy(saved, gpGame->playerDead, sizeof(saved));
    int last = NO_PLAYER;
    for (int i = 0; i < kNumPlayers; ++i) {
        if (saved[i] || gpGame->OnSameTeam(i, giCurPlayer))
            continue;
        if (last == NO_PLAYER)
            last = i;
        else
            gpGame->playerDead[i] = 1;
    }
    const bool one = last >= 0 && GetEnemyCount() == 1;
    if (one)
        gpGame->playerDead[last] = 1;
    const bool cleared = one && GetEnemyCount() == 0;
    memcpy(gpGame->playerDead, saved, sizeof(saved));
    return cleared;
}

static bool validLoss(int chapter, int scenario, const LossConditionStruct& briefing, const hero* tarnum)
{
    const bool deadline = chapter == 1 && scenario == 3;
    const bool noLoss = chapter == 5 && (scenario == 1 || scenario == 2 || scenario == 5);
    const int kind = deadline ? eLCTimeExpires : noLoss ? eLCNone : eLCLoseHero;
    LossConditionStruct loss = gpGame->sMapHeader.m_lossCondition;
    if (briefing.Type != kind || loss.Type != kind || loss.GameLost || loss.playerLoser != NO_PLAYER ||
        loss.CheckForTimeLimitExpired())
        return false;
    if (deadline)
        return briefing.NumDays == 84 && loss.NumDays == 84 && !loss.heroKilled(tarnum) && deadlineBoundary(loss);
    if (noLoss)
        return !loss.heroKilled(tarnum);

    // Check the live identity after placeholder conversion. Losing the
    // companion or another returning captain must not count as losing Tarnum.
    for (int i = 0; i < gpCurPlayer->numHeroes; ++i) {
        const hero* other = gpGame->GetHero(gpCurPlayer->heroes[i]);
        if (other != tarnum && loss.CheckForDefeatedHeroLoss(other))
            return false;
    }
    const type_point square(loss.HeroX, loss.HeroY, loss.HeroZ);
    return briefing.HeroX == loss.HeroX && briefing.HeroY == loss.HeroY && briefing.HeroZ == loss.HeroZ &&
           loss.HeroID == tarnum->id && gpGame->GetHeroId(square) == tarnum->id &&
           loss.heroKilled(tarnum) && loss.GameLost;
}

static bool validVictory(int chapter, int scenario, const VictoryConditionStruct& briefing, hero* tarnum)
{
    const Objective* goal = objectiveFor(chapter, scenario);
    const int kind = goal ? goal->kind : eVCNone;
    const bool targor = chapter == 5 && scenario == 4;
    VictoryConditionStruct win = gpGame->sMapHeader.m_victoryCondition;
    if (briefing.Type != kind || win.Type != kind ||
        win.GameWon || win.playerWinner != NO_PLAYER) {
        printf("    HC%d.%d expected condition %d, briefing %d, in play %d\n",
               chapter, scenario, kind, briefing.Type, win.Type);
        return false;
    }
    if (!goal)
        return true;
    const bool normal = kind == eVCAquireArtifact;
    const bool computer = kind == eVCDefeatMonster ||
        (kind == eVCAccumulateCreature && (goal->target == eCreatureMagicElemental || goal->target == eCreatureFaerieDragon));
    // The game enables ordinary conquest alongside defeat-hero conditions.
    if (briefing.AllowNormalVictory != normal || win.AllowNormalVictory != (normal || kind == eVCDefeatHero) ||
        briefing.AppliesToComputer != computer || win.AppliesToComputer != computer)
        return false;

    const int x = goal->x, y = goal->y, z = goal->z;
    if (x >= MAP_WIDTH || y >= MAP_HEIGHT || z >= gpGame->worldMap.GetNumLevels())
        return false;
    if (goal->owner >= 0 && (gpGame->playerDead[goal->owner] || gpGame->OnSameTeam(giCurPlayer, goal->owner)))
        return false;
    switch (kind) {
    case eVCCaptureTown: {
        const int id = gpGame->GetTownId(x, y, z);
        if (id < 0 || id >= gpGame->townPool.size())
            return false;
        town* city = gpGame->GetTown(id);
        return briefing.TownX == x && briefing.TownY == y && briefing.TownZ == z &&
               win.TownX == x && win.TownY == y && win.TownZ == z &&
               city->townType == goal->target && city->playerOwner == goal->owner &&
               win.IsTownCaptureTarget(city) && townCapture(win, city);
    }
    case eVCDefeatHero: {
        const THeroID id = gpGame->GetHeroId(type_point(x, y, z));
        if (briefing.HeroX != x || briefing.HeroY != y || briefing.HeroZ != z ||
            win.HeroX != x || win.HeroY != y || win.HeroZ != z || id != goal->target)
            return false;
        const hero* enemy = gpGame->GetHero(id);
        if (enemy->playerOwner != goal->owner || win.CheckForHeroDefeatWin(giCurPlayer, tarnum))
            return false;
        if (targor && (gpGame->GetTeam(1) != 0 || gpGame->GetTeam(giCurPlayer) != 1 ||
                       !win.AllowNormalVictory || !targorGate()))
            return false;
        return win.HeroID == id && win.CheckForHeroDefeatWin(giCurPlayer, enemy) && wonByCurrentPlayer(win);
    }
    case eVCAquireArtifact: {
        if (briefing.ArtifactNum != goal->target || win.ArtifactNum != goal->target || win.CheckForArtifactWin())
            return false;
        const NewmapCell& tile = *gpGame->worldMap.cell(x, y, z);
        const bool present = goal->target == eArtifactRingOfInfiniteGems ? ringQuest(tile, tarnum) :
            tile.type == ARTIFACT && tile.is_trigger && tile.GetArtifactIndex() == goal->target;
        return present && artifactAcquired(win, tarnum);
    }
    case eVCAccumulateCreature:
        return briefing.CreatureType == goal->target && briefing.NumCreatures == goal->quantity &&
               win.CreatureType == goal->target && win.NumCreatures == goal->quantity &&
               !win.CheckForTotalCreatures() && creatureThreshold(win);
    case eVCDefeatMonster: {
        const NewmapCell& monster = *gpGame->worldMap.cell(x, y, z);
        return briefing.MonsterX == x && briefing.MonsterY == y && briefing.MonsterZ == z &&
               win.MonsterX == x && win.MonsterY == y && win.MonsterZ == z && win.CreatureType == goal->target &&
               monster.type == MONSTER && monster.is_trigger && monster.GetCreatureType() == goal->target &&
               monster.monster_info.qty == goal->quantity &&
               !win.CheckForDefeatedMonsterWin(tarnum, tarnum->get_location()) &&
               !win.CheckForDefeatedMonsterWin(tarnum, type_point(x - 1, y, z)) &&
               win.CheckForDefeatedMonsterWin(tarnum, type_point(x, y, z)) && wonByCurrentPlayer(win);
    }
    case eVCFlagAllCreatureGenerators: {
        int surface = 0, underground = 0;
        for (unsigned i = 0; i < gpGame->generatorPool.size(); ++i) {
            const generator& site = gpGame->generatorPool[i];
            if (site.genClass != CREATURE_GENERATOR_1 || site.type[0] != goal->target ||
                site.get_owner() != NO_PLAYER)
                return false;
            if (site.mapZ == 0 && site.genType == 71)
                ++surface;
            if (site.mapZ == 1 && site.genType == 16)
                ++underground;
        }
        return gpGame->generatorPool.size() == goal->quantity && surface == 7 && underground == 6 &&
               !win.CheckForFlaggedGeneratorWin() && lastDwelling(win);
    }
    }
    return false;
}

// Probe event handlers on copies. The actual opening must still be undecided
// before we credit a day-one victory for the next transfer.
static void checkObjectives(int chapter, int scenario, const NewSMapHeader& briefing, hero* tarnum)
{
    check(validLoss(chapter, scenario, briefing.m_lossCondition, tarnum),
          "the loss condition protects the actual Tarnum or honors the map's explicit exception");
    check(validVictory(chapter, scenario, briefing.m_victoryCondition, tarnum),
          chapter == 5 && scenario == 4 ?
              "HC5.4 retains the victory for defeating Targor despite his player number matching the human team" :
              "the loaded victory rule starts unfulfilled and recognizes the exact target");
    const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
    const LossConditionStruct& loss = gpGame->sMapHeader.m_lossCondition;
    // The Dragontalker is a single-player collection map with no opponent.
    const bool alone = chapter == 4 && scenario == 1;
    check(!gbGameOver && !gpGame->sCampaign.get_scenario().m_completed && !gpGame->playerDead[giCurPlayer] &&
          !win.GameWon && !loss.GameLost && (GetEnemyCount() == 0) == alone &&
          (!alone || (win.Type == eVCAccumulateCreature && !win.AllowNormalVictory)),
          "normal conquest cannot end the map immediately");
    if (win.Type == eVCNone || win.AllowNormalVictory)
        check(lastEnemy(), "normal conquest distinguishes one surviving enemy from none");
}

static bool playRoute(int number, int route)
{
    const Chapter& data = chapters[number - 1];
    const THeroID tarnum = THeroID(data.hero);
    t_campaign_state& state = gpGame->sCampaign;
    state.selectCampaign(CAMPAIGN_CUSTOM, data.file);
    if (state.m_mapScores.size() != data.count) {
        check(false, data.file);
        return false;
    }
    bool companion = false;
    for (int i = 0; i < data.count; ++i) {
        // The last Sword of Frost scenario has one start, with no choice.
        const bool noBonus = number == 8 && i == 7;
        if (route && noBonus)
            break;
        const int choice = noBonus ? -1 : route;
        printf("    HC%d scenario %d choice %d\n", number, i + 1, choice + 1);
        fflush(stdout);
        t_campaign_header chapter(data.file);
        if (!chapter.open() || chapter.get_region_count() != data.count) {
            check(false, "open campaign at the next briefing");
            return false;
        }
        bool available[8] = { false };
        chapter.compute_scenario_flags(available);
        state.set_scenario(i);
        t_scenario* map = chapter.get_scenario(i);
        NewSMapHeader header;
        const bool ready = available[i] && !state.get_scenario().m_completed &&
            map->get_bonus_count() == (noBonus ? 0 : 2) &&
            chapter.get_starting_position(i, choice) == data.player &&
            chapter.get_map_header(i, header);
        check(ready, "victories unlock the next briefing with the expected choices and owner");
        if (!ready)
            return false;

        // Follow the briefing's normal call sequence, including ResetGame.
        const std::vector<THeroID> before = savedHeroes(state);
        gpGame->ResetGame(map->get_difficulty(), i, &header);
        state.start_scenario(choice);
        memset(ArtifactGoldResource, NEW_MAP_BONUS_RANDOM, sizeof(ArtifactGoldResource));
        playerData& p = gpGame->player[data.player];
        strcpy(p.cName, "Player");
        giThisGamePos = data.player;
        bool started;
        if (noBonus) {
            started = chapter.start_scenario(i, choice);
        } else {
            // The supplied Chronicles all have the bonus-list option type.
            t_bonus_options* options = static_cast<t_bonus_options*>(map->m_options);
            CheckedBonus selected(options->m_bonuses[choice], data, number == 2 && i == 6 && route == 1);
            started = chapter.start_scenario(i, choice);
            if (started)
                check(selected.delivered(), "the chosen bonus runs exactly once");
        }
        check(started, "load the entire embedded campaign scenario");
        if (!started)
            return false;
        check(gpGame->sMapHeader.Name == header.Name && gpGame->sMapHeader.iVersion == 28 &&
              MAP_WIDTH == header.Size && MAP_HEIGHT == header.Size &&
              state.get_scenario_id() == i && state.get_bonus_choice() == choice,
              "map body and selected bonus match the briefing");
        // A missing CRBANKS table would otherwise silently create empty
        // banks and omit the artifact draws during map randomization.
        if (!gpGame->creature_banks.empty()) {
            bool guarded = true;
            for (unsigned bank = 0; bank < gpGame->creature_banks.size(); ++bank)
                guarded = guarded && gpGame->creature_banks[bank].guards.get_creature_total() > 0;
            check(guarded, "the fresh map's creature banks have defending armies");
        }
        const bool controlled = giCurPlayer == data.player && gpCurPlayer == &p && p.IsHuman() &&
            gpGame->GetHero(tarnum)->playerOwner == data.player;
        check(controlled, "the starting player controls Tarnum");
        if (!controlled)
            return false;
        checkObjectives(number, i + 1, header, gpGame->GetHero(tarnum));
        if (i) {
            check(validArrivals(number, i, choice, *map, before),
                  "named and ranked slots receive the eligible survivors and leave spare places vacant");
            check(returnedAtTrigger(tarnum, data.player) && Era::read(Era::PrimaryCredit, tarnum) == i,
                  "Tarnum arrives on the named trigger with his previous map's balance");
        }
        if (number == 4 && i == 2) {
            check(dragonMothersSlots() && map->getMaxCrossoverHeroes() == 1,
                  "The Dragon Mothers places two named heroes and one rank-one slot for player 3");
            if (companion)
                check(returnedAtTrigger(THeroID(18), data.player) && Era::read(Era::PrimaryCredit, 18) == 7,
                      "the other returning hero has a separate trigger and credit");
            if (route)
                Era::store(Era::PrimaryCredit, 18, 8);
        }
        if (number == 4 && i == 3 && route) {
            // Hero 18 is no longer named. The higher rating wins the
            // sole companion, even though its trigger is second in the file.
            const NewmapCell* ranked = gpGame->worldMap.cell(29, 35, 0);
            check(ranked->type == HERO && ranked->GetHeroId() == 18 && Era::read(Era::PrimaryCredit, 18) == 8,
                  "HC4.4 assigns hero 18 to rank two and restores the new balance");
        }
        if (number == 4 && i == 1 && route) {
            check(recruitCompanion(p, data.player), "recruit the second named hero before victory");
            Era::store(Era::PrimaryCredit, 18, 7);
        }

        // Score the day-one position through the campaign's victory code.
        // Advancing the briefing must use the pool this position produced.
        Era::store(Era::PrimaryCredit, tarnum, i + 1);
        state.set_won(chapter);
        const bool last = i + 1 == data.count;
        check(state.get_scenario().m_completed && state.get_scenario().m_completeOrder == i + 1 &&
              state.campaign_won() == last && (state.find_hero(tarnum) != NULL) == !last,
              "the victory records completion and reserves Tarnum only while needed");
        if (number == 4 && i == 1) {
            companion = state.find_hero(THeroID(18)) != NULL;
            check(!route || companion, "the second map carries the recruited companion forward");
        }
        if (!i && !route && !reloadVictory(data)) {
            check(false, "load the complete first victory save before advancing");
            return false;
        }
        Era::endScenario();
    }
    return true;
}

static void playChapter(int number)
{
    const char* root = ResourceManager::ExpansionDirectory();
    const std::string released = std::string(root ? root : ".") + "\\Mods\\WoG\\Maps\\";
    if (GetFileAttributesA(released.c_str()) == DWORD(-1)) {
        if (getenv("H3ERA_TEST_CHRONICLES"))
            check(false, "supply Mods\\WoG\\Maps for the selected Chronicle");
        else
            printf("Chronicles maps absent, skipping HC%d\n", number);
        return;
    }
    Era::endScenario();
    // Monster quests resolve their directions when the map opens, before any hero visits a hut.
    const bool ready = InitializeGeneralText() && InitializeArrayText() &&
        InitializePrimaryStatNames() && InitializeSecondarySkillLevelNames() &&
        InitializeSeerHutText() && !g_seerHutNameList.empty() &&
        initialize_creature_bank_traits() && InitializeCreatureGeneratorNames() &&
        InitializeTownNameText() && InitializeTerrainNames() && InitializeMineNames() &&
        InitializeRandomSignText() && InitializeRandomTavernText() && InitializeAdvObjNames() &&
        InitializePlayerColors() && InitializeResourceNames() && InitializeAdventureEventText() &&
        InitializeMineEventText() && InitializeArtifactEventText() && town::InitializeBuildingCostsTables();
    check(ready, "load campaign map text and building tables");
    if (!ready)
        return;
    gpAdvManager = new advManager;
    gpSearchArray = new searchArray;
    giNumHumanPlayers = 1;
    gbInCampaign = true;
    selectPlayer(chapters[number - 1].player);
    SRand(2306);
    if (playRoute(number, 0))
        playRoute(number, 1);
    gbInCampaign = false;
}

static void playHC1() { playChapter(1); }
static void playHC2() { playChapter(2); }
static void playHC3() { playChapter(3); }
static void playHC4() { playChapter(4); }
static void playHC5() { playChapter(5); }
static void playHC6() { playChapter(6); }
static void playHC7() { playChapter(7); }
static void playHC8() { playChapter(8); }

} // namespace ChronicleChecks
