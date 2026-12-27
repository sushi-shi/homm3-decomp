// The campaign document: the campaign being edited, and the commands that
// refresh and export the scenarios' maps and export and import the
// campaign's texts. CampaignFile.cpp reads and writes the files.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include "Editor/FormattedString.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignFile.h"
#include "CampaignEditor/CampaignDoc.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/NewCampaignDlg.h"

namespace {
// A CString's buffer for a callee to fill, released when it goes out of scope.
class TStringBuffer {
public:
    TStringBuffer(CString& string, i32 minBufLength)
        : m_pString(&string), m_pBuffer(string.GetBuffer(minBufLength)) {}

    ~TStringBuffer() { m_pString->ReleaseBuffer(); }

    operator LPTSTR() const { return m_pBuffer; }

private:
    CString* m_pString;
    LPTSTR m_pBuffer;
};

// Asks for the text file a campaign is exported to or imported from, named
// after the document. kTextFileFilterStr is the filter's description, a line
// break and the extension (".txt").
bool promptTextFileName(LPCTSTR title, BOOL bOpenFileDialog, DWORD flags, CString& fileName)
{
    CString filter;
    CString defaultExt;
    CString filterText(kTextFileFilterStr);
    i32 separator = filterText.ReverseFind('\n');
    defaultExt = filterText.Right(filterText.GetLength() - separator - 2);
    filter = filterText.Left(separator);
    filter += "|*";
    filter += filterText.Right(filterText.GetLength() - separator - 1);
    filter += "|";
    TFormattedString allFilter(AFX_IDS_ALLFILTER);
    filter += allFilter;
    filter += "|*.*||";
    CFileDialog dlg(bOpenFileDialog, defaultExt, NULL, flags, filter, NULL);
    CString name(title);
    i32 dot = name.ReverseFind('.');
    if (dot != -1 && name.GetLength() - dot <= 4)
        name.Delete(dot + 1, name.GetLength() - dot - 1);
    else
        name += '.';
    name += defaultExt;
    fileName = name;
    TStringBuffer buffer(fileName, _MAX_PATH);
    dlg.m_ofn.lpstrFile = buffer;
    return dlg.DoModal() == IDOK;
}
}

// A new campaign is made for this campaign map unless the new campaign
// dialog chose another.
enum { kDefaultNewCampaignType = 1 };

IMPLEMENT_DYNCREATE(TCampaignDoc, CDocument)

BEGIN_MESSAGE_MAP(TCampaignDoc, CDocument)
    ON_COMMAND(ID_FILE_REFRESH_SCENARIO_MAPS, OnRefreshScenarioMaps)
    ON_COMMAND(ID_FILE_EXPORT_SCENARIO_MAPS, OnExportScenarioMaps)
    ON_COMMAND(ID_FILE_EXPORT_TEXT, OnExportText)
    ON_COMMAND(ID_FILE_IMPORT_TEXT, OnImportText)
END_MESSAGE_MAP()

TCampaignDoc::TCampaignDoc()
    : _m_bNewCampaign(false), _m_newOptions(eCampaignVersionShadowOfDeath, kDefaultNewCampaignType)
{
}

TCampaignDoc::~TCampaignDoc()
{
}

BOOL TCampaignDoc::OnNewDocument()
{
    if (!CDocument::OnNewDocument())
        return FALSE;
    _m_pCampaign = auto_ptr<TCampaign>(new TCampaign(_m_newOptions.m_type));
    if (_m_pCampaign.get() == NULL)
        throw TAllocationFailure();
    _m_version = _m_newOptions.m_version;
    _m_newOptions = TNewCampaignOptions(eCampaignVersionShadowOfDeath, kDefaultNewCampaignType);
    return TRUE;
}

// Read a map file for a scenario. A map that cannot be a scenario is
// reported and gives no map.
auto_ptr<TCampaignScenarioMap> TCampaignDoc::loadScenarioMap(const CString& pathName)
{
    CWaitCursor hourglass;
    try {
        return ::loadScenarioMap(string(pathName), _m_version);
    } catch (const TCampaignScenarioMap::TCreateFailure& failure) {
        i32 separator = pathName.ReverseFind('\\');
        CString fileName = pathName.Right(pathName.GetLength() - separator - 1);
        AfxMessageBox(getCreateFailureText(string(fileName), failure).c_str());
    } catch (const TFileFailure& failure) {
        AfxMessageBox(failure.what());
    }
    return auto_ptr<TCampaignScenarioMap>();
}

void TCampaignDoc::exportScenarioMap(const TCampaignScenarioMap* pMap, const CString& pathName)
{
    CWaitCursor hourglass;
    try {
        ::exportScenarioMap(pMap, string(pathName));
    } catch (const TFileFailure& failure) {
        AfxMessageBox(failure.what());
    }
}

void TCampaignDoc::setVersion(i32 newVersion)
{
    _m_version = newVersion;
}

void TCampaignDoc::DeleteContents()
{
    _m_pCampaign = auto_ptr<TCampaign>();
    CDocument::DeleteContents();
}

BOOL TCampaignDoc::OnOpenDocument(LPCTSTR lpszPathName)
{
    CWaitCursor hourglass;
    DeleteContents();
    try {
        pair<TCampaign, i32> loaded = loadCampaignFile(lpszPathName);
        _m_pCampaign = auto_ptr<TCampaign>(new TCampaign(loaded.first));
        _m_version = loaded.second;
    } catch (const TCampaignDocLoadFailure& failure) {
        if (!failure.getMapFailureText().empty())
            AfxMessageBox(failure.getMapFailureText().c_str());
        AfxMessageBox(failure.what(), MB_ICONEXCLAMATION);
        return FALSE;
    } catch (const TFileFailure& failure) {
        AfxMessageBox(failure.what());
        return FALSE;
    }
    SetModifiedFlag(FALSE);
    return TRUE;
}

BOOL TCampaignDoc::OnSaveDocument(LPCTSTR lpszPathName)
{
    CWaitCursor hourglass;
    try {
        saveCampaignFile(*_m_pCampaign, _m_version, lpszPathName);
    } catch (const TFileFailure& failure) {
        AfxMessageBox(failure.what());
        return FALSE;
    }
    SetModifiedFlag(FALSE);
    return TRUE;
}

// Read every scenario's map again from its file in the current directory.
void TCampaignDoc::OnRefreshScenarioMaps()
{
    CWaitCursor hourglass;
    CString directory;
    GetCurrentDirectory(MAX_PATH + 1, directory.GetBuffer(MAX_PATH));
    directory.ReleaseBuffer();
    i32 last = directory.GetLength() - 1;
    if (directory[last] != '\\')
        directory += '\\';
    for (u32 scenario = 0; scenario < getNumRegions(_m_pCampaign->getMapTraits()); scenario++) {
        const TCampaignScenarioMap* pMap = _m_pCampaign->getScenario(scenario).getMap();
        if (pMap == NULL)
            continue;
        auto_ptr<TCampaignScenarioMap> pNewMap = loadScenarioMap(directory + pMap->m_fileName.c_str());
        if (pNewMap.get() != NULL) {
            _m_pCampaign->setScenarioMap(scenario, pNewMap);
            SetModifiedFlag();
        }
    }
}

// Write every scenario's map file to the current directory, asking before
// replacing a file.
void TCampaignDoc::OnExportScenarioMaps()
{
    CWaitCursor hourglass;
    CString directory;
    GetCurrentDirectory(MAX_PATH + 1, directory.GetBuffer(MAX_PATH));
    directory.ReleaseBuffer();
    i32 last = directory.GetLength() - 1;
    if (directory[last] != '\\')
        directory += '\\';
    for (u32 scenario = 0; scenario < getNumRegions(_m_pCampaign->getMapTraits()); scenario++) {
        const TCampaignScenarioMap* pMap = _m_pCampaign->getScenario(scenario).getMap();
        if (pMap == NULL)
            continue;
        CString pathName = directory + pMap->m_fileName.c_str();
        WIN32_FIND_DATA findData;
        HANDLE hFind = FindFirstFile(pathName, &findData);
        if (hFind != INVALID_HANDLE_VALUE) {
            FindClose(hFind);
            if (!(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                CString prompt;
                prompt.Format(kFileExistsFmtStr, (LPCTSTR)pathName);
                if (AfxMessageBox(prompt, MB_YESNO | MB_ICONEXCLAMATION) == IDNO)
                    continue;
            }
        }
        exportScenarioMap(pMap, pathName);
    }
}

BOOL TCampaignDoc::SaveModified()
{
    bool bNewCampaign = _m_bNewCampaign;
    _m_bNewCampaign = false;
    if (!CDocument::SaveModified())
        return FALSE;
    if (bNewCampaign) {
        TNewCampaignDlg dlg(AfxGetMainWnd(), eCampaignVersionShadowOfDeath, kDefaultNewCampaignType);
        if (dlg.DoModal() != IDOK)
            return FALSE;
        _m_newOptions = TNewCampaignOptions(dlg.getVersion(), dlg.getType());
    }
    return TRUE;
}

void TCampaignDoc::OnExportText()
{
    CString pathName;
    if (promptTextFileName(m_strTitle, FALSE,
                            OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST, pathName)) {
        try {
            exportTextFile(*_m_pCampaign, _m_version, string(pathName));
        } catch (const TFileFailure& failure) {
            AfxMessageBox(failure.what());
        }
    }
}

void TCampaignDoc::OnImportText()
{
    CString pathName;
    if (promptTextFileName(m_strTitle, TRUE, OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST, pathName)) {
        try {
            importTextFile(_m_pCampaign.get(), _m_version, string(pathName));
        } catch (const TCampaign::TImportTextFailure&) {
            CString prompt;
            prompt.Format(kImportFailFmtStr, (LPCTSTR)pathName);
            AfxMessageBox(prompt, MB_ICONSTOP);
            return;
        } catch (const TFileFailure& failure) {
            AfxMessageBox(failure.what());
            return;
        }
        SetModifiedFlag();
        CString prompt;
        prompt.Format(kTextImportDoneFormatStr, (LPCTSTR)pathName);
        AfxMessageBox(prompt);
    }
}
