// The state of a game as text, by the names the port's headers use. The
// original's saves have the port's format, so this reads both games.
//
// What has no name here is not lost: dump() also writes the save itself and
// which function wrote which bytes, and compare.py reports every byte that
// differs outside the named fields.
#define private public
#define protected public
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "zlib.h"
#include <stdarg.h>
#include "town.h"
#include "mapcell.h"
#include "creature_bank.h"
#include "advmgr.h"
#include "bridge.h"
#include "state.h"
#include "era_career.h"
#include "era_commanders.h"
#include "era_ranks.h"
#include "era_spies.h"
#undef private
#undef protected
#include "oracle.h"
#include <stdio.h>
#include <limits.h>
#include <set>
#include <string>

namespace Oracle {

static gzFile g_out;
static std::string* g_text;     // takes the lines instead of the file

static void print(gzFile file, const char* format, ...)
{
    static char text[20000];
    va_list list;
    va_start(list, format);
    int size = _vsnprintf(text, sizeof(text), format, list);
    va_end(list);
    if (g_text) {
        g_text->append(text, size < 0 ? 0 : size);
        return;
    }
    if (size < 0 || gzwrite(file, text, size) != size)
        fail("cannot write a dump");
}
static std::string g_prefix;
static std::set<std::pair<int, int> > g_kept;   // the port's own state that carry() took from variables of scripts

static void put(const char* name, int value)
{
    print(g_out, "%s%s=%d\n", g_prefix.c_str(), name, value);
}

static void put(const char* name, int index, int value)
{
    print(g_out, "%s%s.%d=%d\n", g_prefix.c_str(), name, index, value);
}

static void put(const char* name, const char* value)
{
    print(g_out, "%s%s=%s\n", g_prefix.c_str(), name, field(value));
}

static void begin(const char* kind, int index)
{
    char text[64];
    sprintf(text, "%s.%d.", kind, index);
    g_prefix = text;
}

static void army(const char* name, const armyGroup& group)
{
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        print(g_out, "%s%s.%d=%d x %d\n", g_prefix.c_str(), name, i,
                group.numTroops[i] ? group.armies[i] : -1, group.numTroops[i]);
}

static void dumpHero(const hero& h)
{
    int i;
    begin("hero", h.id);
    put("name", h.name);
    put("owner", h.playerOwner);
    put("x", h.mapX);
    put("y", h.mapY);
    put("z", h.mapZ);
    put("covers", h.type);
    put("coversTrigger", h.was_trigger);
    put("coversInfo", h.extra_info);
    put("class", h.hero_class);
    if (Era::subscribed(Era::onHeroSheet, "advanced_classes")) {
        put("chosenPath", Era::careerValue(h.id, Era::ChosenPath));
        put("delayedChoice", Era::careerValue(h.id, Era::DelayedChoice));
        put("activePath", Era::careerValue(h.id, Era::ActivePath));
        put("activeLevel", Era::careerValue(h.id, Era::ActiveLevel));
    }
    put("level", h.Level);
    put("experience", h.experience);
    put("mana", h.mana);
    put("movement", h.currMobility);
    put("maxMovement", h.maxMobility);
    put("attack", h.stats[0]);
    put("defense", h.stats[1]);
    put("power", h.stats[2]);
    put("knowledge", h.stats[3]);
    put("morale", h.moraleBonus);
    put("luck", h.luckBonus);
    put("flags", h.flags);
    put("asleep", h.IsSleeping);
    put("formation", h.formation);
    put("facing", h.facing);
    put("levelSeed", h.iLevelSeed);
    put("lastWisdom", h.lastWisdom);
    put("lastMagicSchool", h.last_magic_school_level);
    put("dimensionDoors", h.dWalkSpellsCast);
    put("disguise", h.disguiseLevel);
    put("flight", h.flightLevel);
    put("waterWalk", h.waterWalkLevel);
    put("skills", h.numSSs);
    put("patrolX", h.patrolX);
    put("patrolY", h.patrolY);
    put("patrolRadius", h.patrolRadius);
    put("visited.training", h.TrainingGroundFlags);
    put("visited.tower", h.DefenseTowerFlags);
    put("visited.garden", h.GardenOfRevelationFlags);
    put("visited.camp", h.MercCampFlags);
    put("visited.power", h.PowerSchoolFlags);
    put("visited.tree", h.TreeOfKnowledgeFlags);
    put("visited.library", h.LibraryFlags);
    put("visited.arena", h.ArenaFlags);
    put("visited.magic", h.MagicSchoolFlags);
    put("visited.war", h.WarSchoolFlags);
    put("visited.university", h.UniversityFlags);
    put("visited.shrine1", h.Shrine1Flags);
    put("visited.shrine2", h.Shrine2Flags);
    put("visited.shrine3", h.Shrine3Flags);
    army("army", h.heroArmy);
    for (i = 0; i < kNumSecSkills; ++i) {
        put("skill", i, Era::skillRank(&h, i));
        put("skillOrder", i, h.SSOrder[i]);
    }
    for (i = 0; i < kNumArtifactSlots; ++i)
        print(g_out, "%sworn.%d=%d/%d\n", g_prefix.c_str(), i, h.equipped[i].type, h.equipped[i].spell);
    for (i = 0; i < kNumArtifactSlotClasses; ++i)
        put("locked", i, h.m_lockedSlotCounts[i]);
    for (i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
        print(g_out, "%spack.%d=%d/%d\n", g_prefix.c_str(), i, h.backpack[i].type, h.backpack[i].spell);
    put("packed", h.backpack_count);
    for (i = 0; i < kNumSpells; ++i) {
        put("spell", i, h.in_spellbook[i]);
        put("castable", i, h.available_spells[i]);
    }
}

static void dumpTown(const town& t)
{
    int i, j;
    begin("town", t.id);
    put("name", t.cName.c_str());
    put("owner", t.playerOwner);
    put("type", t.townType);
    put("x", t.mapX);
    put("y", t.mapY);
    put("z", t.mapZ);
    put("builtToday", t.builtThisTurn);
    put("garrison", t.garrisonHero);
    put("visitor", t.occupyingHero);
    put("mageLevel", t.mageLevel);
    put("vortexFull", t.ManaVortexFull);
    put("pondAmount", t.pond_amount);
    put("pondResource", t.pond_resource);
    put("portal", t.summoningType);
    put("portalCount", t.summoningPopulation);
    army("army", t.town_army);
    for (i = 0; i < TOWN_DWELLING_SLOTS; ++i) {
        put("stock", i, t.population[i]);
        put("bonus", i, t.generator_bonus[i]);
    }
    for (i = 0; i < 64; ++i) {
        put("built", i, int(t.populationMask >> i & 1));
        put("allowed", i, int(t.legal_buildings >> i & 1));
    }
    for (i = 0; i < MAGE_GUILD_LEVELS; ++i) {
        put("guildSpells", i, t.maxTownSpellAvailable[i]);
        // One more than usual, for the Tower's library. The rest is never set.
        for (j = 0; j <= MAGE_GUILD_LEVELS - i && j < MAGE_GUILD_COLUMNS; ++j)
            put("guild", i * MAGE_GUILD_COLUMNS + j, t.townSpells[i][j]);
    }
}

static void dumpPlayer(int id)
{
    static const char* const names[NUM_RESOURCES] = {"wood", "mercury", "ore", "sulfur", "crystal", "gems", "gold"};
    const playerData& p = gpGame->player[id];
    int i;
    begin("player", id);
    put("human", p.isHuman);
    put("dead", gpGame->playerDead[id]);
    put("team", gpGame->sMapHeader.teamInfo[id]);
    put("heroes", p.numHeroes);
    put("currentHero", p.currHero);
    for (i = 0; i < p.numHeroes; ++i)
        put("hero", i, p.heroes[i]);
    for (i = 0; i < playerData::TAVERN_RECRUIT_COUNT; ++i)
        put("tavern", i, p.recruits[i]);
    put("personality", p.personality);
    put("puzzlePieces", p.extraPuzzlePieces);
    put("daysWithoutTown", p.iDeathCountDown);
    put("towns", p.numTowns);
    put("currentTown", p.currTown);
    for (i = 0; i < p.numTowns; ++i)
        put("town", i, p.towns[i]);
    for (i = 0; i < NUM_RESOURCES; ++i)
        put(names[i], p.resources[i]);
    put("visited.garden", p.MysticalGardenFlags);
    put("visited.spring", p.MagicSpringFlags);
    put("visited.dead", p.DeadGuyFlags);
    put("visited.leanTo", p.LeanToFlags);
}

// Which bytes the names stand for: each byte is changed in turn to see which
// lines it changes.
static void nameBytes(FILE* out, const char* kind, char* bytes, int size, int hidden, void (*dumpIt)())
{
    std::string was, now;
    g_text = &was;
    dumpIt();
    g_text = &now;
    for (int at = 0; at < size; ++at) {
        if (hidden && at >= hidden && at < hidden + int(sizeof(std::string)))
            continue;
        now.erase();
        bytes[at] = ~bytes[at];
        dumpIt();
        bytes[at] = ~bytes[at];
        for (unsigned i = 0, j = 0; i < was.size() && j < now.size();) {
            unsigned a = was.find('\n', i) + 1, b = now.find('\n', j) + 1;
            unsigned name = was.find('=', i) + 1;
            if (was.compare(i, name - i, now, j, name - i))
                break;      // other lines, as with a number of heroes
            if (was.compare(i, a - i, now, j, b - j)) {
                unsigned start = was.find('.', was.find('.', i) + 1) + 1;
                fprintf(out, "%s\t%d\t%s\n", kind, at, was.substr(start, name - 1 - start).c_str());
            }
            i = a;
            j = b;
        }
    }
    g_text = NULL;
}

static hero* g_hero;
static town* g_town;
static void dumpThisHero() { dumpHero(*g_hero); }
static void dumpThisTown() { dumpTown(*g_town); }
static void dumpThisPlayer() { dumpPlayer(0); }

void nameFields(const char* path)
{
    FILE* out = fopen(path, "w");
    if (!out || sizeof(hero) != 0x492 || sizeof(town) != 0x168 || sizeof(playerData) != 0x168)
        fail("cannot name the fields");
    g_hero = &gpGame->heroPool[0];
    nameBytes(out, "hero", (char*)g_hero, sizeof(hero), 0, dumpThisHero);
    nameBytes(out, "player", (char*)&gpGame->player[0], sizeof(playerData), 0, dumpThisPlayer);
    if (!gpGame->townPool.empty()) {
        g_town = &gpGame->townPool[0];
        nameBytes(out, "town", (char*)g_town, sizeof(town), (char*)&g_town->cName - (char*)g_town, dumpThisTown);
    }
    fclose(out);
}

// The message, guards and treasure that a map or a script gives an object.
static void dumpCustom(const NewmapCell& cell)
{
    if (cell.type == MONSTER && cell.monster_info.custom) {
        const MonsterData& data = gpGame->worldMap.CustomMonsterList[cell.monster_info.index];
        put("message", data.Message.c_str());
        put("artifact", data.Artifact);
        for (int i = 0; i < NUM_RESOURCES; ++i)
            put("resource", i, data.ResQty[i]);
    } else if ((cell.type == ARTIFACT || cell.type == SPELL_SCROLL || cell.type == RESOURCE) && cell.IsCustomized()) {
        const TreasureData& data = gpGame->worldMap.CustomTreasureList[cell.get_custom_index()];
        put("message", data.Message.c_str());
        if (data.HasCustomGuardians)
            army("guards", data.Guardians);
    }
}

// The numbers of a chest of the two new types (src/Game/era_chests.cpp).
enum { ChestNumbers = 10, ChestRolls = 9 };

// Piles keep their native kind 7. A fire, mill or garden holds a regular
// resource in its packed reward and records the bars separately.
enum { MithrilKind = 7, GardenBars = 5 };

// The square's number with this kind and this many bars.
static int withMithril(const NewmapCell& cell, int kind, int bars)
{
    NewmapCell copy(cell);
    switch (cell.type) {
    case CAMPFIRE: return bars << 4 | kind;
    case WINDMILL: copy.set_windmill(EGameResource(kind), short(bars)); break;
    case MYSTICAL_GARDEN: copy.mystic_garden_info.resource = EGameResource(kind); break;
    }
    return copy.extraInfo;
}

static int mithrilOf(const NewmapCell& cell)
{
    return cell.object_type_index < 0 ? 0 : Era::read(Era::MithrilCache, cell.object_type_index);
}

static void carryMithril()
{
    if (!Era::handles(Era::onMithrilFind))
        return;
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                NewmapCell* cell = gpGame->get_cell(type_point(x, y, z));
                if (cell->object_type_index < 0 || !cell->is_trigger)
                    continue;
                int kind, bars;
                switch (cell->type) {
                case RESOURCE: kind = cell->objectIndex; bars = cell->custom_resource_info.qty; break;
                case CAMPFIRE: kind = cell->extraInfo & 15; bars = cell->extraInfo >> 4; break;
                case WINDMILL: kind = cell->get_windmill_resource(); bars = cell->get_windmill_amount(); break;
                case MYSTICAL_GARDEN:
                    kind = cell->GetGardenResource();
                    bars = cell->GardenIsFull() ? GardenBars : 0;
                    break;
                default: continue;
                }
                if (kind != MithrilKind)
                    continue;
                Era::store(Era::MithrilCache, cell->object_type_index, bars);
                if (cell->type != RESOURCE)
                    cell->extraInfo = withMithril(*cell, CRYSTAL, bars);
            }
}

static std::set<int> g_spies;

// Script 20 tracks a destination by the coordinates of the town entrance.
// w51 distinguishes travelling from arrived. The port keeps the departure
// day and computes the delay on the next visit to the hero screen.
void carrySpy(const int* values)
{
    int id = values[0], attempts = values[1], status = values[2], successes = values[3], date = values[4];
    if (unsigned(id) >= kNumHeroes || unsigned(status) > 5 || !Era::subscribed(Era::onHeroAssignment, "wog_espionage"))
        fail("no spy %d of hero %d", status, id);
    int index = id * Era::SpyFieldCount;
    int duty = status == 2 ? 1 : 0, departure = 0;
    if (status && status != 2) {
        bool guard = status >= 4;
        for (int i = 0; i < gpGame->townPool.size(); ++i) {
            const town& t = gpGame->townPool[i];
            if (t.mapX == values[5] && t.mapY == values[6] && t.mapZ == values[7]) {
                duty = guard ? -2 - i : 2 + i;
                break;
            }
        }
        if (!duty)
            fail("spy of hero %d has no town at %d/%d/%d", id, values[5], values[6], values[7]);
        departure = (status == 1 || status == 4) ? gpGame->get_current_turn() - (guard ? 1 : 3) : date;
    }
    Era::store(Era::SpyRecord, index + Era::Duty, duty);
    Era::store(Era::SpyRecord, index + Era::Departure, departure);
    Era::store(Era::SpyRecord, index + Era::Successes, status == 1 ? successes : 0);
    Era::store(Era::SpyRecord, index + Era::PriorDay, status == 1 ? date : 0);
    Era::store(Era::SpyRecord, index + Era::Attempts, status == 1 ? attempts : 0);
    g_spies.insert(id);
}

static void dumpSpy(int id)
{
    begin("spy", id);
    int index = id * Era::SpyFieldCount;
    int duty = Era::read(Era::SpyRecord, index + Era::Duty);
    put("duty", duty);
    if (duty == 0 || duty == 1)
        return;
    int day = gpGame->get_current_turn();
    int delay = Era::read(Era::SpyRecord, index + Era::Departure) + (duty < 0 ? 1 : 3) - day;
    put("wait", delay > 0 ? delay : 0);
    if (duty > 1 && delay <= 0) {
        put("successes", Era::read(Era::SpyRecord, index + Era::Successes));
        put("attempts", day == Era::read(Era::SpyRecord, index + Era::PriorDay)
            ? Era::read(Era::SpyRecord, index + Era::Attempts) : 0);
    }
}

// The .wog recording has six visible skills. The game also saves S6
// and OldHeroExp, which scripts can set independently with CO:S6 and CO:X0.
// _B1.cpp:3420-3432 writes fixed-size blocks through the end of MP3.
// Read just that prefix and the NPCS records of this original save.
struct CommanderFields {
    int resistanceRank;
    int oldHeroExperience;
    int healthOffset;
    int damageOffset;
    int stones[4];
    bool spoils;
};
static CommanderFields s_commanders[kNumHeroes];

void readCommanderFields(TAbstractFile* file)
{
    if (!Era::subscribed(Era::onCommanderProgress, "wog_commanders"))
        return;
    char bytes[8192];
    if (file->read(bytes,4)!=4 || (memcmp(bytes,"ZVSS",4) && memcmp(bytes,"ZVZS",4)))
        fail("missing WoG save header before Commander records");
    unsigned left = 1318828-4;
    while (left) {
        const unsigned size = left < sizeof(bytes) ? left : sizeof(bytes);
        if (file->read(bytes,size) != size)
            fail("short WoG save before Commander records");
        left -= size;
    }
    if (file->read(bytes,8)!=8 || memcmp(bytes,"-MP3NPCS",8))
        fail("missing Commander records after MP3");
    // AdjastCommanderStat (npc.cpp:3137) adds the four Power Stones
    // directly to MP, AT, DF and SP. WoG 51 raises base speed to five.
    const int primary[] = {11, 7, 8, 12};
    const int base[] = {1, 5, 5, Era::enhancedCommanders() ? 5 : 4};
    for (int id=0; id<kNumHeroes; ++id) {
        int npc[0x128/4];
        if (file->read(npc,sizeof(npc))!=sizeof(npc) || npc[2]!=id ||
            unsigned(npc[5])>1 || unsigned(npc[20])>5 || unsigned(npc[71])>74)
            fail("invalid Commander record for hero %d",id);
        CommanderFields& fields = s_commanders[id];
        fields.spoils = npc[5] != 0;
        fields.resistanceRank = npc[20];
        fields.oldHeroExperience = npc[69];
        // CO:X2 can leave HP and DM at an earlier level (npc.cpp:3027).
        fields.healthOffset = npc[9] - (40 + 20*npc[71]);
        fields.damageOffset = npc[10] - (12 + 4*npc[71]);
        for (int i=0; i<4; ++i) {
            const int value = npc[primary[i]];
            if (value < base[i] || value > base[i]+100000)
                fail("unsupported Commander primary %d for hero %d, value %d",primary[i]-7,id,value);
            fields.stones[i] = value-base[i];
        }
    }
}

void carry(const char* name)
{
    g_spies.clear();
    char kind[16], line[512];
    enum { ClassVariables = 8 };
    int career[ClassVariables], classes = 0;
    FILE* file = fopen((std::string(HERE) + name).c_str(), "r");
    if (!file)
        fail("cannot read %s", name);
    for (int i = 0; i < (kNumHeroes + gpGame->townPool.size()) * 7; ++i) {
        Era::store(Era::StackType, i, 0);
        Era::store(Era::StackCount, i, 0);
        Era::store(Era::StackXP, i, 0);
        Era::store(Era::StackBanner, i, 0);
        Era::store(Era::BannerCount, i, 0);
    }
    while (fgets(line, sizeof(line), file)) {
        int n[32] = {0}, count = 0, at, next;
        if (sscanf(line, "%15s%n", kind, &at) != 1)
            fail("%s: %s", name, line);
        for (; count < 32 && sscanf(line + at, "%d%n", &n[count], &next) == 1; ++count)
            at += next;
        if (!strcmp(kind, "commander") && count == 24) {
            Era::Commander c = {n[1], n[2], n[3], n[4]};
            c.abilities = n[5];
            if (unsigned(n[0]) >= kNumHeroes)
                fail("%s: Commander index %d out of range",name,n[0]);
            const CommanderFields& fields = s_commanders[n[0]];
            c.resistanceRank = fields.resistanceRank;
            c.healthOffset = fields.healthOffset;
            c.damageOffset = fields.damageOffset;
            c.spoils = fields.spoils;
            for (int j = 0; j < 4; ++j)
                c.stones[j] = fields.stones[j];
            for (int i = 0; i < 6; ++i) {
                c.skills[i] = n[6 + i];
                c.equipment[i] = n[12 + 2 * i] ? n[12 + 2 * i] : -1;
                c.battles[i] = n[13 + 2 * i];
            }
            if (Era::subscribed(Era::onCommanderProgress, "wog_commanders")) {
                Era::saveCommander(n[0], c);
                // The original normally settles before each case. Its
                // setup can then write the hero baseline again (CO:X0).
                const __int64 due = __int64(gpGame->heroPool[n[0]].experience) - fields.oldHeroExperience;
                if (due < -INT_MAX || due > INT_MAX)
                    fail("%s: Commander experience difference out of range for hero %d", name, n[0]);
                Era::store(Era::CommanderDue, n[0], int(due));
            }
        } else if (!strcmp(kind, "stack") && count == 6) {
            if (Era::handles(Era::onBattleExperience)) {
                Era::store(Era::StackType, n[0], n[1] + 1);
                Era::store(Era::StackCount, n[0], n[2]);
                Era::store(Era::StackXP, n[0], n[3]);
                Era::store(Era::StackBanner, n[0], n[4]);
                Era::store(Era::BannerCount, n[0], n[5]);
            }
        } else if (!strcmp(kind, "mine") && count == 5) {
            if (Era::handles(Era::onMineReserve)) {
                if (unsigned(n[0]) >= gpGame->minePool.size())
                    fail("%s: no mine %d", name, n[0]);
                const mine& m = gpGame->minePool[n[0]];
                if (m.mapX != n[1] || m.mapY != n[2] || m.mapZ != n[3])
                    fail("%s: coordinates of mine %d differ from the original save", name, n[0]);
                Era::store(Era::MineDays, n[0], n[4]);
            }
        } else if (!strcmp(kind, "chest") && count == 3 + ChestRolls) {
            if (Era::handles(Era::onChestFill))
                for (int i = 0; i < ChestRolls; ++i)
                    Era::store(Era::CofferSeed, Era::tile(type_point(n[0], n[1], n[2])) * ChestNumbers + i, n[3 + i]);
        } else if (!strcmp(kind, "temper") && count == 2) {
            // hero::aggression, which is private and not in a saved game.
            hero* who = gpGame->GetHero(THeroID(n[0]));
            float value;
            memcpy(&value, &n[1], sizeof(value));
            memcpy((char*)who + 0x47A, &value, sizeof(value));
            if (who->get_aggression() != value)
                fail("%s: hero::aggression is not where it was", name);
        } else if (!strcmp(kind, "seed") && count == 1)
            Era::store(Era::ScriptSeed, 0, n[0]);
        else if (!strcmp(kind, "rank") && count == 3)
            Era::setRank(gpGame->GetHero(THeroID(n[0])), n[1], n[2] + 3);
        else if (!strcmp(kind, "state") && count == 3 && !n[0]) {
            // advanced classes skills.erm:407-427, 1334-1338. Keep the
            // chosen path even when the hero no longer has enough points
            // to hold it. Master flags give the mask 1/2/4, also for pairs.
            if (n[1] != classes || classes >= kNumHeroes * ClassVariables)
                fail("%s: unexpected class variable %d", name, n[1]);
            const int hero = classes / ClassVariables;
            career[classes++ % ClassVariables] = n[2];
            if (classes % ClassVariables == 0) {
                const int path = (career[2] == 1) + 2 * (career[3] == 1) + 4 * (career[4] == 1);
                const bool grand = career[5] == 1 || career[6] == 1 || career[7] == 1;
                Era::setCareerValue(hero, Era::ChosenPath, career[0]);
                Era::setCareerValue(hero, Era::DelayedChoice, career[1]);
                Era::setCareerValue(hero, Era::ActivePath, path);
                Era::setCareerValue(hero, Era::ActiveLevel, !path ? 0 : grand ? 5 : 4);
            }
        } else if (!strcmp(kind, "state") && count == 3) {
            Era::store(Era::Field(n[0]), n[1], n[2]);
            g_kept.insert(std::make_pair(n[0], n[1]));
        } else
            fail("%s: %s", name, line);
    }
    fclose(file);
    if (classes != (Era::subscribed(Era::onHeroSheet, "advanced_classes") ? kNumHeroes * ClassVariables : 0))
        fail("%s: incomplete or unexpected class variables (%d)", name, classes);
    carryMithril();
}

// The records are compared as the original shows them, counted again for the troops of
// now. The game goes on with the records as they were.
static void dumpStacks(armyGroup& group, int first)
{
    static const Era::Field fields[] =
        {Era::StackType, Era::StackCount, Era::StackXP, Era::StackBanner, Era::BannerCount};
    int kept[armyGroup::ARMY_GROUP_SLOT_COUNT][5];
    int slot, k;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot)
        for (k = 0; k < 5; ++k)
            kept[slot][k] = Era::read(fields[k], first + slot);
    Era::syncRanks(group);
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (int xp = Era::read(Era::StackXP, first + i))
            put("army.xp", i, xp);
    for (int j = 0; j < armyGroup::ARMY_GROUP_SLOT_COUNT; ++j)
        if (int banner = Era::read(Era::StackBanner, first + j))
            print(g_out, "%sarmy.banner.%d=%d x %d\n", g_prefix.c_str(), j, banner,
                    Era::read(Era::BannerCount, first + j));
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot)
        for (k = 0; k < 5; ++k)
            Era::store(fields[k], first + slot, kept[slot][k]);
}

// What WoG saves beside the game's own state.
static void dumpCompanions()
{
    for (int i = 0; i < kNumHeroes; ++i) {
        Era::Commander c;
        begin("hero", i);
        dumpStacks(gpGame->heroPool[i].heroArmy, i * 7);
        if (!Era::commanderState(&gpGame->heroPool[i], c))
            continue;
        // CommanderArtsAI can transfer gear even when CO:E0 has
        // dismissed the wearer, as when a hero destroys a Power Stone.
        for (int slot = 0; slot < 6; ++slot)
            if (c.equipment[slot] >= 0)
                print(g_out, "%scommander.worn.%d=%d/%d\n", g_prefix.c_str(), slot,
                      c.equipment[slot], c.battles[slot]);
        if (!c.status)
            continue;
        put("commander.dead", c.status == 2);
        put("commander.class", c.faction);
        put("commander.level", c.level);
        put("commander.experience", c.experience);
        put("commander.abilities", c.abilities);
        if (c.healthOffset)
            put("commander.baseHP", 40+20*c.level+c.healthOffset);
        if (c.damageOffset)
            put("commander.baseDamage", 12+4*c.level+c.damageOffset);
        if (c.spoils)
            put("commander.spoils", 1);
        for (int stone = 0; stone < 4; ++stone)
            if (c.stones[stone])
                put("commander.stone", stone, c.stones[stone]);
        put("commander.skill", 6, c.resistanceRank);
        for (int j = 0; j < 6; ++j)
            put("commander.skill", j, c.skills[j]);
    }
    for (int t = 0; t < gpGame->townPool.size(); ++t) {
        begin("town", t);
        dumpStacks(gpGame->townPool[t].town_army, (kNumHeroes + t) * 7);
    }
}

static void dumpChest(const NewmapCell& cell, const type_point& at)
{
    if (cell.type == TREASURE_CHEST && cell.is_trigger && (cell.objectIndex == 1 || cell.objectIndex == 5)
        && Era::handles(Era::onChestFill))
        for (int i = 0; i < ChestRolls; ++i)
            put("contents", i, Era::read(Era::CofferSeed, Era::tile(at) * ChestNumbers + i));
}

static void dumpMap()
{
    char text[64];
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                const NewmapCell& cell = *gpGame->worldMap.cell(x, y, z);
                sprintf(text, "map.%d.%d.%d.", x, y, z);
                g_prefix = text;
                put("terrain", cell.GroundSet);
                put("flags", cell.cellFlags & ~0x80);
                put("animated", cell.cellFlags >> 7 & 1);
                put("road", cell.RoadSet);
                put("type", cell.type);
                const int bars = cell.type == RESOURCE || cell.is_trigger ? mithrilOf(cell) : 0;
                put("subtype", bars && cell.type == RESOURCE ? MithrilKind : cell.objectIndex);
                put("info", bars && cell.type != RESOURCE ? withMithril(cell, MithrilKind, bars) : cell.extraInfo);
                dumpCustom(cell);
                dumpChest(cell, type_point(x, y, z));
                put("seen", *(unsigned short*)&mapExtra[(z * MAP_HEIGHT + y) * MAP_WIDTH + x]);
            }
}

static void dumpSites()
{
    int i, j, k;
    for (i = 0; i < gpGame->minePool.size(); ++i) {
        const mine& m = gpGame->minePool[i];
        begin("mine", i);
        put("owner", m.playerOwner);
        put("type", m.type);
        put("abandoned", m.is_abandoned);
        if (m.type != mine::MINE_TYPE_LIGHTHOUSE && Era::handles(Era::onMineReserve)) {
            const int days = Era::read(Era::MineDays, i);
            put("reserve", days < 0 ? 0 : days); // the port marks a closed mine with -1
        }
        put("x", m.mapX);
        put("y", m.mapY);
        put("z", m.mapZ);
        army("army", m.m_guards);
    }
    for (i = 0; i < gpGame->generatorPool.size(); ++i) {
        const generator& g = gpGame->generatorPool[i];
        begin("dwelling", i);
        put("owner", g.playerOwner);
        put("class", g.genClass);
        put("type", g.genType);
        put("x", g.mapX);
        put("y", g.mapY);
        put("z", g.mapZ);
        for (j = 0; j < GENERATOR_CREATURE_SLOTS; ++j) {
            put("creature", j, g.type[j]);
            put("stock", j, g.population[j]);
        }
        army("army", g.guards);
    }
    for (i = 0; i < gpGame->garrisonPool.size(); ++i) {
        const garrison& g = gpGame->garrisonPool[i];
        begin("garrison", i);
        put("owner", g.playerOwner);
        put("removable", g.m_removableTroops);
        put("x", g.mapX);
        put("y", g.mapY);
        put("z", g.mapZ);
        army("army", g.garrisonArmy);
    }
    for (i = 0; i < gpGame->BlackMarkets.size(); ++i) {
        begin("blackMarket", i);
        for (j = 0; j < MARKET_ARTIFACT_COUNT; ++j)
            put("artifact", j, gpGame->BlackMarkets[i].artifacts[j]);
    }
    for (i = 0; i < gpGame->university_pool.size(); ++i) {
        begin("university", i);
        for (j = 0; j < UNIVERSITY_SKILL_COUNT; ++j)
            put("skill", j, gpGame->university_pool[i].skills[j]);
    }
    for (i = 0; i < gpGame->creature_banks.size(); ++i) {
        type_creature_bank& b = gpGame->creature_banks[i];
        begin("bank", i);
        army("army", b.guards);
        for (j = 0; j < NUM_RESOURCES; ++j)
            put("resource", j, b.resources[j]);
        put("creature", b.reward_creature);
        put("creatures", b.reward_creatures);
        for (k = 0; k < b.artifacts.size(); ++k)
            put("artifact", k, b.artifacts[k]);
    }
}

static void dumpGame()
{
    int i;
    g_prefix = "";
    put("day", gpGame->day);
    put("week", gpGame->week);
    put("month", gpGame->month);
    put("weekType", giWeekType);
    put("weekExtra", giWeekTypeExtra);
    put("monthType", giMonthType);
    put("monthExtra", giMonthTypeExtra);
    put("currentPlayer", giCurPlayer);
    put("difficulty", gpGame->sSetup.difficulty);
    put("grail.x", gpGame->ultimateX);
    put("grail.y", gpGame->ultimateY);
    put("grail.z", gpGame->ultimateZ);
    put("rumour", gpGame->cCurRumour);
    for (i = 0; i < MARKET_ARTIFACT_COUNT; ++i)
        put("merchant", i, gpGame->marketArtifacts[i]);
    for (i = 0; i < kNumArtifacts; ++i) {
        put("artifactUsed", i, gpGame->artifactAllocInfo[i]);
        put("artifactReserved", i, gpGame->reservedArtifactInfo[i]);
    }
    for (i = 0; i < kNumHeroes; ++i)
        put("heroPlace", i, gpGame->heroAllocInfo[i]);
    for (i = 0; i < kNumPlayers; ++i)
        dumpPlayer(i);
    for (i = 0; i < kNumHeroes; ++i)
        dumpHero(gpGame->heroPool[i]);
    for (i = 0; i < gpGame->townPool.size(); ++i)
        dumpTown(gpGame->townPool[i]);
    dumpSites();
    dumpCompanions();
    for (std::set<int>::const_iterator s = g_spies.begin(); s != g_spies.end(); ++s)
        dumpSpy(*s);
    for (std::set<std::pair<int, int> >::const_iterator k = g_kept.begin(); k != g_kept.end(); ++k) {
        begin("state", k->first);
        put("value", k->second, Era::read(Era::Field(k->first), k->second));
    }
    dumpMap();
}

// The save, and beside it the function that wrote each part.
class Raw : public TAbstractFile {
public:
    Raw(const char* name)
    {
        m_bytes = gzopen((std::string(name) + ".raw.gz").c_str(), "wb1");
        m_index = gzopen((std::string(name) + ".index.gz").c_str(), "wb1");
        m_at = 0;
    }
    ~Raw()
    {
        gzclose(m_bytes);
        gzclose(m_index);
    }
    virtual unsigned int read(void*, unsigned int) { return 0; }
    virtual unsigned int write(const void* data, unsigned int size)
    {
        const char* writer = functionAt(*((unsigned*)&data - 1));
        if (m_writer != writer) {
            m_writer = writer;
            print(m_index, "%u %s\n", m_at, writer);
        }
        m_at += size;
        return gzwrite(m_bytes, (void*)data, size);
    }

private:
    gzFile m_bytes;
    gzFile m_index;
    unsigned m_at;
    std::string m_writer;
};

void dump(const char* name)
{
    g_out = gzopen((std::string(name) + ".txt.gz").c_str(), "wb1");
    if (!g_out)
        fail("cannot write %s", name);
    dumpGame();
    gzclose(g_out);
    Raw raw(name);
    typedef int (__fastcall *Save)(game*, int, TAbstractFile*);
    ((Save)address("?Save@game@@AAEHPAVTAbstractFile@@@Z"))(gpGame, 0, &raw);
}

}
