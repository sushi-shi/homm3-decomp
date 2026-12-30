// The game on a mirrored random map of HD+ (mirroredmap.h).
#include "mirroredmap.h"

#include <string.h>

#include "armygrp.h"
#include "artifact.h"
#include "creature_bank_types.h"
#include "game.h"
#include "hero.h"
#include "herotraits.h"
#include "mapcell.h"
#include "mapformat.h"
#include "misc.h"
#include "spell_type.h"
#include "town.h"

TMirroredMap gMirroredMap;

TMirroredMap::TMirroredMap() : m_rolls(ROLLS_FREE), m_recruit(NO_OFFER)
{
    memset(m_noted, 0, sizeof(m_noted));
    Clear();
}

void TMirroredMap::Clear()
{
    active = false;
    portals = TMirrorPortals();
    justMade = false;
    for (i32 i = 0; i < kNumPlayers; ++i)
        chosenHeroes[i] = eHeroNone;
}

bool TMirroredMap::Reaches(i32 objectType, i32 colour, i32 fromLevel, i32 toLevel) const
{
    if (!active || fromLevel == toLevel)
        return true;
    switch (objectType) {
    case LITH_ONEWAY_ENTRANCE:
        return TMirrorPortals::Has(portals.entrances, colour);
    case LITH_ONEWAY_EXIT:
        return TMirrorPortals::Has(portals.exits, colour);
    case LITH_TWOWAY:
        return TMirrorPortals::Has(portals.twoWay, colour);
    default:
        return false;
    }
}

// ---------------------------------------------------------------------
// The heroes players start with and hire. The first of a pair gets a hero
// of his town, the second one another hero of the same class, or else of
// the town's other class. The game's own draws come after all of these.

namespace {

// In place of a class: any class, or the classes of the player's town.
const i32 ANY_CLASS = kNumHeroClasses;
const i32 CLASSES_OF_TOWN = -1;

// The classes of a town are an even number and the next one.
i32 OtherClassOfTown(i32 heroClass)
{
    return heroClass ^ 1;
}

bool IsFreeFor(i32 heroId, i32 player)
{
    return gpGame->heroAllocInfo[heroId] == hero::HERO_AVAILABILITY_FREE
        && gpGame->m_heroPoolMap[heroId][player];
}

TMirrorHeroPool FreeHeroes(i32 player)
{
    TMirrorHeroPool pool;
    for (i32 heroId = 0; heroId < kNumHeroes; ++heroId) {
        if (IsFreeFor(heroId, player))
            pool.Offer(THeroID(heroId));
    }
    pool.BarHeroes();
    return pool;
}

THeroID DrawAmong(const std::vector<THeroID>& heroes)
{
    if (heroes.empty())
        return eHeroNone;
    return heroes[Random(1, heroes.size()) - 1];
}

// The barred heroes, when nobody else is left: the first list with any.
THeroID DrawBarred(i32 player, i32 heroClass)
{
    for (i32 list = 0; list < MIRROR_BARRED_LISTS; ++list) {
        std::vector<THeroID> heroes;
        for (i32 i = 0; i < g_mirrorBarredHeroes[list].count; ++i) {
            const THeroID heroId = g_mirrorBarredHeroes[list].heroes[i];
            const i32 itsClass = akHeroTraits[heroId].m_class;
            const bool fits = heroClass == ANY_CLASS || itsClass == heroClass
                || (heroClass == CLASSES_OF_TOWN
                    && akHeroClassTraits[itsClass].m_townType
                        == gpGame->sSetup.alignment[player]);
            if (fits && IsFreeFor(heroId, player))
                heroes.push_back(heroId);
        }
        const THeroID drawn = DrawAmong(heroes);
        if (drawn != eHeroNone)
            return drawn;
    }
    return eHeroNone;
}

THeroID DrawOfClass(const TMirrorHeroPool& pool, i32 player, i32 heroClass)
{
    std::vector<THeroID> heroes;
    for (i32 heroId = 0; heroId < kNumHeroes; ++heroId) {
        if (pool.IsFree(heroId)
            && (heroClass == ANY_CLASS || akHeroTraits[heroId].m_class == heroClass))
            heroes.push_back(THeroID(heroId));
    }
    const THeroID drawn = DrawAmong(heroes);
    return drawn != eHeroNone ? drawn : DrawBarred(player, heroClass);
}

// A class by its weight, or kNumHeroClasses when none has any.
i32 DrawClass(const i32* weights)
{
    i32 heroClass;
    i32 total = 0;
    for (heroClass = 0; heroClass < kNumHeroClasses; ++heroClass)
        total += weights[heroClass];
    i32 choice = Random(1, total);
    if (total == 0)
        return kNumHeroClasses;
    for (heroClass = 0; heroClass < kNumHeroClasses; ++heroClass) {
        choice -= weights[heroClass];
        if (choice <= 0)
            break;
    }
    return heroClass;
}

THeroID DrawOfDrawnClass(const TMirrorHeroPool& pool, i32 heroClass)
{
    if (heroClass >= kNumHeroClasses)
        return eHeroNone;
    i32 choice = Random(1, pool.CountOf(heroClass));
    for (i32 heroId = 0; heroId < kNumHeroes; ++heroId) {
        if (pool.IsFree(heroId) && akHeroTraits[heroId].m_class == heroClass && --choice <= 0)
            return THeroID(heroId);
    }
    return eHeroNone;
}

// A hero of a town's two classes, by how often they are found there.
THeroID DrawOfTown(const TMirrorHeroPool& pool, i32 town)
{
    i32 weights[kNumHeroClasses];
    i32 free = 0;
    for (i32 heroClass = 0; heroClass < kNumHeroClasses; ++heroClass) {
        const THeroClassTraits& traits = akHeroClassTraits[heroClass];
        weights[heroClass] = 0;
        if (traits.m_townType == town && pool.CountOf(heroClass) != 0) {
            weights[heroClass] = traits.m_foundInTownType[town];
            free += pool.CountOf(heroClass);
        }
    }
    if (free == 0)
        return eHeroNone;
    return DrawOfDrawnClass(pool, DrawClass(weights));
}

// The tavern's ordinary draw (GetNewHeroId) from the smaller pool.
THeroID DrawForTavern(const TMirrorHeroPool& pool, i32 player, i32 excludedClass,
                      bool firstOffer, i32 preferredClass)
{
    const i32 town = gpGame->sSetup.alignment[player];
    i32 weights[kNumHeroClasses];
    i32 free = 0;
    i32 heroClass;
    for (heroClass = 0; heroClass < kNumHeroClasses; ++heroClass) {
        free += pool.CountOf(heroClass);
        weights[heroClass] = pool.CountOf(heroClass) != 0
            ? akHeroClassTraits[heroClass].m_foundInTownType[town] : 0;
    }
    if (free == 0)
        return eHeroNone;
    if (excludedClass < kNumHeroClasses && pool.CountOf(excludedClass) < free)
        weights[excludedClass] = 0;
    if (firstOffer) {
        i32 ofTown = 0;
        for (heroClass = 0; heroClass < kNumHeroClasses; ++heroClass) {
            if (akHeroClassTraits[heroClass].m_townType == town)
                ofTown += weights[heroClass];
        }
        for (heroClass = 0; ofTown > 0 && heroClass < kNumHeroClasses; ++heroClass) {
            if (akHeroClassTraits[heroClass].m_townType != town)
                weights[heroClass] = 0;
        }
    }
    if (preferredClass == ANY_CLASS || weights[preferredClass] == 0)
        preferredClass = DrawClass(weights);
    return DrawOfDrawnClass(pool, preferredClass);
}

// Stacks of the same creature, in their order, get the same number.
void CopyTroopCounts(const armyGroup& first, armyGroup& twin)
{
    i32 start = 0;
    for (i32 slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        for (i32 its = start; its < armyGroup::ARMY_GROUP_SLOT_COUNT; ++its) {
            if (twin.armies[its] == first.armies[slot]) {
                twin.numTroops[its] = first.numTroops[slot];
                start = its + 1;
                break;
            }
        }
    }
}

TTownType TownOfHero(THeroID heroId)
{
    return akHeroClassTraits[akHeroTraits[heroId].m_class].m_townType;
}

} // namespace

THeroID TMirroredMap::StartingHero(i32 player, TTownType town) const
{
    const TMirrorHeroPool pool = FreeHeroes(player);
    THeroID drawn = eHeroNone;
    if (IsTwin(player)) {
        const THeroID first = gpGame->sSetup.startingHero[player - MIRROR_TWIN];
        if (first != eHeroNone) {
            const i32 heroClass = akHeroTraits[first].m_class;
            drawn = DrawOfClass(pool, player, heroClass);
            if (drawn == eHeroNone)
                drawn = DrawOfClass(pool, player, OtherClassOfTown(heroClass));
        }
    } else {
        drawn = DrawOfTown(pool, town);
        if (drawn == eHeroNone)
            drawn = DrawBarred(player, CLASSES_OF_TOWN);
    }
    if (drawn == eHeroNone)
        drawn = DrawOfClass(pool, player, ANY_CLASS);
    return drawn;
}

THeroID TMirroredMap::Recruit(i32 player, i32 excludedClass, bool firstOffer,
                              i32 preferredClass)
{
    ++m_recruit;
    const TMirrorHeroPool pool = FreeHeroes(player);
    THeroID drawn = eHeroNone;
    if (IsTwin(player)) {
        const THeroID first = gpGame->player[player - MIRROR_TWIN].recruits[
            firstOffer ? playerData::FIRST_RECRUIT : playerData::SECOND_RECRUIT];
        if (first != eHeroNone) {
            excludedClass = ANY_CLASS;
            preferredClass = akHeroTraits[first].m_class;
            drawn = DrawOfClass(pool, player, preferredClass);
            if (drawn == eHeroNone)
                drawn = DrawOfClass(pool, player, OtherClassOfTown(preferredClass));
            if (drawn == eHeroNone)
                preferredClass = ANY_CLASS;
        }
    } else if (firstOffer) {
        const i32 town = gpGame->sSetup.alignment[player];
        // HD draws twice and takes the second hero. The first draw was
        // meant for a Beastmaster's player, who should get a Witch.
        const THeroID start = gpGame->sSetup.startingHero[player];
        if (town == eTownFortress && start != eHeroNone
            && akHeroTraits[start].m_class == eClassBeastmaster)
            DrawOfClass(pool, player, eClassWitch);
        else
            DrawOfTown(pool, town);
        drawn = DrawOfTown(pool, town);
        if (drawn == eHeroNone)
            drawn = DrawBarred(player, CLASSES_OF_TOWN);
        if (drawn == eHeroNone)
            preferredClass = ANY_CLASS;
    }
    if (drawn == eHeroNone)
        drawn = DrawForTavern(pool, player, excludedClass, firstOffer, preferredClass);
    if (drawn == eHeroNone)
        drawn = DrawBarred(player, preferredClass);
    return drawn;
}

// ---------------------------------------------------------------------
// The heroes' armies

i32 TMirroredMap::ArmyRoll(EArmyStack stack)
{
    const bool noted = m_recruit >= 0 && m_recruit < NOTED_OFFERS;
    if (m_rolls == ROLLS_REPEATED && noted)
        return m_noted[m_recruit][stack];
    const i32 roll = Random(1, 100);
    if (m_rolls == ROLLS_NOTED && noted)
        m_noted[m_recruit][stack] = roll;
    return roll;
}

void TMirroredMap::BeginRecruits(i32 player)
{
    m_rolls = !active ? ROLLS_FREE : IsTwin(player) ? ROLLS_REPEATED : ROLLS_NOTED;
    m_recruit = NO_OFFER;
}

// The rolls stay as they are, as in HD. After the last player's draw the
// heroes of the next game, whatever its map, then all have a second and a
// third stack or none has (RandomizeHeroPool).
void TMirroredMap::EndRecruits(i32 player)
{
    if (!active || !IsTwin(player))
        return;
    for (i32 slot = 0; slot < playerData::TAVERN_RECRUIT_COUNT; ++slot) {
        const THeroID first = gpGame->player[player - MIRROR_TWIN].recruits[slot];
        const THeroID twin = gpGame->player[player].recruits[slot];
        if (first != eHeroNone && twin != eHeroNone && TownOfHero(first) == TownOfHero(twin))
            CopyTroopCounts(gpGame->heroPool[first].heroArmy, gpGame->heroPool[twin].heroArmy);
    }
}

// The twin gets an army with a second and a third stack where the first
// hero has them, and as many troops when both are of one town.
void TMirroredMap::MirrorArmy(hero& first, hero& twin)
{
    const THeroTraits& traits = akHeroTraits[first.id];
    const TCreatureType stacks[ROLLED_STACKS] = { traits.m_2ndStack, traits.m_3rdStack };
    for (i32 stack = 0; stack < ROLLED_STACKS; ++stack) {
        m_noted[FIRST_OFFER][stack] = ROLL_WITHOUT_STACK;
        for (i32 slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            if (first.heroArmy.armies[slot] == stacks[stack])
                m_noted[FIRST_OFFER][stack] = ROLL_WITH_STACK;
        }
    }
    if ((traits.m_2ndStack == eCreatureBallista && first.IsWieldingArtifact(eArtifactBallista))
        || (traits.m_2ndStack == eCreatureFirstAidTent
            && first.IsWieldingArtifact(eArtifactFirstAidTent)))
        m_noted[FIRST_OFFER][SECOND_STACK] = ROLL_WITH_STACK;
    twin.DestroySiegeWeaponArtifact(eCreatureBallista);
    twin.DestroySiegeWeaponArtifact(eCreatureFirstAidTent);
    m_rolls = ROLLS_REPEATED;
    m_recruit = FIRST_OFFER;
    gpGame->SetRandomHeroArmies(THeroID(twin.id), false, false);
    m_rolls = ROLLS_FREE;
    if (TownOfHero(THeroID(first.id)) == TownOfHero(THeroID(twin.id)))
        CopyTroopCounts(first.heroArmy, twin.heroArmy);
}

void TMirroredMap::MirrorPlayers()
{
    for (i32 i = 0; i < kNumPlayers; i += MIRROR_COPIES) {
        const playerData& first = gpGame->player[i];
        playerData& twin = gpGame->player[i + MIRROR_TWIN];
        memcpy(twin.resources, first.resources, sizeof(twin.resources));
        twin.personality = first.personality;
        const THeroID firstHero = gpGame->sSetup.startingHero[i];
        const THeroID twinHero = gpGame->sSetup.startingHero[i + MIRROR_TWIN];
        if (firstHero != eHeroNone && twinHero != eHeroNone)
            MirrorArmy(gpGame->heroPool[firstHero], gpGame->heroPool[twinHero]);
    }
}

// ---------------------------------------------------------------------
// The underground's objects and towns

namespace {

// Town Portal's level. Dimension Door and Fly are of the last one.
const i32 PORTAL_LEVEL = 4;

// Mage guilds that can have a spell of the fifth level: Castle's stops at
// four, Stronghold's and Fortress's at three.
bool GuildHasLevel(const town& where, i32 level)
{
    return where.mapZ == MAP_LEVEL_SURFACE && where.townType != eTownStronghold
        && where.townType != eTownFortress
        && (level < MAGE_GUILD_LEVELS || where.townType != eTownCastle);
}

// The library of a Tower adds a spell to each level.
i32 GuildSpells(const town& where, i32 level)
{
    return MAGE_GUILD_LEVELS + 1 - level + (where.townType == eTownTower ? 1 : 0);
}

// Somewhere on a large mirrored map a mage guild has Town Portal, one
// Dimension Door and one Fly. A spell none has takes the place of another
// in a guild above, which that below copies.
void OfferTravelSpells()
{
    std::vector<town>& towns = gpGame->townPool;
    size_t i;
    i32 slot;
    i32 fourthSlots = 0;
    i32 fifthSlots = 0;
    i32 doors = 0;
    i32 flights = 0;
    bool portal = false;
    for (i = 0; i < towns.size(); ++i) {
        const town& where = towns[i];
        if (GuildHasLevel(where, MAGE_GUILD_LEVELS)) {
            fifthSlots += GuildSpells(where, MAGE_GUILD_LEVELS);
            for (slot = 0; slot < GuildSpells(where, MAGE_GUILD_LEVELS); ++slot) {
                if (where.townSpells[MAGE_GUILD_LEVELS - 1][slot] == eSpellDimensionWalk)
                    ++doors;
                if (where.townSpells[MAGE_GUILD_LEVELS - 1][slot] == eSpellFlight)
                    ++flights;
            }
        }
        if (GuildHasLevel(where, PORTAL_LEVEL)) {
            fourthSlots += GuildSpells(where, PORTAL_LEVEL);
            for (slot = 0; slot < GuildSpells(where, PORTAL_LEVEL); ++slot) {
                if (where.townSpells[PORTAL_LEVEL - 1][slot] == eSpellPortal)
                    portal = true;
            }
        }
    }

    if (!portal && fourthSlots > 0) {
        i32 place = Random(0, fourthSlots - 1);
        for (i = 0; i < towns.size(); ++i) {
            if (!GuildHasLevel(towns[i], PORTAL_LEVEL))
                continue;
            const i32 count = GuildSpells(towns[i], PORTAL_LEVEL);
            if (place < count) {
                towns[i].townSpells[PORTAL_LEVEL - 1][place] = eSpellPortal;
                break;
            }
            place -= count;
        }
    }

    if (fifthSlots == 0)
        return;
    // The places counted are those of other spells. Where a guild has one
    // of the two next to another spell, HD's arithmetic can hit the wrong
    // one of the Tower's two places, or none; kept as it is.
    i32 others = fifthSlots - doors - flights;
    if (doors == 0) {
        const bool passOver = others > 0 && flights > 0;
        if (others == 0) {
            others = 1;
            if (flights > 0)
                --flights;
        }
        i32 place = Random(0, others - 1);
        for (i = 0; others > 0 && i < towns.size(); ++i) {
            if (!GuildHasLevel(towns[i], MAGE_GUILD_LEVELS))
                continue;
            SpellID* const spells = towns[i].townSpells[MAGE_GUILD_LEVELS - 1];
            const i32 count = GuildSpells(towns[i], MAGE_GUILD_LEVELS);
            if (passOver) {
                for (slot = 0; slot < count; ++slot) {
                    if (spells[slot] != eSpellFlight)
                        --place;
                }
            } else {
                place -= count;
            }
            if (place >= 0)
                continue;
            if (spells[place + count] == eSpellFlight)
                --flights;
            // One place too low in a Tower; the lowest is then the unused
            // sixth of the level below.
            if (place + 1 >= 0)
                spells[place + 1] = eSpellDimensionWalk;
            else
                towns[i].townSpells[MAGE_GUILD_LEVELS - 2][MAGE_GUILD_COLUMNS - 1]
                    = eSpellDimensionWalk;
            --others;
            break;
        }
    }
    if (flights == 0) {
        const bool passOver = others > 0;
        if (others == 0 && doors > 1)
            others = 1;
        i32 place = Random(0, others - 1);
        for (i = 0; others > 0 && i < towns.size(); ++i) {
            if (!GuildHasLevel(towns[i], MAGE_GUILD_LEVELS))
                continue;
            SpellID* const spells = towns[i].townSpells[MAGE_GUILD_LEVELS - 1];
            const i32 count = GuildSpells(towns[i], MAGE_GUILD_LEVELS);
            if (passOver) {
                for (slot = 0; slot < count; ++slot) {
                    if (spells[slot] != eSpellDimensionWalk)
                        --place;
                }
            } else {
                place -= count;
            }
            if (place < 0) {
                spells[place + count] = eSpellFlight;
                break;
            }
        }
    }
}

} // namespace

void TMirroredMap::MirrorNeutralTown(i32 townId)
{
    const town& first = gpGame->townPool[townId];
    const i32 twinId = gpGame->GetTownId(first.mapX, first.mapY, MAP_LEVEL_UNDERGROUND);
    if (twinId < 0)
        return;
    town& twin = gpGame->townPool[twinId];
    if (first.playerOwner >= 0 || twin.playerOwner >= 0)
        return;
    memcpy(twin.population, first.population, sizeof(twin.population));
    twin.get_army() = first.get_army();
}

void TMirroredMap::MirrorObjects()
{
    if (!active)
        return;
    if (gpGame->GetNumMapLevels() > MAP_LEVELS_SURFACE_ONLY) {
        for (i32 y = 0; y < MAP_HEIGHT; ++y) {
            for (i32 x = 0; x < MAP_WIDTH; ++x) {
                const NewmapCell& first = *gpGame->worldMap.cell(x, y, MAP_LEVEL_SURFACE);
                NewmapCell& twin = *gpGame->worldMap.cell(x, y, MAP_LEVEL_UNDERGROUND);
                if (!first.is_trigger)
                    continue;
                // An index of none in a cell means it has no such object.
                const bool indexed = first.extraInfo != NO_EXTRA_INFO
                    && twin.extraInfo != NO_EXTRA_INFO;
                switch (first.type) {
                case ARTIFACT:
                case REFUGEE_CAMP:
                case RESOURCE:
                    twin.extraInfo = first.extraInfo;
                    twin.objectIndex = first.objectIndex;
                    break;
                case BLACK_MARKET:
                    if (indexed)
                        gpGame->BlackMarkets[twin.extraInfo] = gpGame->BlackMarkets[first.extraInfo];
                    break;
                case CAMPFIRE:
                case FLOTSAM:
                case FOUNTAIN_OF_FORTUNE:
                case MONSTER:
                case MYSTICAL_GARDEN:
                case PYRAMID:
                case SCHOLAR:
                case SEA_CHEST:
                case SHIPWRECK_SURVIVOR:
                case SHRINE1:
                case SHRINE2:
                case SHRINE3:
                case TREASURE_CHEST:
                case WAGON:
                case WARRIOR_TOMB:
                case WATER_WHEEL:
                case WINDMILL:
                case WITCH_HUT:
                    twin.extraInfo = first.extraInfo;
                    break;
                case CREATURE_BANK:
                case DERELICT_SHIP:
                case DRAGON_CITY:
                case SEPULCHER:
                case SHIPWRECK:
                    if (indexed)
                        twin.get_creature_bank() = first.get_creature_bank();
                    break;
                case DEAD_GUY:
                    twin.skeleton_info.artifact = first.skeleton_info.artifact;
                    twin.skeleton_info.has_treasure = first.skeleton_info.has_treasure;
                    break;
                case LEAN_TO:
                    twin.lean_to_info.resource = first.lean_to_info.resource;
                    twin.lean_to_info.amount = first.lean_to_info.amount;
                    break;
                case PRISON:
                    if (indexed)
                        MirrorArmy(gpGame->heroPool[first.extraInfo],
                                   gpGame->heroPool[twin.extraInfo]);
                    break;
                case TREE_OF_KNOWLEDGE:
                    twin.tree_info.price = first.tree_info.price;
                    break;
                case UNIVERSITY:
                    if (indexed)
                        *twin.get_university() = *first.get_university();
                    break;
                default:
                    break;
                }
                // The picture follows the artifact or resource.
                if (twin.extraInfo != NO_EXTRA_INFO
                    && (twin.type == ARTIFACT || twin.type == RESOURCE))
                    gpGame->ConvertObject(&twin);
            }
        }
    }

    if (MAP_WIDTH > MAP_DIMENSION_MEDIUM)
        OfferTravelSpells();
    for (size_t i = 0; i < gpGame->townPool.size(); ++i) {
        const town& first = gpGame->townPool[i];
        if (first.mapZ != MAP_LEVEL_SURFACE)
            continue;
        const i32 id = gpGame->GetTownId(first.mapX, first.mapY, MAP_LEVEL_UNDERGROUND);
        if (id < 0)
            continue;
        town& twin = gpGame->townPool[id];
        MirrorNeutralTown(i);
        memcpy(twin.townSpells, first.townSpells, sizeof(twin.townSpells));
    }
}
