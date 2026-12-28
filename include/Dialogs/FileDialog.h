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
// In a page of a browser (Painter::isInPage) the program has a folder of its
// own, and the dialog has one more button: to open a file of the computer,
// which comes into that folder first, or to save the file there and download
// it too.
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
    // A file to open must be there. One to save gets the first filter's
    // extension if it is typed without it, and the player is asked before it
    // replaces another.
    enum class Purpose : u8 { Open, Save };
    Purpose purpose = Purpose::Open;
    std::string title;
    std::vector<FileFilter> filters;
    std::string folder;
    // The name of the file to begin with, as the system has it, "" for none.
    std::string name;
    // Folders that the library's dialog goes to at once, by their names. The
    // first is the player's own. In a page the files from the computer go there.
    struct Place {
        std::string name;
        std::string folder;
    };
    std::vector<Place> places;
    const std::string& ownFolder() const { return places.empty() ? folder : places.front().folder; }
};

// How the system's own dialog ended (Painter::showFileDialog).
struct FileAnswer {
    enum class Result : u8 { Chosen, Cancelled, NoDialog };
    Result result = Result::NoDialog;
    std::string path;
};

// The path of the file, or nothing if the player gave up. Who asked for a file to
// save says when it is written, for a player who wants to download it.
std::optional<std::string> askForFile(const FileQuestion& question);
void fileWritten(const std::string& path);

// The path to open for a file that was let go over the window: its own, or in a
// page that of its copy in the player's folder. Nothing if the player rather
// keeps another file of this name.
std::optional<std::string> ownFile(const std::string& path, const std::string& folder);
// Whether a file of the computer has just taken the place of this one, so that a
// program that has it open must read it again. True once.
bool wasReplaced(const std::string& path);

// A path or a name in the code page, "?" for what that lacks, and back.
std::string textOfPath(const std::string& path);
std::string pathOfText(const std::string& text);
// The path for the player to read, in the code page. In a page this is the
// file's name, as the folders there mean nothing to the player.
std::string shownPath(const std::string& path);

}

#endif
