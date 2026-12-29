#ifndef HOMM3_ERA_FILE_WINDOW_H
#define HOMM3_ERA_FILE_WINDOW_H
#include <string>

// NewDlg_ChooseFile of "wog native dialogs.era": the window that asks for a file with WoG's
// options.
namespace Era {
struct FileQuestion {
    std::string title, description;
    std::string folder, name;       // what it shows first
    std::string extension;          // "dat". Every name gets it
};
// "path" is the chosen file. The question keeps the folder and the name.
bool askFile(FileQuestion& question, std::string& path);
}
#endif
