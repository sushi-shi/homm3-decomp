// The campaign document: the campaign being edited, and the commands that
// save it, refresh and export the scenarios' maps and export and import the
// campaign's texts. CampaignFile.cpp reads and writes the files.
#include "CampaignEditor/common.h"

#include <filesystem>

#include "messages.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignDoc.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/CampaignFile.h"
#include "CampaignEditor/CampaignView.h"
#include "CampaignEditor/DialogUtil.h"
#include "CampaignEditor/NewCampaignDlg.h"
#include "Dialogs/Desktop.h"
#include "Editor/RecentFiles.h"
#include "Platform/File.h"
#include "Platform/Folder.h"

using dialogs::FileQuestion;

namespace {
const char kMapsFolder[] = "Maps\\";
const char kNewTitle[] = "Untitled";

// The name of a file for a person to read.
utf8::Text getShownName(const utf8::Text& pathName)
{
    return dialogs::shownPath(platform::systemPathOf(pathName));
}

utf8::Text getFileName(const utf8::Text& pathName)
{
    return pathName.substr(pathName.findLastOf("\\/") + 1);
}

// what() begins with the path as it was given.
void showFailure(const utf8::Text& pathName, const TFileFailure& failure)
{
    showMessage(getShownName(pathName) + utf8::Text::fromBytes(failure.what()).substr(pathName.size()));
}

}

// A new campaign is made for this campaign map unless the new campaign
// dialog chose another.
enum { kDefaultNewCampaignType = 1 };

TCampaignDoc::TCampaignDoc(TRecentFiles* pRecentFiles)
    : _m_pRecentFiles(pRecentFiles), _m_pView(NULL), _m_bModified(false), _m_folder(kMapsFolder), _m_bNewCampaign(false),
      _m_newOptions(eCampaignVersionShadowOfDeath, kDefaultNewCampaignType)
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

void TCampaignDoc::SetPathName(const utf8::Text& pathName)
{
    _m_pathName = pathName;
    _m_pRecentFiles->add(pathName);
}

utf8::Text TCampaignDoc::GetTitle() const
{
    return _m_pathName.empty() ? utf8::Text(kNewTitle) : getFileName(_m_pathName);
}

void TCampaignDoc::OnNewDocument()
{
    _m_pCampaign = make_unique<TCampaign>(_m_newOptions.m_type);
    _m_version = _m_newOptions.m_version;
    _m_newOptions = TNewCampaignOptions(eCampaignVersionShadowOfDeath, kDefaultNewCampaignType);
    _m_pathName = utf8::Text();
    SetModifiedFlag(false);
}

// The player's own files and the installed game share the folder Maps
// (Platform/File.h), and what is written goes to the player's own. So the
// folder of a file in either is Maps, where the maps of both are found.
void TCampaignDoc::setFolderOf(const utf8::Text& pathName)
{
    const size_t nameStart = pathName.findLastOf("\\/") + 1;
    const auto isSame = [](const utf8::Text& left, const utf8::Text& right) {
        error_code error;
        return filesystem::equivalent(filesystem::u8path(left.bytes()), filesystem::u8path(right.bytes()), error);
    };
    const bool bInMaps = isSame(platform::systemPathOf(pathName.substr(0, nameStart)), platform::playersFolder(kMapsFolder))
                         || isSame(platform::systemPathOf(pathName),
                                   platform::systemPathOf(kMapsFolder + getFileName(pathName)));
    _m_folder = bInMaps ? kMapsFolder : pathName.substr(0, nameStart);
}

utf8::Text TCampaignDoc::getFolderToSave() const
{
    return _m_folder == kMapsFolder ? platform::gamePathOf(platform::playersFolder(kMapsFolder)) + "/" : _m_folder;
}

optional<utf8::Text> TCampaignDoc::promptFileName(FileQuestion::Purpose purpose, const dialogs::FileFilter& filter,
                                              const utf8::Text& name) const
{
    FileQuestion question;
    question.purpose = purpose;
    question.title = purpose == FileQuestion::Purpose::Open ? utf8::View("Open") : utf8::View("Save As");
    question.filters = { filter, { "All Files (*.*)", "" } };
    question.folder = platform::systemPathOf(purpose == FileQuestion::Purpose::Open ? _m_folder : getFolderToSave());
    question.name = name;
    question.places = { { "My maps", platform::playersFolder(kMapsFolder, false) } };
    if (purpose == FileQuestion::Purpose::Open)
        question.places.push_back({ "Installed maps", platform::installedFolder(kMapsFolder) });
    const optional<utf8::Text> pathName = dialogs::askForFile(question);
    if (!pathName)
        return nullopt;
    return platform::gamePathOf(*pathName);
}

optional<utf8::Text> TCampaignDoc::promptCampaignFileName(FileQuestion::Purpose purpose, const utf8::Text& name) const
{
    return promptFileName(purpose, { kCampaignFileFilterStr, "h3c" }, name);
}

// The text file a campaign is exported to or imported from is named after
// the document.
optional<utf8::Text> TCampaignDoc::_promptTextFileName(FileQuestion::Purpose purpose) const
{
    const dialogs::FileFilter filter = dialogs::filterOf(kTextFileFilterStr);
    utf8::Text name = _m_pathName.empty() ? kNewTitle : getFileName(_m_pathName);
    const size_t dot = name.rfind('.');
    if (dot != utf8::Text::npos && name.size() - dot <= 4)
        name = name.substr(0, dot);
    return promptFileName(purpose, filter, name + "." + filter.extension);
}

// Read a map file for a scenario. A map that cannot be a scenario is
// reported and gives no map.
auto_ptr<TCampaignScenarioMap> TCampaignDoc::loadScenarioMap(const utf8::Text& pathName)
{
    try {
        auto_ptr<TCampaignScenarioMap> pMap = ::loadScenarioMap(pathName, _m_version);
        pMap->m_fileName = getFileName(pathName);
        return pMap;
    } catch (const TCampaignScenarioMap::TCreateFailure& failure) {
        showMessage(getCreateFailureText(getFileName(pathName), failure));
    } catch (const TFileFailure& failure) {
        showFailure(pathName, failure);
    }
    return auto_ptr<TCampaignScenarioMap>();
}

void TCampaignDoc::exportScenarioMap(const TCampaignScenarioMap* pMap, const utf8::Text& pathName)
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

bool TCampaignDoc::OnOpenDocument(const utf8::Text& pathName)
{
    if (!_load(pathName))
        return false;
    SetModifiedFlag(false);
    return true;
}

bool TCampaignDoc::_load(const utf8::Text& pathName)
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
        showMessage(utf8::View::parse(failure.what()));
        return false;
    } catch (const TFileFailure& failure) {
        showFailure(pathName, failure);
        return false;
    }
    return true;
}

bool TCampaignDoc::OnSaveDocument(const utf8::Text& pathName)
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
    const optional<utf8::Text> pathName = promptCampaignFileName(
        FileQuestion::Purpose::Save, _m_pathName.empty() ? utf8::Text(kNewTitle) + ".h3c" : getFileName(_m_pathName));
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
        const utf8::Text fileName = pMap->m_fileName;
        auto_ptr<TCampaignScenarioMap> pNewMap = loadScenarioMap(_m_folder + fileName);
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
        const utf8::Text pathName = getFolderToSave() + pMap->m_fileName;
        if (platform::fileExists(pathName.c_str())) {
            const auto prompt = language::FormatText(kFileExistsFmtStr, getShownName(pathName));
            if (showMessage(prompt, dialogs::Buttons::YesNo) == IDNO)
                continue;
        }
        exportScenarioMap(pMap, pathName);
    }
}

void TCampaignDoc::OnExportText()
{
    const optional<utf8::Text> pathName = _promptTextFileName(FileQuestion::Purpose::Save);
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
    const optional<utf8::Text> pathName = _promptTextFileName(FileQuestion::Purpose::Open);
    if (!pathName)
        return;
    try {
        importTextFile(_m_pCampaign.get(), _m_version, *pathName);
    } catch (const TCampaign::TImportTextFailure&) {
        showMessage(language::FormatText(kImportFailFmtStr, getShownName(*pathName)), dialogs::Buttons::OK,
                    dialogs::Sign::Error);
        return;
    } catch (const TFileFailure& failure) {
        showFailure(*pathName, failure);
        return;
    }
    SetModifiedFlag();
    showMessage(language::FormatText(kTextImportDoneFormatStr, getShownName(*pathName)));
}
