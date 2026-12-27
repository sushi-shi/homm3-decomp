// The map editor's entry: the window, the data and the application. A failure
// that nothing in the editor handles is reported and ends it.
#include <exception>

#include "Dialogs/Desktop.h"
#include "Dialogs/WindowPainter.h"
#include "Platform/File.h"
#include "Platform/Notice.h"
#include "Platform/Program.h"
#include "Editor/MapEditor.h"
#include "Editor/ProgramPictures.h"
#include "Editor/Resources.h"
#include "Editor/resource.h"

i32 EditorMain(const std::vector<std::string>& arguments)
{
    try {
        const std::unique_ptr<dialogs::WindowPainter> pPainter =
            dialogs::openWindow("Heroes of Might and Magic III Map Editor", TMainFrame::loadWindowSize());
        dialogs::Desktop desktop(*pPainter, kMapEditorResources);
        TMapEditorApp::loadData();
        pPainter->setIcon(getProgramIcon());
        TMapEditorApp app;
        app.InitInstance(arguments.empty() ? "" : platform::pathFromSystem(arguments.front()));
        app.Run();
        TMainFrame::saveWindowSize(pPainter->size());
        return 0;
    } catch (const std::exception& e) {
        platform::showNotice(nullptr, e.what(), kMapEditorResources.string(IDS_FATAL_ERROR), platform::noticeError);
        return 1;
    }
}
