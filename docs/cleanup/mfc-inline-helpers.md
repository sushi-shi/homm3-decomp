# MFC inline bodies written by hand

The editors are MFC 4.2 applications. MFC's inline members (`AFXWIN1.INL`,
`AFXWIN2.INL`, `AFX.INL` and the other `AFX*.INL` files) expand at their
callers, so retail shows their bodies (`::EnableWindow(m_hWnd, ...)`,
`::SendMessage(m_hWnd, BM_GETCHECK, 0, 0)`, `rect.right - rect.left`)
rather than calls. A reconstruction that writes the body out is debt: the
original called the member (`CWnd::EnableWindow`, `CButton::GetCheck`,
`CRect::Width`).

## Inventory

`homm3.cleanliness.mfc_inline` reads every `_AFX*_INLINE` definition of the
staged MFC 4.2 headers (`build/mfc-sp3/include` over the toolchain's
`mfc/INCLUDE`) and classifies the bodies it can recognize when pasted:

| Kind | Body | Members (2026-12-04) |
| --- | --- | ---: |
| message | `::SendMessage(m_hWnd, MSG, ...)`, a control's message wrapper (`CButton::GetCheck`, `CComboBox::GetCurSel`, ...) | 549 |
| api | one Win32 call on the object's handle (`m_hWnd`, `m_hDC`, `m_hAttribDC`, `m_hObject`, `m_hMenu`) or on the object itself (`::PtInRect(this, ...)`) | 304 |
| data | `CString`'s `GetData()->n...` accessors | 3 |
| field | `return right - left;` over the object's own fields (`CRect::Width`, `Height`) | 2 |

The `mfc` row of `homm3 debt` counts editor sites whose text matches one of
those bodies: a message constant passed to `SendMessage`, a wrapped API
called with a `m_h...` handle (or `&object` for the struct wrappers), the
field difference over one object, or `GetData()->n...`. A raw `HWND` that
never was a `CWnd` keeps its Win32 call. Owner: lane D.

## Dispositions (2026-12-04)

The editors already called the members almost everywhere; three sites
matched.

| Site | Before | After | Build |
| --- | --- | --- | --- |
| `MemoryDC.cpp` `getTransparentColor` (h3maped 0x486fb4) | `::GetPixel(dc.m_hDC, 0, 0)` | `dc.GetPixel(0, 0)` | `MemoryDC` 16/16 exact |
| `MemoryDC.cpp` `isPixelColor` (h3maped 0x487543) | `::GetPixel(dc.m_hDC, x, y)` | `dc.GetPixel(x, y)` | as above |
| `MainFrame.cpp` `TMainFrame::OnCreate` (h3maped 0x45a962) | `CMenu::FromHandle(::GetMenu(m_hWnd))` | `GetMenu()` | `MainFrame` object identical (lane RF) |

`GetMenu()` in `OnCreate` compiles to the function's current bytes. It
was first left open because the function's current score sat below its
banked MAX; a MAX that falls to an unchanged CUR is no reason to keep a
hand expansion (lane RF, 2026-12-04).
