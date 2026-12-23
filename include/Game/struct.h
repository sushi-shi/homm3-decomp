// struct.h - the engine's small shared value types
#ifndef HOMM3_STRUCT_H
#define HOMM3_STRUCT_H

#include <string.h>

#include "message_record.h"
#include "videogamestate.h"

// Byte-sized map coordinates use 0xff when no cell is specified.
enum EMapCoordinate { NO_MAP_COORDINATE = 0xff };

// A packed map coordinate.

//   x: dword @ +0, shl 6, movsx ax, sar 6      -> signed 10 bits @ 0..9
//   y: dword @ +2, shl 6, movsx ax, sar 6      -> signed 10 bits @ 0..9
//   z: dword @ +2, shl 2, movsx ax, sar 12     -> signed  4 bits @ 10..13
// and can_take_town builds one the other way round, masking the three
// source bytes with 0x3ff, 0x3ff and 0xf before packing.
#pragma pack(push, 1)
struct type_point {
public:
    short x : 10;
private:
    // No coordinate uses these bits. Saved games hold whole points, so they
    // are clear.
    short m_unusedX : 6;
public:
    short y : 10;
    short z : 4;
private:
    short m_unusedZ : 2;
public:

    type_point() : x(0), m_unusedX(0), y(0), z(0), m_unusedZ(0) {}

    type_point(short new_x, short new_y, short new_z) : m_unusedX(0), m_unusedZ(0)
    {
        x = new_x;
        y = new_y;
        z = new_z;
    }
    bool is_valid() const;

    bool operator==(const type_point& arg) const
    {
        return x == arg.x && y == arg.y && z == arg.z;
    }

    bool operator!=(const type_point& arg) const
    {
        return x != arg.x || y != arg.y || z != arg.z;
    }

    int DistanceSquared(const type_point& p2) const
    {
        int dx = x - p2.x;
        int dy = y - p2.y;
        return dy * dy + dx * dx;
    }
};
#pragma pack(pop)

// A step from one map tile to a neighbour, clockwise from north: the index
// of the path finder's step table normalDirTable (findpath.h), the
// direction advManager::StartCursor takes and keeps in cursorDirection, and
// the value of hero::facing and boat::facing, which the adventure manager
// stores from that cursor direction. The hero stand table fixes the
// mapping. Declared beside type_point because hero.h and findpath.h both
// need it.
enum EMapDirection {
    MAP_DIRECTION_NONE = -1,  // No key or edge selected. Never stored in a path.
    MAP_DIRECTION_NORTH = 0,
    MAP_DIRECTION_NORTHEAST = 1,
    MAP_DIRECTION_EAST = 2,
    MAP_DIRECTION_SOUTHEAST = 3,
    MAP_DIRECTION_SOUTH = 4,
    MAP_DIRECTION_SOUTHWEST = 5,
    MAP_DIRECTION_WEST = 6,
    MAP_DIRECTION_NORTHWEST = 7,
    MAP_DIRECTION_COUNT = 8
};

// The shared inclusive rectangle used by the adventure and combat drawing
// code.
struct SLimitData {
public:
    int iMinX;
    int iMinY;
    int iMaxX;
    int iMaxY;

    SLimitData() {}

    SLimitData(int minx, int miny, int maxx, int maxy)
        : iMinX(minx), iMinY(miny), iMaxX(maxx), iMaxY(maxy) {}

    int Width() const { return iMaxX - iMinX + 1; }

    int Height() const { return iMaxY - iMinY + 1; }

    bool Intersects(const SLimitData& check_limits) const
    {
        return iMinX <= check_limits.iMaxX
            && iMaxX >= check_limits.iMinX
            && iMinY <= check_limits.iMaxY
            && iMaxY >= check_limits.iMinY;
    }

    bool Contains(int x, int y) const
    {
        return iMinX <= x && x <= iMaxX
            && iMinY <= y && y <= iMaxY;
    }

    bool IsEmpty() const
    {
        return iMaxX < iMinX || iMaxY < iMinY;
    }

    void Clip(const SLimitData& clip_limits)
    {
        if (iMinX < clip_limits.iMinX)
            iMinX = clip_limits.iMinX;
        if (iMinY < clip_limits.iMinY)
            iMinY = clip_limits.iMinY;
        if (iMaxX > clip_limits.iMaxX)
            iMaxX = clip_limits.iMaxX;
        if (iMaxY > clip_limits.iMaxY)
            iMaxY = clip_limits.iMaxY;
    }

    void Include(const SLimitData& include_limits)
    {
        if (iMinX > include_limits.iMinX)
            iMinX = include_limits.iMinX;
        if (iMinY > include_limits.iMinY)
            iMinY = include_limits.iMinY;
        if (iMaxX < include_limits.iMaxX)
            iMaxX = include_limits.iMaxX;
        if (iMaxY < include_limits.iMaxY)
            iMaxY = include_limits.iMaxY;
    }
};

class CNetPlayerInfo {
public:
    unsigned long dpid;
    char sName[24];
    t_install_level m_installLevel;

    CNetPlayerInfo()
    {
        dpid = 0;
        sName[0] = 0;
        m_installLevel = g_installedGameContext;
    }

    CNetPlayerInfo(char* _sName, unsigned long _dpid, t_install_level installLevel)
    {
        dpid = _dpid;
        strcpy(sName, _sName);
        m_installLevel = g_installedGameContext;
    }
};

namespace GameTime {
    unsigned long Get();
    void DelayTil(unsigned long time);
    void Delay(int interval);

    // The deadline is tested by the SIGN of the difference, not an unsigned
    // `Get() >= deadline`.
    inline long Elapsed(unsigned long stop, unsigned long start)
    {
        return static_cast<long>(stop - start);
    }

    inline long ElapsedSince(unsigned long time)
    {
        return Elapsed(Get(), time);
    }

    inline bool IsPast(unsigned long time)
    {
        return ElapsedSince(time) >= 0;
    }

    inline unsigned long NextFrameTime(unsigned long this_frame,
                                       long interval)
    {
        long lag = ElapsedSince(this_frame);
        return this_frame + (interval > lag ? interval : lag);
    }
} // namespace GameTime

#endif
