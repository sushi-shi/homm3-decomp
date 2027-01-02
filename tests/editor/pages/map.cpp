// Plays pages/map.steps in the map editor:
//
//     homm3_editor_page_map map.steps map-editor.toml PICTURES
//
// HOMM3_DATA names the installed game and HOMM3_USER_DATA the player's folder,
// which begins empty but for the settings.
#include "steps.h"

#include "../../../src/Platform/Host.h"

#include "Editor/MapEditor.h"
#include "Editor/Resources.h"

i32 main(i32 argc, char** argv)
{
    if (argc != 4)
        return 2;
    if (platform::host::environment("HOMM3_DATA").empty()) {
        std::printf("skipped: name an installed game (HOMM3_DATA)\n");
        return 77;
    }
    const std::filesystem::path player = platform::host::environment("HOMM3_USER_DATA");
    std::filesystem::remove_all(player);
    std::filesystem::create_directories(player);
    std::filesystem::copy_file(argv[2], player / "map-editor.toml");
    if (!platform::host::startup(platform::host::Program::Editor))
        return 1;
    return steps::play(argv[1], argv[3], kMapEditorResources, [] {
        TMapEditorApp::openData();
        TMapEditorApp::loadData();
        TMapEditorApp app;
        app.InitInstance("");
        app.Run();
    });
}
