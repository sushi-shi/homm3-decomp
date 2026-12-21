#include "va.h"

#include <assert.h>
#include <string.h>
#include <string>

#include "adventureobjecttype.h"
#include "objnames.h"
#include "autoarrayptr.h"

#include "exceptions.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"

// Loki's AdvObjectTypeTraits.cpp keeps the rows in its anonymous
// namespace and exports the pointer below.
namespace {
DATA(0x00691698)
TAdvObjectTypeTraits aAdvObjectTypeTraitsImp[ADVENTURE_OBJECT_TRAIT_COUNT];
} // namespace

// The loader fills the rows. Readers see a shared read-only table.
DATA(0x00660428) const TAdvObjectTypeTraits* akAdvObjectTypeTraits =
    aAdvObjectTypeTraitsImp;


// The first list pairs each variant with its base object type. Each
// remaining list identifies the objects that get one particular flag.
//
// Evidence: SoD 3.1 at 0x4441bb increments the first index by two.
// The flat array at 0x63a6e4 is aligned on a four-byte boundary.
DATA(0x0063a6e4)
static const TAdventureObjectType g_adventureObjectBaseTypes[] = {
    TERRAIN_BRUSH_2,           TERRAIN_BRUSH,
    TERRAIN_BUSH_2,            TERRAIN_BUSH,
    TERRAIN_CACTUS_2,          TERRAIN_CACTUS,
    TERRAIN_CANYON_2,          TERRAIN_CANYON,
    TERRAIN_CRATER_2,          TERRAIN_CRATER,
    TERRAIN_DEAD_VEGETATION_2, TERRAIN_DEAD_VEGETATION,
    TERRAIN_FLOWER_2,          TERRAIN_FLOWER,
    TERRAIN_FROZEN_LAKE_2,     TERRAIN_FROZEN_LAKE,
    TERRAIN_HEDGE_2,           TERRAIN_HEDGE,
    TERRAIN_HILL_2,            TERRAIN_HILL,
    TERRAIN_HOLE_2,            TERRAIN_HOLE,
    TERRAIN_KELP_2,            TERRAIN_KELP,
    TERRAIN_LAKE_2,            TERRAIN_LAKE,
    TERRAIN_LAVA_FLOW_2,       TERRAIN_LAVA_FLOW,
    TERRAIN_LAVA_LAKE_2,       TERRAIN_LAVA_LAKE,
    TERRAIN_MUSHROOM_2,        TERRAIN_MUSHROOM,
    TERRAIN_LOG_2,             TERRAIN_LOG,
    TERRAIN_MANDRAKE_2,        TERRAIN_MANDRAKE,
    TERRAIN_MOSS_2,            TERRAIN_MOSS,
    TERRAIN_MOUND_2,           TERRAIN_MOUND,
    TERRAIN_MOUNTAIN_2,        TERRAIN_MOUNTAIN,
    TERRAIN_OAK_TREE_2,        TERRAIN_OAK_TREE,
    TERRAIN_OUTCROPPING_2,     TERRAIN_OUTCROPPING,
    TERRAIN_PINE_TREE_2,       TERRAIN_PINE_TREE,
    TERRAIN_PLANT_2,           TERRAIN_PLANT,
    TERRAIN_RIVER_DELTA_2,     TERRAIN_RIVER_DELTA,
    TERRAIN_ROCK_2,            TERRAIN_ROCK,
    TERRAIN_SAND_DUNE_2,       TERRAIN_SAND_DUNE,
    TERRAIN_SAND_PIT_2,        TERRAIN_SAND_PIT,
    TERRAIN_SHRUB_2,           TERRAIN_SHRUB,
    TERRAIN_SKULL_2,           TERRAIN_SKULL,
    TERRAIN_STALAGMITE_2,      TERRAIN_STALAGMITE,
    TERRAIN_STUMP_2,           TERRAIN_STUMP,
    TERRAIN_TAR_PIT_2,         TERRAIN_TAR_PIT,
    TERRAIN_TREE_2,            TERRAIN_TREE,
    TERRAIN_VINE_2,            TERRAIN_VINE,
    TERRAIN_VOLCANIC_VENT_2,   TERRAIN_VOLCANIC_VENT,
    TERRAIN_VOLCANO_2,         TERRAIN_VOLCANO,
    TERRAIN_WILLOW_TREE_2,     TERRAIN_WILLOW_TREE,
    TERRAIN_YUCCA_TREE_2,      TERRAIN_YUCCA_TREE,
    TERRAIN_REEF_2,            TERRAIN_REEF,
    GARRISON2,                 GARRISON,
    ABANDONED_MINE,            MINE,
    TRADING_POST_2,            TRADING_POST,
    CURSED_GROUND_2,           CURSED_GROUND,
    MAGIC_PLAINS_2,            MAGIC_PLAINS
};

DATA(0x0063a854)
static const TAdventureObjectType g_adventureObjectDecorationIds[] = {
    TERRAIN_BRUSH, TERRAIN_BUSH, TERRAIN_CACTUS, TERRAIN_CANYON, TERRAIN_CRATER,
    TERRAIN_DEAD_VEGETATION, TERRAIN_FLOWER, TERRAIN_FROZEN_LAKE, TERRAIN_HEDGE,
    TERRAIN_HILL, TERRAIN_HOLE, TERRAIN_KELP, TERRAIN_LAKE, TERRAIN_LAVA_FLOW,
    TERRAIN_LAVA_LAKE, TERRAIN_MUSHROOM, TERRAIN_LOG, TERRAIN_MANDRAKE,
    TERRAIN_MOSS, TERRAIN_MOUND, TERRAIN_MOUNTAIN, TERRAIN_OAK_TREE,
    TERRAIN_OUTCROPPING, TERRAIN_PINE_TREE, TERRAIN_PLANT, TERRAIN_RIVER_1,
    TERRAIN_RIVER_2, TERRAIN_RIVER_3, TERRAIN_RIVER_4, TERRAIN_RIVER_DELTA,
    TERRAIN_ROAD_1, TERRAIN_ROAD_2, TERRAIN_ROAD_3, TERRAIN_ROCK,
    TERRAIN_SAND_DUNE, TERRAIN_SAND_PIT, TERRAIN_SHRUB, TERRAIN_SKULL,
    TERRAIN_STALAGMITE, TERRAIN_STUMP, TERRAIN_TAR_PIT, TERRAIN_TREE,
    TERRAIN_VINE, TERRAIN_VOLCANIC_VENT, TERRAIN_VOLCANO, TERRAIN_WILLOW_TREE,
    TERRAIN_YUCCA_TREE, TERRAIN_REEF, TERRAIN_BRUSH_2, TERRAIN_BUSH_2,
    TERRAIN_CACTUS_2, TERRAIN_CANYON_2, TERRAIN_CRATER_2,
    TERRAIN_DEAD_VEGETATION_2, TERRAIN_FLOWER_2, TERRAIN_FROZEN_LAKE_2,
    TERRAIN_HEDGE_2, TERRAIN_HILL_2, TERRAIN_HOLE_2, TERRAIN_KELP_2,
    TERRAIN_LAKE_2, TERRAIN_LAVA_FLOW_2, TERRAIN_LAVA_LAKE_2,
    TERRAIN_MUSHROOM_2, TERRAIN_LOG_2, TERRAIN_MANDRAKE_2, TERRAIN_MOSS_2,
    TERRAIN_MOUND_2, TERRAIN_MOUNTAIN_2, TERRAIN_OAK_TREE_2,
    TERRAIN_OUTCROPPING_2, TERRAIN_PINE_TREE_2, TERRAIN_PLANT_2,
    TERRAIN_RIVER_DELTA_2, TERRAIN_ROCK_2, TERRAIN_SAND_DUNE_2,
    TERRAIN_SAND_PIT_2, TERRAIN_SHRUB_2, TERRAIN_SKULL_2, TERRAIN_STALAGMITE_2,
    TERRAIN_STUMP_2, TERRAIN_TAR_PIT_2, TERRAIN_TREE_2, TERRAIN_VINE_2,
    TERRAIN_VOLCANIC_VENT_2, TERRAIN_VOLCANO_2, TERRAIN_WILLOW_TREE_2,
    TERRAIN_YUCCA_TREE_2, TERRAIN_REEF_2, TERRAIN_DESERT_HILLS,
    TERRAIN_DIRT_HILLS, TERRAIN_GRASS_HILLS, TERRAIN_ROUGH_HILLS,
    TERRAIN_SUBTERRANEAN_ROCKS, TERRAIN_SWAMP_FOLIAGE
};

DATA(0x0063a9d0)
static const TAdventureObjectType g_adventureObjectClearedOnVisitIds[] = {
    ARTIFACT, BLACK_BOX, BORDER_GUARD, CAMPFIRE, EVENT, FLOTSAM, HERO, MONSTER,
    OCEAN_BOTTLE, PRISON, RANDOM_ARTIFACT, RANDOM_ARTIFACT_1, RANDOM_ARTIFACT_2,
    RANDOM_ARTIFACT_3, RANDOM_ARTIFACT_4, RANDOM_HERO, RANDOM_MONSTER,
    RANDOM_MONSTER_1, RANDOM_MONSTER_2, RANDOM_MONSTER_3, RANDOM_MONSTER_4,
    RANDOM_MONSTER_5, RANDOM_MONSTER_6, RANDOM_MONSTER_7, RANDOM_RESOURCE,
    RESOURCE, SCHOLAR, SEA_CHEST, SHIPWRECK_SURVIVOR, SPELL_SCROLL,
    TREASURE_CHEST, BORDER_GATE, HERO_PLACEHOLDER, QUEST_GUARD
};

DATA(0x0063aa58)
static const TAdventureObjectType g_stopOnTriggerIds[] = {
    ANCHOR_POINT, ARTIFACT, BLACK_BOX, BOAT, BORDER_GUARD, BUOY, CAMPFIRE,
    DEAD_GUY, EVENT, FLOTSAM, HERO, HOLY_GRAIL, MERMAID, MONSTER, OCEAN_BOTTLE,
    PRISON, RANDOM_ARTIFACT, RANDOM_ARTIFACT_1, RANDOM_ARTIFACT_2,
    RANDOM_ARTIFACT_3, RANDOM_ARTIFACT_4, RANDOM_HERO, RANDOM_MONSTER,
    RANDOM_MONSTER_1, RANDOM_MONSTER_2, RANDOM_MONSTER_3, RANDOM_MONSTER_4,
    RANDOM_MONSTER_5, RANDOM_MONSTER_6, RANDOM_MONSTER_7, RANDOM_RESOURCE,
    RESOURCE, SCHOLAR, SEA_CHEST, SHIPWRECK, SHIPWRECK_SURVIVOR, SIREN,
    SPELL_SCROLL, TAVERN, TREASURE_CHEST, HERO_PLACEHOLDER, QUEST_GUARD
};

DATA(0x0063ab00)
static const TAdventureObjectType g_approachFromAnyDirectionIds[] = {
    ANCHOR_POINT, ARTIFACT, BLACK_BOX, BOAT, BORDER_GUARD, BUOY, CAMPFIRE,
    DEAD_GUY, EVENT, FLOTSAM, GARRISON, HERO, HOLY_GRAIL, MONSTER, OCEAN_BOTTLE,
    RANDOM_ARTIFACT, RANDOM_ARTIFACT_1, RANDOM_ARTIFACT_2, RANDOM_ARTIFACT_3,
    RANDOM_ARTIFACT_4, RANDOM_HERO, RANDOM_MONSTER, RANDOM_MONSTER_1,
    RANDOM_MONSTER_2, RANDOM_MONSTER_3, RANDOM_MONSTER_4, RANDOM_MONSTER_5,
    RANDOM_MONSTER_6, RANDOM_MONSTER_7, RANDOM_RESOURCE, RESOURCE, SCHOLAR,
    SEA_CHEST, SHIPWRECK, SHIPWRECK_SURVIVOR, SPELL_SCROLL, TREASURE_CHEST,
    WHIRLPOOL, BORDER_GATE, HERO_PLACEHOLDER, QUEST_GUARD, GARRISON2
};

// Every object starts with empty flags and itself as the base type.
// Variants can share a template but still have separate names. Copy
// all names into one buffer before releasing the text resource.
//
// Evidence: Loki at 0x8136022 asserts that the text resource contains
// MAX_EVENT_TYPE names. Its original roster had 165 rows. Complete
// loads 232 at 0x41b500.
VA(0x0041b500, 0x28B)
MAC_ADDRESS(0x21d350, 0x6dc)
void InitializeAdvObjectTypeTraitsTable()
{
    DATA_COMPGEN_GUARD(0x00691690, nameBufferGuard, pAutoNameBuf)

    VA_COMPGEN(0x0041b790, 0x16, STATIC_DTOR, pAutoNameBuf)
    DATA(0x00691688)
    static TAutoArrayPtr<char> pAutoNameBuf;

    TAdvObjectTypeTraits* row = aAdvObjectTypeTraitsImp;
    int i;
    for (i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; i++, row++) {
        row->m_approachFromAnyDirection = false;
        row->m_clearedOnVisit = false;
        row->m_stopOnTrigger = false;
        row->m_isDecoration = false;
        row->m_name = "";
        row->m_baseType = i;
    }

    int j;
    for (j = 0; j < sizeof(g_adventureObjectBaseTypes)
                        / sizeof(g_adventureObjectBaseTypes[0]); j += 2) {
        aAdvObjectTypeTraitsImp[g_adventureObjectBaseTypes[j]]
            .m_baseType = g_adventureObjectBaseTypes[j + 1];
    }
    for (j = 0; j < sizeof(g_adventureObjectDecorationIds)
                        / sizeof(g_adventureObjectDecorationIds[0]); j++) {
        aAdvObjectTypeTraitsImp[g_adventureObjectDecorationIds[j]].m_isDecoration = true;
    }
    for (j = 0; j < sizeof(g_adventureObjectClearedOnVisitIds)
                        / sizeof(g_adventureObjectClearedOnVisitIds[0]); j++) {
        aAdvObjectTypeTraitsImp[g_adventureObjectClearedOnVisitIds[j]].m_clearedOnVisit = true;
    }
    for (j = 0; j < sizeof(g_stopOnTriggerIds)
                        / sizeof(g_stopOnTriggerIds[0]); j++) {
        aAdvObjectTypeTraitsImp[g_stopOnTriggerIds[j]]
            .m_stopOnTrigger = true;
    }
    for (j = 0; j < sizeof(g_approachFromAnyDirectionIds)
                        / sizeof(g_approachFromAnyDirectionIds[0]); j++) {
        aAdvObjectTypeTraitsImp[g_approachFromAnyDirectionIds[j]].m_approachFromAnyDirection = true;
    }

    TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText(
        DATA_COMPGEN(0x006604b4, objectNamesFileName, "objnames.txt")));
    if (!pTextResource.get())
        throw TRuntimeError();

    assert(pTextResource->GetNumberOfStrings() >= ADVENTURE_OBJECT_TRAIT_COUNT);
    unsigned int total = 0;
    unsigned int line;
    for (line = 0; line < ADVENTURE_OBJECT_TRAIT_COUNT; ++line)
        total += strlen(pTextResource->GetText(line)) + 1;

    pAutoNameBuf = TAutoArrayPtr<char>(new char[total]);
    if (pAutoNameBuf.get() == NULL)
        throw TAllocationFailure();

    char* next = pAutoNameBuf.get();
    for (line = 0; line < ADVENTURE_OBJECT_TRAIT_COUNT; ++line) {
        const char* text = pTextResource->GetText(line);
        unsigned int size = strlen(text) + 1;
        memcpy(next, text, size);
        aAdvObjectTypeTraitsImp[line].m_name = next;
        next += size;
    }
}
