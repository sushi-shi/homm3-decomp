// Asks the player for a file: with the system's own dialog where there is
// one, or else for the path in an edit.
#ifndef HOMM3_DIALOGS_FILEDIALOG_H
#define HOMM3_DIALOGS_FILEDIALOG_H

#include "fixed_ints.h"

#include <optional>
#include <string>
#include <vector>

namespace dialogs {

struct FileKind {
    std::string name;      // "Heroes III Maps", in the texts' code page
    std::string extension; // "h3m"
};

struct FileQuestion {
    enum class Purpose : u8 { Open, Save };

    Purpose purpose;
    std::string title;
    FileKind kind;
    // Where the dialog starts, as the system spells it: a folder, or a folder
    // and the name offered for the file.
    std::string start;
};

// What a painter's dialog says about it.
struct FileAnswer {
    enum class Result : u8 { Chosen, Cancelled, NoDialog };

    Result result;
    std::string path;
};

// Waits for the answer: the path as the system spells it, or nothing. A path
// to save at gets the extension if it has none, and an old file is replaced
// only if the player says so.
std::optional<std::string> askForFile(const FileQuestion& question);

}

#endif
