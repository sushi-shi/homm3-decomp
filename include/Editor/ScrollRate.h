// How fast one axis of the map scrolls while the pointer is off to a side: the
// panner's and a drag's beyond the map window's edge. The distance decides
// about the milliseconds from one cell to the next:
//
//     interval = 1440000 / distance^2, within 30..1200
//
// so a distance of 34 pixels or less steps every 1.2 s and one of 216 pixels
// or more every 30 ms.
#ifndef HOMM3_EDITOR_SCROLLRATE_H
#define HOMM3_EDITOR_SCROLLRATE_H

#include "fixed_ints.h"
#include "Editor/Clamp.h"

class TScrollRate {
public:
    // The timer's period in milliseconds.
    enum { s_kPeriod = 50 };

    void stop() { _m_offset = 0; }

    // Set the distance, negative towards the left or the top, 0 for none, and
    // return the cells to scroll at once. An axis that starts or turns round is
    // due for its first cell at the next tick. Otherwise the time left to the
    // next cell changes as the interval does, and the cells that fall due
    // thereby are scrolled now.
    i32 setOffset(i32 offset, u32 sinceTick)
    {
        const i32 oldOffset = _m_offset;
        const u32 oldInterval = _m_interval;
        _m_offset = offset;
        if (offset == 0)
            return 0;
        const u32 distance = offset < 0 ? -offset : offset;
        _m_interval = ::clamp<u32>(_s_kMinInterval, _s_kIntervalScale / (distance * distance), _s_kMaxInterval);
        if (oldOffset == 0 || (oldOffset < 0) != (offset < 0)) {
            _m_remaining = sinceTick;
            return 0;
        }
        u32 cells = 0;
        _m_remaining += _m_interval;
        if (oldInterval >= _m_remaining) {
            cells = (oldInterval - _m_remaining) / _m_interval + 1;
            _m_remaining += _m_interval * cells;
        }
        _m_remaining -= oldInterval;
        return _signed(cells);
    }

    // The cells that fell due since the last tick.
    i32 advance(u32 elapsed)
    {
        if (_m_offset == 0)
            return 0;
        u32 cells = 0;
        if (elapsed >= _m_remaining) {
            elapsed -= _m_remaining;
            _m_remaining = _m_interval;
            cells = elapsed / _m_interval + 1;
            elapsed %= _m_interval;
        }
        _m_remaining -= elapsed;
        return _signed(cells);
    }

private:
    enum {
        _s_kMinInterval = 30,
        _s_kMaxInterval = 1200,
        _s_kIntervalScale = 1440000
    };

    i32 _signed(u32 cells) const { return _m_offset < 0 ? -static_cast<i32>(cells) : static_cast<i32>(cells); }

    i32 _m_offset = 0;
    u32 _m_interval = 0;
    // Milliseconds until the next cell.
    u32 _m_remaining = 0;
};

#endif
