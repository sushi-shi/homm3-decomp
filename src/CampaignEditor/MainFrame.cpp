// The campaign editor's main frame. CmpEdCmd.txt gives each command its
// status bar prompt (column 0) and its tool tip (column 1), one row per
// command.
#include "CampaignEditor/common.h"

#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "CampaignEditor/CampaignDoc.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/MainFrame.h"
#include "CampaignEditor/resource.h"
#include "Platform/File.h"
#include "Platform/Folder.h"

static void setMainMenuText(dialogs::Menu& menu)
{
    menu.setTexts({ SMainMenuText::kFileStr, SMainMenuText::kEditStr, SMainMenuText::kHelpStr });
}

// The words for the recent files stand in the place of the first one. The
// others have none of their own.
static void setFileMenuText(dialogs::Menu& menu)
{
    menu.setTexts({ SFileMenuText::kNewStr, SFileMenuText::kOpenStr, SFileMenuText::kSaveStr, SFileMenuText::kSaveAsStr,
                    SFileMenuText::kExportTextStr, SFileMenuText::kImportTextStr, SFileMenuText::kRefreshMapsStr,
                    SFileMenuText::kExportScenarioMapsStr, SFileMenuText::kRecentFileStr, "", "", "",
                    SFileMenuText::kExitStr });
}

static void setEditMenuText(dialogs::Menu& menu)
{
    menu.setTexts({ SEditMenuText::kCampaignPropertiesStr, SEditMenuText::kScenarioPropertiesStr });
}

static void setHelpMenuText(dialogs::Menu& menu)
{
    menu.setTexts({ SHelpMenuText::kAboutCampaignEditorStr });
}

// A command's row in CmpEdCmd.txt.
struct TCommandRow {
    i32 m_id;
    i32 m_row;
};

static const TCommandRow akCommandRows[] = {
    { ID_FILE_NEW, 3 },
    { ID_FILE_OPEN, 4 },
    { ID_FILE_SAVE, 5 },
    { ID_FILE_SAVE_AS, 6 },
    { ID_APP_ABOUT, 7 },
    { ID_APP_EXIT, 8 },
    { ID_FILE_MRU_FILE1, 11 },
    { ID_FILE_MRU_FILE1 + 1, 11 },
    { ID_FILE_MRU_FILE1 + 2, 11 },
    { ID_FILE_MRU_FILE1 + 3, 11 },
    { ID_FILE_REFRESH_SCENARIO_MAPS, 18 },
    { ID_FILE_EXPORT_SCENARIO_MAPS, 19 },
    { ID_CAMPAIGN_PROPERTIES, 20 },
    { ID_SCENARIO_PROPERTIES, 21 },
    { ID_FILE_EXPORT_TEXT, 22 },
    { ID_FILE_IMPORT_TEXT, 23 }
};

// The panes of the status bar show the prompt and, in 30 letters, the
// region's name.
enum { kScenarioPaneWidth = 30 * dialogs::kCellWidth };

TMainFrame::TMainFrame(TClient* pClient, TCampaignDoc* pDocument, const dialogs::Image& toolBarPictures)
    : MainWindow(kAppTitleStr, IDR_MAINFRAME, IDR_MAINFRAME), _m_pClient(pClient), _m_pDocument(pDocument), _m_view(pDocument, this)
{
    onCommand(ID_APP_EXIT, &TMainFrame::OnAppExit);
    addTarget(_m_view.getMapWnd());
    addTarget(_m_view);
    addTarget(*_m_pDocument);
    setContents(_m_view);

    TResourcePtr<TSpreadsheetResource> pSpreadsheet(ResourceManager::GetSpreadsheet("CmpEdCmd.txt"));
    if (pSpreadsheet.get() == NULL)
        throw TRuntimeError();
    for (const TCommandRow& commandRow : akCommandRows) {
        const TSpreadsheetResource::TStringVector& cells = pSpreadsheet->GetRow(commandRow.m_row);
        _m_commandTexts[commandRow.m_id] = { cells[0], cells.size() > 1 ? cells[1] : "" };
    }

    setMainMenuText(menu());
    setFileMenuText(menu().submenu(0));
    setEditMenuText(menu().submenu(1));
    setHelpMenuText(menu().submenu(2));
    addToolbar(IDR_MAINFRAME).setPictures(toolBarPictures);
    statusBar().addPane(kScenarioPaneWidth);
}

utf8::Text TMainFrame::title() const
{
    return _m_pDocument->GetTitle() + " - " + kAppTitleStr;
}

void TMainFrame::setScenarioName(const utf8::Text& name)
{
    statusBar().setText(1, name);
}

utf8::Text TMainFrame::prompt(i32 id) const
{
    const auto it = _m_commandTexts.find(id);
    return it != _m_commandTexts.end() ? it->second.first : utf8::Text();
}

utf8::Text TMainFrame::tip(i32 id) const
{
    const auto it = _m_commandTexts.find(id);
    return it != _m_commandTexts.end() ? it->second.second : utf8::Text();
}

bool TMainFrame::onClose()
{
    return _m_pDocument->SaveModified();
}

void TMainFrame::onFileDropped(const utf8::Text& path)
{
    if (const optional<utf8::Text> pathName = dialogs::ownFile(path, platform::playersFolder("Maps")))
        _m_pClient->OpenDocumentFile(platform::gamePathOf(*pathName));
}

bool TMainFrame::hasChanges() const
{
    return _m_pDocument->IsModified();
}

void TMainFrame::OnAppExit()
{
    if (onClose())
        close();
}
