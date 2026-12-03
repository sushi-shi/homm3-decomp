// stdafx.h - the campaign editor's precompiled header (C:\Dev\Heroes 3 Exp
// 2\CampaignEditor\). An MFC 4.2 AppWizard application linked with the static
// SP3 NAFXCW library: StdAfx.cpp compiles this header with /Yc and every other
// campaign editor source reads it first with /Yu, so it holds exactly
// AppWizard's MFC block.
//
// Retail evidence (docs/reference/editor-link.md, "The campaign editor's
// precompiled header"): MFC's inline bodies come out of retail's objects where
// VC6 puts them only from a precompiled stream (CampaignPropsDlg's CButton,
// CComboBox, CEdit and CStatic deleting destructors, ScenarioPropsCrossoverPage's
// CCheckListBox, EditStartingBonusDlg's CSpinButtonCtrl, NewCampaignDlg's
// CListBox), while the standard library is NOT precompiled: std::logic_error's
// and out_of_range's constructors follow their callers in
// EditCrossoverScenarioOptionDlg, basic_string's template tail precedes the
// trailing initializer in CampaignPropsDlg, and NewCampaignDlg, which reads
// this header, runs no <string> guard. What the sources share beyond MFC is in
// campaign_editor/common.h.
#ifndef HOMM3_CAMPAIGN_EDITOR_STDAFX_H
#define HOMM3_CAMPAIGN_EDITOR_STDAFX_H

#define VC_EXTRALEAN

#include <afxwin.h>
#include <afxext.h>
#include <afxdisp.h>
#include <afxdtctl.h>
#include <afxcmn.h>

#endif  /* HOMM3_CAMPAIGN_EDITOR_STDAFX_H */
