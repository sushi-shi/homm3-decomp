// The map editor's entry: the window, the data and the application. A failure
// that nothing in the editor handles is reported and ends it.
#include <exception>
#include <filesystem>

#include "Dialogs/Desktop.h"
#include "Dialogs/Layout.h"
#include "Dialogs/WindowPainter.h"
#include "Platform/File.h"
#include "Platform/Notice.h"
#include "Platform/Program.h"
#include "Editor/EditorSettings.h"
#include "Editor/MapEditor.h"
#include "Editor/ProgramPictures.h"
#include "Editor/Resources.h"
#include "Editor/resource.h"
#include "Editor/SplashWnd.h"

namespace fs = std::filesystem;

std::string DefaultSettings()
{
    return MapEditorSettings{}.toToml();
}

i32 EditorMain(const std::vector<utf8::Text>& arguments)
{
    try {
        const std::unique_ptr<dialogs::WindowPainter> pPainter =
            dialogs::openWindow("Heroes of Might and Magic III Map Editor", TMainFrame::loadWindowSize(),
                                dialogs::roomForDialogs(kMapEditorResources));
        dialogs::Desktop desktop(*pPainter, kMapEditorResources);
        TMapEditorApp::openData();
        pPainter->setIcon(getProgramIcon());
        TSplashWnd splash(getSplashPicture());
        TMapEditorApp::loadData();
        TMapEditorApp app;
        // A path that begins at the folder where the player is.
        app.InitInstance(arguments.empty() ? "" : platform::gamePathOf(
                             utf8::Text::fromBytes(fs::absolute(fs::u8path(arguments.front().bytes())).lexically_normal().u8string())));
        splash.close(IDOK);
        app.Run();
        TMainFrame::saveWindowSize(pPainter->size());
        return 0;
    } catch (const std::exception& e) {
        platform::showNotice(nullptr, utf8::View::parse(e.what()), kMapEditorResources.string(IDS_FATAL_ERROR), platform::noticeError);
        return 1;
    }
}
