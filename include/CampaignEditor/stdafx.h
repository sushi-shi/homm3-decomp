// The campaign editor's precompiled header, AppWizard's MFC block for an
// MFC 4.2 application. StdAfx.cpp compiles it and every other source reads
// it first. What the sources share beyond MFC is in CampaignEditor/common.h.
//
// Evidence: The project directory is C:\Dev\Heroes 3 Exp 2\CampaignEditor\,
// linked with the static SP3 NAFXCW library. MFC's inline bodies come out
// where VC6 puts them only from a precompiled stream (CampaignPropsDlg's
// CButton, CComboBox, CEdit and CStatic deleting destructors,
// ScenarioPropsCrossoverPage's CCheckListBox, EditStartingBonusDlg's
// CSpinButtonCtrl, NewCampaignDlg's CListBox), while the standard library
// is not precompiled: std::logic_error's and out_of_range's constructors
// follow their callers in EditCrossoverScenarioOptionDlg, basic_string's
// template tail precedes the trailing initializer in CampaignPropsDlg, and
// NewCampaignDlg runs no <string> guard. See docs/reference/editor-link.md,
// "The campaign editor's precompiled header".
#ifndef HOMM3_CAMPAIGN_EDITOR_STDAFX_H
#define HOMM3_CAMPAIGN_EDITOR_STDAFX_H

#define VC_EXTRALEAN

#include <afxwin.h>
#include <afxext.h>
#include <afxdisp.h>
#include <afxdtctl.h>
#include <afxcmn.h>

#endif  /* HOMM3_CAMPAIGN_EDITOR_STDAFX_H */
