// Asks the player for a file and waits for the answer. The system's own
// dialog opens where it has one, and else one of this library, which the
// tests use too:
//
//     +- Save As -----------------------------+
//     | /home/gem/.local/share/homm3/Maps     |   the folder
//     | +-----------------------------------+ |
//     | | [..]                              | |   folders, then the files that
//     | | [Old]                             | |   the filter lets through
//     | | Gem.h3c                           | |
//     | +-----------------------------------+ |
//     | [ Gelu.h3c                          ] |   a name, or a whole path
//     | [ Heroes 3 Campaign Files (*.h3c) v ] |
//     |                   [  OK  ] [Cancel]   |
//     +---------------------------------------+
//
// Paths are the system's own, in UTF-8. The other texts are in the code page.
#ifndef HOMM3_DIALOGS_FILEDIALOG_H
#define HOMM3_DIALOGS_FILEDIALOG_H

#include "fixed_ints.h"

#include <optional>
#include <string>
#include <vector>

namespace dialogs {

struct FileFilter {
    std::string text;
    std::string extension; // "h3c", or "" for every file
};
// The editors' texts have a filter in one piece: "Text Files (*.txt)\n.txt".
FileFilter filterOf(const std::string& text);

struct FileQuestion {
    // A file to open must be there. One to save takes the first filter's
    // extension if it is typed without any, and the player is asked before it
    // replaces another.
    enum class Purpose : u8 { Open, Save };
    Purpose purpose = Purpose::Open;
    std::string title;
    std::vector<FileFilter> filters;
    std::string folder;
    // The name of the file to begin with, as the system has it, "" for none.
    std::string name;
};

// How the system's own dialog ended (Painter::showFileDialog).
struct FileAnswer {
    enum class Result : u8 { Chosen, Cancelled, NoDialog };
    Result result = Result::NoDialog;
    std::string path;
};

// The path of the file, or nothing if the player gave up.
std::optional<std::string> askForFile(const FileQuestion& question);

// A path or a name in the code page, "?" for what that lacks, and back.
std::string textOfPath(const std::string& path);
std::string pathOfText(const std::string& text);

}

#endif
