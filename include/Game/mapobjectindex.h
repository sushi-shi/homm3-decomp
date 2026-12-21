#ifndef HOMM3_MAPOBJECTINDEX_H
#define HOMM3_MAPOBJECTINDEX_H

#include <assert.h>

// Objects and ObjectTypes are separate, append-only tables for the life
// of a map. Only the map and its packed cell records supply row numbers.
class NewfullMap;

// Placement uses the full row number. Erase records save it as a long.
class PlacedObjectId {
    friend class NewfullMap;
    friend class DrawObjectIndex;
    friend class CellObjectRef;
    friend class type_record_erase;

    long m_row;
    explicit PlacedObjectId(long row) : m_row(row) {}
    PlacedObjectId() : m_row(-1) {} // Empty erase record awaiting load.

public:
    bool operator==(PlacedObjectId other) const { return m_row == other.m_row; }
};

// Each four-byte drawing entry stores the low 16 bits of the placement
// row. Even 0xffff denotes a row here.
class DrawObjectIndex {
    friend class NewfullMap;
    friend class CellObjectRef;
    friend class AttackingObjectRef;

    unsigned short m_row;
    explicit DrawObjectIndex(PlacedObjectId id)
        : m_row(static_cast<unsigned short>(id.m_row)) {}
    DrawObjectIndex() : m_row(0) {} // Space for an entry awaiting load.

public:
    PlacedObjectId id() const { return PlacedObjectId(m_row); }
    bool operator!=(DrawObjectIndex other) const { return m_row != other.m_row; }
};

// The object's trigger or blocking cell keeps a signed copy. A negative
// row acts as absent, including high drawing indices narrowed by the game.
class CellObjectRef {
    friend class NewfullMap;
    friend class AttackingObjectRef;

    short m_row;
    explicit CellObjectRef(short row) : m_row(row) {}

public:
    CellObjectRef() : m_row(-1) {}
    explicit CellObjectRef(DrawObjectIndex entry)
        : m_row(static_cast<short>(entry.m_row)) {}

    bool hasObject() const { return m_row >= 0; }
    PlacedObjectId id() const
    {
        assert(hasObject());
        return PlacedObjectId(m_row);
    }
};

// During an attack the renderer remembers the sign-extended cell
// reference. No negative reference matches an unsigned drawing row.
class AttackingObjectRef {
    long m_row;

public:
    AttackingObjectRef() : m_row(-1) {}
    explicit AttackingObjectRef(CellObjectRef cell) : m_row(cell.m_row) {}
    bool matches(DrawObjectIndex index) const { return m_row == index.m_row; }
};

// Each type and its sprite share this unsigned row. A new object starts
// with 0xffff until its type is read or selected.
class MapObjectTypeIndex {
    friend class NewfullMap;
    friend class CachedObjectTypeIndex;
    friend class CObject;

    unsigned short m_row;
    explicit MapObjectTypeIndex(unsigned short row) : m_row(row) {}
    MapObjectTypeIndex() : m_row(0xffff) {}
};

// A base template caches its map type in a signed word. Negative values
// cause another lookup on the next placement.
class CachedObjectTypeIndex {
    friend class NewfullMap;

    short m_row;
    explicit CachedObjectTypeIndex(MapObjectTypeIndex index)
        : m_row(static_cast<short>(index.m_row)) {}

    bool hasIndex() const { return m_row >= 0; }
    MapObjectTypeIndex index() const
    {
        return MapObjectTypeIndex(static_cast<unsigned short>(m_row));
    }

public:
    CachedObjectTypeIndex() : m_row(-1) {}
};

#endif
