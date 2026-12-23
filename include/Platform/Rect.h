#ifndef HOMM3_PLATFORM_RECT_H
#define HOMM3_PLATFORM_RECT_H

#include "fixed_ints.h"

// Windows' rectangle and point, which the game's own records and
// interfaces use. A rectangle ends before its right column and bottom row.
//
//     (left,top) +-------+
//                |       |
//                +-------+ (right,bottom)
//
// On Windows each function is the original user32 call, inline here;
// elsewhere they compute the same.
#ifdef _WIN32
#include <windows.h>
#else
struct tagRECT {
    i32 left;
    i32 top;
    i32 right;
    i32 bottom;
};
typedef tagRECT RECT;

struct tagPOINT {
    i32 x;
    i32 y;
};
typedef tagPOINT POINT;
#endif

namespace platform {

#ifdef _WIN32

inline bool isRectEmpty(const RECT* rect) { return IsRectEmpty(rect) != 0; }
inline void offsetRect(RECT* rect, i32 dx, i32 dy) { OffsetRect(rect, dx, dy); }

// Both leave an empty rectangle at 0,0 when there is nothing in common or
// nothing at all.
inline void intersectRect(RECT* result, const RECT* first, const RECT* second)
{
    IntersectRect(result, first, second);
}

inline void unionRect(RECT* result, const RECT* first, const RECT* second)
{
    UnionRect(result, first, second);
}

#else

inline bool isRectEmpty(const RECT* rect)
{
    return rect->right <= rect->left || rect->bottom <= rect->top;
}

inline void offsetRect(RECT* rect, i32 dx, i32 dy)
{
    rect->left += dx;
    rect->right += dx;
    rect->top += dy;
    rect->bottom += dy;
}

inline void intersectRect(RECT* result, const RECT* first, const RECT* second)
{
    RECT common;
    common.left = first->left > second->left ? first->left : second->left;
    common.top = first->top > second->top ? first->top : second->top;
    common.right = first->right < second->right ? first->right : second->right;
    common.bottom = first->bottom < second->bottom ? first->bottom : second->bottom;
    if (isRectEmpty(&common))
        common.left = common.top = common.right = common.bottom = 0;
    *result = common;
}

// An empty rectangle adds nothing.
inline void unionRect(RECT* result, const RECT* first, const RECT* second)
{
    RECT whole = *first;
    if (isRectEmpty(first)) {
        whole = *second;
        if (isRectEmpty(second))
            whole.left = whole.top = whole.right = whole.bottom = 0;
    } else if (!isRectEmpty(second)) {
        if (second->left < whole.left)
            whole.left = second->left;
        if (second->top < whole.top)
            whole.top = second->top;
        if (second->right > whole.right)
            whole.right = second->right;
        if (second->bottom > whole.bottom)
            whole.bottom = second->bottom;
    }
    *result = whole;
}

#endif

}

#endif
