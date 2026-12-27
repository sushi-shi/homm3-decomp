// The pictures of the installed h3maped.exe in the forms that the windows
// take.
#include "Editor/ProgramPictures.h"

#include <map>
#include <variant>

#include "EditorResources/EditorPictures.h"
#include "Platform/Report.h"
#include "Editor/GUIGameObject.h"
#include "Editor/T16bppPalette.h"
#include "Editor/resource.h"

namespace {
std::map<i32, dialogs::Image> toolbarPictures;
std::map<i32, dialogs::Cursor> cursors;
std::map<i32, T16bppBitmap> bitmaps;
std::vector<dialogs::Image> icon;

dialogs::Image toImage(const editorresources::Picture& picture)
{
    return { picture.width, picture.height, picture.pixels };
}

// A cut-out's transparent pixels get the color that its top left pixel has
// here, which none of the others may have.
//
//     . . # .      . transparent -> 0x7c1f, a pink that no picture of the
//     . # # .        program has
T16bppBitmap toBitmap(const editorresources::Picture& picture)
{
    const u16 kTransparent = 0x7c1f;
    T16bppBitmap bitmap(picture.width, picture.height);
    for (i32 y = 0; y < picture.height; ++y)
        for (i32 x = 0; x < picture.width; ++x) {
            const u32 pixel = picture.pixels[y * picture.width + x];
            const TRGB color = { static_cast<u8>(pixel), static_cast<u8>(pixel >> 8), static_cast<u8>(pixel >> 16) };
            bitmap.getLine(y)[x] = pixel >> 24 ? T16bppPalette::rgbToEntry(color) : kTransparent;
        }
    return bitmap;
}

T16bppBitmap makeBlank()
{
    T16bppBitmap bitmap(1, 1);
    bitmap.fillRect(0, 0, 1, 1, 0);
    return bitmap;
}
}

void loadProgramPictures()
{
    using namespace editorresources;
    const Result<EditorPictures> result = installedPictures(mapEditorProgram());
    if (const EditorPictures* pPictures = std::get_if<EditorPictures>(&result)) {
        for (const auto& [id, picture] : pPictures->toolbars)
            toolbarPictures[id] = toImage(picture);
        for (const auto& [id, picture] : pPictures->bitmaps)
            bitmaps[id] = toBitmap(picture);
        for (const auto& [id, cursor] : pPictures->cursors)
            cursors[id] = { dialogs::Cursor::Shape::Picture, toImage(cursor.picture), { cursor.hotspotX, cursor.hotspotY } };
        for (const Picture& picture : pPictures->icons.at(IDR_MAINFRAME))
            icon.push_back(toImage(picture));
    } else {
        platform::noteOnce("the editor's pictures", std::get<Problem>(result).text.c_str());
    }
    setCheckMarks(getProgramBitmap(IDB_CHECK_MARK), getProgramBitmap(IDB_CHECK_MARK_SMALL));
}

const dialogs::Image& getToolbarPictures(i32 id)
{
    static const dialogs::Image none;
    const auto found = toolbarPictures.find(id);
    return found != toolbarPictures.end() ? found->second : none;
}

const dialogs::Cursor& getProgramCursor(i32 id)
{
    static const dialogs::Cursor arrow;
    const auto found = cursors.find(id);
    return found != cursors.end() ? found->second : arrow;
}

const std::vector<dialogs::Image>& getProgramIcon()
{
    return icon;
}

const T16bppBitmap& getProgramBitmap(i32 id)
{
    static const T16bppBitmap blank = makeBlank();
    const auto found = bitmaps.find(id);
    return found != bitmaps.end() ? found->second : blank;
}
