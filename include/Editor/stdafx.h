// The map editor's precompiled header, AppWizard's MFC block for an MFC 4.2
// application: CWinApp, the frame, document and view classes, the property
// sheets and the OLE control container that InitInstance enables.
// StdAfx.cpp compiles it and every other source reads it first. What the
// sources share beyond MFC is in Editor/common.h.
//
// Evidence: The project directory is C:\Dev\Heroes 3 Exp 2\Editor\,
// linked with the static SP3 NAFXCW library. Loki's port replaced these
// headers with a GTK+ shim under the same name. MFC's inline bodies come
// out where VC6 puts them only from a precompiled stream (the CSliderCtrl,
// CTreeCtrl, CStatic, CComboBox, CEdit, CSpinButtonCtrl, CTabCtrl and
// CButton deleting destructors of the dialogs, MemoryDC's CDC::BitBlt and
// SelectObject), while the standard library is not precompiled: with
// <string> or <vector> in the header std::runtime_error's destructor loses
// its exception frame, which 0x401f42 keeps. See
// docs/reference/editor-link.md, "The map editor's precompiled header".
#ifndef HOMM3_EDITOR_STDAFX_H
#define HOMM3_EDITOR_STDAFX_H

#define VC_EXTRALEAN

#include <afxwin.h>
#include <afxext.h>
#include <afxdisp.h>
#include <afxdtctl.h>
#include <afxcmn.h>

#endif  /* HOMM3_EDITOR_STDAFX_H */
