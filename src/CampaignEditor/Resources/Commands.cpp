// The campaign editor's menus, shortcuts, toolbars and strings, converted from its
// original Win32 resource script (CampaignEditor.rc) and edited by hand from now on.
// The words of the menus come at run time from the editor's text file.
#include "CampaignEditor/Resources.h"
#include "CampaignEditor/resource.h"
#include "Dialogs/StandardIds.h"

using namespace dialogs;

namespace {

const MenuItemTemplate kMenu128[] = {
    { 0, MenuItemKind::Submenu, 0 },
        { 1, MenuItemKind::Command, ID_FILE_NEW },
        { 1, MenuItemKind::Command, ID_FILE_OPEN },
        { 1, MenuItemKind::Command, ID_FILE_SAVE },
        { 1, MenuItemKind::Command, ID_FILE_SAVE_AS },
        { 1, MenuItemKind::Separator, 0 },
        { 1, MenuItemKind::Command, ID_FILE_EXPORT_TEXT },
        { 1, MenuItemKind::Command, ID_FILE_IMPORT_TEXT },
        { 1, MenuItemKind::Separator, 0 },
        { 1, MenuItemKind::Command, ID_FILE_REFRESH_SCENARIO_MAPS },
        { 1, MenuItemKind::Command, ID_FILE_EXPORT_SCENARIO_MAPS },
        { 1, MenuItemKind::Separator, 0 },
        { 1, MenuItemKind::Command, ID_FILE_MRU_FILE1 },
        { 1, MenuItemKind::Command, ID_FILE_MRU_FILE1 + 1 },
        { 1, MenuItemKind::Command, ID_FILE_MRU_FILE1 + 2 },
        { 1, MenuItemKind::Command, ID_FILE_MRU_FILE1 + 3 },
        { 1, MenuItemKind::Separator, 0 },
        { 1, MenuItemKind::Command, ID_APP_EXIT },
    { 0, MenuItemKind::Submenu, 0 },
        { 1, MenuItemKind::Command, ID_CAMPAIGN_PROPERTIES },
        { 1, MenuItemKind::Command, ID_SCENARIO_PROPERTIES },
    { 0, MenuItemKind::Submenu, 0 },
        { 1, MenuItemKind::Command, ID_APP_ABOUT },
};

const MenuItemTemplate kMenu151[] = {
    { 0, MenuItemKind::Command, ID_SCENARIO_PROPERTIES },
};

const MenuTemplate kMenus[] = {
    { IDR_MAINFRAME, "IDR_MAINFRAME", kMenu128 },
    { IDR_SCENARIO_MENU, "IDR_SCENARIO_MENU", kMenu151 },
};

const ShortcutTemplate kShortcuts128[] = {
    { { Key('E'), kControl }, ID_FILE_EXPORT_SCENARIO_MAPS },
    { { Key('N'), kControl }, ID_FILE_NEW },
    { { Key('O'), kControl }, ID_FILE_OPEN },
    { { Key('R'), kControl }, ID_FILE_REFRESH_SCENARIO_MAPS },
    { { Key('S'), kControl }, ID_FILE_SAVE },
    { { Key::Enter, 0 }, ID_SCENARIO_PROPERTIES },
    { { Key::Enter, kControl }, ID_CAMPAIGN_PROPERTIES },
};

const ShortcutsTemplate kShortcuts[] = {
    { IDR_MAINFRAME, "IDR_MAINFRAME", kShortcuts128 },
};

const i32 kToolbar128[] = {
    ID_FILE_NEW,
    ID_FILE_OPEN,
    ID_FILE_SAVE,
    0,
    ID_SCENARIO_PROPERTIES,
};

const ToolbarTemplate kToolbars[] = {
    { IDR_MAINFRAME, "IDR_MAINFRAME", 16, 15, kToolbar128 },
};

const StringTemplate kStrings[] = {
    { IDR_MAINFRAME, "\n\nh3camp\n\n.h3c\nHeroes3CampaignEditor.Document\n" },
    { IDS_FATAL_ERROR, "Fatal run-time error!" },
};

}

const Resources kCampaignEditorResources = {
    kCampaignEditorDialogs, kMenus, kShortcuts, kToolbars, kStrings
};
