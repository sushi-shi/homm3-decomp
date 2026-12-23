// Temporary: the rectangle calls of the game, and the shell's.
#define NOMINMAX
#include <windows.h>

#include "../Host.h"

BOOL SetRect(LPRECT rect, int left, int top, int right, int bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
    return TRUE;
}

BOOL SetRectEmpty(LPRECT rect)
{
    return SetRect(rect, 0, 0, 0, 0);
}

BOOL CopyRect(LPRECT destination, const RECT* source)
{
    *destination = *source;
    return TRUE;
}

BOOL OffsetRect(LPRECT rect, int dx, int dy)
{
    rect->left += dx;
    rect->right += dx;
    rect->top += dy;
    rect->bottom += dy;
    return TRUE;
}

BOOL IsRectEmpty(const RECT* rect)
{
    return rect->right <= rect->left || rect->bottom <= rect->top;
}

// An empty intersection is the empty rectangle at the origin, as Windows
// leaves it.
BOOL IntersectRect(LPRECT destination, const RECT* first, const RECT* second)
{
    RECT result;
    result.left = first->left > second->left ? first->left : second->left;
    result.top = first->top > second->top ? first->top : second->top;
    result.right = first->right < second->right ? first->right : second->right;
    result.bottom = first->bottom < second->bottom ? first->bottom : second->bottom;
    if (IsRectEmpty(&result)) {
        SetRectEmpty(destination);
        return FALSE;
    }
    *destination = result;
    return TRUE;
}

BOOL UnionRect(LPRECT destination, const RECT* first, const RECT* second)
{
    if (IsRectEmpty(first)) {
        if (IsRectEmpty(second)) {
            SetRectEmpty(destination);
            return FALSE;
        }
        *destination = *second;
        return TRUE;
    }
    if (IsRectEmpty(second)) {
        *destination = *first;
        return TRUE;
    }
    destination->left = first->left < second->left ? first->left : second->left;
    destination->top = first->top < second->top ? first->top : second->top;
    destination->right = first->right > second->right ? first->right : second->right;
    destination->bottom = first->bottom > second->bottom ? first->bottom : second->bottom;
    return TRUE;
}

BOOL PtInRect(const RECT* rect, POINT point)
{
    return point.x >= rect->left && point.x < rect->right && point.y >= rect->top
        && point.y < rect->bottom;
}

BOOL EqualRect(const RECT* first, const RECT* second)
{
    return first->left == second->left && first->top == second->top
        && first->right == second->right && first->bottom == second->bottom;
}

HINSTANCE ShellExecuteA(HWND, LPCSTR, LPCSTR file, LPCSTR, LPCSTR, int)
{
    platform::host::report("ShellExecute", "%s", file ? file : "");
    return reinterpret_cast<HINSTANCE>(2);
}
