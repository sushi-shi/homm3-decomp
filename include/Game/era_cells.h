#ifndef HOMM3_ERA_CELLS_H
#define HOMM3_ERA_CELLS_H
class NewmapCell;
class hero;
class boat;
struct type_point;

namespace Era {
// A temporary or incomplete map can have a visitor with no pool entry yet.
bool canUncover(const NewmapCell* cell);

// A hero or boat covers the object it stands on, and the cell then shows only the
// visitor. This takes the visitor off while the object is read or changed.
class Uncovered {
    hero* m_hero;
    boat* m_boat;
    Uncovered(const Uncovered&);
    void operator=(const Uncovered&);

public:
    explicit Uncovered(const NewmapCell* cell);
    ~Uncovered();
};
// Exposed triggers exclude anything under a visiting hero or boat.
bool matchesObject(const NewmapCell& c, int kind, int subtype, bool exposedOnly);
// Visits the cells of one kind of object as ERM's UN:U does: level by level, row by row.
// Start with "at" -1. It returns NULL after the last one.
NewmapCell* nextObject(int kind,int subtype,type_point& at);
// A footprint, its entrance and the object under a visitor share the
// entrance's identity. Never retain a cell or pool pointer across dialogs.
struct MapTarget {
    int x, y, z, kind, subtype, instance, pool;
    int visible, occupant, spell;
};
bool targetAt(const type_point& point, MapTarget& out);
// Count matches in z, y, x order and copy the requested zero-based match.
// An omitted point is never counted. A missing pick leaves kind at -1.
int findTarget(int kind, int value, const type_point* omit, bool covered, int pick, MapTarget& out);

// Nobody can own a mine whose entrance was closed. The pool keeps its entry.
bool closedMine(int index);
// The id in the mine pool, or -1 at the end of the same search.
int nextMine(type_point& at);
}
#endif
