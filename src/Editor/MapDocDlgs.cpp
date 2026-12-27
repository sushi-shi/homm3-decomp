// What the map document asks the user and tells them: the names of its files,
// whether to save changes, the recovery of an autosaved map, the parameters of
// a new map, the random map generator's progress, and the failures. The
// document itself (MapDoc.cpp) has no window.
#include "Editor/MapDocDlgs.h"
#include "terrain.h"

#include "progress_bar.h"
#include "Dialogs/Desktop.h"
#include "Platform/File.h"
#include "Platform/Folder.h"
#include "Editor/Clamp.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapDoc.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapFile.h"
#include "Editor/NewMapDlg.h"
#include "Editor/resource.h"
#include "Editor/TextCodePage.h"

using dialogs::FileQuestion;

namespace {
const char kNewTitle[] = "Untitled";

// The folder of a file, as the system has it and with the separator.
std::string getFolder(const std::string& name)
{
    return name.substr(0, name.find_last_of("/\\") + 1);
}

// Where the document's next file goes: beside the map, or among the player's
// maps if the map is new or belongs to the installed game.
std::string getFolderToSave(const TMapDoc& doc)
{
    const std::string& pathName = doc.getPathName();
    return pathName.empty() || platform::fileIsInstalled(pathName.c_str()) ? platform::playersFolder("Maps")
                                                                           : getFolder(platform::systemPathOf(pathName));
}

std::string getFileName(const std::string& pathName)
{
    return pathName.substr(pathName.find_last_of("/\\") + 1);
}

// A path for the player to read.
std::string getShownName(const std::string& pathName)
{
    return dialogs::shownPath(platform::systemPathOf(pathName));
}

// The game path of the file that the player chooses in a folder of the
// system's, or nothing.
std::string promptForFileName(FileQuestion::Purpose purpose, const dialogs::FileFilter& filter,
                              const std::string& folder, const std::string& name)
{
    const bool isToOpen = purpose == FileQuestion::Purpose::Open;
    FileQuestion question = { purpose, isToOpen ? "Open" : "Save As", { filter, { "All Files (*.*)", "" } }, folder, name,
                              { { "My maps", platform::playersFolder("Maps", false) } } };
    if (isToOpen)
        question.places.push_back({ "Installed maps", platform::installedFolder("Maps") });
    const std::optional<std::string> pathName = dialogs::askForFile(question);
    return pathName ? platform::gamePathOf(*pathName) : "";
}

// The name of the document's file with another extension, as the system has it.
std::string getNameWith(const TMapDoc& doc, const std::string& extension)
{
    const std::string name = doc.getPathName().empty() ? kNewTitle : getFileName(doc.getPathName());
    return name.substr(0, name.rfind('.')) + "." + extension;
}

std::string promptForTextFileName(const TMapDoc& doc, FileQuestion::Purpose purpose)
{
    const dialogs::FileFilter filter = dialogs::filterOf(kTextFileFilterStr);
    return promptForFileName(purpose, filter, getFolderToSave(doc), getNameWith(doc, filter.extension));
}

// The dialog that shows the random map generator's progress while the main
// window waits.
class TMapGenerationProgressDlg : public dialogs::Dialog, public type_progress_bar {
public:
    enum { IDD = IDD_MAP_GENERATION_PROGRESS };

    TMapGenerationProgressDlg();
    ~TMapGenerationProgressDlg() override { close(IDOK); }

    void set_max_value(i32 totalSteps) override;
    void increment(i32 amount) override;

private:
    dialogs::Gauge& _m_progressCtrl = get<dialogs::Gauge>(IDC_GENERATION_PROGRESS);
};

TMapGenerationProgressDlg::TMapGenerationProgressDlg() : Dialog(IDD), type_progress_bar(1)
{
    setText(kMapGenerationProgressCaptionStr);
    control(IDC_GENERATING_MAP_STATIC).setText(kGeneratingMapStr);
    set_max_value(m_steps);
    open();
}

void TMapGenerationProgressDlg::set_max_value(i32 totalSteps)
{
    type_progress_bar::set_max_value(totalSteps);
    _m_progressCtrl.setRange(0, totalSteps);
}

// Advance the bar, kept between 0 and the step count, and show it when it has
// moved by a hundredth.
void TMapGenerationProgressDlg::increment(i32 amount)
{
    const i32 shown = m_done * 100 / m_steps;
    m_done = ::clamp<i32>(0, m_done + amount, m_steps);
    _m_progressCtrl.setPosition(m_done);
    if (m_done * 100 / m_steps != shown)
        dialogs::Desktop::current().refresh();
}
}  // namespace

void showMapEditorError(const std::string& text)
{
    dialogs::messageBox(text, kAppTitleStr, dialogs::Buttons::OK, dialogs::Sign::Error);
}

// what() begins with the path as it was given.
void showFileFailure(const std::string& pathName, const TFileFailure& failure)
{
    showMapEditorError(getShownName(pathName) + std::string(failure.what()).substr(pathName.size()));
}

std::string getMapTitle(const TMapDoc& doc)
{
    return doc.getPathName().empty() ? kNewTitle : dialogs::textOfPath(getFileName(doc.getPathName()));
}

// Before the first new map, offer the map an editor left in the autosave
// file.
void newMapDocument(TMapDoc* pDoc)
{
    if (pDoc->offerAutosave()
        && dialogs::messageBox(kRecoverAutosavedMapStr, kAppTitleStr, dialogs::Buttons::YesNo, dialogs::Sign::Question)
               == IDYES) {
        try {
            pDoc->recoverAutosave();
            if (!useCodePageOf(pDoc->getAutosavePathName()))
                useSystemCodePage();
            return;
        } catch (const TRuntimeError& e) {
            showMapEditorError(e.what());
        }
    }
    useSystemCodePage();
    bool bMade;
    if (pDoc->isNewMapRandom()) {
        TMapGenerationProgressDlg dlg;
        bMade = pDoc->OnNewDocument(&dlg);
    } else {
        bMade = pDoc->OnNewDocument(NULL);
    }
    if (!bMade)
        showMapEditorError(kUnableToGenerateRandomMapStr);
}

bool promptForNewMapParams(TMapDoc* pDoc)
{
    TNewMapDlg dlg(TMapDoc::s_kDefaultNewMapParams);
    if (dlg.run() != IDOK)
        return false;
    pDoc->setNewMapParams(dlg.getParams());
    return true;
}

std::string promptForMapToOpen(const std::string& lastPathName)
{
    const std::string folder =
        lastPathName.empty() ? platform::systemPathOf("Maps") : getFolder(platform::systemPathOf(lastPathName));
    return promptForFileName(FileQuestion::Purpose::Open, { kMapFileFilterStr, "h3m" }, folder, "");
}

static bool saveMap(TMapDoc* pDoc, const std::string& pathName)
{
    try {
        pDoc->OnSaveDocument(pathName);
        dialogs::fileWritten(platform::systemPathOf(pathName));
        return true;
    } catch (const TFileFailure& e) {
        showFileFailure(pathName, e);
        return false;
    }
}

// The installed game is only read, so its maps get a new file. So do those
// whose file is read-only or gone.
bool saveMapDocument(TMapDoc* pDoc)
{
    const std::string pathName = pDoc->getPathName();
    if (pathName.empty() || !platform::fileIsWritable(pathName.c_str()))
        return saveMapDocumentAs(pDoc);
    return saveMap(pDoc, pathName);
}

bool saveMapDocumentAs(TMapDoc* pDoc)
{
    const std::string pathName = promptForFileName(FileQuestion::Purpose::Save, { kMapFileFilterStr, "h3m" },
                                                   getFolderToSave(*pDoc), getNameWith(*pDoc, "h3m"));
    return !pathName.empty() && saveMap(pDoc, pathName);
}

bool saveModifiedMap(TMapDoc* pDoc)
{
    if (!pDoc->IsModified())
        return true;
    switch (dialogs::messageBox("Save changes to " + getMapTitle(*pDoc) + "?", kAppTitleStr,
                                dialogs::Buttons::YesNoCancel, dialogs::Sign::Question)) {
    case IDYES:
        return saveMapDocument(pDoc);
    case IDNO:
        return true;
    default:
        return false;
    }
}

// Write the map's text form to a file the user chooses.
void exportMapText(TMapDoc* pDoc)
{
    const std::string pathName = promptForTextFileName(*pDoc, FileQuestion::Purpose::Save);
    if (pathName.empty())
        return;
    try {
        pDoc->exportText(pathName);
        dialogs::fileWritten(platform::systemPathOf(pathName));
    } catch (const TFileFailure& e) {
        showFileFailure(pathName, e);
    }
}

void importMapText(TMapDoc* pDoc)
{
    const std::string pathName = promptForTextFileName(*pDoc, FileQuestion::Purpose::Open);
    if (pathName.empty())
        return;
    const std::string text = getShownName(pathName);
    try {
        pDoc->importText(pathName);
    } catch (const TGameMap::TImportTextFailure&) {
        showMapEditorError(TFormattedStdString(kUnableToImportTextFmtStr, text.c_str()));
        return;
    } catch (const TFileFailure& e) {
        showFileFailure(pathName, e);
        return;
    }
    dialogs::messageBox(TFormattedStdString(kTextImportedSuccessfullyFmtStr, text.c_str()), kAppTitleStr,
                        dialogs::Buttons::OK, dialogs::Sign::Information);
}
