#include "includes.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "armygrp.h"
#include "game.h"
#include "hero.h"
#include "mapcell.h"
#include "sskilltraits.h"
#include "town.h"

// The HD edition's map consistency check. The game keeps several facts in
// more than one record: a hero's owner and that player's hero list, a
// hero's position and the hero cell of the map, a town's garrison and
// visiting heroes and what those heroes record as the cell they cover.
// The check compares the records and, where two disagree, takes one as
// right and changes the other. Its rules are those of the HD edition,
// rough ones included: a learned skill can be dropped, and a hero can be
// left listed but on no cell.
//
// It runs on the machine of the player whose turn it is: before the
// adventure screen is drawn for the first time since another window was
// drawn or a game was loaded, and once a replay of the turns is over. It
// never runs during the replay.
//
// Each change is one line of HD3_Autofix.log beside the game's program.
// The file stays empty while the rest of the game keeps its records in
// step; a line names the records some other part left out of step.

namespace {

const char kLogFileName[] = "HD3_Autofix.log";

const char* const kColorNames[kNumPlayers] = {
    "Red", "Blue", "Tan", "Green", "Orange", "Purple", "Teal", "Pink"
};

// The checks of eliminated players' taverns and of heroes marked free
// stop before the last player, Pink.
const i32 kPlayersBeforeLast = kNumPlayers - 1;

const i32 kHeroSlots = playerData::HERO_SLOT_COUNT;

const i32 kFirstPlayer = 0;

// The two values of game::playerDead the check knows.
const i32 kPlayerInPlay = 0;
const i32 kPlayerEliminated = 1;

// A skill's place in the order of learning (hero::SSOrder), a byte.
const i32 kNoSkillPlace = 0;
const i32 kFirstSkillPlace = 1;
const i32 kLastSkillPlace = 255;

bool IsPlayer(i32 color)
{
    return color >= 0 && color < kNumPlayers;
}

const char* ColorName(i32 color)
{
    return IsPlayer(color) ? kColorNames[color] : "nobody";
}

// The hero of the pool with that id, or NULL for an id outside the pool.
hero* PoolHero(i32 id)
{
    if (id < 0 || id >= kNumHeroes)
        return NULL;
    return &gpGame->heroPool[id];
}

// The hero has an owner.
bool HeroHasOwner(i32 id)
{
    const hero* listed = PoolHero(id);
    return listed != NULL && listed->playerOwner != NO_PLAYER;
}

// The hero belongs to one of the eight players.
bool HeroBelongsToPlayer(i32 id)
{
    const hero* listed = PoolHero(id);
    return listed != NULL && IsPlayer(listed->playerOwner);
}

bool StandsAt(const hero& standing, i32 x, i32 y, i32 z)
{
    return standing.mapX == x && standing.mapY == y && standing.mapZ == z;
}

std::string HeroText(i32 id)
{
    char text[64];
    const hero* named = PoolHero(id);
    if (id == eHeroNone)
        strcpy(text, "nobody");
    else if (named == NULL)
        sprintf(text, "hero %d", id);
    else
        sprintf(text, "hero %d %.*s", id, static_cast<i32>(sizeof(named->name)),
                named->name);
    return text;
}

std::string TownText(i32 t)
{
    char text[96];
    const town& named = gpGame->townPool[t];
    sprintf(text, "town %d %.32s at (%d, %d, %d)", t, named.cName.c_str(),
            named.mapX, named.mapY, named.mapZ);
    return text;
}

std::string SkillText(i32 skill)
{
    char text[64];
    const char* name = akSSkillTraits[skill].m_name;
    sprintf(text, "skill %d %.32s", skill, name != NULL ? name : "");
    return text;
}

std::string HeroListText(const THeroID* heroes, i32 count)
{
    std::string text = "[";
    i32 slot;
    for (slot = 0; slot < kHeroSlots; ++slot) {
        if (slot != 0)
            text += ", ";
        if (heroes[slot] == eHeroNone)
            text += "-";
        else
            text += HeroText(heroes[slot]);
    }
    char countText[32];
    sprintf(countText, "] (count %d)", count);
    return text + countText;
}

// The map cell at a position, or NULL for a position off the map. The
// column is compared with both the width and the height, the row only
// with zero: a row past the bottom edge stands for the bottom row.
NewmapCell* CellAt(i32 x, i32 y, i32 z)
{
    if (x < 0 || x >= MAP_WIDTH || y < 0 || x >= MAP_HEIGHT || z < 0
        || z >= gpGame->worldMap.GetNumLevels())
        return NULL;
    if (y > MAP_HEIGHT - 1)
        y = MAP_HEIGHT - 1;
    return gpGame->worldMap.cell(x, y, z);
}

// A player's hero list holds, from the first place on, each hero that
// belongs to a player, once, and the count matches. The list of an
// eliminated player is left alone, and so is the selected hero.
bool CompactHeroList(playerData& player, const char* check)
{
    i32 slot;
    i32 later;
    if (!IsPlayer(player.color) || gpGame->playerDead[player.color] == kPlayerEliminated)
        return false;

    THeroID before[kHeroSlots];
    THeroID kept[kHeroSlots];
    const i32 countBefore = player.numHeroes;
    i32 count = 0;
    for (slot = 0; slot < kHeroSlots; ++slot) {
        before[slot] = player.heroes[slot];
        kept[slot] = eHeroNone;
    }
    for (slot = 0; slot < kHeroSlots; ++slot) {
        const THeroID id = player.heroes[slot];
        if (id == eHeroNone || !HeroBelongsToPlayer(id))
            continue;
        kept[count] = id;
        for (later = slot + 1; later < kHeroSlots; ++later) {
            if (player.heroes[later] == id)
                player.heroes[later] = eHeroNone;
        }
        ++count;
    }

    bool changed = count != countBefore;
    for (slot = 0; slot < kHeroSlots; ++slot) {
        if (kept[slot] != before[slot])
            changed = true;
        player.heroes[slot] = kept[slot];
    }
    player.numHeroes = static_cast<i8>(count);
    if (changed)
        gpGame->LogMapRepair(check, "%s's hero list %s became %s",
                             ColorName(player.color),
                             HeroListText(before, countBefore).c_str(),
                             HeroListText(kept, count).c_str());
    return changed;
}

// Take a hero out of its owner's list, closing the gap. A list that does
// not hold it is compacted instead.
void RemoveFromOwnersList(hero& listed, const char* check)
{
    i32 slot;
    i32 next;
    if (!IsPlayer(listed.playerOwner))
        return;
    playerData& owner = gpGame->player[listed.playerOwner];
    for (slot = 0; slot < kHeroSlots; ++slot) {
        if (owner.heroes[slot] != listed.id)
            continue;
        for (next = slot; next < kHeroSlots - 1; ++next)
            owner.heroes[next] = owner.heroes[next + 1];
        owner.heroes[kHeroSlots - 1] = eHeroNone;
        --owner.numHeroes;
        gpGame->LogMapRepair(check, "%s taken out of %s's hero list",
                             HeroText(listed.id).c_str(), ColorName(owner.color));
        return;
    }
    CompactHeroList(owner, check);
}

// Put a hero at the end of its owner's compacted list, unless it is there
// already or the list is full.
void AddToOwnersList(hero& listed, const char* check)
{
    i32 slot;
    if (!IsPlayer(listed.playerOwner))
        return;
    playerData& owner = gpGame->player[listed.playerOwner];
    CompactHeroList(owner, check);
    for (slot = 0; slot < kHeroSlots; ++slot) {
        if (owner.heroes[slot] == listed.id)
            return;
        if (owner.heroes[slot] == eHeroNone)
            break;
    }
    if (slot == kHeroSlots)
        return;
    owner.heroes[slot] = listed.id;
    ++owner.numHeroes;
    gpGame->LogMapRepair(check, "%s added to %s's hero list",
                         HeroText(listed.id).c_str(), ColorName(owner.color));
}

// The players.

// An eliminated player's tavern offers nobody.
void EliminatedPlayerOffersNoHeroes(playerData& player)
{
    if (player.recruits[playerData::FIRST_RECRUIT] == eHeroNone
        && player.recruits[playerData::SECOND_RECRUIT] == eHeroNone)
        return;
    gpGame->LogMapRepair("tavern of an eliminated player",
                         "%s's offers %s and %s withdrawn", ColorName(player.color),
                         HeroText(player.recruits[playerData::FIRST_RECRUIT]).c_str(),
                         HeroText(player.recruits[playerData::SECOND_RECRUIT]).c_str());
    player.recruits[playerData::SECOND_RECRUIT] = eHeroNone;
    player.recruits[playerData::FIRST_RECRUIT] = eHeroNone;
}

// Two players list the same hero. The owner's list keeps it. When neither
// owns it, the first in colour order keeps it if it is the current player
// and human, if the second is a computer player, or if both are human and
// the second is not the current player; otherwise the second keeps it.
// Either way the keeper becomes its owner.
void KeepHeroInOneList(playerData& first, i32 firstSlot, playerData& second, i32 secondSlot)
{
    static const char check[] = "hero listed by two players";
    hero& listed = gpGame->heroPool[first.heroes[firstSlot]];
    const i32 owner = listed.playerOwner;
    playerData* keeper;
    if (owner == first.color && owner != second.color) {
        keeper = &first;
    } else if (owner == first.color || owner != second.color) {
        if ((&first == gpCurPlayer && first.IsHuman()) || !second.IsHuman()
            || (first.IsHuman() && second.IsHuman() && &second != gpCurPlayer))
            keeper = &first;
        else
            keeper = &second;
        listed.playerOwner = keeper->color;
    } else {
        keeper = &second;
    }

    gpGame->LogMapRepair(check, "%s listed by %s and %s, owned by %s; %s keeps it",
                         HeroText(listed.id).c_str(), ColorName(first.color),
                         ColorName(second.color), ColorName(owner),
                         ColorName(keeper->color));
    if (keeper == &first) {
        second.heroes[secondSlot] = eHeroNone;
        CompactHeroList(second, check);
    } else {
        first.heroes[firstSlot] = eHeroNone;
        CompactHeroList(first, check);
    }
}

// A hero is listed by one player only.
void HeroesListedOnce()
{
    i32 firstColor;
    i32 secondColor;
    i32 firstSlot;
    i32 secondSlot;
    for (firstColor = 0; firstColor < kNumPlayers; ++firstColor) {
        if (gpGame->playerDead[firstColor] == kPlayerEliminated)
            continue;
        playerData& first = gpGame->player[firstColor];
        for (secondColor = firstColor + 1; secondColor < kNumPlayers; ++secondColor) {
            if (gpGame->playerDead[secondColor] == kPlayerEliminated)
                continue;
            playerData& second = gpGame->player[secondColor];
            for (firstSlot = 0; firstSlot < kHeroSlots; ++firstSlot) {
                if (first.heroes[firstSlot] == eHeroNone
                    || !HeroHasOwner(first.heroes[firstSlot]))
                    continue;
                for (secondSlot = 0; secondSlot < kHeroSlots; ++secondSlot) {
                    const THeroID id = second.heroes[secondSlot];
                    if (id != eHeroNone && HeroHasOwner(id)
                        && first.heroes[firstSlot] == id)
                        KeepHeroInOneList(first, firstSlot, second, secondSlot);
                }
            }
        }
    }
}

// Every hero of the pool, in play or not.

// An empty army slot holds no troops.
void EmptySlotsHoldNoTroops(armyGroup& army, bool ofTown, i32 index)
{
    i32 slot;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (army.armies[slot] != eCreatureNone || army.numTroops[slot] == 0)
            continue;
        gpGame->LogMapRepair("empty army slot", "%s: empty slot %d held %d troops",
                             (ofTown ? TownText(index) : HeroText(index)).c_str(),
                             slot + 1, army.numTroops[slot]);
        army.numTroops[slot] = 0;
    }
}

// A learned secondary skill has a place in the order of learning. A skill
// without one gets the number of learned skills as its place, even when
// another skill holds it; the next check then keeps one of the two.
void LearnedSkillsHaveAPlace(hero& learner)
{
    i32 skill;
    const u8 place = static_cast<u8>(learner.numSSs);
    for (skill = 0; skill < kNumSecSkills; ++skill) {
        if (learner.SSLevel[skill] == eMasteryNone || learner.SSOrder[skill] != kNoSkillPlace
            || place == kNoSkillPlace)
            continue;
        gpGame->LogMapRepair("skill without a place", "%s: %s (level %d) given place %d",
                             HeroText(learner.id).c_str(), SkillText(skill).c_str(),
                             learner.SSLevel[skill], place);
        learner.SSOrder[skill] = place;
    }
}

// One secondary skill per place. The skills sharing a place are taken in
// skill order, each compared with the best level met so far: a higher one
// becomes the best and drops the skill just before it, any other is
// dropped itself. Of two, the higher stays (the first of equals); of
// three or more, two can stay.
void OneSkillPerPlace(hero& learner)
{
    i32 place;
    i32 skill;
    i32 i;
    i32 sharing[kNumSecSkills];
    const i32 lastPlace =
        static_cast<u32>(learner.numSSs) < kLastSkillPlace ? learner.numSSs : kLastSkillPlace;
    for (place = kFirstSkillPlace; place <= lastPlace; ++place) {
        i32 count = 0;
        for (skill = 0; skill < kNumSecSkills; ++skill) {
            if (learner.SSOrder[skill] == place)
                sharing[count++] = skill;
        }
        if (count < 2)
            continue;
        u8 best = static_cast<u8>(learner.SSLevel[sharing[0]]);
        for (i = 1; i < count; ++i) {
            const u8 level = static_cast<u8>(learner.SSLevel[sharing[i]]);
            i32 dropped;
            if (level > best) {
                best = level;
                dropped = sharing[i - 1];
            } else {
                dropped = sharing[i];
            }
            if (learner.SSOrder[dropped] == kNoSkillPlace
                && learner.SSLevel[dropped] == eMasteryNone)
                continue;
            gpGame->LogMapRepair("skills sharing a place",
                                 "%s: %s (level %d) shared place %d and was dropped",
                                 HeroText(learner.id).c_str(), SkillText(dropped).c_str(),
                                 learner.SSLevel[dropped], place);
            learner.SSOrder[dropped] = kNoSkillPlace;
            learner.SSLevel[dropped] = eMasteryNone;
        }
    }
}

// A hero on the map standing on a town's entrance visits the town, unless
// it is the town's garrison hero or another hero visits.
void HeroOnEntranceVisitsTown(hero& visitor)
{
    const i32 t = gpGame->GetTownId(visitor.mapX, visitor.mapY, visitor.mapZ);
    if (t == NO_TOWN_ID)
        return;
    town& visited = gpGame->townPool[t];
    if (visited.garrisonHero == visitor.id || visited.occupyingHero != eHeroNone)
        return;
    gpGame->LogMapRepair("hero on a town entrance", "%s stands on %s, which had no visitor",
                         HeroText(visitor.id).c_str(), TownText(t).c_str());
    visited.occupyingHero = visitor.id;
}

// The heroes of an eliminated player are off the map. Only the map
// changes: the hero keeps its owner, its place in the list and its
// position.
void HeroOfEliminatedPlayerOffMap(hero& lost)
{
    if (gpGame->playerDead[lost.playerOwner] == kPlayerInPlay)
        return;
    gpGame->LogMapRepair("hero of an eliminated player", "%s of %s taken off the map at (%d, %d, %d)",
                         HeroText(lost.id).c_str(), ColorName(lost.playerOwner),
                         lost.mapX, lost.mapY, lost.mapZ);
    lost.restore_cell();
}

// A hero listed by a player, or garrisoned in a town of that player, is
// not free to be offered in a tavern; the last such player is recorded as
// having it.
void HeroesInPlayAreTaken()
{
    i32 id;
    i32 color;
    i32 slot;
    for (id = 0; id < kNumHeroes; ++id) {
        if (gpGame->heroAllocInfo[id] != hero::HERO_AVAILABILITY_FREE)
            continue;
        for (color = 0; color < kPlayersBeforeLast; ++color) {
            if (gpGame->playerDead[color] == kPlayerEliminated)
                continue;
            const playerData& player = gpGame->player[color];
            for (slot = 0; slot < player.numHeroes && slot < kHeroSlots; ++slot) {
                if (player.heroes[slot] == id && HeroBelongsToPlayer(id))
                    gpGame->heroAllocInfo[id] = player.color;
            }
            for (slot = 0; slot < player.numTowns && slot < playerData::TOWN_SLOT_COUNT;
                 ++slot) {
                const i32 t = player.towns[slot];
                if (t < 0 || t >= static_cast<i32>(gpGame->townPool.size()))
                    continue;
                const town& owned = gpGame->townPool[t];
                if (owned.playerOwner == player.color && owned.garrisonHero == id)
                    gpGame->heroAllocInfo[id] = player.color;
            }
        }
        if (gpGame->heroAllocInfo[id] != hero::HERO_AVAILABILITY_FREE)
            gpGame->LogMapRepair("hero in play marked free", "%s now marked as taken by %s",
                                 HeroText(id).c_str(),
                                 ColorName(gpGame->heroAllocInfo[id]));
    }
}

// The towns, from the last to the first.

// A town's entrance shows the town or a hero.
void EntranceShowsTownOrHero(i32 t, NewmapCell& entrance)
{
    if (entrance.type == TOWN || entrance.type == HERO)
        return;
    gpGame->LogMapRepair("town entrance", "%s: the entrance showed object type %d (%u)",
                         TownText(t).c_str(), entrance.type, entrance.extraInfo);
    entrance.type = TOWN;
    entrance.extraInfo = t;
}

// The entrance of a town nobody visits is a trigger.
void UnvisitedEntranceIsTrigger(i32 t, NewmapCell& entrance)
{
    if (gpGame->townPool[t].occupyingHero != eHeroNone || entrance.is_trigger)
        return;
    gpGame->LogMapRepair("town entrance trigger", "%s: the entrance of the unvisited town was no trigger",
                         TownText(t).c_str());
    entrance.is_trigger = 1;
}

// A garrison hero stands at its town. When it stands elsewhere and its
// owner has fewer than eight heroes, the town lets it go. When the owner
// has eight and the cell at the hero's position shows it, the hero is
// taken off that cell and out of the list and put at the town. lastCell
// becomes the cell read at the hero's position.
void GarrisonHeroStandsAtTown(i32 t, NewmapCell*& lastCell)
{
    static const char check[] = "garrison hero away from its town";
    town& garrisoned = gpGame->townPool[t];
    if (garrisoned.garrisonHero == eHeroNone
        || garrisoned.garrisonHero == garrisoned.occupyingHero)
        return;
    hero* garrison = PoolHero(garrisoned.garrisonHero);
    if (garrison == NULL || !IsPlayer(garrison->playerOwner))
        return;
    playerData& owner = gpGame->player[garrison->playerOwner];
    CompactHeroList(owner, check);
    if (StandsAt(*garrison, garrisoned.mapX, garrisoned.mapY, garrisoned.mapZ))
        return;

    if (owner.numHeroes < kHeroSlots) {
        gpGame->LogMapRepair(check, "%s: garrison hero %s stands at (%d, %d, %d); the town lets it go",
                             TownText(t).c_str(), HeroText(garrison->id).c_str(),
                             garrison->mapX, garrison->mapY, garrison->mapZ);
        garrisoned.garrisonHero = eHeroNone;
        return;
    }
    if (!garrison->is_on_map())
        return;
    lastCell = CellAt(garrison->mapX, garrison->mapY, garrison->mapZ);
    if (lastCell == NULL || lastCell->type != HERO
        || lastCell->extraInfo != static_cast<u32>(garrison->id))
        return;
    gpGame->LogMapRepair(check, "%s: garrison hero %s taken off the map at (%d, %d, %d) and put at the town",
                         TownText(t).c_str(), HeroText(garrison->id).c_str(),
                         garrison->mapX, garrison->mapY, garrison->mapZ);
    garrison->restore_cell();
    RemoveFromOwnersList(*garrison, check);
    garrison->mapX = garrisoned.mapX;
    garrison->mapY = garrisoned.mapY;
    garrison->mapZ = garrisoned.mapZ;
}

// A garrison hero is off the map and records its town as the cell it
// covers. The map is not touched.
void GarrisonHeroCoversTown(i32 t)
{
    const town& garrisoned = gpGame->townPool[t];
    if (garrisoned.garrisonHero == eHeroNone)
        return;
    hero* garrison = PoolHero(garrisoned.garrisonHero);
    if (garrison == NULL)
        return;
    const u32 townRecord = static_cast<u32>(static_cast<i32>(garrisoned.id));
    if (garrison->get_obscured_type() == TOWN
        && garrison->get_obscured_extra_info() == townRecord && !garrison->is_on_map())
        return;
    gpGame->LogMapRepair("garrison hero's covered cell",
                         "%s: garrison hero %s covered object type %d (%u)%s; now the town, off the map",
                         TownText(t).c_str(), HeroText(garrison->id).c_str(),
                         garrison->get_obscured_type(), garrison->get_obscured_extra_info(),
                         garrison->is_on_map() ? " and was on the map" : "");
    garrison->set_obscured_object(TOWN, townRecord);
    garrison->forget_cell();
}

// A visiting hero stands at the town's entrance; one standing elsewhere
// stops visiting. So does one at the entrance when the cell last read for
// the town shows the town, the hero is off the map, belongs to another
// player than the town, has exactly one creature, and the town's owner is
// a computer player.
void VisitorStandsAtTown(i32 t, const NewmapCell* lastCell)
{
    static const char check[] = "visitor away from its town";
    town& visited = gpGame->townPool[t];
    if (visited.occupyingHero == eHeroNone || visited.occupyingHero == visited.garrisonHero)
        return;
    const hero* visitor = PoolHero(visited.occupyingHero);
    if (visitor == NULL)
        return;
    if (StandsAt(*visitor, visited.mapX, visited.mapY, visited.mapZ)) {
        if (lastCell == NULL || lastCell->type != TOWN || visitor->is_on_map()
            || visitor->playerOwner == visited.playerOwner
            || visitor->heroArmy.get_creature_total() != 1
            || gpGame->IsHuman(visited.playerOwner))
            return;
        gpGame->LogMapRepair(check, "%s: visitor %s of %s, off the map with one creature, no longer visits",
                             TownText(t).c_str(), HeroText(visitor->id).c_str(),
                             ColorName(visitor->playerOwner));
    } else {
        gpGame->LogMapRepair(check, "%s: visitor %s stands at (%d, %d, %d); no longer visits",
                             TownText(t).c_str(), HeroText(visitor->id).c_str(),
                             visitor->mapX, visitor->mapY, visitor->mapZ);
    }
    visited.occupyingHero = eHeroNone;
}

// A hero is not both a town's garrison hero and its visitor. It stays in
// the garrison: an entrance showing it shows the town again, and it
// leaves its owner's hero list.
void GarrisonHeroDoesNotVisit(i32 t)
{
    static const char check[] = "garrison hero also visiting";
    town& garrisoned = gpGame->townPool[t];
    if (garrisoned.garrisonHero == eHeroNone
        || garrisoned.garrisonHero != garrisoned.occupyingHero)
        return;
    hero* garrison = PoolHero(garrisoned.occupyingHero);
    if (garrison == NULL)
        return;
    gpGame->LogMapRepair(check, "%s: %s was both garrison hero and visitor",
                         TownText(t).c_str(), HeroText(garrison->id).c_str());
    NewmapCell* entrance = CellAt(garrisoned.mapX, garrisoned.mapY, garrisoned.mapZ);
    if (entrance != NULL && entrance->type == HERO
        && entrance->extraInfo == static_cast<u32>(garrisoned.occupyingHero)) {
        entrance->type = TOWN;
        entrance->extraInfo = t;
    }
    RemoveFromOwnersList(*garrison, check);
    garrisoned.occupyingHero = eHeroNone;
}

void RepairTown(i32 t)
{
    town& checked = gpGame->townPool[t];
    // A town whose entrance lies off the map is left alone.
    NewmapCell* entrance = CellAt(checked.mapX, checked.mapY, checked.mapZ);
    if (entrance == NULL)
        return;
    EntranceShowsTownOrHero(t, *entrance);
    UnvisitedEntranceIsTrigger(t, *entrance);
    if (checked.garrisonHero == eHeroNone || PoolHero(checked.garrisonHero) != NULL)
        EmptySlotsHoldNoTroops(checked.get_army(), true, t);
    NewmapCell* lastCell = entrance;
    GarrisonHeroStandsAtTown(t, lastCell);
    GarrisonHeroCoversTown(t);
    VisitorStandsAtTown(t, lastCell);
    GarrisonHeroDoesNotVisit(t);
}

// The map cells.

// A hero without an owner is off the map, unless it covers a hero cell.
void OwnerlessHeroOffMap(hero& standing)
{
    if (standing.playerOwner != NO_PLAYER || standing.get_obscured_type() == HERO
        || !standing.is_on_map())
        return;
    gpGame->LogMapRepair("ownerless hero on the map", "%s taken off the map at (%d, %d, %d)",
                         HeroText(standing.id).c_str(), standing.mapX, standing.mapY,
                         standing.mapZ);
    standing.restore_cell();
}

// A hero cell names a hero standing there. When the named hero stands on
// another hero cell, this stale cell gets the object that hero records as
// covered at its new place; otherwise it is left alone.
void StaleHeroCellShowsCoveredObject(NewmapCell& cell, const hero& named, i32 x, i32 y, i32 z)
{
    const NewmapCell* heroCell = CellAt(named.mapX, named.mapY, named.mapZ);
    if (heroCell == NULL || heroCell->type != HERO)
        return;
    const u16 trigger = named.obscured_is_trigger() ? 1 : 0;
    if (cell.type == named.get_obscured_type()
        && cell.extraInfo == named.get_obscured_extra_info() && cell.is_trigger == trigger)
        return;
    gpGame->LogMapRepair("stale hero cell",
                         "(%d, %d, %d) named %s, who stands at (%d, %d, %d); now shows object type %d (%u)",
                         x, y, z, HeroText(named.id).c_str(), named.mapX, named.mapY,
                         named.mapZ, named.get_obscured_type(),
                         named.get_obscured_extra_info());
    cell.type = named.get_obscured_type();
    cell.extraInfo = named.get_obscured_extra_info();
    cell.is_trigger = trigger;
}

// A hero cell on a town's entrance belongs to a hero covering the town.
// A hero recording the cell's own hero as covered records the town. A
// cell naming the garrison hero gets what that hero records as covered.
// A cell still naming a hero: a hero standing there records the town,
// one standing elsewhere gives the cell back to the town. Returns the
// hero the cell names afterwards, or NULL for a name outside the pool.
hero* HeroOnEntranceCoversTown(NewmapCell& cell, hero& named, i32 t, i32 x, i32 y, i32 z)
{
    static const char check[] = "hero cell on a town entrance";
    const town& entered = gpGame->townPool[t];
    if (named.get_obscured_type() == HERO && named.get_obscured_extra_info() == cell.extraInfo) {
        gpGame->LogMapRepair(check, "%s on %s recorded its own cell; now covers the town",
                             HeroText(named.id).c_str(), TownText(t).c_str());
        named.set_obscured_object(TOWN, t);
    }
    if (cell.extraInfo == static_cast<u32>(entered.garrisonHero)
        && (cell.type != named.get_obscured_type()
            || cell.extraInfo != named.get_obscured_extra_info())) {
        gpGame->LogMapRepair(check, "%s: the entrance named garrison hero %s; now shows object type %d (%u)",
                             TownText(t).c_str(), HeroText(named.id).c_str(),
                             named.get_obscured_type(), named.get_obscured_extra_info());
        cell.type = named.get_obscured_type();
        cell.extraInfo = named.get_obscured_extra_info();
    }
    if (cell.type != HERO)
        return &named;

    hero* current = PoolHero(static_cast<i32>(cell.extraInfo));
    if (current == NULL)
        return NULL;
    if (StandsAt(*current, x, y, z)) {
        if (current->get_obscured_type() != TOWN
            || current->get_obscured_extra_info() != static_cast<u32>(t)) {
            gpGame->LogMapRepair(check, "%s on %s covered object type %d (%u); now covers the town",
                                 HeroText(current->id).c_str(), TownText(t).c_str(),
                                 current->get_obscured_type(),
                                 current->get_obscured_extra_info());
            current->set_obscured_object(TOWN, t);
        }
    } else {
        gpGame->LogMapRepair(check, "%s: the entrance named %s, who stands at (%d, %d, %d); now shows the town",
                             TownText(t).c_str(), HeroText(current->id).c_str(),
                             current->mapX, current->mapY, current->mapZ);
        cell.type = TOWN;
        cell.extraInfo = t;
    }
    return current;
}

// A town's entrance does not name its garrison hero, who is off the map.
// Returns whether the cell named it; the cell's last checks are skipped
// then.
bool EntranceDoesNotNameGarrisonHero(NewmapCell& cell, i32 t)
{
    const town& entered = gpGame->townPool[t];
    if (cell.extraInfo != static_cast<u32>(entered.garrisonHero))
        return false;
    if (cell.type != TOWN || cell.extraInfo != static_cast<u32>(t))
        gpGame->LogMapRepair("garrison hero on the town entrance",
                             "%s: the entrance named garrison hero %s; now shows the town",
                             TownText(t).c_str(), HeroText(entered.garrisonHero).c_str());
    cell.type = TOWN;
    cell.extraInfo = t;
    return true;
}

// A hero covering a town records the town it stands on. One recording
// another town gives the cell back to this town and leaves its owner's
// list; the next check lists it again, so it stays listed and marked as
// on the map, on no cell.
void HeroCoversTheTownItStandsOn(NewmapCell& cell, hero& standing, i32 t)
{
    static const char check[] = "hero covering another town";
    if (standing.get_obscured_type() != TOWN
        || standing.get_obscured_extra_info() == static_cast<u32>(t))
        return;
    gpGame->LogMapRepair(check, "%s on %s recorded town %u as covered; the entrance shows the town",
                         HeroText(standing.id).c_str(), TownText(t).c_str(),
                         standing.get_obscured_extra_info());
    cell.type = TOWN;
    cell.extraInfo = t;
    RemoveFromOwnersList(standing, check);
}

// A hero on the map is in its owner's hero list, unless it is the
// garrison hero of the town whose entrance it is on.
void HeroOnMapIsListed(hero& standing, i32 t)
{
    if (!IsPlayer(standing.playerOwner))
        return;
    if (t != NO_TOWN_ID && gpGame->townPool[t].garrisonHero == standing.id)
        return;
    AddToOwnersList(standing, "hero on the map missing from its owner's list");
}

// A town cell names the town whose entrance it is.
void TownCellNamesItsTown(NewmapCell& cell, i32 x, i32 y, i32 z)
{
    if (cell.type != TOWN)
        return;
    const i32 t = gpGame->GetTownId(x, y, z);
    if (t == NO_TOWN_ID || cell.extraInfo == static_cast<u32>(t))
        return;
    gpGame->LogMapRepair("town cell", "%s: the entrance named town %u",
                         TownText(t).c_str(), cell.extraInfo);
    cell.extraInfo = t;
}

void RepairCell(i32 x, i32 y, i32 z)
{
    NewmapCell& cell = *gpGame->worldMap.cell(x, y, z);
    if (cell.type != HERO) {
        TownCellNamesItsTown(cell, x, y, z);
        return;
    }
    hero* named = PoolHero(static_cast<i32>(cell.extraInfo));
    if (named == NULL)
        return;
    if (StandsAt(*named, x, y, z))
        OwnerlessHeroOffMap(*named);
    else
        StaleHeroCellShowsCoveredObject(cell, *named, x, y, z);

    const i32 t = gpGame->GetTownId(x, y, z);
    if (t != NO_TOWN_ID) {
        if (named->get_obscured_type() != TOWN) {
            named = HeroOnEntranceCoversTown(cell, *named, t, x, y, z);
            if (named == NULL)
                return;
        }
        if (EntranceDoesNotNameGarrisonHero(cell, t))
            return;
        HeroCoversTheTownItStandsOn(cell, *named, t);
    }
    HeroOnMapIsListed(*named, t);
    TownCellNamesItsTown(cell, x, y, z);
}

// The current player.

// Withdraw the player's tavern offers that the lister lists, and draw
// new ones.
void WithdrawListedOffers(playerData& player, const playerData& lister)
{
    i32 slot;
    i32 offer;
    if (!IsPlayer(lister.color) || gpGame->playerDead[player.color] == kPlayerEliminated
        || gpGame->playerDead[lister.color] == kPlayerEliminated)
        return;
    for (slot = 0; slot < kHeroSlots; ++slot) {
        const THeroID id = lister.heroes[slot];
        if (id == eHeroNone || !HeroHasOwner(id))
            continue;
        for (offer = 0; offer < playerData::TAVERN_RECRUIT_COUNT; ++offer) {
            if (player.recruits[offer] != id)
                continue;
            player.recruits[offer] = eHeroNone;
            gpGame->replace_recruit(player.color, offer);
            gpGame->LogMapRepair("tavern offers a hero in play",
                                 "%s's tavern offered %s, listed by %s; now offers %s",
                                 ColorName(player.color), HeroText(id).c_str(),
                                 ColorName(lister.color),
                                 HeroText(player.recruits[offer]).c_str());
        }
    }
}

// The tavern offers no hero listed by the player itself or by a player of
// another team. Allies' heroes are not looked at.
void TavernOffersNoHeroInPlay(playerData& player)
{
    if (!IsPlayer(player.color))
        return;
    WithdrawListedOffers(player, player);
    const char* const teams = gpGame->sMapHeader.teamInfo;
    i32 other = player.color;
    for (;;) {
        ++other;
        if (other >= kNumPlayers)
            other = kFirstPlayer;
        if (other == player.color)
            break;
        if (gpGame->playerDead[other] != kPlayerEliminated
            && teams[other] != teams[player.color])
            WithdrawListedOffers(player, gpGame->player[other]);
    }
}

// HD3_Autofix.log beside the game's program.
const char* LogPath()
{
    static char path[MAX_PATH] = "";
    if (path[0] == '\0') {
        const DWORD length = GetModuleFileNameA(NULL, path, sizeof(path));
        char* name = length > 0 && length < sizeof(path) ? strrchr(path, '\\') : NULL;
        if (name != NULL && name - path + sizeof(kLogFileName) < sizeof(path))
            strcpy(name + 1, kLogFileName);
        else
            strcpy(path, kLogFileName);
    }
    return path;
}
}

void game::RepairMapConsistency()
{
    i32 color;
    i32 id;
    i32 t;
    i32 x;
    i32 y;
    i32 z;
    if (!worldMap.has_cells() || m_replayingTurn || GetLocalPlayer() != gpCurPlayer)
        return;

    for (color = 0; color < kPlayersBeforeLast; ++color) {
        if (playerDead[color] == kPlayerEliminated)
            EliminatedPlayerOffersNoHeroes(player[color]);
        else
            CompactHeroList(player[color], "hero list");
    }
    HeroesListedOnce();

    for (id = 0; id < kNumHeroes; ++id) {
        hero& checked = heroPool[id];
        EmptySlotsHoldNoTroops(checked.heroArmy, false, id);
        LearnedSkillsHaveAPlace(checked);
        OneSkillPerPlace(checked);
        if (IsPlayer(checked.playerOwner) && checked.is_on_map()) {
            HeroOnEntranceVisitsTown(checked);
            HeroOfEliminatedPlayerOffMap(checked);
        }
    }
    HeroesInPlayAreTaken();

    for (t = static_cast<i32>(townPool.size()) - 1; t >= 0; --t)
        RepairTown(t);

    const i32 levels = worldMap.GetNumLevels();
    for (z = 0; z < levels; ++z) {
        for (y = 0; y < MAP_HEIGHT; ++y) {
            for (x = 0; x < MAP_WIDTH; ++x)
                RepairCell(x, y, z);
        }
    }

    if (gpCurPlayer != NULL) {
        CompactHeroList(*gpCurPlayer, "hero list");
        TavernOffersNoHeroInPlay(*gpCurPlayer);
    }
}

void game::LogMapRepair(const char* check, const char* format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    _vsnprintf(text, sizeof(text) - 1, format, args);
    va_end(args);
    text[sizeof(text) - 1] = '\0';

    FILE* log = fopen(LogPath(), "a");
    if (log == NULL)
        return;
    fprintf(log, "Month %d, week %d, day %d, %s's turn: %s: %s\n", month, week, day,
            ColorName(giCurPlayer), check, text);
    fclose(log);
}

void advManager::CheckMapBeforeDraw(const heroWindow* window)
{
    if (window != advWindow || !gpGame->worldMap.has_cells()) {
        m_mapChecked = false;
        return;
    }
    if (m_mapChecked || gpGame->GetLocalPlayerGamePos() != giCurPlayer)
        return;
    gpGame->RepairMapConsistency();
    // The HD edition tells the other players of a network game here.
    m_mapChecked = true;
}

void advManager::CheckMapAfterReplay()
{
    gpGame->RepairMapConsistency();
    // The HD edition tells the other players of a network game here.
    m_mapChecked = true;
    RedrawAdvScreen(true, false);
}
