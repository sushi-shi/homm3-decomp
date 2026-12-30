#include "era_world_impl.h"
#include "artifact.h"
#include "era_factions.h"
#include "era_fate.h"
#include "spelldefs.h"

#include <string>

namespace Era {
namespace World {

// ----------------------------------------------------------------- Piece
// A rule names an artifact by its place, so a handle always means what lies
// there now. Taking something out of the pack leaves a gap, and the rest
// stays put.
//
//     0         18 19                    82
//    +------------+------------------------+
//    |    worn    |          pack          |
//    +------------+------------------------+

enum { PiecePlaces = 128, Body = kNumArtifactSlots, AllPlaces = Body + HERO_BACKPACK_CAPACITY };
typedef char CheckPieces[AllPlaces <= PiecePlaces ? 1 : -1];

hero* findPiece(int id)
{
    return id >= 0 && id % PiecePlaces < AllPlaces ? findHero(id / PiecePlaces) : NULL;
}

static type_artifact itemAt(const hero& who, int place)
{
    return place < Body ? who.get_artifact(TArtifactSlot(place)) : who.get_backpack(place - Body);
}

static type_artifact pieceAt(const hero& self, int id) { return itemAt(self, id % PiecePlaces); }

static int pieces(hero& self, Call& c, int from, int to)
{
    for (int i = from; i < to; ++i) {
        const int id = c.id * PiecePlaces + i;
        if (unsigned(pieceAt(self, id).type) < kNumArtifactTypes)
            append(c, id);
    }
    return Done;
}

int heroWorn(hero& self, Call& c) { return pieces(self, c, 0, Body); }
int heroPack(hero& self, Call& c) { return pieces(self, c, Body, AllPlaces); }

int heroOutfit(hero& self, Call& c)
{
    for (int place = 0; place < Body; ++place) {
        const int type = itemAt(self, place).type;
        if (unsigned(type) < kNumArtifactTypes)
            append(c, type);
    }
    return Done;
}

int pieceArtifact(hero& self, Call& c)
{
    const int type = pieceAt(self, c.id).type;
    return number(c, unsigned(type) < kNumArtifactTypes ? type : eArtifactNone);
}

int pieceSpell(hero& self, Call& c)
{
    const type_artifact piece = pieceAt(self, c.id);
    return number(c, piece.type == eArtifactSpellScroll && unsigned(piece.spell) < kNumSpells ? int(piece.spell) : eSpellNone);
}

int pieceName(hero& self, Call& c)
{
    const type_artifact piece = pieceAt(self, c.id);
    if (unsigned(piece.type) >= kNumArtifactTypes)
        return words(c, "");
    std::string name = akArtifactTraits[piece.type].m_name;
    if (piece.type == eArtifactSpellScroll && heroSpell(piece.spell))
        name += std::string(": ") + akSpellTraits[piece.spell].m_name;
    return words(c, name.c_str());
}

int pieceDescription(hero& self, Call& c)
{
    type_artifact piece = pieceAt(self, c.id);
    return words(c, unsigned(piece.type) < kNumArtifactTypes ? piece.get_description(&self).c_str() : "");
}

int pieceWorn(hero&, Call& c) { return number(c, c.id % PiecePlaces < Body); }

int piecePlace(hero&, Call& c)
{
    const int place = c.id % PiecePlaces;
    return number(c, 1 + (place < Body ? place : place - Body));
}

static void vacate(hero& who, int place)
{
    if (place < Body)
        who.remove_artifact(TArtifactSlot(place));
    else
        who.clearBackpackSlot(place - Body);
}

int pieceStow(hero& self, Call& c)
{
    const int place = c.id % PiecePlaces;
    if (place >= Body)
        return refuse(c, "it is in the pack already");
    const type_artifact item = itemAt(self, place);
    if (unsigned(item.type) >= kNumArtifactTypes)
        return refuse(c, "the place is empty");
    if (item.type == eArtifactSpellbook || !self.add_to_backpack(item, eArtifactSlotAny))
        return refuse(c, "the pack is full or cannot hold it");
    vacate(self, place);
    return Done;
}

static bool miscPlace(int place)
{
    return place == eArtifactSlotMisc5 || (place >= eArtifactSlotMisc1 && place < eArtifactSlotWarMachine1);
}
static bool machineOrBookPlace(int place) { return place >= eArtifactSlotWarMachine1 && place <= eArtifactSlotSpellbook; }

// The two change places, so a full pack is no obstacle.
int pieceWear(hero& self, Call& c)
{
    const int place = c.id % PiecePlaces, to = c.args[0] - 1;
    if (unsigned(to) >= Body)
        return fault(c, "a place is 1 to 19");
    if (place < Body || machineOrBookPlace(to))
        return refuse(c, "it is worn already, or the place is for war machines and the spell book");
    const type_artifact item = itemAt(self, place), old = itemAt(self, to);
    if (unsigned(item.type) >= kNumArtifactTypes)
        return refuse(c, "the place is empty");
    vacate(self, place);
    vacate(self, to);
    const bool worn = self.equip_artifact(item, TArtifactSlot(to));
    if (!worn && old.type != eArtifactNone)
        self.equip_artifact(old, TArtifactSlot(to));
    const type_artifact& rest = worn ? old : item;
    if (rest.type != eArtifactNone)
        self.add_to_backpack(rest, place - Body);
    return worn ? Done : refuse(c, "it does not fit there");
}

int pieceBecome(hero& self, Call& c)
{
    const int place = c.id % PiecePlaces, type = c.args[0];
    if (unsigned(type) >= kNumArtifactTypes || type == eArtifactSpellScroll || type == eArtifactSpellbook)
        return fault(c, "unknown artifact");
    if (place >= Body || machineOrBookPlace(place))
        return refuse(c, "only what the hero wears can change");
    const type_artifact old = itemAt(self, place);
    if (unsigned(old.type) >= kNumArtifactTypes)
        return refuse(c, "the place is empty");
    if (gpGame->reservedArtifactInfo[type])
        return refuse(c, "the only one is spoken for");
    if (old.type == type)
        return Done;
    if (!akArtifactTraits[type].m_name || !self.canReplaceArtifactInSlot(type, place))
        return refuse(c, "it does not fit there");
    vacate(self, place);
    if (self.equip_artifact(type_artifact(TArtifact(type)), TArtifactSlot(place)))
        return Done;
    self.equip_artifact(old, TArtifactSlot(place));
    return refuse(c, "it does not fit there");
}

int piecePass(hero& self, Call& c)
{
    hero* other = findHero(c.args[0]);
    if (!other)
        return fault(c, "expected a hero");
    if (other == &self || (other->playerOwner >= 0 && other->playerOwner != self.playerOwner))
        return refuse(c, "the other hero serves somebody else");
    const type_artifact item = itemAt(self, c.id % PiecePlaces);
    if (unsigned(item.type) >= kNumArtifactTypes)
        return refuse(c, "the place is empty");
    if (item.type == eArtifactSpellbook || !other->GiveArtifact(item, true, true))
        return refuse(c, "the pack of the other hero is full");
    vacate(self, c.id % PiecePlaces);
    return Done;
}

int pieceRemove(hero& self, Call& c)
{
    if (unsigned(pieceAt(self, c.id).type) >= kNumArtifactTypes)
        return refuse(c, "the place is empty");
    vacate(self, c.id % PiecePlaces);
    return Done;
}

int heroHolds(hero& self, Call& c)
{
    const int place = c.args[0] - 1;
    if (unsigned(place) >= Body)
        return fault(c, "a place is 1 to 19");
    return handle(c, itemAt(self, place).type == eArtifactNone ? -1 : c.id * PiecePlaces + place);
}

// The groups of places after the first six, which have the numbers of their
// places. Counted from 0, as in era_fate.cpp.
enum { RingLocks = 6, FeetLocks, OtherLocks };

// The parts of a set and some curses lock places. Rings and the places for
// other items share a number of locks, which cover the free places from the
// last one down.
static bool locked(const hero& who, int place)
{
    int last = place, group = place;
    if (miscPlace(place)) {
        last = eArtifactSlotMisc5;
        group = OtherLocks;
    } else if (place == eArtifactSlotRightRing || place == eArtifactSlotLeftRing) {
        last = eArtifactSlotLeftRing;
        group = RingLocks;
    } else if (place == eArtifactSlotFeet)
        group = FeetLocks;
    else if (machineOrBookPlace(place))
        return false;
    int locks = reservedSlots(&who, group);
    if (!locks)
        return false;
    if (group != RingLocks && group != OtherLocks)
        return true;
    if (itemAt(who, place).type != eArtifactNone)
        return false;
    for (int i = last; i > place && locks > 0; --i) {
        if (i == eArtifactSlotSpellbook)
            i = eArtifactSlotMisc4;
        if (i > place && itemAt(who, i).type == eArtifactNone)
            --locks;
    }
    return locks > 0;
}

int heroFits(hero& self, Call& c)
{
    const int item = c.args[0], place = c.args[1] - 1;
    if (unsigned(item) >= kNumArtifactTypes || unsigned(place) >= Body)
        return fault(c, "expected an artifact and a place 1 to 19");
    return number(c, artifactAllowedInSlot(TArtifact(item), TArtifactSlot(place)) && !locked(self, place));
}

// Every artifact but the spell book and the catapult goes along, or none.
static bool handOver(hero& from, hero& to)
{
    hero preview = to;
    int place;
    for (place = 0; place < AllPlaces; ++place) {
        const type_artifact item = itemAt(from, place);
        if (item.type != eArtifactNone && item.type != eArtifactSpellbook && item.type != eArtifactCatapult &&
            !preview.add_to_backpack(item, eArtifactSlotAny))
            return false;
    }
    for (place = AllPlaces - 1; place >= 0; --place) {
        const type_artifact item = itemAt(from, place);
        if (item.type == eArtifactNone || item.type == eArtifactSpellbook || item.type == eArtifactCatapult)
            continue;
        to.add_to_backpack(item, eArtifactSlotAny);
        vacate(from, place);
    }
    return true;
}

// On a boat or in a garrison somebody else has the square.
static bool standsAlone(const hero& who)
{
    if (unsigned(who.playerOwner) >= kNumPlayers || !who.is_on_map() || (who.flags & hero::HERO_FLAG_IN_BOAT) ||
        gpGame->player[who.playerOwner].FindHero(who.id) < 0)
        return false;
    const NewmapCell* cell = gpGame->get_cell(who.get_location());
    return cell->type == HERO && cell->GetHeroId() == who.id;
}

enum { TownClasses = 2 };       // a fighter and a caster for each kind of town

int heroGiveWay(hero& self, Call& c)
{
    hero* next = findHero(c.args[0]);
    if (!next)
        return fault(c, "expected a hero");
    const int color = self.playerOwner;
    if (!standsAlone(self) || self.m_mapIdentifier > 0 || self.hero_class / TownClasses != next->hero_class / TownClasses ||
        !freeHero(*next, color) || !next->heroArmy.HasCreatures())
        return refuse(c, "one of the two heroes is not free to change places");
    if (!handOver(self, *next))
        return refuse(c, "the artifacts cannot go along");
    playerData& player = gpGame->player[color];
    const bool selected = player.currHero == self.id;
    const type_point spot = self.get_location();
    if (gpGame->sSetup.startingHero[color] == self.id)
        gpGame->sSetup.startingHero[color] = next->id;
    self.Deallocate(true, false);
    // The game also looks heroes up by their place on the map.
    self.mapX = self.mapY = self.mapZ = -1;
    placeUnownedHero(*next, color, spot);
    if (selected)
        player.currHero = next->id;
    return Done;
}

} // namespace World
} // namespace Era
