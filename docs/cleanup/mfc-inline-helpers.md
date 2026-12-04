# MFC inline bodies written by hand

The editors are MFC 4.2 applications. MFC's inline members (`AFXWIN1.INL`,
`AFXWIN2.INL`, `AFX.INL` and the other `AFX*.INL` files) expand at their
callers, so retail shows their bodies (`::EnableWindow(m_hWnd, ...)`,
`::SendMessage(m_hWnd, BM_GETCHECK, 0, 0)`, `rect.right - rect.left`)
rather than calls. A reconstruction that writes the body out is debt: the
original called the member (`CWnd::EnableWindow`, `CButton::GetCheck`,
`CRect::Width`).

The census inventories the inline members of the staged MFC headers and
looks for their bodies in the editors' sources. Until that inventory exists
the `mfc` row of `homm3 debt` shows as not measured. Owner: lane D.
