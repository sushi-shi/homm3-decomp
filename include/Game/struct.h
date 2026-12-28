// struct.h - the engine's small shared value types
#ifndef HOMM3_STRUCT_H
#define HOMM3_STRUCT_H

#include <string.h>

#include "fixed_ints.h"
#include "message_record.h"
#include "videogamestate.h"

class TAbstractFile;

// A path search reserves the largest positive signed 12-bit coordinate.
// Victory conditions still use a one-byte wildcard for any town.
enum EMapCoordinate { NO_MAP_COORDINATE = 0x7ff, ANY_TOWN_COORDINATE = 0xff };

// Keep signed coordinates for camera origins outside the playable area.
// The two words still fit in a path cell, including the underground flag.
//
//   | unused |    x     | z |    y     |
//     4 bits    12 bits   4    12 bits
#pragma pack(push, 1)
struct type_point {
public:
    i16 x : 12;
    i16 y : 12;
    i16 z : 4;

    type_point() {}

    type_point(i16 new_x, i16 new_y, i16 new_z)
    {
        x = new_x;
        y = new_y;
        z = new_z;
    }
    bool is_valid() const;
    bool load(TAbstractFile* infile);
    bool save(TAbstractFile* outfile) const;

    bool operator==(const type_point& arg) const
    {
        return x == arg.x && y == arg.y && z == arg.z;
    }

    bool operator!=(const type_point& arg) const
    {
        return x != arg.x || y != arg.y || z != arg.z;
    }

    i32 DistanceSquared(const type_point& p2) const
    {
        i32 dx = x - p2.x;
        i32 dy = y - p2.y;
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
    i32 iMinX;
    i32 iMinY;
    i32 iMaxX;
    i32 iMaxY;

    SLimitData() {}

    SLimitData(i32 minx, i32 miny, i32 maxx, i32 maxy)
        : iMinX(minx), iMinY(miny), iMaxX(maxx), iMaxY(maxy) {}

    i32 Width() const { return iMaxX - iMinX + 1; }

    i32 Height() const { return iMaxY - iMinY + 1; }

    bool Intersects(const SLimitData& check_limits) const
    {
        return iMinX <= check_limits.iMaxX
            && iMaxX >= check_limits.iMinX
            && iMinY <= check_limits.iMaxY
            && iMaxY >= check_limits.iMinY;
    }

    bool Contains(i32 x, i32 y) const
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
    u32 dpid;
    char sName[24];
    t_install_level m_installLevel;

    CNetPlayerInfo()
    {
        dpid = 0;
        sName[0] = 0;
        m_installLevel = g_installedGameContext;
    }

    CNetPlayerInfo(char* _sName, u32 _dpid, t_install_level installLevel)
    {
        dpid = _dpid;
        strcpy(sName, _sName);
        m_installLevel = g_installedGameContext;
    }
};

namespace GameTime {
    u32 Get();
    void DelayTil(u32 time);
    void Delay(i32 interval);

    // The deadline is tested by the SIGN of the difference, not an unsigned
    // `Get() >= deadline`.
    inline i32 Elapsed(u32 stop, u32 start)
    {
        return static_cast<i32>(stop - start);
    }

    inline i32 ElapsedSince(u32 time)
    {
        return Elapsed(Get(), time);
    }

    inline bool IsPast(u32 time)
    {
        return ElapsedSince(time) >= 0;
    }

    inline u32 NextFrameTime(u32 this_frame,
                             i32 interval)
    {
        i32 lag = ElapsedSince(this_frame);
        return this_frame + (interval > lag ? interval : lag);
    }
} // namespace GameTime

#endif
