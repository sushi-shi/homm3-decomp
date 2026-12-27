// What the map document asks the user and tells them: the file names of the
// text form, the recovery of an autosaved map, the parameters of a new map,
// the random map generator's progress, and the failures. The document itself
// (MapDoc.cpp) has no window.
//
// Still MFC, and compiled again with the editor's dialogs.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "progress_bar.h"
#include "Editor/Clamp.h"
#include "Editor/FormattedString.h"
#include "Editor/MapDoc.h"
#include "Editor/MapDocDlgs.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapFile.h"
#include "Editor/NewMapDlg.h"
#include "Editor/resource.h"

namespace {
// Ask for a file name with the common file dialog, filtering by the file
// type the filter text names ("description\n.ext") and by all files. The
// name offered is the given one with the type's extension: an extension of
// up to three letters is replaced, otherwise the extension is appended.
//
//     filter text    "description\n.ext"
//     dialog filter  "description|*.ext|All Files (*.*)|*.*||"
//     "Map.h3m"   -> "Map.ext"
//     "My.Maps"   -> "My.Maps.ext"
bool promptForFileName(LPCTSTR pszName, BOOL bOpenFileDialog, DWORD flags, CString& fileName)
{
    CString filter;
    CString defExt;
    CString filterText(kTextFileFilterStr);
    i32 i = filterText.ReverseFind('\n');
    defExt = filterText.Right(filterText.GetLength() - i - 2);
    filter = filterText.Left(i);
    filter += "|*";
    filter += filterText.Right(filterText.GetLength() - i - 1);
    filter += "|";
    TFormattedString allFilter(AFX_IDS_ALLFILTER);
    filter += allFilter;
    filter += "|*.*||";
    CFileDialog dlg(bOpenFileDialog, defExt, NULL, flags, filter, NULL);
    CString name(pszName);
    i32 dot = name.ReverseFind('.');
    if (dot != -1 && name.GetLength() - dot <= 4)
        name.Delete(dot + 1, name.GetLength() - dot - 1);
    else
        name += '.';
    name += defExt;
    fileName = name;
    dlg.m_ofn.lpstrFile = fileName.GetBuffer(MAX_PATH);
    i32 response = dlg.DoModal();
    fileName.ReleaseBuffer();
    return response == IDOK;
}

// The modeless dialog that shows the random map generator's progress.
class TMapGenerationProgressDlg : public CDialog, public type_progress_bar {
public:
    enum { IDD = IDD_MAP_GENERATION_PROGRESS };

    TMapGenerationProgressDlg(CWnd* pParent);

    virtual void set_max_value(i32 totalSteps);
    virtual void increment(i32 amount);

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    afx_msg void OnDestroy();
    DECLARE_MESSAGE_MAP()

private:
    bool _m_bInitialized;
    CProgressCtrl _m_progressCtrl;
};

BEGIN_MESSAGE_MAP(TMapGenerationProgressDlg, CDialog)
    ON_WM_DESTROY()
END_MESSAGE_MAP()

// Create the dialog, centre it over its parent's client area (or the
// screen) and show it at once.
TMapGenerationProgressDlg::TMapGenerationProgressDlg(CWnd* pParent)
    : type_progress_bar(1),
      _m_bInitialized(false)
{
    if (!Create(IDD, pParent))
        throw TRuntimeError();
    SetWindowText(kMapGenerationProgressCaptionStr);
    CRect rect;
    if (pParent != NULL) {
        pParent->GetClientRect(&rect);
        pParent->ClientToScreen(&rect);
    } else {
        CSize screenSize(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
        rect = CRect(CPoint(0, 0), screenSize);
    }
    CSize size = rect.Size();
    CRect dlgRect;
    GetWindowRect(&dlgRect);
    CSize dlgSize = dlgRect.Size();
    dlgRect = CRect(CPoint(rect.left + (size.cx - dlgSize.cx) / 2, rect.top + (size.cy - dlgSize.cy) / 2), dlgSize);
    MoveWindow(&dlgRect);
    ShowWindow(SW_SHOW);
    UpdateWindow();
}

void TMapGenerationProgressDlg::set_max_value(i32 totalSteps)
{
    type_progress_bar::set_max_value(totalSteps);
    if (_m_bInitialized)
        _m_progressCtrl.SetRange32(0, totalSteps);
}

// Advance the bar, kept between 0 and the step count.
void TMapGenerationProgressDlg::increment(i32 amount)
{
    m_done = ::clamp<i32>(0, m_done + amount, m_steps);
    if (_m_bInitialized)
        _m_progressCtrl.SetPos(m_done);
}

void TMapGenerationProgressDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_GENERATION_PROGRESS, _m_progressCtrl);
}

BOOL TMapGenerationProgressDlg::OnInitDialog()
{
    GetDlgItem(IDC_GENERATING_MAP_STATIC)->SetWindowText(kGeneratingMapStr);
    CDialog::OnInitDialog();
    _m_progressCtrl.SetRange32(0, m_steps);
    _m_progressCtrl.SetPos(m_done);
    _m_bInitialized = true;
    return TRUE;
}

void TMapGenerationProgressDlg::OnDestroy()
{
    _m_bInitialized = false;
    CDialog::OnDestroy();
}
}  // namespace

// Before the first new map, offer the map an editor left in the autosave
// file.
void newMapDocument(TMapDoc* pDoc)
{
    if (pDoc->offerAutosave() && AfxMessageBox(kRecoverAutosavedMapStr, MB_YESNO | MB_ICONQUESTION) == IDYES) {
        try {
            pDoc->recoverAutosave();
            return;
        } catch (const TRuntimeError& e) {
            AfxMessageBox(e.what(), MB_ICONEXCLAMATION);
        }
    }
    CWaitCursor waitCursor;
    bool bMade;
    if (pDoc->isNewMapRandom()) {
        TMapGenerationProgressDlg dlg(AfxGetMainWnd());
        bMade = pDoc->OnNewDocument(&dlg);
    } else {
        bMade = pDoc->OnNewDocument(NULL);
    }
    if (!bMade)
        AfxMessageBox(kUnableToGenerateRandomMapStr);
}

// Ask for the next new map's version, size and levels (File New); false when
// the user cancels.
bool promptForNewMapParams(TMapDoc* pDoc)
{
    CWnd* pMainWnd = AfxGetMainWnd();
    TNewMapDlg dlg(pMainWnd, TMapDoc::s_kDefaultNewMapParams);
    if (dlg.DoModal() != IDOK)
        return false;
    pDoc->setNewMapParams(dlg.getParams());
    if (pMainWnd != NULL)
        pMainWnd->UpdateWindow();
    return true;
}

// Write the map's text form to a file the user chooses.
void exportMapText(TMapDoc* pDoc, const CString& title)
{
    CString pathName;
    if (!promptForFileName(title, FALSE,
                           OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST, pathName))
        return;
    try {
        pDoc->exportText(std::string(pathName));
    } catch (const TFileFailure& e) {
        AfxMessageBox(e.what(), MB_ICONEXCLAMATION);
    }
}

void importMapText(TMapDoc* pDoc, const CString& title)
{
    CString pathName;
    if (!promptForFileName(title, TRUE, OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST, pathName))
        return;
    CString message;
    try {
        pDoc->importText(std::string(pathName));
    } catch (const TGameMap::TImportTextFailure&) {
        message.Format(kUnableToImportTextFmtStr, (LPCTSTR)pathName);
        AfxMessageBox(message, MB_ICONSTOP);
        return;
    } catch (const TFileFailure& e) {
        AfxMessageBox(e.what(), MB_ICONEXCLAMATION);
        return;
    }
    message.Format(kTextImportedSuccessfullyFmtStr, (LPCTSTR)pathName);
    AfxMessageBox(message);
}
