#include "era_world_impl.h"
#include "artifact.h"

namespace Era {
namespace World {

// ----------------------------------------------------------------- Piece

enum { PiecePlaces = 128 };
typedef char CheckPieces[kNumArtifactSlots + HERO_BACKPACK_CAPACITY <= PiecePlaces ? 1 : -1];

hero* findPiece(int id)
{
    return id >= 0 && id % PiecePlaces < kNumArtifactSlots + HERO_BACKPACK_CAPACITY ? findHero(id / PiecePlaces) : NULL;
}

static type_artifact pieceAt(const hero& self, int id)
{
    const int place = id % PiecePlaces;
    return place < kNumArtifactSlots ? self.get_artifact(TArtifactSlot(place)) : self.get_backpack(place - kNumArtifactSlots);
}

static int pieces(hero& self, Call& c, int from, int to)
{
    for (int i = from; i < to; ++i) {
        const int id = self.id * PiecePlaces + i;
        if (unsigned(pieceAt(self, id).type) < kNumArtifactTypes)
            append(c, id);
    }
    return Done;
}

int heroWorn(hero& self, Call& c) { return pieces(self, c, 0, kNumArtifactSlots); }
int heroPack(hero& self, Call& c)
{
    return pieces(self, c, kNumArtifactSlots, kNumArtifactSlots + HERO_BACKPACK_CAPACITY);
}

int pieceArtifact(hero& self, Call& c)
{
    const int type = pieceAt(self, c.id).type;
    return number(c, unsigned(type) < kNumArtifactTypes ? type : -1);
}

int pieceSpell(hero& self, Call& c)
{
    const type_artifact piece = pieceAt(self, c.id);
    return number(c, piece.type == eArtifactSpellScroll && unsigned(piece.spell) < kNumSpells ? int(piece.spell) : -1);
}

int pieceWorn(hero&, Call& c) { return number(c, c.id % PiecePlaces < kNumArtifactSlots); }

int piecePlace(hero&, Call& c)
{
    const int place = c.id % PiecePlaces;
    return number(c, place < kNumArtifactSlots ? place + 1 : place - kNumArtifactSlots + 1);
}

int pieceRemove(hero& self, Call& c)
{
    const int place = c.id % PiecePlaces;
    if (unsigned(pieceAt(self, c.id).type) >= kNumArtifactTypes)
        return refuse(c, "the place is empty");
    if (place < kNumArtifactSlots)
        self.remove_artifact(TArtifactSlot(place));
    else
        self.clearBackpackSlot(place - kNumArtifactSlots);
    return Done;
}

}
}
