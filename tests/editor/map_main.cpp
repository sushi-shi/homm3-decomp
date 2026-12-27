// Runs one of the tests of the map editor's model (map_test.h).
#include "map_test.h"

namespace {

void run(const std::string& test, const std::string& expected)
{
    if (test == "basics") {
        map_test::basics();
        return;
    }
    map_test::startEditor();
    if (test == "roundtrip")
        map_test::roundTrip();
    else if (test == "validation")
        map_test::validation(expected);
    else if (test == "texts")
        map_test::texts();
    else if (test == "document")
        map_test::document();
    else if (test == "random")
        map_test::randomMaps();
    else if (test == "drawing")
        map_test::drawing();
    else
        map_test::fail("no test %s", test.c_str());
}

}

i32 main(i32 argc, char** argv)
{
    if (argc < 2)
        return 2;
    return map_test::runTest([&] { run(argv[1], argc > 2 ? argv[2] : ""); });
}
