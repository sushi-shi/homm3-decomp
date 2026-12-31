// RMG_CustomizeObjectProperties.era, ObjectSound and SoundManager.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "objnames.h"
#include "rmg.h"
#include "armygrp.h"
#include "mapcell.h"
#include "advmgr.h"
#include "resrce.h"
#include "era.h"
#include "era_choices.h"
#include "era_abyss.h"
#include "era_generation.h"
#include "era_lang.h"
#include "era_object_sounds.h"
#include "era_profile.h"
#include "text_compare.h"
#include <map>
#include <string.h>
#include <vector>

namespace Era {

// "sound" in wog_CreatureBanks.json and wog_RMG_CustomizeObjectProperties.json.
struct SiteSound {
    TAdventureObjectType type;
    int kind;
    // NULL and invalid_sound: the game's own.
    const char* enter;
    e_looping_sound_id loop;
};

static const SiteSound g_siteSounds[] = {
    {CREATURE_BANK, CatalogBankMartialSpirit, "WOGMAP11.wav", invalid_sound},
    {CREATURE_BANK, CatalogBankPacification, "WOGMAP11.wav", invalid_sound},
    {CREATURE_BANK, CatalogBankMagicians, "WOGMAP11.wav", invalid_sound},
    {CREATURE_BANK, CatalogBankLegends, "WOGMAP11.wav", invalid_sound},
    {CREATURE_BANK, CatalogBankSanctuary, NULL, beholder_bank_sound},
    {CREATURE_BANK, CatalogBankMansion, "mansionv.wav", mansion_sound},
    {CREATURE_BANK, CatalogBankSpit, NULL, spit_sound},
    {CREATURE_BANK, CatalogBankRedTower, "REDTWRVS.wav", red_tower_sound},
    {CREATURE_BANK, CatalogBankBlackTower, "BLCKTWRS.wav", black_tower_sound},
    {CREATURE_BANK, CatalogBankIvoryTower, "IVORYTOW.wav", ivory_tower_sound},
    {CREATURE_BANK, CatalogBankChurchyard, "CEMETRY.wav", churchyard_sound},
    {CREATURE_BANK, CatalogBankShop, NULL, experimental_shop_sound},
    {CREATURE_BANK, CatalogBankPicket, NULL, picket_sound},
    // WoG's own objects are kinds of pyramids.
    {PYRAMID, CatalogLandmarkVenus, "LUCK.wav", fountain_of_youth_sound},
    {PYRAMID, CatalogLandmarkDwelling, "MILITARY.wav", invalid_sound},
    {PYRAMID, CatalogLandmarkMerchant, "STORE.wav", windmill_sound},
    {PYRAMID, CatalogLandmarkFirstSphinx, "WOGMAP10.wav", invalid_sound},
    {PYRAMID, CatalogLandmarkSecondSphinx, "WOGMAP10.wav", invalid_sound},
    {PYRAMID, CatalogLandmarkThirdSphinx, "WOGMAP10.wav", invalid_sound},
    {PYRAMID, CatalogLandmarkFourthSphinx, "WOGMAP10.wav", invalid_sound},
    {PYRAMID, CatalogLandmarkAir, "LUCK.wav", invalid_sound},
    {PYRAMID, CatalogLandmarkChamber, "ROGUE.wav", invalid_sound},
    {PYRAMID, CatalogLandmarkWater, "LUCK.wav", invalid_sound},
    {PYRAMID, CatalogLandmarkAltar, NULL, lith_one_way_sound},
    {PYRAMID, CatalogLandmarkStones, "NOMAD.wav", invalid_sound},
    {PYRAMID, CatalogLandmarkShrine, "NOMAD.wav", shrine_sound},
    {PYRAMID, CatalogLandmarkEarth, "LUCK.wav", invalid_sound},
    {PYRAMID, CatalogLandmarkAlms, "GAZEBO.wav", invalid_sound},
    {PYRAMID, CatalogLandmarkFire, "LUCK.wav", pillar_of_fire_sound},
    {PYRAMID, CatalogLandmarkAcademy, "MILITARY.wav", swordsman_generator_sound},
    {PYRAMID, CatalogLandmarkPalace, "MORALE.wav", trading_post_sound},
    {PYRAMID, CatalogLandmarkBerserker, "LUCK.wav", fountain_of_fortune_sound},
    {PYRAMID, CatalogLandmarkSkull, NULL, lith_one_way_sound},
    {PYRAMID, CatalogLandmarkWorkshop, "STORE.wav", siege_weapon_factory_sound},
    {PYRAMID, CatalogLandmarkCave, "ROGUE.wav", invalid_sound},
    {PYRAMID, CatalogLandmarkSchool, "MORALE.wav", invalid_sound},
    {PYRAMID, CatalogLandmarkMirror, NULL, training_grounds_sound},
    // Horn of the Abyss
    {Warehouse, WOOD, "WERHOUSE.wav", wood_warehouse_sound},
    {Warehouse, MERCURY, "WERHOUSE.wav", mercury_warehouse_sound},
    {Warehouse, ORE, "WERHOUSE.wav", ore_warehouse_sound},
    {Warehouse, SULFUR, "WERHOUSE.wav", sulfur_warehouse_sound},
    {Warehouse, CRYSTAL, "WERHOUSE.wav", crystal_warehouse_sound},
    {Warehouse, GEMS, "WERHOUSE.wav", gem_warehouse_sound},
    {Warehouse, GOLD, "WERHOUSE.wav", gold_warehouse_sound},
    {Warehouse, CatalogResourceMithril, "WERHOUSE.wav", crystal_warehouse_sound},
    {AbyssPlace, Colosseum, "GAZEBO.wav", ivory_tower_sound},
    {AbyssPlace, Gazebo, "GAZEBO.wav", invalid_sound}
};

static const SiteSound* siteSound(const NewmapCell* cell)
{
    if (cell->type != CREATURE_BANK && cell->type != PYRAMID && cell->type != Warehouse && cell->type != AbyssPlace)
        return NULL;
    for (unsigned int i = 0; i < sizeof(g_siteSounds) / sizeof(g_siteSounds[0]); ++i)
        if (g_siteSounds[i].type == cell->type && g_siteSounds[i].kind == cell->objectIndex)
            return &g_siteSounds[i];
    return NULL;
}

// The sample loader also searches loose files. A resource name must fit
// the game's cache key and must stay in the data directory.
static bool sampleName(const char* name)
{
    const size_t size = strlen(name);
    return size > 4 && size < sizeof(resource::TResourceName) && !strpbrk(name, "\\/:") &&
           !compareIgnoringCase(name + size - 4, ".wav");
}

struct SoundOrder {
    bool operator()(const char* left, const char* right) const { return compareIgnoringCase(left, right) < 0; }
};

typedef std::map<TRmgKind, int> LoopTable;
static LoopTable g_loops;
static std::vector<const char*> g_extraLoops;

// 0x1002E0D0. Reuse an existing ID even when the file's case differs.
// Empty strings get ID -1. A missing key falls through to the type.
void loadObjectLoops()
{
    g_loops.clear();
    g_extraLoops.clear();
    typedef std::map<const char*, int, SoundOrder> SoundIds;
    SoundIds ids;
    for (int id = 0; id < max_environment_sounds; ++id)
        ids[LoopingSampleNames[id]] = id;
    const std::vector<TRmgKind> kinds = configuredKinds();
    for (unsigned int i = 0; i < kinds.size(); ++i) {
        const TRmgKind& kind = kinds[i];
        const char* name = findModText(placeKey(kind.m_type, kind.m_variant) + ".sound.loop");
        if (!name)
            continue;
        if (!*name) {
            g_loops[kind] = invalid_sound;
            continue;
        }
        if (!sampleName(name))
            continue;
        SoundIds::const_iterator found = ids.find(name);
        if (found == ids.end()) {
            const int next = max_environment_sounds + int(g_extraLoops.size());
            ids[name] = next;
            g_extraLoops.push_back(name);
            g_loops[kind] = next;
        }
        else
            g_loops[kind] = found->second;
    }
}

int loopSoundCount()
{
    return max_environment_sounds + (running() && !network() ? int(g_extraLoops.size()) : 0);
}

const char* loopSoundName(int id)
{
    if (id < 0 || id >= loopSoundCount())
        return NULL;
    if (id < max_environment_sounds)
        return LoopingSampleNames[id];
    return g_extraLoops[id - max_environment_sounds];
}

// 0x1002EDC0. The fallback table also serves profiles without loose Lang files.
bool loopSound(const NewmapCell* cell, int& id)
{
    if (!running() || network())
        return false;
    LoopTable::const_iterator found = g_loops.find(TRmgKind(cell->type, cell->objectIndex));
    if (found == g_loops.end()) {
        const SiteSound* site = siteSound(cell);
        if (site && site->loop != invalid_sound) {
            id = site->loop;
            return true;
        }
        found = g_loops.find(TRmgKind(cell->type, TRmgExtension::AnyVariant));
        if (found == g_loops.end())
            return false;
    }
    id = found->second;
    return true;
}

// 0x1002EF50 looks up the subtype again on each visit. At 0x1002F046
// an empty entry skips both the plugin's sample and the game's own.
const char* visitSound(const NewmapCell* cell)
{
    if (!running() || network())
        return NULL;
    const char* name = findModText(placeKey(cell->type, cell->objectIndex) + ".sound.enter");
    if (name)
        return !*name || sampleName(name) ? name : NULL;
    const SiteSound* site = siteSound(cell);
    return site ? site->enter : NULL;
}
} // namespace Era
