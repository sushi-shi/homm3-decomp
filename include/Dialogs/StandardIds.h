// The numbers every dialog and menu shares: the answers of a dialog, which
// are also the ids of the buttons that give them, and the commands that both
// editors name alike. The rest is in each editor's resource.h.
#ifndef HOMM3_DIALOGS_STANDARDIDS_H
#define HOMM3_DIALOGS_STANDARDIDS_H

enum {
    IDC_STATIC = -1,
    IDOK = 1,
    IDCANCEL = 2,
    IDYES = 6,
    IDNO = 7
};

enum {
    ID_FILE_NEW = 0xE100,
    ID_FILE_OPEN = 0xE101,
    ID_FILE_SAVE = 0xE103,
    ID_FILE_SAVE_AS = 0xE104,
    // The first of the recent files.
    ID_FILE_MRU_FILE1 = 0xE110,
    ID_EDIT_COPY = 0xE122,
    ID_EDIT_CUT = 0xE123,
    ID_EDIT_FIND = 0xE124,
    ID_EDIT_PASTE = 0xE125,
    ID_EDIT_UNDO = 0xE12B,
    ID_EDIT_REDO = 0xE12C,
    ID_APP_ABOUT = 0xE140,
    ID_APP_EXIT = 0xE141,
    ID_HELP_FINDER = 0xE143,
    ID_CONTEXT_HELP = 0xE145,
    ID_HELP = 0xE146,
    ID_NEXT_PANE = 0xE150,
    ID_PREV_PANE = 0xE151,
    ID_VIEW_TOOLBAR = 0xE800,
    ID_VIEW_STATUS_BAR = 0xE801,
    ID_VIEW_REBAR = 0xE804
};

#endif
