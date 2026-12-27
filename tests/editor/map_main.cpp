// Starts the editor without a window and runs one of the tests of its model.
#include "map_test.h"

#include <cstdio>
#include <cstdlib>
#include <exception>

#include "../../src/Platform/Host.h"
#include "Editor/EditorData.h"
#include "Editor/ObjectSpecializations.h"

namespace map_test {

namespace {

void run(const std::string& test, const std::string& expected)
{
    if (test == "basics") {
        basics();
        return;
    }
    openEditorData(".\\");
    loadEditorTables();
    // Every run hands out the same link ids.
    TLinkableObject::s_nextLinkID = 1;
    check(!installedMaps().empty(), "the game has maps");
    if (test == "roundtrip")
        roundTrip();
    else if (test == "validation")
        validation(expected);
    else if (test == "texts")
        texts();
    else if (test == "document")
        document();
    else if (test == "random")
        randomMaps();
    else if (test == "drawing")
        drawing();
    else
        fail("no test %s", test.c_str());
}

}

}

i32 main(i32 argc, char** argv)
{
    const char* data = std::getenv("HOMM3_DATA");
    if (!data || !*data) {
        std::printf("skipped: no installed game (HOMM3_DATA)\n");
        return 77;
    }
    if (argc < 2 || !platform::host::startup())
        return 2;
    try {
        map_test::run(argv[1], argc > 2 ? argv[2] : "");
    } catch (const std::exception& error) {
        map_test::fail("%s", error.what());
    }
    std::printf("%d failures\n", map_test::failures());
    platform::host::shutdown();
    return map_test::failures() ? 1 : 0;
}
