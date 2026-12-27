// The map editor application. Its start opens the resources, loads the texts
// and the start-up tables, reads the options and opens the map that the command
// line names, or a new one. The idle loop autosaves and steps
// the object and terrain animations; the View and Tools handlers keep the
// options and the view in step.
#include "Editor/MapEditor.h"
#include "terrain.h"

#include "Dialogs/Desktop.h"
#include "Dialogs/FileDialog.h"
#include "Platform/Clock.h"
#include "Platform/File.h"
#include "Platform/Folder.h"
#include "Editor/EditorData.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapDocDlgs.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapFile.h"
#include "Editor/Options.h"
#include "Editor/OptionsDlg.h"
#include "Editor/ProgramPictures.h"
#include "Editor/resource.h"
#include "Editor/SplashWnd.h"
#include "Editor/TextCodePage.h"
#include "Editor/Tile.h"

namespace {
const char kVersion[] = "4.0";
const char kRecentFilesKey[] = "SOFTWARE\\New World Computing\\Heroes of Might and Magic\xae III Map Editor\\Recent File List";
const char kAutosavePathName[] = "autosave.h3m";
const char kAutosaveLock[] = "autosave.lock";

// A step of the animations, and the time between two tries to take the autosave
// file over from an editor that has ended, in milliseconds.
const u32 kAnimationStep = 180;
const u32 kAutosaveLockPeriod = 10000;
// The time between two pictures while the pointer holds something.
const i32 kDragPause = 20;

// The about box: the title, version, build and copyright from editor.txt.
class CAboutDlg : public dialogs::Dialog {
public:
    CAboutDlg() : Dialog(IDD_ABOUTBOX) {}

protected:
    void onInit() override;
};

void CAboutDlg::onInit()
{
    setText(kAboutBoxCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDC_ABOUT_TITLE_STATIC).setText(kAppTitleStr);
    control(IDC_ABOUT_VERSION_STATIC).setText(TFormattedStdString(kVersionFmtStr, kVersion));
    control(IDC_ABOUT_BUILD_STATIC).setText(kReleaseBuildStr);
    control(IDC_ABOUT_COPYRIGHT_STATIC).setText(kCopyrightStr);
    showIcon(static_cast<dialogs::Picture&>(*children().front()), getProgramIcon());
    Dialog::onInit();
}
}  // namespace

void TMapEditorApp::openData()
{
    openEditorData(".\\");
    loadProgramPictures();
}

void TMapEditorApp::loadData()
{
    loadEditorTables();
    SOptions::load();
    TMapView::setZoom(TZoom(SOptions::kZoom));
    TMapView::setViewPassability(SOptions::kPassability);
    TMapView::setViewGrid(SOptions::kGrid);
    TMapDoc::setAutosaveInterval(SOptions::kAutosaveMinutes);
    TMapDoc::setSpecialTileFrequency(SOptions::kSpecialTileFrequency);
}

TMapEditorApp::TMapEditorApp()
    : _m_document(kAutosavePathName),
      _m_bOwnsAutosave(platform::holdFile(kAutosaveLock)),
      _m_ownsAutosaveTime(platform::milliseconds()),
      _m_recentFiles(kRecentFilesKey),
      _m_animationTime(platform::milliseconds()),
      _m_mainFrame(this)
{
    dialogs::Desktop::Words words;
    words.ok = kOKStr;
    words.cancel = kCancelStr;
    dialogs::Desktop::current().setWords(words);
    _m_document.setOwnsAutosave(_m_bOwnsAutosave);
    onCommand(ID_APP_ABOUT, &TMapEditorApp::OnAppAbout);
    onCommand(ID_APP_EXIT, &TMapEditorApp::OnAppExit);
    onCommand(ID_FILE_NEW, &TMapEditorApp::OnFileNew);
    onCommand(ID_FILE_OPEN, &TMapEditorApp::OnFileOpen);
    onCommand(ID_FILE_SAVE, &TMapEditorApp::OnFileSave);
    onCommand(ID_FILE_SAVE_AS, &TMapEditorApp::OnFileSaveAs);
    onCommand(ID_FILE_EXPORT_TEXT, &TMapEditorApp::OnFileExportText);
    onCommand(ID_FILE_IMPORT_TEXT, &TMapEditorApp::OnFileImportText);
    onCommand(ID_TOOLS_REPAINT_MAP, &TMapEditorApp::OnToolsRepaintMap);
    onCommand(ID_TOOLS_OPTIONS, &TMapEditorApp::OnToolsOptions);
    onCommand(ID_VIEW_OBJECT_ANIMATION, &TMapEditorApp::OnViewObjectAnimation);
    onState(ID_VIEW_OBJECT_ANIMATION, &TMapEditorApp::OnUpdateViewObjectAnimation);
    onCommand(ID_VIEW_TERRAIN_ANIMATION, &TMapEditorApp::OnViewTerrainAnimation);
    onState(ID_VIEW_TERRAIN_ANIMATION, &TMapEditorApp::OnUpdateViewTerrainAnimation);
    onCommand(ID_VIEW_GRID, &TMapEditorApp::OnViewGrid);
    onState(ID_VIEW_GRID, &TMapEditorApp::OnUpdateViewGrid);
    onCommand(ID_VIEW_PASSABILITY, &TMapEditorApp::OnViewPassability);
    onState(ID_VIEW_PASSABILITY, &TMapEditorApp::OnUpdateViewPassability);
    onCommand(ID_VIEW_ZOOM_IN, &TMapEditorApp::OnViewZoomIn);
    onState(ID_VIEW_ZOOM_IN, &TMapEditorApp::OnUpdateViewZoomIn);
    onCommand(ID_VIEW_ZOOM_OUT, &TMapEditorApp::OnViewZoomOut);
    onState(ID_VIEW_ZOOM_OUT, &TMapEditorApp::OnUpdateViewZoomOut);
    onCommands(ID_FILE_MRU_FILE1, ID_FILE_MRU_FILE1 + TRecentFiles::kMaxFiles - 1, &TMapEditorApp::OnFileRecent);
    onStates(ID_FILE_MRU_FILE1, ID_FILE_MRU_FILE1 + TRecentFiles::kMaxFiles - 1, &TMapEditorApp::OnUpdateFileRecent);
}

void TMapEditorApp::InitInstance(const std::string& pathName)
{
    if (!pathName.empty())
        _loadDocument(pathName);
    if (_m_document.getPMap() == NULL)
        newMapDocument(&_m_document);
    _m_mainFrame.createView(&_m_document);
    _m_mainFrame.addTarget(*this);
    _onDocumentNamed();
}

// Read a map into the document. False if the file cannot be opened.
bool TMapEditorApp::_loadDocument(const std::string& pathName)
{
    try {
        _m_document.OnOpenDocument(pathName);
        if (!useCodePageOf(pathName))
            useSystemCodePage();
        return true;
    } catch (const TFileFailure& e) {
        showFileFailure(pathName, e);
    } catch (const TRuntimeError& e) {
        showMapEditorError(e.what());
    }
    return false;
}

// Open another map. The one that is open already stays as it is, with its
// changes, unless its file is another one now. False if the player keeps the
// open map.
//
// Retail bug: Cancel at the question whether to save the open map does not end
// it, nor does a file that cannot be opened. The editor then opens a new map.
// It asks a second time if there are changes, and only Cancel keeps the map.
bool TMapEditorApp::_openDocument(const std::string& pathName)
{
    const bool bReplaced = dialogs::wasReplaced(platform::systemPathOf(pathName));
    if (platform::isSameFile(pathName.c_str(), _m_document.getPathName().c_str()) && !bReplaced)
        return true;
    if (!saveModifiedMap(&_m_document) || !_loadDocument(pathName)) {
#if HOMM3_FIX_BUGS
        return false;
#else
        if (!saveModifiedMap(&_m_document))
            return false;
        newMapDocument(&_m_document);
#endif
    }
    _m_mainFrame.getPView()->OnInitialUpdate();
    _onDocumentNamed();
    return true;
}

// The document has another file, or none.
void TMapEditorApp::_onDocumentNamed()
{
    if (!_m_document.getPathName().empty())
        _m_recentFiles.add(_m_document.getPathName());
    _m_mainFrame.showDocumentName(getMapTitle(_m_document));
}

bool TMapEditorApp::OnClose()
{
    return saveModifiedMap(&_m_document);
}

// Autosave, then step the animations by the whole 180 ms frames that have
// passed. The result is the time until the next step of whatever goes on.
i32 TMapEditorApp::OnIdle()
{
    const u32 time = platform::milliseconds();
    _autosave(time);
    TMapView* pView = _m_mainFrame.getPView();
    if (pView == NULL || _m_document.getPMap() == NULL)
        return dialogs::Desktop::kLongestPause;
    const bool bAnimation = SOptions::kAnimation;
    const bool bCycling = SOptions::kCycling;
    if (bAnimation || bCycling) {
        const u32 frames = (time - _m_animationTime) / kAnimationStep;
        if (frames > 0) {
            _m_animationTime += frames * kAnimationStep;
            if (bCycling)
                animateTilesets(frames);
            TMapView::animate(bAnimation ? frames : 0);
        }
    }
    return pView->OnIdle(time) ? kDragPause : i32{ dialogs::Desktop::kLongestPause };
}

// The editor that ended last leaves the autosave file to another one that
// runs.
void TMapEditorApp::_autosave(u32 time)
{
    if (!_m_bOwnsAutosave && time - _m_ownsAutosaveTime >= kAutosaveLockPeriod) {
        _m_ownsAutosaveTime = time;
        _m_bOwnsAutosave = platform::holdFile(kAutosaveLock);
        _m_document.setOwnsAutosave(_m_bOwnsAutosave);
    }
    try {
        TMapDoc::autosaveAll();
    } catch (const TFileFailure& e) {
        showFileFailure(kAutosavePathName, e);
    }
}

void TMapEditorApp::OnFileDropped(const std::string& name)
{
    if (const std::optional<std::string> pathName = dialogs::ownFile(name, platform::playersFolder("Maps")))
        _openDocument(platform::gamePathOf(*pathName));
}

void TMapEditorApp::OnAppAbout()
{
    CAboutDlg().run();
}

void TMapEditorApp::OnAppExit()
{
    if (OnClose())
        _m_mainFrame.close();
}

void TMapEditorApp::OnFileNew()
{
    if (!saveModifiedMap(&_m_document) || !promptForNewMapParams(&_m_document))
        return;
    newMapDocument(&_m_document);
    _m_mainFrame.getPView()->OnInitialUpdate();
    _onDocumentNamed();
}

void TMapEditorApp::OnFileOpen()
{
    std::string lastPathName = _m_document.getPathName();
    if (lastPathName.empty() && !_m_recentFiles.getFiles().empty())
        lastPathName = _m_recentFiles.getFiles().front();
    const std::string pathName = promptForMapToOpen(lastPathName);
    if (!pathName.empty())
        _openDocument(pathName);
}

// Retail bug: A file that is gone stays in the list. One that the player chose
// and then decided not to open leaves it.
void TMapEditorApp::OnFileRecent(i32 id)
{
    const std::string pathName = _m_recentFiles.getFiles()[id - ID_FILE_MRU_FILE1];
    bool bRemove = !_openDocument(pathName);
#if HOMM3_FIX_BUGS
    bRemove = !platform::fileExists(pathName.c_str());
#endif
    if (bRemove)
        _m_recentFiles.remove(pathName);
}

// The maps beside the open one have their names alone.
void TMapEditorApp::OnUpdateFileRecent(i32 id, dialogs::CommandState& state)
{
    const std::string& pathName = _m_document.getPathName();
    _m_recentFiles.showItem(id - ID_FILE_MRU_FILE1, pathName.substr(0, pathName.find_last_of("/\\") + 1), state);
}

void TMapEditorApp::OnFileSave()
{
    if (saveMapDocument(&_m_document))
        _onDocumentNamed();
}

void TMapEditorApp::OnFileSaveAs()
{
    if (saveMapDocumentAs(&_m_document))
        _onDocumentNamed();
}

void TMapEditorApp::OnFileExportText()
{
    exportMapText(&_m_document);
}

void TMapEditorApp::OnFileImportText()
{
    importMapText(&_m_document);
}

void TMapEditorApp::OnToolsRepaintMap()
{
    _m_document.OnToolsRepaintMap();
}

// Apply the options the dialog changed, and repaint the map when it asks.
void TMapEditorApp::OnToolsOptions()
{
    TOptionsDlg dlg;
    if (dlg.run() != IDOK)
        return;
    SOptions::setAutosaveMinutes(dlg.getAutosaveMinutes());
    TMapDoc::setAutosaveInterval(dlg.getAutosaveMinutes());
    SOptions::setSpecialTileFrequency(dlg.getSpecialTileFrequency());
    TMapDoc::setSpecialTileFrequency(dlg.getSpecialTileFrequency());
    SOptions::save();
    if (dlg.getBRepaint())
        OnToolsRepaintMap();
}

// Turning the object animation off resets the objects to their first
// frame; turning it on while the terrain is still restarts the clock.
void TMapEditorApp::OnViewObjectAnimation()
{
    const bool bAnimation = !SOptions::kAnimation;
    SOptions::setAnimation(bAnimation);
    SOptions::save();
    if (!bAnimation)
        TMapView::resetAnimation();
    else if (!SOptions::kCycling)
        _m_animationTime = platform::milliseconds();
}

void TMapEditorApp::OnUpdateViewObjectAnimation(dialogs::CommandState& state)
{
    state.checked = SOptions::kAnimation;
}

void TMapEditorApp::OnViewTerrainAnimation()
{
    const bool bCycling = !SOptions::kCycling;
    SOptions::setCycling(bCycling);
    SOptions::save();
    if (bCycling && !SOptions::kAnimation)
        _m_animationTime = platform::milliseconds();
}

void TMapEditorApp::OnUpdateViewTerrainAnimation(dialogs::CommandState& state)
{
    state.checked = SOptions::kCycling;
}

void TMapEditorApp::OnViewGrid()
{
    const bool bGrid = !SOptions::kGrid;
    SOptions::setGrid(bGrid);
    SOptions::save();
    TMapView::setViewGrid(bGrid);
}

void TMapEditorApp::OnUpdateViewGrid(dialogs::CommandState& state)
{
    state.checked = SOptions::kGrid;
}

void TMapEditorApp::OnViewPassability()
{
    const bool bPassability = !SOptions::kPassability;
    SOptions::setPassability(bPassability);
    SOptions::save();
    TMapView::setViewPassability(bPassability);
}

void TMapEditorApp::OnUpdateViewPassability(dialogs::CommandState& state)
{
    state.checked = SOptions::kPassability;
}

void TMapEditorApp::_setZoom(i32 zoom)
{
    SOptions::setZoom(zoom);
    SOptions::save();
    TMapView::setZoom(TZoom(zoom));
}

void TMapEditorApp::OnViewZoomIn()
{
    _setZoom(SOptions::kZoom - 1);
}

void TMapEditorApp::OnUpdateViewZoomIn(dialogs::CommandState& state)
{
    state.enabled = SOptions::kZoom > eZoom100;
}

void TMapEditorApp::OnViewZoomOut()
{
    _setZoom(SOptions::kZoom + 1);
}

void TMapEditorApp::OnUpdateViewZoomOut(dialogs::CommandState& state)
{
    state.enabled = SOptions::kZoom < eZoom25;
}
