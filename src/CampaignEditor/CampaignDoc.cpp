// The campaign document: the campaign being edited, and the commands that
// save it, refresh and export the scenarios' maps and export and import the
// campaign's texts. CampaignFile.cpp reads and writes the files.
#include "CampaignEditor/common.h"

#include <filesystem>

#include "Editor/FormattedStdString.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignDoc.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/CampaignFile.h"
#include "CampaignEditor/CampaignView.h"
#include "CampaignEditor/DialogUtil.h"
#include "CampaignEditor/NewCampaignDlg.h"
#include "Dialogs/Desktop.h"
#include "Editor/RecentFiles.h"
#include "Editor/TextCodePage.h"
#include "Platform/File.h"
#include "Platform/Folder.h"

using dialogs::FileQuestion;
using dialogs::pathOfText;
using dialogs::textOfPath;

namespace {
const char kMapsFolder[] = "Maps\\";
const char kNewTitle[] = "Untitled";

// The name of a file for a person to read.
string getShownName(const string& pathName)
{
    return dialogs::shownPath(platform::systemPathOf(pathName));
}

// The name of a file as the system has it, and for a person to read.
string getSystemName(const string& pathName)
{
    return pathName.substr(pathName.find_last_of("\\/") + 1);
}

string getFileName(const string& pathName)
{
    return textOfPath(getSystemName(pathName));
}

// The game path of a file by its name in the code page. Folders have such names
// in Unicode, or in the same bytes if a program of the original's kind made the
// file.
string getPathIn(const string& folder, const string& name)
{
    const string inUnicode = folder + pathOfText(name);
    return platform::fileExists(inUnicode.c_str()) ? inUnicode : folder + name;
}

// what() begins with the path as it was given.
void showFailure(const string& pathName, const TFileFailure& failure)
{
    showMessage(getShownName(pathName) + string(failure.what()).substr(pathName.size()));
}

}

// A new campaign is made for this campaign map unless the new campaign
// dialog chose another.
enum { kDefaultNewCampaignType = 1 };

TCampaignDoc::TCampaignDoc(TRecentFiles* pRecentFiles)
    : _m_pRecentFiles(pRecentFiles), _m_pView(NULL), _m_bModified(false), _m_folder(kMapsFolder), _m_bNewCampaign(false),
      _m_newOptions(eCampaignVersionShadowOfDeath, kDefaultNewCampaignType), _m_bCodePageKnown(false)
{
    onCommand(ID_FILE_SAVE, &TCampaignDoc::OnFileSave);
    onCommand(ID_FILE_SAVE_AS, &TCampaignDoc::OnFileSaveAs);
    onCommand(ID_FILE_REFRESH_SCENARIO_MAPS, &TCampaignDoc::OnRefreshScenarioMaps);
    onCommand(ID_FILE_EXPORT_SCENARIO_MAPS, &TCampaignDoc::OnExportScenarioMaps);
    onCommand(ID_FILE_EXPORT_TEXT, &TCampaignDoc::OnExportText);
    onCommand(ID_FILE_IMPORT_TEXT, &TCampaignDoc::OnImportText);
    OnNewDocument();
}

void TCampaignDoc::UpdateAllViews()
{
    if (_m_pView != NULL)
        _m_pView->OnUpdate();
}

void TCampaignDoc::SetPathName(const string& pathName)
{
    _m_pathName = pathName;
    _m_pRecentFiles->add(pathName);
}

string TCampaignDoc::GetTitle() const
{
    return _m_pathName.empty() ? string(kNewTitle) : getFileName(_m_pathName);
}

void TCampaignDoc::OnNewDocument()
{
    _m_pCampaign = make_unique<TCampaign>(_m_newOptions.m_type);
    _m_version = _m_newOptions.m_version;
    _m_newOptions = TNewCampaignOptions(eCampaignVersionShadowOfDeath, kDefaultNewCampaignType);
    _m_pathName = string();
    _m_bCodePageKnown = false;
    useSystemCodePage();
    SetModifiedFlag(false);
}

// The player's own files and the installed game share the folder Maps
// (Platform/File.h), and what is written goes to the player's own. So the
// folder of a file in either is Maps, where the maps of both are found.
void TCampaignDoc::setFolderOf(const string& pathName)
{
    const size_t nameStart = pathName.find_last_of("\\/") + 1;
    const auto isSame = [](const string& left, const string& right) {
        error_code error;
        return filesystem::equivalent(filesystem::u8path(left), filesystem::u8path(right), error);
    };
    const bool bInMaps = isSame(platform::systemPathOf(pathName.substr(0, nameStart)), platform::playersFolder(kMapsFolder))
                         || isSame(platform::systemPathOf(pathName),
                                   platform::systemPathOf(getPathIn(kMapsFolder, getFileName(pathName))));
    _m_folder = bInMaps ? kMapsFolder : pathName.substr(0, nameStart);
}

string TCampaignDoc::getFolderToSave() const
{
    return _m_folder == kMapsFolder ? platform::gamePathOf(platform::playersFolder(kMapsFolder)) + "/" : _m_folder;
}

optional<string> TCampaignDoc::promptFileName(FileQuestion::Purpose purpose, const dialogs::FileFilter& filter,
                                              const string& name) const
{
    FileQuestion question;
    question.purpose = purpose;
    question.title = purpose == FileQuestion::Purpose::Open ? "Open" : "Save As";
    question.filters = { filter, { "All Files (*.*)", "" } };
    question.folder = platform::systemPathOf(purpose == FileQuestion::Purpose::Open ? _m_folder : getFolderToSave());
    question.name = name;
    question.places = { { "My maps", platform::playersFolder(kMapsFolder, false) } };
    if (purpose == FileQuestion::Purpose::Open)
        question.places.push_back({ "Installed maps", platform::installedFolder(kMapsFolder) });
    const optional<string> pathName = dialogs::askForFile(question);
    if (!pathName)
        return nullopt;
    return platform::gamePathOf(*pathName);
}

optional<string> TCampaignDoc::promptCampaignFileName(FileQuestion::Purpose purpose, const string& name) const
{
    return promptFileName(purpose, { kCampaignFileFilterStr, "h3c" }, name);
}

// The text file a campaign is exported to or imported from is named after
// the document.
optional<string> TCampaignDoc::_promptTextFileName(FileQuestion::Purpose purpose) const
{
    const dialogs::FileFilter filter = dialogs::filterOf(kTextFileFilterStr);
    string name = _m_pathName.empty() ? kNewTitle : getSystemName(_m_pathName);
    const size_t dot = name.rfind('.');
    if (dot != string::npos && name.size() - dot <= 4)
        name.erase(dot);
    return promptFileName(purpose, filter, name + "." + filter.extension);
}

// Read a map file for a scenario. A map that cannot be a scenario is
// reported and gives no map. The first map with letters of a code page gives
// it to a campaign that had none, so that the campaign can hold their names.
auto_ptr<TCampaignScenarioMap> TCampaignDoc::loadScenarioMap(const string& pathName)
{
    try {
        auto_ptr<TCampaignScenarioMap> pMap = ::loadScenarioMap(pathName, _m_version);
        if (!_m_bCodePageKnown)
            _m_bCodePageKnown = useCodePageOf(pathName);
        pMap->m_fileName = getFileName(pathName);
        return pMap;
    } catch (const TCampaignScenarioMap::TCreateFailure& failure) {
        showMessage(getCreateFailureText(getFileName(pathName), failure));
    } catch (const TFileFailure& failure) {
        showFailure(pathName, failure);
    }
    return auto_ptr<TCampaignScenarioMap>();
}

void TCampaignDoc::exportScenarioMap(const TCampaignScenarioMap* pMap, const string& pathName)
{
    try {
        ::exportScenarioMap(pMap, pathName);
        dialogs::fileWritten(platform::systemPathOf(pathName));
    } catch (const TFileFailure& failure) {
        showFailure(pathName, failure);
    }
}

void TCampaignDoc::setVersion(i32 newVersion)
{
    _m_version = newVersion;
}

// The messages about a campaign that cannot be opened have the names of its
// maps, in its own code page.
bool TCampaignDoc::OnOpenDocument(const string& pathName)
{
    const i32 codePage = dialogs::Desktop::current().codePage();
    const bool bCodePageKnown = useCodePageOf(pathName);
    if (!bCodePageKnown)
        useSystemCodePage();
    if (!_load(pathName)) {
        dialogs::Desktop::current().setCodePage(codePage);
        return false;
    }
    _m_bCodePageKnown = bCodePageKnown;
    SetModifiedFlag(false);
    return true;
}

bool TCampaignDoc::_load(const string& pathName)
{
    try {
        const pair<TCampaign, i32> loaded = loadCampaignFile(pathName);
        _m_pCampaign = make_unique<TCampaign>(loaded.first);
        _m_version = loaded.second;
    } catch (const TCampaignDocLoadFailure& failure) {
#if !HOMM3_FIX_BUGS
        // Retail bug: The open campaign is lost by now.
        SetModifiedFlag(false);
#endif
        if (!failure.getMapFailureText().empty())
            showMessage(failure.getMapFailureText());
        showMessage(failure.what());
        return false;
    } catch (const TFileFailure& failure) {
        showFailure(pathName, failure);
        return false;
    }
    return true;
}

bool TCampaignDoc::OnSaveDocument(const string& pathName)
{
    try {
        saveCampaignFile(*_m_pCampaign, _m_version, pathName);
        dialogs::fileWritten(platform::systemPathOf(pathName));
    } catch (const TFileFailure& failure) {
        showFailure(pathName, failure);
        return false;
    }
    SetModifiedFlag(false);
    return true;
}

// A campaign whose file is read-only or gone gets a new one.
bool TCampaignDoc::_save()
{
    if (_m_pathName.empty() || !platform::fileIsWritable(_m_pathName.c_str()))
        return _saveAs();
    if (!OnSaveDocument(_m_pathName))
        return false;
    SetPathName(_m_pathName);
    return true;
}

bool TCampaignDoc::_saveAs()
{
    const optional<string> pathName = promptCampaignFileName(
        FileQuestion::Purpose::Save, _m_pathName.empty() ? string(kNewTitle) + ".h3c" : getSystemName(_m_pathName));
    if (!pathName)
        return false;
    setFolderOf(*pathName);
    if (!OnSaveDocument(*pathName))
        return false;
    SetPathName(*pathName);
    return true;
}

bool TCampaignDoc::SaveModified()
{
    bool bNewCampaign = _m_bNewCampaign;
    _m_bNewCampaign = false;
    if (IsModified()) {
        const i32 answer = showMessage("Save changes to " + GetTitle() + "?", dialogs::Buttons::YesNoCancel);
        if (answer == IDCANCEL || (answer == IDYES && !_save()))
            return false;
    }
    if (bNewCampaign) {
        TNewCampaignDlg dlg(eCampaignVersionShadowOfDeath, kDefaultNewCampaignType);
        if (dlg.run() != IDOK)
            return false;
        _m_newOptions = TNewCampaignOptions(dlg.getVersion(), dlg.getType());
    }
    return true;
}

void TCampaignDoc::OnFileSave()
{
    _save();
}

void TCampaignDoc::OnFileSaveAs()
{
    _saveAs();
}

// Read every scenario's map again from its file in the document's folder.
void TCampaignDoc::OnRefreshScenarioMaps()
{
    for (i32 scenario = 0; scenario < getNumRegions(_m_pCampaign->getMapTraits()); scenario++) {
        const TCampaignScenarioMap* pMap = _m_pCampaign->getScenario(scenario).getMap();
        if (pMap == NULL)
            continue;
        const string fileName = pMap->m_fileName;
        auto_ptr<TCampaignScenarioMap> pNewMap = loadScenarioMap(getPathIn(_m_folder, fileName));
        if (pNewMap.get() != NULL) {
            pNewMap->m_fileName = fileName;
            _m_pCampaign->setScenarioMap(scenario, pNewMap);
            SetModifiedFlag();
        }
    }
}

// Write every scenario's map file to the document's folder, asking before
// replacing a file.
void TCampaignDoc::OnExportScenarioMaps()
{
    for (i32 scenario = 0; scenario < getNumRegions(_m_pCampaign->getMapTraits()); scenario++) {
        const TCampaignScenarioMap* pMap = _m_pCampaign->getScenario(scenario).getMap();
        if (pMap == NULL)
            continue;
        const string pathName = getFolderToSave() + pathOfText(pMap->m_fileName);
        if (platform::fileExists(pathName.c_str())) {
            const TFormattedStdString prompt(kFileExistsFmtStr, getShownName(pathName).c_str());
            if (showMessage(prompt, dialogs::Buttons::YesNo) == IDNO)
                continue;
        }
        exportScenarioMap(pMap, pathName);
    }
}

void TCampaignDoc::OnExportText()
{
    const optional<string> pathName = _promptTextFileName(FileQuestion::Purpose::Save);
    if (!pathName)
        return;
    try {
        exportTextFile(*_m_pCampaign, _m_version, *pathName);
        dialogs::fileWritten(platform::systemPathOf(*pathName));
    } catch (const TFileFailure& failure) {
        showFailure(*pathName, failure);
    }
}

void TCampaignDoc::OnImportText()
{
    const optional<string> pathName = _promptTextFileName(FileQuestion::Purpose::Open);
    if (!pathName)
        return;
    try {
        importTextFile(_m_pCampaign.get(), _m_version, *pathName);
    } catch (const TCampaign::TImportTextFailure&) {
        showMessage(TFormattedStdString(kImportFailFmtStr, getShownName(*pathName).c_str()), dialogs::Buttons::OK,
                    dialogs::Sign::Error);
        return;
    } catch (const TFileFailure& failure) {
        showFailure(*pathName, failure);
        return;
    }
    SetModifiedFlag();
    showMessage(TFormattedStdString(kTextImportDoneFormatStr, getShownName(*pathName).c_str()));
}
