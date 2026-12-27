// The tests of the map editor's model on the maps of an installed game
// (docs/editors.md). map_test.cpp starts the editor without a window, also
// for the tests of its dialogs, and map_main.cpp runs one of these:
//
//     homm3_editor_maps basics
//     homm3_editor_maps roundtrip | validation <expected> | texts | document
//                       | random | drawing
//
// Only basics runs without the installed game.
#ifndef HOMM3_TESTS_EDITOR_MAP_TEST_H
#define HOMM3_TESTS_EDITOR_MAP_TEST_H

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "fixed_ints.h"
#include "Editor/GameMap.h"

namespace map_test {

// Whether this build has the fixes of docs/optional-fixes.md. The tests that
// show a mistake of the original then show that it is gone.
constexpr bool kFixesBugs = HOMM3_FIX_BUGS != 0;

// The names of the installed scenarios and of the tutorial, which is a map
// file too. The tests give the maps they save other extensions.
const std::vector<std::string>& installedMaps();
// The game path of one of them.
std::string mapPath(const std::string& name);

// A map file's bytes, and what they are before gzip.
std::string packedBytes(const std::string& name);
std::string unpackedBytes(const std::string& name);
std::string unpack(const std::string& packed);
std::string unpackedBytes(const TGameMap& map);

// The map without a document.
std::auto_ptr<TGameMap> load(const std::string& name);

// A map inside a campaign of the two archives, packed, and what to call it.
struct CampaignMap {
    std::string name;
    std::string data;
};
std::vector<CampaignMap> campaignMaps();
std::auto_ptr<TGameMap> load(const CampaignMap& map);

// Prints a line and makes the test fail.
void fail(const char* format, ...);
// Fails with the text unless the condition holds.
void check(bool condition, const std::string& text);
// Fails and names the first difference unless the bytes are the same.
void checkSame(const std::string& expected, const std::string& actual, const std::string& text);

// Opens the archives and loads the editor's texts and tables.
void startEditor();
// Runs a test and returns the program's exit status, 77 without an installed
// game.
i32 runTest(const std::function<void()>& test);

void basics();
void roundTrip();
void validation(const std::string& expectedPath);
void texts();
void document();
void randomMaps();
void drawing();

}

#endif
