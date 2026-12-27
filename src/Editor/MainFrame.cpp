// The editor's main window. The frame names its menus from editor.txt, has the
// tool bar and the mode bar, and shows the object's name, the player and the map
// size in the status bar. It keeps its size and which bars it shows with the
// editor's settings.
//
// Every command's status bar prompt and tool tip come from the two columns
// of its row of "editrcmd.txt"; the player commands share one row whose
// prompt formats the player's colour.
#include "Editor/MainFrame.h"
#include "terrain.h"

#include <algorithm>
#include <map>

#include "exceptions.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Dialogs/Desktop.h"
#include "Platform/Settings.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapDocDlgs.h"
#include "Editor/MapEditor.h"
#include "Editor/MapEditorText.h"
#include "Editor/Player.h"
#include "Editor/ProgramPictures.h"
#include "Editor/resource.h"

namespace {
void setFileMenuTexts(dialogs::Menu* pMenu)
{
    pMenu->setTexts({ SFileMenuText::kNewStr, SFileMenuText::kOpenStr, SFileMenuText::kSaveStr,
                      SFileMenuText::kSaveAsStr, SFileMenuText::kExportTextStr, SFileMenuText::kImportTextStr,
                      SFileMenuText::kRecentFileStr, SFileMenuText::kExitStr });
}

void setEditMenuTexts(dialogs::Menu* pMenu)
{
    pMenu->setTexts({ SEditMenuText::kUndoStr, SEditMenuText::kRedoStr, SEditMenuText::kCutStr, SEditMenuText::kCopyStr,
                      SEditMenuText::kPasteStr, SEditMenuText::kDeleteStr, SEditMenuText::kFindStr,
                      SEditMenuText::kFindNextStr, SEditMenuText::kFindPrevStr, SEditMenuText::kPropertiesStr });
}

void setViewMenuTexts(dialogs::Menu* pMenu)
{
    pMenu->setTexts({ SViewMenuText::kZoomInStr, SViewMenuText::kZoomOutStr, SViewMenuText::kUndergroundStr,
                      SViewMenuText::kGridStr, SViewMenuText::kPassabilityStr, SViewMenuText::kObjectAnimationStr,
                      SViewMenuText::kTerrainAnimationStr, SViewMenuText::kToolbarStr, SViewMenuText::kModeBarStr,
                      SViewMenuText::kStatusBarStr });
}

void setToolsMenuTexts(dialogs::Menu* pMenu)
{
    pMenu->setTexts({ SToolsMenuText::kTerrainStr, SToolsMenuText::kRiversStr, SToolsMenuText::kRoadsStr,
                      SToolsMenuText::kEraseStr, SToolsMenuText::kObstaclesStr, SToolsMenuText::kObjectsStr,
                      SToolsMenuText::kMapSpecificationsStr, SToolsMenuText::kValidateMapStr,
                      SToolsMenuText::kOptionsStr });
}

void setToolsTerrainMenuTexts(dialogs::Menu* pMenu)
{
    using namespace SToolsTerrainMenuText;
    pMenu->setTexts({ k1x1Str, k2x2Str, k4x4Str, kFillStr, kDirtStr, kSandStr, kGrassStr, kSnowStr, kSwampStr, kRoughStr,
                      kSubterraneanStr, kLavaStr, kWaterStr, kRockStr });
}

void setToolsRiversMenuTexts(dialogs::Menu* pMenu)
{
    using namespace SToolsRiversMenuText;
    pMenu->setTexts({ kClearStr, kIcyStr, kMuddyStr, kLavaStr, kEraserStr });
}

void setToolsRoadsMenuTexts(dialogs::Menu* pMenu)
{
    using namespace SToolsRoadsMenuText;
    pMenu->setTexts({ kDirtStr, kGravelStr, kCobblestoneStr, kEraserStr });
}

void setToolsEraseMenuTexts(dialogs::Menu* pMenu)
{
    using namespace SToolsEraseMenuText;
    pMenu->setTexts({ k1x1Str, k2x2Str, k4x4Str, kFillStr });
}

void setToolsBrushMenuTexts(dialogs::Menu* pMenu)
{
    using namespace SToolsObstaclesMenuText;
    pMenu->setTexts({ k1x1SolidBrushStr, k2x2SolidBrushStr, k4x4SolidBrushStr, kSolidAreaBrushStr, k1x1FuzzyBrushStr,
                      k2x2FuzzyBrushStr, k4x4FuzzyBrushStr, kFuzzyAreaBrushStr, k1x1SolidEraserStr, k2x2SolidEraserStr,
                      k4x4SolidEraserStr, kSolidAreaEraserStr, k1x1FuzzyEraserStr, k2x2FuzzyEraserStr,
                      k4x4FuzzyEraserStr, kFuzzyAreaEraserStr, kPlaceObstaclesStr });
}

void setToolsObjectsMenuTexts(dialogs::Menu* pMenu)
{
    using namespace SToolsObjectsMenuText;
    pMenu->setTexts({ kDirtObjectsStr, kSandObjectsStr, kGrassObjectsStr, kSnowObjectsStr, kSwampObjectsStr,
                      kRoughObjectsStr, kSubterraneanObjectsStr, kLavaObjectsStr, kWaterObjectsStr, kAllTerrainObjectsStr,
                      kTownsStr, kMonstersStr, SToolsObjectsMenuText::kHeroesStr, SToolsObjectsMenuText::kArtifactsStr,
                      kTreasuresStr });
}

void setPlayerMenuTexts(dialogs::Menu* pMenu)
{
    using namespace SPlayerMenuText;
    const char* const apFormats[kNumPlayers] = { kPlayer1FmtStr, kPlayer2FmtStr, kPlayer3FmtStr, kPlayer4FmtStr,
                                                 kPlayer5FmtStr, kPlayer6FmtStr, kPlayer7FmtStr, kPlayer8FmtStr };
    std::vector<std::string> texts = { kNoneStr };
    for (i32 player = 0; player < kNumPlayers; ++player)
        texts.push_back(TFormattedStdString(apFormats[player], akPlayerTraits[player].m_pColorName));
    pMenu->setTexts(texts);
}

void setMenuTexts(dialogs::Menu* pMenu)
{
    pMenu->setTexts({ SMainMenuText::kFileStr, SMainMenuText::kEditStr, SMainMenuText::kViewStr, SMainMenuText::kToolsStr,
                      SMainMenuText::kPlayerStr, SMainMenuText::kHelpStr });
    setFileMenuTexts(&pMenu->submenu(0));
    setEditMenuTexts(&pMenu->submenu(1));
    setViewMenuTexts(&pMenu->submenu(2));
    dialogs::Menu* pToolsMenu = &pMenu->submenu(3);
    setToolsMenuTexts(pToolsMenu);
    setToolsTerrainMenuTexts(&pToolsMenu->submenu(0));
    setToolsRiversMenuTexts(&pToolsMenu->submenu(1));
    setToolsRoadsMenuTexts(&pToolsMenu->submenu(2));
    setToolsEraseMenuTexts(&pToolsMenu->submenu(3));
    setToolsBrushMenuTexts(&pToolsMenu->submenu(4));
    setToolsObjectsMenuTexts(&pToolsMenu->submenu(5));
    setPlayerMenuTexts(&pMenu->submenu(4));
    pMenu->submenu(5).setTexts({ SHelpMenuText::kHelpTopicsStr, SHelpMenuText::kAboutMapEditorStr });
}

// The Help menu's topics were a file of Windows' help program, which no system
// has any longer.
void dropHelpTopics(dialogs::Menu* pMenu)
{
    std::vector<dialogs::MenuItem>& items = pMenu->submenu(5).items();
    items.erase(items.begin(), items.end() - 1);
}

// The row of each command's texts. The player commands share one row.
struct TCommandRow {
    i32 m_id;
    i32 m_row;
};

enum { kPlayerCommandRow = 70 };

const TCommandRow aCommandRows[] = {
    { ID_FILE_NEW, 3 },
    { ID_FILE_OPEN, 4 },
    { ID_FILE_SAVE, 5 },
    { ID_FILE_SAVE_AS, 6 },
    { ID_APP_ABOUT, 7 },
    { ID_APP_EXIT, 8 },
    { ID_FILE_MRU_FILE1, 11 },
    { ID_EDIT_COPY, 12 },
    { ID_EDIT_CUT, 13 },
    { ID_EDIT_FIND, 14 },
    { ID_EDIT_PASTE, 15 },
    { ID_EDIT_UNDO, 16 },
    { ID_EDIT_REDO, 17 },
    { ID_VIEW_UNDERGROUND, 24 },
    { ID_VIEW_PASSABILITY, 25 },
    { ID_TOOLS_TERRAIN, 26 },
    { ID_TOOLS_RIVERS, 27 },
    { ID_TOOLS_ROADS, 28 },
    { ID_TOOLS_ERASE, 29 },
    { ID_TOOLS_OBJECTS_DIRT, 30 },
    { ID_TOOLS_OBJECTS_SAND, 31 },
    { ID_TOOLS_OBJECTS_GRASS, 32 },
    { ID_TOOLS_OBJECTS_SNOW, 33 },
    { ID_TOOLS_OBJECTS_SWAMP, 34 },
    { ID_TOOLS_OBJECTS_ROUGH, 35 },
    { ID_TOOLS_OBJECTS_SUBTERRANEAN, 36 },
    { ID_TOOLS_OBJECTS_LAVA, 37 },
    { ID_TOOLS_OBJECTS_WATER, 38 },
    { ID_TOOLS_OBJECTS_TOWNS, 39 },
    { ID_TOOLS_OBJECTS_MONSTERS, 40 },
    { ID_TOOLS_OBJECTS_HEROES, 41 },
    { ID_TOOLS_OBJECTS_ARTIFACTS, 42 },
    { ID_TOOLS_OBJECTS_TREASURES, 43 },
    { ID_VIEW_OBJECT_ANIMATION, 44 },
    { ID_TOOLS_MAP_SPECIFICATIONS, 45 },
    { ID_TOOLS_TERRAIN_1X1, 46 },
    { ID_TOOLS_TERRAIN_2X2, 47 },
    { ID_TOOLS_TERRAIN_4X4, 48 },
    { ID_TOOLS_TERRAIN_FILL, 49 },
    { ID_TOOLS_TERRAIN_DIRT, 50 },
    { ID_TOOLS_TERRAIN_SAND, 51 },
    { ID_TOOLS_TERRAIN_GRASS, 52 },
    { ID_TOOLS_TERRAIN_SNOW, 53 },
    { ID_TOOLS_TERRAIN_SWAMP, 54 },
    { ID_TOOLS_TERRAIN_ROUGH, 55 },
    { ID_TOOLS_TERRAIN_SUBTERRANEAN, 56 },
    { ID_TOOLS_TERRAIN_LAVA, 57 },
    { ID_TOOLS_TERRAIN_WATER, 58 },
    { ID_TOOLS_RIVERS_CLEAR, 59 },
    { ID_TOOLS_RIVERS_ICY, 60 },
    { ID_TOOLS_RIVERS_MUDDY, 61 },
    { ID_TOOLS_RIVERS_LAVA, 62 },
    { ID_TOOLS_ROADS_GRAVEL, 63 },
    { ID_TOOLS_ROADS_COBBLESTONE, 64 },
    { ID_TOOLS_ERASE_1X1, 65 },
    { ID_TOOLS_ERASE_2X2, 66 },
    { ID_TOOLS_ERASE_4X4, 67 },
    { ID_TOOLS_ERASE_FILL, 68 },
    { ID_PLAYERS_NONE, 69 },
    { ID_TOOLS_ROADS_DIRT, 71 },
    { ID_TOOLS_TERRAIN_ROCK, 72 },
    { ID_EDIT_DELETE, 73 },
    { ID_EDIT_PROPERTIES, 74 },
    { ID_VIEW_GRID, 75 },
    { ID_TOOLS_OBJECTS_ALL_TERRAIN, 76 },
    { ID_TOOLS_BRUSH_1X1, 77 },
    { ID_TOOLS_BRUSH_2X2, 78 },
    { ID_TOOLS_BRUSH_4X4, 79 },
    { ID_TOOLS_BRUSH_FILL, 80 },
    { ID_TOOLS_VALIDATE_MAP, 81 },
    { ID_VIEW_TERRAIN_ANIMATION, 82 },
    { ID_TOOLS_OPTIONS, 83 },
    { ID_FILE_EXPORT_TEXT, 84 },
    { ID_FILE_IMPORT_TEXT, 85 },
    { ID_EDIT_FIND_NEXT, 87 },
    { ID_EDIT_FIND_PREV, 88 },
    { ID_VIEW_ZOOM_OUT, 89 },
    { ID_VIEW_ZOOM_IN, 90 },
    { ID_VIEW_TOOLBAR, 91 },
    { ID_VIEW_STATUS_BAR, 92 },
    { ID_VIEW_REBAR, 93 },
    { ID_TOOLS_OBSTACLES, 94 },
    { ID_TOOLS_OBSTACLES_AREA_1X1, 95 },
    { ID_TOOLS_OBSTACLES_AREA_2X2, 96 },
    { ID_TOOLS_OBSTACLES_AREA_4X4, 97 },
    { ID_TOOLS_OBSTACLES_AREA_FILL, 98 },
    { ID_TOOLS_OBSTACLES_BORDERED_AREA_1X1, 99 },
    { ID_TOOLS_OBSTACLES_BORDERED_AREA_2X2, 100 },
    { ID_TOOLS_OBSTACLES_BORDERED_AREA_4X4, 101 },
    { ID_TOOLS_OBSTACLES_BORDERED_AREA_FILL, 102 },
    { ID_TOOLS_OBSTACLES_ERASE_1X1, 103 },
    { ID_TOOLS_OBSTACLES_ERASE_2X2, 104 },
    { ID_TOOLS_OBSTACLES_ERASE_4X4, 105 },
    { ID_TOOLS_OBSTACLES_ERASE_FILL, 106 },
    { ID_TOOLS_OBSTACLES_BORDERED_ERASE_1X1, 107 },
    { ID_TOOLS_OBSTACLES_BORDERED_ERASE_2X2, 108 },
    { ID_TOOLS_OBSTACLES_BORDERED_ERASE_4X4, 109 },
    { ID_TOOLS_OBSTACLES_BORDERED_ERASE_FILL, 110 },
    { ID_TOOLS_OBSTACLES_PLACE, 111 },
    { ID_TOOLS_RIVERS_ERASE, 112 },
    { ID_TOOLS_ROADS_ERASE, 113 }
};

// A command's status bar prompt and tool tip.
struct TCommandTexts {
    std::string m_prompt;
    std::string m_toolTip;
};

// A row's first cell is the prompt and its second, when there is one, the
// tool tip.
TCommandTexts getRowTexts(const TSpreadsheetResource& spreadsheet, i32 row)
{
    const TSpreadsheetResource::TStringVector& cells = spreadsheet.GetRow(row);
    return { cells[0], cells.size() > 1 ? cells[1] : "" };
}

// Every command's texts by command id, from "editrcmd.txt": each listed
// command's row, and for each player command the shared row's tool tip and its
// prompt with the player's colour.
std::map<i32, TCommandTexts> readCommandTexts()
{
    const TResourcePtr<TSpreadsheetResource> pSpreadsheet(ResourceManager::GetSpreadsheet("editrcmd.txt"));
    if (pSpreadsheet.get() == NULL)
        throw TRuntimeError("editrcmd.txt is missing");
    std::map<i32, TCommandTexts> texts;
    for (const TCommandRow& row : aCommandRows)
        texts[row.m_id] = getRowTexts(*pSpreadsheet.get(), row.m_row);
    const i32 aPlayerCommands[kNumPlayers] = { ID_PLAYERS_PLAYER1, ID_PLAYERS_PLAYER2, ID_PLAYERS_PLAYER3,
                                               ID_PLAYERS_PLAYER4, ID_PLAYERS_PLAYER5, ID_PLAYERS_PLAYER6,
                                               ID_PLAYERS_PLAYER7, ID_PLAYERS_PLAYER8 };
    const TCommandTexts playerTexts = getRowTexts(*pSpreadsheet.get(), kPlayerCommandRow);
    for (i32 player = 0; player < kNumPlayers; ++player)
        texts[aPlayerCommands[player]] = {
            TFormattedStdString(playerTexts.m_prompt.c_str(), akPlayerTraits[player].m_pColorName), playerTexts.m_toolTip
        };
    return texts;
}

const TCommandTexts& getCommandTexts(i32 id)
{
    static const std::map<i32, TCommandTexts> commandTexts = readCommandTexts();
    static const TCommandTexts none;
    const auto found = commandTexts.find(id);
    return found != commandTexts.end() ? found->second : none;
}

bool isRecentFileCommand(i32 command)
{
    return command >= ID_FILE_MRU_FILE1 && command < ID_FILE_MRU_FILE1 + TRecentFiles::s_kMaxFiles;
}

const char kLayoutKey[] = "SOFTWARE\\New World Computing\\Heroes of Might and Magic\xae III Map Editor\\Layout";
const char kToolBarEntry[] = "ToolBar";
const char kModeBarEntry[] = "ModeBar";
const char kStatusBarEntry[] = "StatusBar";
const char kWidthEntry[] = "Width";
const char kHeightEntry[] = "Height";
const char kMaximizedEntry[] = "Maximized";

u32 readLayout(platform::Settings settings, const char* name, u32 value)
{
    u32 size = sizeof(value);
    platform::readSetting(settings, name, &value, &size);
    return value;
}
}  // namespace

// Name the menus, add the bars and size the status panes. The
// object name pane starts hidden; the player and map size panes are as
// wide as their widest text and one average character:
//
//     +-------------------------+---------------+--------+-----------+
//     | prompt                  | object name   | Player | 144x144x2 |
//     +-------------------------+---------------+--------+-----------+
//      pane 0, the rest          1: 35 average   2: the   3: the map
//                                characters,     widest   size's form
//                                width 0 when    name
//                                hidden
TMainFrame::TMainFrame(TMapEditorApp* pApp)
    : MainWindow(kAppTitleStr, IDR_MAINFRAME, IDR_MAINFRAME),
      _m_pApp(pApp),
      _m_toolBar(addToolbar(IDR_MAINFRAME)),
      _m_modeBar(addToolbar(IDR_MODE_BAR))
{
    setMenuTexts(&menu());
    dropHelpTopics(&menu());
    _m_toolBar.setPictures(getToolbarPictures(IDR_MAINFRAME));
    _m_modeBar.setPictures(getToolbarPictures(IDR_MODE_BAR));
    const auto textWidth = [](const std::string& text) {
        return dialogs::Desktop::current().painter().textWidth(text) + 2 * dialogs::kCellWidth;
    };
    i32 playerWidth = textWidth(kPlayerNoneStr);
    for (i32 player = 0; player < kNumPlayers; ++player)
        playerWidth = std::max(playerWidth, textWidth(akPlayerTraits[player].m_pName));
    statusBar().addPane(0);
    statusBar().addPane(playerWidth);
    statusBar().addPane(textWidth("000x000x0"));
    onCommand(ID_VIEW_TOOLBAR, &TMainFrame::OnViewToolBar);
    onState(ID_VIEW_TOOLBAR, &TMainFrame::OnUpdateViewToolBar);
    onCommand(ID_VIEW_REBAR, &TMainFrame::OnViewModeBar);
    onState(ID_VIEW_REBAR, &TMainFrame::OnUpdateViewModeBar);
    onCommand(ID_VIEW_STATUS_BAR, &TMainFrame::OnViewStatusBar);
    onState(ID_VIEW_STATUS_BAR, &TMainFrame::OnUpdateViewStatusBar);
    _loadLayout();
}

TMainFrame::~TMainFrame()
{
    if (_m_pView != nullptr) {
        removeTarget(_m_pView->getEditTarget());
        removeTarget(*_m_pView);
    }
    _saveLayout();
}

// Create the map view, which reports to the frame's status bar.
void TMainFrame::createView(TMapDoc* pDocument)
{
    _m_pView.reset(new TMapView(pDocument, this));
    setContents(*_m_pView);
    addTarget(_m_pView->getEditTarget());
    addTarget(*_m_pView);
}

dialogs::WindowSize TMainFrame::loadWindowSize()
{
    dialogs::WindowSize size = { 1200, 900 };
    platform::Settings settings;
    if (!platform::openSettingsToRead(kLayoutKey, &settings))
        return size;
    // The bars of a smaller window would leave no room for the map.
    size.width = std::max<i32>(readLayout(settings, kWidthEntry, size.width), 400);
    size.height = std::max<i32>(readLayout(settings, kHeightEntry, size.height), 300);
    size.maximized = readLayout(settings, kMaximizedEntry, 0) != 0;
    platform::closeSettings(settings);
    return size;
}

void TMainFrame::saveWindowSize(const dialogs::WindowSize& size)
{
    platform::Settings settings;
    platform::createSettings(kLayoutKey, &settings);
    const u32 maximized = size.maximized;
    platform::writeNumber(settings, kWidthEntry, &size.width);
    platform::writeNumber(settings, kHeightEntry, &size.height);
    platform::writeNumber(settings, kMaximizedEntry, &maximized);
    platform::closeSettings(settings);
}

void TMainFrame::_loadLayout()
{
    platform::Settings settings;
    if (!platform::openSettingsToRead(kLayoutKey, &settings))
        return;
    _m_toolBar.show(readLayout(settings, kToolBarEntry, 1) != 0);
    _m_modeBar.show(readLayout(settings, kModeBarEntry, 1) != 0);
    statusBar().show(readLayout(settings, kStatusBarEntry, 1) != 0);
    platform::closeSettings(settings);
}

void TMainFrame::_saveLayout()
{
    platform::Settings settings;
    platform::createSettings(kLayoutKey, &settings);
    const auto write = [settings](const char* name, bool bShown) {
        const u32 shown = bShown;
        platform::writeNumber(settings, name, &shown);
    };
    write(kToolBarEntry, _m_toolBar.isVisible());
    write(kModeBarEntry, _m_modeBar.isVisible());
    write(kStatusBarEntry, statusBar().isVisible());
    platform::closeSettings(settings);
}

// The recent files stand in the place of the menu's one line for them, each
// with its number to press:
//
//     Import Text...
//     ----------------
//     1 Arrogance.h3m
//     2 New.h3m
//     ----------------
//     Exit
void TMainFrame::showRecentFiles(const std::vector<std::string>& pathNames)
{
    std::vector<dialogs::MenuItem>& items = menu().submenu(0).items();
    const auto isRecent = [](const dialogs::MenuItem& item) { return isRecentFileCommand(item.command); };
    const size_t first = std::find_if(items.begin(), items.end(), isRecent) - items.begin();
    items.erase(std::remove_if(items.begin(), items.end(), isRecent), items.end());
    std::vector<std::string> texts;
    for (const std::string& pathName : pathNames)
        texts.push_back("&" + std::to_string(texts.size() + 1) + " " + getPathText(pathName));
    if (texts.empty())
        texts.push_back(SFileMenuText::kRecentFileStr);
    for (size_t number = 0; number < texts.size(); ++number) {
        dialogs::MenuItem item;
        item.command = ID_FILE_MRU_FILE1 + static_cast<i32>(number);
        item.text = texts[number];
        items.insert(items.begin() + first + number, std::move(item));
    }
}

void TMainFrame::showDocumentName(const std::string& name)
{
    setTitle(name + " - " + kAppTitleStr);
}

// The object name pane gets its width back.
void TMainFrame::showObjectName()
{
    statusBar().panes()[1].width = 35 * dialogs::kCellWidth;
}

void TMainFrame::hideObjectName()
{
    statusBar().panes()[1] = {};
}

void TMainFrame::setObjectName(const std::string& name)
{
    statusBar().setText(1, name);
}

void TMainFrame::setCurPlayer(TPlayer player)
{
    statusBar().setText(2, player != ePlayerNone ? akPlayerTraits[player].m_pName : kPlayerNoneStr);
}

// Width x height x levels, as 72x72x2.
void TMainFrame::setMapSize(u32 width, u32 height, bool bTwoLayer)
{
    statusBar().setText(3, TFormattedStdString("%dx%dx%d", width, height, bTwoLayer ? 2 : 1));
}

std::string TMainFrame::prompt(i32 command) const
{
    return getCommandTexts(isRecentFileCommand(command) ? i32{ ID_FILE_MRU_FILE1 } : command).m_prompt;
}

std::string TMainFrame::tip(i32 command) const
{
    return getCommandTexts(command).m_toolTip;
}

bool TMainFrame::onClose()
{
    return _m_pApp->OnClose();
}

i32 TMainFrame::onIdle()
{
    return _m_pApp->OnIdle();
}

void TMainFrame::onDropFile(const std::string& name)
{
    _m_pApp->OnDropFile(name);
}

void TMainFrame::OnViewToolBar()
{
    _m_toolBar.show(!_m_toolBar.isVisible());
}

void TMainFrame::OnUpdateViewToolBar(dialogs::CommandState& state)
{
    state.checked = _m_toolBar.isVisible();
}

void TMainFrame::OnViewModeBar()
{
    _m_modeBar.show(!_m_modeBar.isVisible());
}

void TMainFrame::OnUpdateViewModeBar(dialogs::CommandState& state)
{
    state.checked = _m_modeBar.isVisible();
}

void TMainFrame::OnViewStatusBar()
{
    statusBar().show(!statusBar().isVisible());
}

void TMainFrame::OnUpdateViewStatusBar(dialogs::CommandState& state)
{
    state.checked = statusBar().isVisible();
}
