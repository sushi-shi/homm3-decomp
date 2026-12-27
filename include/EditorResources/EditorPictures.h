// The toolbars' pictures, the cursors and the icons of the two editors. They
// are the original's artwork, so they are read at run time from the player's
// own h3maped.exe and h3ccmped.exe, which lie beside the game. An editor
// that gets a Problem in their place shows buttons with words.
//
//     auto result = installedPictures(mapEditorProgram());
//     if (auto* pictures = std::get_if<EditorPictures>(&result))
//         ... pictures->toolbars.at(IDR_MAINFRAME) ...
//     else
//         ... std::get<Problem>(result).text ...
#ifndef HOMM3_EDITORRESOURCES_EDITORPICTURES_H
#define HOMM3_EDITORRESOURCES_EDITORPICTURES_H

#include "EditorResources/Picture.h"
#include "EditorResources/ProgramFile.h"

#include <map>
#include <string>
#include <vector>

namespace editorresources {

// What an editor takes from its program: the number of each resource, as in
// the editor's resource.h, and the name of its file in the original's
// resource script.
struct PictureFile {
    i32 id;
    const char* file;
};

struct ToolbarFile {
    i32 id;
    const char* file;
    i32 buttons;
};

// The pictures of a toolbar's buttons stand side by side in one picture. The
// gaps between the buttons have none.
enum { kButtonWidth = 16, kButtonHeight = 15 };

struct EditorProgram {
    const char* file;
    // Of GOG's Complete 4.0.
    size_t size;
    const char* sha256;

    std::vector<ToolbarFile> toolbars;
    // Drawn as they are.
    std::vector<PictureFile> bitmaps;
    // Drawn without the color of their top left pixel.
    std::vector<PictureFile> cutOuts;
    std::vector<PictureFile> cursors;
    std::vector<PictureFile> icons;
};

const EditorProgram& mapEditorProgram();
const EditorProgram& campaignEditorProgram();

enum class Build {
    Gog,    // the file of GOG's Complete 4.0
    Signed, // the same program with a signature, as Steam has it
    Other
};

// By the numbers of the resources. Every picture that the EditorProgram names
// is here.
struct EditorPictures {
    Build build;
    // Without MFC's button color, the light gray around the drawings.
    std::map<i32, Picture> toolbars;
    std::map<i32, Picture> bitmaps; // the cut-outs too
    std::map<i32, Cursor> cursors;
    std::map<i32, Icon> icons;
};

// From the program in the folder of the installed game, found as the game
// finds its own files (Platform/File.h).
Result<EditorPictures> installedPictures(const EditorProgram& program);

// From the bytes of the program's file.
Result<EditorPictures> readPictures(const EditorProgram& program, std::vector<u8> file);

}

#endif
