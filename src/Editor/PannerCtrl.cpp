// The map window's middle-button panner: a small round picture shown under
// the pointer that scrolls its client while the pointer stays outside it.
#include "Editor/PannerCtrl.h"

#include "Editor/ProgramPictures.h"
#include "Editor/WindowsMetrics.h"
#include "Editor/resource.h"

// Start panning when the client can scroll at least one way. The mode picks
// the picture, which is centred on the click.
bool TPannerCtrl::start(dialogs::Point point, u32 time)
{
    const bool bHorz = _m_pClient->canPanHorizontally();
    const bool bVert = _m_pClient->canPanVertically();
    if (!bHorz && !bVert)
        return false;
    _m_mode = !bVert ? eHorizontal : !bHorz ? eVertical : eBoth;
    _m_bSticky = false;
    _m_lastTime = time;
    _m_clickTime = time;
    _m_corner = { point.x - s_kSize / 2, point.y - s_kSize / 2 };
    _m_point = point;
    _m_horz.stop();
    _m_vert.stop();
    _m_pClient->onPannerCursor(getProgramCursor(!bVert ? IDC_PAN_HORZ : !bHorz ? IDC_PAN_VERT : IDC_PAN_BOTH));
    return true;
}

// A white circle with a black outline, and the mode's picture over it:
//
//     distance from the middle of the 28 pixels
//     0 ....... 13        14
//     white      black    beyond
void TPannerCtrl::draw(T16bppBitmap* pDestBmp, const TPixelExtent& clip) const
{
    if (_m_mode == eNone)
        return;
    const TPixelExtent place(TPixelExtent::TPosition(_m_corner.x, _m_corner.y), TPixelExtent::TSize(s_kSize, s_kSize));
    const TPixelExtent drawn = clip & place;
    for (i32 y = drawn.top(); y < drawn.bottom(); ++y) {
        u16* pLine = pDestBmp->getLine(y);
        for (i32 x = drawn.left(); x < drawn.right(); ++x) {
            // In half pixels, from the middle between two of them.
            const i32 dx = 2 * (x - place.left()) + 1 - s_kSize;
            const i32 dy = 2 * (y - place.top()) + 1 - s_kSize;
            const i32 distance = dx * dx + dy * dy;
            if (distance <= (s_kSize - 2) * (s_kSize - 2))
                pLine[x] = 0x7fff;
            else if (distance <= s_kSize * s_kSize)
                pLine[x] = 0;
        }
    }
    drawTransparentBitmap(pDestBmp, clip,
                          getProgramBitmap(_m_mode == eHorizontal ? IDB_PANNER_HORZ
                                           : _m_mode == eVertical ? IDB_PANNER_VERT
                                                                  : IDB_PANNER_BOTH),
                          _m_corner.x, _m_corner.y);
}

// Turn the pointer's place into the distances to scroll by and the cursor
// that shows the direction. Each axis's distance is the pointer's beyond the
// panner's edge, and 0 within it:
//
//               x < 0       0 <= x < 28     x >= 28
//     y < 0      NW              N             NE
//                    +--------------------+
//     inside     W   |      panner        |    E
//                    +--------------------+
//     y >= 28    SW              S             SE
//
// A one-way pan reads only its own axis.
void TPannerCtrl::_track(dialogs::Point point, u32 time)
{
    if (point == _m_point)
        return;
    _m_point = point;
    const i32 x = _m_mode == eVertical ? 0 : point.x - _m_corner.x;
    const i32 y = _m_mode == eHorizontal ? 0 : point.y - _m_corner.y;
    const i32 still = _m_mode == eHorizontal ? IDC_PAN_HORZ : _m_mode == eVertical ? IDC_PAN_VERT : IDC_PAN_BOTH;
    const i32 cursors[3][3] = {
        { IDC_PAN_NORTHWEST, IDC_PAN_NORTH, IDC_PAN_NORTHEAST },
        { IDC_PAN_WEST, still, IDC_PAN_EAST },
        { IDC_PAN_SOUTHWEST, IDC_PAN_SOUTH, IDC_PAN_SOUTHEAST },
    };
    _m_pClient->onPannerCursor(getProgramCursor(cursors[_way(y) + 1][_way(x) + 1]));
    const u32 sinceTick = time - _m_lastTime;
    const i32 dx = _m_horz.setOffset(_distance(x), sinceTick);
    const i32 dy = _m_vert.setOffset(_distance(y), sinceTick);
    _m_pClient->pan(dx, dy);
}

void TPannerCtrl::OnMouseMove(dialogs::Point point, u32 time)
{
    _track(point, time);
}

// A release within the double-click time of the press, inside the
// double-click box around the panner's middle, leaves the pan sticky: it
// goes on without the button until another button, a key or the wheel is
// used. Any other release ends the pan.
void TPannerCtrl::OnMButtonUp(u32 time)
{
    if (!_m_bSticky && time - _m_clickTime <= kDoubleClickTime) {
        const i32 left = _m_corner.x + s_kSize / 2 - kDoubleClickSize / 2;
        const i32 top = _m_corner.y + s_kSize / 2 - kDoubleClickSize / 2;
        if (_m_point.x >= left && _m_point.x < left + kDoubleClickSize && _m_point.y >= top
            && _m_point.y < top + kDoubleClickSize) {
            _m_bSticky = true;
            return;
        }
    }
    _m_pClient->onPanEnd();
}

void TPannerCtrl::OnOtherInput()
{
    if (_m_bSticky)
        _m_pClient->onPanEnd();
}

// On each tick scroll each moving axis by the cells that fell due.
void TPannerCtrl::OnTimer(u32 time)
{
    const u32 elapsed = time - _m_lastTime;
    if (elapsed < TScrollRate::s_kPeriod)
        return;
    _m_lastTime = time;
    const i32 dx = _m_horz.advance(elapsed);
    const i32 dy = _m_vert.advance(elapsed);
    _m_pClient->pan(dx, dy);
}
