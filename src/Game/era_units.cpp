// Named creatures belong to a scenario. Its rule book owns the names and
// artwork references until endScenario restores the game's original tables.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "objecttype.h"
#include "mapcell.h"
#include "monframeinfo.h"
#include "resourcemanager.h"
#include "modpicture.h"
#include "lodfile.h"
#include "resrce.h"
#include "expansion.h"
#include "era.h"
#include "era_language.h"
#include "era_creatures.h"
#include "era_rule_host.h"
#include "era_sites.h"
#include "bridge.h"

namespace Era {
namespace {
typedef char CheckCreatureCapacity[creatureCapacity == kMaxCreatureRows ? 1 : -1];
const UnitRow* rows[kMaxCreatureRows];
int limit = kNumCreatureAndSiegeWeaponTypes;
unsigned templatesAdded;
const WanderingPool* pool;

bool reject(const UnitRow& row, const std::string& reason)
{
    report(("Creature " + std::string(row.key) + " " + reason).c_str());
    return false;
}

bool spriteType(const char* name, unsigned type)
{
    LODFile* file = ResourceManager::PointToSpriteResource(name);
    const LODEntry* entry = file ? file->getItemIndex(name) : NULL;
    u32 header[4];
    return entry && entry->size >= 800 && !file->read(header, sizeof(header)) &&
           header[0] == type && header[1] && header[2] && header[3];
}

bool portraitSize(const ModPicture& picture, bool large)
{
    return picture.width == (large ? 58 : 32) && picture.height == (large ? 64 : 32);
}

bool ready(const UnitRow& row, int id)
{
    if (hasTemplate(MONSTER, id))
        return reject(row, "already has a map template");
    if (row.missile[0] && !ResourceManager::PointToSpriteResource(row.missile))
        return reject(row, std::string("requires ") + row.missile);
    if (!spriteType(row.battle, RType_creature))
        return reject(row, "has an incompatible battle sprite");
    for (int p = 0; p < 2; ++p) {
        const char* file = p ? row.smallPortrait : row.portrait;
        const ModPicture* picture = ResourceManager::GetModPicture(file);
        if (!picture)
            return reject(row, std::string("requires the picture ") + file);
        if (!portraitSize(*picture, p == 0))
            return reject(row, std::string("has a portrait of the wrong size in ") + file);
    }
    static const char* const actions[] = { "move", "attk", "dfnd", "kill", "wnce", "shot" };
    for (int i = 0; i < (row.shots ? 6 : 5); ++i) {
        const std::string name = std::string(row.sound) + actions[i];
        if (!ResourceManager::HasSample(name.c_str()))
            return reject(row, "requires the sound " + name);
    }
    return true;
}

std::vector<int> repainted;

bool applyAppearance(int id, const UnitAppearance& art)
{
    if (!unitAvailable(id) || !creatureTable[id].m_name)
        return false;
    if (*art.battle) {
        if (!spriteType(art.battle, RType_creature))
            return false;
        creatureTable[id].m_sprite_name = art.battle;
    }
    if (*art.portrait) {
        for (int p = 0; p < 2; ++p) {
            const char* name = p ? art.smallPortrait : art.portrait;
            const ModPicture* picture = ResourceManager::GetModPicture(name);
            if (!picture || !portraitSize(*picture, p == 0))
                return false;
        }
        const int frame = id + CREATURE_PORTRAIT_FIRST_FRAME;
        ResourceManager::RedirectFrame("twcrport.def", frame, art.portrait);
        ResourceManager::RedirectFrame("cprsmall.def", frame, art.smallPortrait);
        if (!rows[id]) repainted.push_back(frame);
    }
    return true;
}

void install(int id, const UnitRow& r)
{
    TCreatureTypeTraits& t = creatureTable[id];
    t.townType = TTownType(r.faction);
    t.level = r.tier - 1;
    t.cSamplePrefix = r.sound;
    t.m_sprite_name = r.battle;
    t.attributes = r.flags | (r.shots ? creatureShootingArmy : 0);
    t.m_name = r.name;
    t.m_plural_name = r.plural;
    t.special_ability = r.ability;
    int i;
    for (i = 0; i < NUM_RESOURCES; ++i)
        t.cost[i] = r.cost[i];
    t.baseFightValue = r.fight;
    t.AI_value = r.value;
    t.growthRate = r.growth;
    t.horde_growth_rate = static_cast<i16>(r.horde);
    t.hitPoints = r.health;
    t.speed = r.speed;
    t.attackSkill = r.attack;
    t.defenseSkill = r.defense;
    t.damageLowBound = r.low;
    t.damageHighBound = r.high;
    t.numShots = r.shots;
    t.m_numSpells = r.casts;
    t.wanderingLow = r.bandLow;
    t.wanderingHigh = r.bandHigh;

    SMonFrameInfo animation;
    animation.iFidgetFrequency = r.fidgetMs;
    animation.iWalkCycleTime = r.walkMs;
    animation.iAttackStartCycleTime = r.attackMs;
    animation.iFlightPixelSpan = r.flightPixels;
    animation.iExtraNumTroopsXOffset = r.countOffset;
    animation.iAttackFrames = r.climax;
    for (i = 0; i < 6; ++i)
        animation.iMissileOffset[i/2][i%2] = static_cast<i16>(r.offset[i]);
    for (i = 0; i < 12; ++i)
        animation.fArrowAngle[i] = r.angleTenths[i] / 10.0f;
    setUnitAnimation(id, animation);
    const int frame = id + CREATURE_PORTRAIT_FIRST_FRAME;
    ResourceManager::RedirectFrame("twcrport.def", frame, r.portrait);
    ResourceManager::RedirectFrame("cprsmall.def", frame, r.smallPortrait);
}
}

int unitLimit() { return limit; }

bool checkMapUnit(int id)
{
    if (id < kNumCreatureAndSiegeWeaponTypes || unitAvailable(id))
        return true;
    if (running())
        report(("The map requires an unavailable creature " + numberText(id)).c_str());
    return false;
}

const char* unitMissile(int id)
{
    return unsigned(id) < limit && rows[id] && rows[id]->missile[0] ? rows[id]->missile : NULL;
}

bool validatePool()
{
    if (!pool)
        return true;
    bool levels[kNumCreatureLevels] = { false };
    for (int i = 0; i < pool->count; ++i) {
        const int id = pool->units[i];
        if (!ordinaryUnit(id) || !hasTemplate(MONSTER, id) || unsigned(creatureTable[id].level) >= kNumCreatureLevels) {
            report(("Invalid wandering creature " + numberText(id)).c_str());
            return false;
        }
        levels[creatureTable[id].level] = true;
    }
    for (int tier = 0; pool->replace && tier < kNumCreatureLevels; ++tier)
        if (!levels[tier]) {
            report(("The wandering pool needs a creature of tier " + numberText(tier + 1)).c_str());
            return false;
        }
    return true;
}

bool wanderers(int lowest, int highest, std::vector<int>& units)
{
    if (!pool)
        return false;
    for (int i = 0; i < pool->count; ++i) {
        const int id = pool->units[i];
        const int level = akCreatureTypeTraits[id].level;
        if (level >= lowest && level <= highest)
            units.push_back(id);
    }
    return pool->replace;
}

// Random maps are made before the scenario has a runtime. Both stages
// require the same map sprite, validated footprint and single entrance.
bool monsterPicture(const UnitRow& row, int id, TObjectType& object)
{
    std::string mask(row.adventure);
    mask.replace(mask.rfind('.'), 4, ".msk");
    if (!ResourceManager::PointToSpriteResource(mask.c_str()))
        return reject(row, "requires " + mask);
    if (!spriteType(row.adventure, RType_advobj))
        return reject(row, std::string("requires an adventure sprite ") + row.adventure);
    object.setImageName(row.adventure).setType(MONSTER).setExtra(id).setBUnderlay(false);
    object.setBCellPassable(0, 0, false).setBCellTrigger(0, 0, true);
    object.setRecommendedTerrainMask(TTerrainMask().set());
    if (!object.hasTrigger() || !object.getWidth() || !object.getHeight() ||
        object.getWidth() > OBJECT_MASK_WIDTH || object.getHeight() > OBJECT_MASK_HEIGHT)
        return reject(row, std::string("invalid wandering mask for ") + row.adventure);
    return true;
}

bool installUnits()
{
    const Rules::Api* api = Rules::active();
    pool = api->game->wanderers(api->session);
    int id;
    for (id = kNumCreatureAndSiegeWeaponTypes; id < kMaxCreatureRows; ++id) {
        const UnitRow* row = api->game->unit(api->session, id);
        if (!row)
            continue;
        TObjectType object;
        if (!ready(*row, id) || !monsterPicture(*row, id, object))
            return false;
        std::vector<CObjectType>& types = gpGame->worldMap.m_objectTypeTemplates[MONSTER];
        types.push_back(CObjectType(object));
        types.back().m_mapTypeId = -1;
        ++templatesAdded;
        rows[id] = row;
        limit = id + 1;
        install(id, *row);
    }
    for (id = 0; id < limit; ++id) {
        const UnitAppearance* art = api->game->appearance(api->session, id);
        if (art && !applyAppearance(id, *art)) {
            report(("Unavailable creature or incompatible artwork for " + numberText(id)).c_str());
            return false;
        }
    }
    return true;
}

void releaseUnits()
{
    for (unsigned i = 0; i < repainted.size(); ++i) {
        const int frame = repainted[i];
        ResourceManager::RedirectFrame("twcrport.def", frame, NULL);
        ResourceManager::RedirectFrame("cprsmall.def", frame, NULL);
    }
    repainted.clear();
    pool = NULL;
    for (int id = kNumCreatureAndSiegeWeaponTypes; id < limit; ++id) {
        if (!rows[id])
            continue;
        rows[id] = NULL;
        static const SMonFrameInfo empty = { {{0}} };
        setUnitAnimation(id, empty);
        const int frame = id + CREATURE_PORTRAIT_FIRST_FRAME;
        ResourceManager::RedirectFrame("twcrport.def", frame, NULL);
        ResourceManager::RedirectFrame("cprsmall.def", frame, NULL);
    }
    if (templatesAdded) {
        std::vector<CObjectType>& types = gpGame->worldMap.m_objectTypeTemplates[MONSTER];
        types.resize(types.size() - templatesAdded);
        templatesAdded = 0;
    }
    limit = kNumCreatureAndSiegeWeaponTypes;
}
}
