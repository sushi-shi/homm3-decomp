// stdafx.h - the map editor's precompiled header (C:\Dev\Heroes 3 Exp
// 2\Editor\). An MFC 4.2 AppWizard application: the static SP3 NAFXCW library
// supplies CWinApp, the frame, document and view classes, the property sheets
// and the OLE control container that InitInstance enables. StdAfx.cpp compiles
// this header with /Yc and the project's sources read it first with /Yu, so it
// holds exactly AppWizard's MFC block. Loki's port replaced these headers with
// a GTK+ shim under the same name.
//
// Retail evidence (docs/reference/editor-link.md, "The map editor's
// precompiled header"): MFC's inline bodies come out of retail's objects where
// VC6 puts them only from a precompiled stream (the CSliderCtrl, CTreeCtrl,
// CStatic, CComboBox, CEdit, CSpinButtonCtrl, CTabCtrl and CButton deleting
// destructors of the dialogs, MemoryDC's CDC::BitBlt and SelectObject), while the standard library is NOT precompiled: with
// <string> or <vector> in the header std::runtime_error's destructor loses
// its exception frame, and retail's (0x401f42) keeps it. What the sources
// share beyond MFC is in editor/common.h.
#ifndef HOMM3_EDITOR_STDAFX_H
#define HOMM3_EDITOR_STDAFX_H

#define VC_EXTRALEAN

#include <afxwin.h>
#include <afxext.h>
#include <afxdisp.h>
#include <afxdtctl.h>
#include <afxcmn.h>

#endif  /* HOMM3_EDITOR_STDAFX_H */
