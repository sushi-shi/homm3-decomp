// struct.h - the engine's small shared value types (E:\gamedcs\struct.h)
#ifndef HOMM3_STRUCT_H
#define HOMM3_STRUCT_H

#include "va.h"

#include <string.h>

#include "message_record.h"
#include "videogamestate.h"

// A packed map coordinate. The DC layout (classes.csv: 4 B, three
// members) puts x at offset 0 and BOTH y and z at offset 2 - the
// signature of short-based bitfields, where x:10 fills the first
// 16-bit unit's low bits and y:10 forces a new unit at +2 with z:4
// tucked into that unit's remaining six.

// Every retail reader agrees on the widths. searchArray::get_danger_value
// (0x42ed30) and game::get_cell (0x42ed80) both read the field trio as
//   x: dword @ +0, shl 6, movsx ax, sar 6      -> signed 10 bits @ 0..9
//   y: dword @ +2, shl 6, movsx ax, sar 6      -> signed 10 bits @ 0..9
//   z: dword @ +2, shl 2, movsx ax, sar 12     -> signed  4 bits @ 10..13
// and can_take_town (0x428410) builds one the other way round, masking
// the three source bytes with 0x3ff, 0x3ff and 0xf before packing.
// Mac embeds this four-byte point at playerData+0x39. CodeWarrior
// needs native type alignment because it ignores packing inside a class.
#if defined(__MWERKS__)
#pragma options align=packed
#endif
struct type_point {
public:
    short x : 10;
    short y : 10;
    short z : 4;

    DC_ADDRESS(0x01eda8, 0x8)
    DC_LOC(100, 1)
    type_point() {}

    VA(0x004192b0, 0x44)  // anchor-callee
    DC_ADDRESS(0x01edb0, 0x6e)
    DC_LOC(102, 6)
    type_point(short new_x, short new_y, short new_z)
    {
        x = new_x;
        y = new_y;
        z = new_z;
    }
    bool is_valid() const;

    VA(0x0042ec20, 0x45)  // exact body + sole caller
    DC_ADDRESS(0x01ee20, 0x7a)
    DC_LOC(110, 3)
    bool operator==(const type_point& arg) const
    {
        return x == arg.x && y == arg.y && z == arg.z;
    }

    VA(0x00482340, 0x45)  // call edge + byte-identical point comparison
    DC_ADDRESS(0x037d2c, 0x5a)
    DC_LOC(114, 2)
    bool operator!=(const type_point& arg) const
    {
        return x != arg.x || y != arg.y || z != arg.z;
    }

    // E:\gamedcs\struct.h:120, and advspells.obj's own Dreamcast roster
    // retains it out of line. Inlined twice in advManager::TownGate's
    // statement pair (the `< best` test and the store). The z plane takes
    // no part, which is what makes it a MAP distance. DC struct.h:120 proves
    // const type_point& p2.
    DC_ADDRESS(0x022fe4, 0x2e)
    DC_LOC(120, 5)
    int DistanceSquared(const type_point& p2) const
    {
        int dx = x - p2.x;
        int dy = y - p2.y;
        return dy * dy + dx * dx;
    }
};
#if defined(__MWERKS__)
#pragma options align=reset
#endif

// A step from one map tile to a neighbour, clockwise from north: the index
// of the path finder's step table normalDirTable (findpath.h), the
// direction advManager::StartCursor takes and keeps in cursorDirection,
// and the value of hero::facing and boat::facing, which the adventure
// manager stores from that cursor direction. The hero stand table fixes the
// mapping: facing 0..4 selects the n, ne, e, se and s sequences and 5..7
// fold back onto se, e and ne mirrored. No Dreamcast enum covers it (the
// roster types the facing a bare T_UCHAR); names are descriptive. Declared
// beside type_point because hero.h and findpath.h both need it.
enum EMapDirection {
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
// code. Dreamcast CodeView fixes the four names, offsets, and 16-byte extent;
// retail's combat drawing wrappers read the same four dwords in this order.
struct SLimitData {
public:
    int iMinX;
    int iMinY;
    int iMaxX;
    int iMaxY;

    DC_ADDRESS(0x0639e8, 0x4)
    DC_LOC(270, 1)  // DC stub
    SLimitData() {}

    DC_ADDRESS(0x01ee9c, 0x26)
    DC_LOC(273, 2)
    SLimitData(int minx, int miny, int maxx, int maxy)
        : iMinX(minx), iMinY(miny), iMaxX(maxx), iMaxY(maxy) {}

    DC_ADDRESS(0x023014, 0xa)
    DC_LOC(277, 1)
    int Width() const { return iMaxX - iMinX + 1; }

    DC_ADDRESS(0x023020, 0xa)
    DC_LOC(280, 1)
    int Height() const { return iMaxY - iMinY + 1; }

    DC_ADDRESS(0x0872a8, 0x32)
    DC_LOC(284, 5)
    bool Intersects(const SLimitData& check_limits) const
    {
        return iMinX <= check_limits.iMaxX
            && iMaxX >= check_limits.iMinX
            && iMinY <= check_limits.iMaxY
            && iMaxY >= check_limits.iMinY;
    }

    DC_ADDRESS(0x0639ec, 0x2a)
    DC_LOC(293, 3)
    bool Contains(int x, int y) const
    {
        return iMinX <= x && x <= iMaxX
            && iMinY <= y && y <= iMaxY;
    }

    DC_ADDRESS(0x0872dc, 0x16)
    DC_LOC(300, 2)
    bool IsEmpty() const
    {
        return iMaxX < iMinX || iMaxY < iMinY;
    }

    DC_ADDRESS(0x02302c, 0x2c)
    DC_LOC(306, 6)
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

    DC_ADDRESS(0x04c968, 0x2c)
    DC_LOC(315, 6)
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
SIZE(SLimitData, 0x10);

// CodeView struct.h:340/346 owns this network player record. Complete
// extends DC's 28-byte dpid/name pair with the version dword at +0x1c;
// retail's seat-record constructor proves the same base initialization.
class CNetPlayerInfo {
public:
    unsigned long dpid;  // +0x00
    char sName[24];  // +0x04
    int m_version;

    VA(0x0057F720, 0x18)
    DC_ADDRESS(0x11f5e4, 0xe)
    DC_LOC(340, 5)
    CNetPlayerInfo()
    {
        dpid = 0;
        sName[0] = 0;
        m_version = g_installedGameContext;
    }

    // The /Od SoD 3.1 body (0x674750) takes a third argument it does not
    // read (`ret 0xc`): the joining players' versions, which SetupLoadGameMode
    // and SetupNewGameMode pass (the hot-seat seats the installed context).
    // Dreamcast's older signature has two.
    DC_ADDRESS(0x1473cc, 0x2c)
    DC_LOC(346, 5)
    CNetPlayerInfo(char* _sName, unsigned long _dpid, int version)
    {
        dpid = _dpid;
        strcpy(sName, _sName);
        m_version = g_installedGameContext;
    }
};
SIZE(CNetPlayerInfo, 32);

// GameTime has header-inline helpers in struct.h (DC lines 411-438);
// Get, DelayTil and Delay remain ordinary definitions in kbwin.cpp.
namespace GameTime {
    unsigned long Get();             // 0x4f82e0
    void DelayTil(unsigned long time);  // 0x4f82f0
    void Delay(int interval);        // 0x4f83c0

    // DC struct.h:411 / :419 - the other two header inlines of the same
    // family, inlined everywhere. The deadline is tested by the SIGN of the
    // difference, not an unsigned `Get() >= deadline`.
    DC_ADDRESS(0x01eec4, 0x10)
    DC_LOC(403, 3)
    inline long Elapsed(unsigned long stop, unsigned long start)
    {
        return static_cast<long>(stop - start);
    }

    // DC struct.h:412 explicitly calls Get then Elapsed(stop, start).
    DC_ADDRESS(0x01eed4, 0x30)
    DC_LOC(411, 3)
    inline long ElapsedSince(unsigned long time)
    {
        return Elapsed(Get(), time);
    }

    // DC struct.h:420 calls ElapsedSince then tests the sign.
    DC_ADDRESS(0x01ef04, 0x24)
    DC_LOC(419, 3)
    inline bool IsPast(unsigned long time)
    {
        return ElapsedSince(time) >= 0;
    }

    // DC struct.h:438 - the frame-pacing step, a header inline expanded at
    // every site. `this_frame` is read once and the clamp compares
    // `interval` on the left. DC struct.h:439 calls ElapsedSince before the
    // clamp/add at line442.
    DC_ADDRESS(0x04c994, 0x2c)
    DC_LOC(438, 5)
    inline unsigned long NextFrameTime(unsigned long this_frame,
                                       long interval)
    {
        // The /Od SoD 3.1 body (0x485290, `cmp; jle; tmp = interval; jmp;
        // tmp = lag; return this_frame + tmp`) selects the longer of the two
        // into a second slot and leaves lag as it was. Both spellings of that
        // are /Od-equal, and each breaks one exact caller (2026-12-11, lane
        // OT2, with CampaignBriefHandler and army::Fly in their /Od forms):
        // `this_frame + (interval > lag ? interval : lag)` prices this at
        // 38, under the 41..61 CampaignBriefHandler's OK-arm map header needs
        // (95.08%); a second local set by if / else prices it at 54 but adds
        // this_frame into its own register in army::Fly (99.92%). The
        // reassigning form (45) keeps both, so it stays until the missing
        // fact is found.
        long lag = ElapsedSince(this_frame);
        if (interval > lag)
            lag = interval;
        return this_frame + lag;
    }
} // namespace GameTime

#endif /* HOMM3_STRUCT_H */
