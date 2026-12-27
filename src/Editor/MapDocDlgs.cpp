// What the map document asks the user and tells them: the names of its files,
// whether to save changes, the recovery of an autosaved map, the parameters of
// a new map, the random map generator's progress, and the failures. The
// document itself (MapDoc.cpp) has no window.
#include "Editor/MapDocDlgs.h"
#include "terrain.h"

#include "codepage.h"
#include "progress_bar.h"
#include "Dialogs/Desktop.h"
#include "Platform/CodePages.h"
#include "Platform/File.h"
#include "Platform/Folder.h"
#include "Editor/Clamp.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapDoc.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapFile.h"
#include "Editor/NewMapDlg.h"
#include "Editor/resource.h"

namespace {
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
    return getFolder(pathName.empty() || platform::fileIsInstalled(pathName.c_str())
                         ? platform::newPathForSystem("Maps\\New.h3m")
                         : platform::pathForSystem(pathName.c_str()));
}

std::string getFileName(const std::string& pathName)
{
    return pathName.substr(pathName.find_last_of("/\\") + 1);
}

std::string getBaseName(const TMapDoc& doc)
{
    const std::string name = getFileName(doc.getPathName());
    return name.empty() ? "Untitled" : name.substr(0, name.rfind('.'));
}

// The filter text names a type of files: "description\n.ext".
dialogs::FileKind getTextFileKind()
{
    const std::string text(kTextFileFilterStr);
    const std::string::size_type line = text.find('\n');
    return { text.substr(0, line), text.substr(line + 2) };
}

// Ask for the name of the map's text form. The name offered is the map's with
// the type's extension.
std::string promptForTextFileName(const TMapDoc& doc, dialogs::FileQuestion::Purpose purpose, const char* title)
{
    const dialogs::FileKind kind = getTextFileKind();
    const std::string start = getFolderToSave(doc) + getBaseName(doc) + "." + kind.extension;
    const std::optional<std::string> name = dialogs::askForFile({ purpose, title, kind, start });
    return name ? platform::pathFromSystem(*name) : "";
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

// The system's names are UTF-8, or on Linux any bytes, which stay as they are.
// A drive has a slash in front of it only inside the program.
std::string getPathText(const std::string& pathName)
{
    const std::string name = pathName.substr(pathName.size() > 2 && pathName[0] == '/' && pathName[2] == ':' ? 1 : 0);
    const i32 codePage = dialogs::Desktop::current().codePage();
    std::string text;
    for (const char* at = name.c_str(); *at != '\0';) {
        const i32 character = codepage::nextCharacter(at);
        if (character == -1)
            return name;
        const i32 byte = platform::byteOfCharacter(codePage, character);
        text += byte != 0 ? static_cast<char>(byte) : '?';
    }
    return text;
}

std::string getMapTitle(const TMapDoc& doc)
{
    return doc.getPathName().empty() ? "Untitled" : getPathText(getFileName(doc.getPathName()));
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
            return;
        } catch (const TRuntimeError& e) {
            showMapEditorError(e.what());
        }
    }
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
    const std::string start = getFolder(platform::pathForSystem(lastPathName.empty() ? "Maps\\" : lastPathName.c_str()));
    const std::optional<std::string> name =
        dialogs::askForFile({ dialogs::FileQuestion::Purpose::Open, "Open", { kMapFileFilterStr, "h3m" }, start });
    return name ? platform::pathFromSystem(*name) : "";
}

static bool saveMap(TMapDoc* pDoc, const std::string& pathName)
{
    try {
        pDoc->OnSaveDocument(pathName);
        return true;
    } catch (const TFileFailure& e) {
        showMapEditorError(e.what());
        return false;
    }
}

// The installed game is only read, so its maps get a new file.
bool saveMapDocument(TMapDoc* pDoc)
{
    const std::string pathName = pDoc->getPathName();
    if (pathName.empty() || platform::fileIsInstalled(pathName.c_str()))
        return saveMapDocumentAs(pDoc);
    return saveMap(pDoc, pathName);
}

bool saveMapDocumentAs(TMapDoc* pDoc)
{
    const std::string start = getFolderToSave(*pDoc) + getBaseName(*pDoc) + ".h3m";
    const std::optional<std::string> name = dialogs::askForFile(
        { dialogs::FileQuestion::Purpose::Save, "Save As", { kMapFileFilterStr, "h3m" }, start });
    return name && saveMap(pDoc, platform::pathFromSystem(*name));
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
    const std::string pathName = promptForTextFileName(*pDoc, dialogs::FileQuestion::Purpose::Save, "Save As");
    if (pathName.empty())
        return;
    try {
        pDoc->exportText(pathName);
    } catch (const TFileFailure& e) {
        showMapEditorError(e.what());
    }
}

void importMapText(TMapDoc* pDoc)
{
    const std::string pathName = promptForTextFileName(*pDoc, dialogs::FileQuestion::Purpose::Open, "Open");
    if (pathName.empty())
        return;
    const std::string text = getPathText(pathName);
    try {
        pDoc->importText(pathName);
    } catch (const TGameMap::TImportTextFailure&) {
        showMapEditorError(TFormattedStdString(kUnableToImportTextFmtStr, text.c_str()));
        return;
    } catch (const TFileFailure& e) {
        showMapEditorError(e.what());
        return;
    }
    dialogs::messageBox(TFormattedStdString(kTextImportedSuccessfullyFmtStr, text.c_str()), kAppTitleStr,
                        dialogs::Buttons::OK, dialogs::Sign::Information);
}
