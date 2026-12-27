// The tests of the map editor's model on the maps of an installed game
// (docs/editors.md). map_main.cpp starts the editor without a window and
// runs one of them:
//
//     homm3_editor_maps basics
//     homm3_editor_maps roundtrip | validation <expected> | texts | document
//                       | random | drawing
//
// Only basics runs without the installed game.
#ifndef HOMM3_TESTS_EDITOR_MAP_TEST_H
#define HOMM3_TESTS_EDITOR_MAP_TEST_H

#include <memory>
#include <string>
#include <vector>

#include "fixed_ints.h"
#include "Editor/GameMap.h"

namespace map_test {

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

// Prints a line and makes the test fail.
void fail(const char* format, ...);
i32 failures();
// Fails with the text unless the condition holds.
void check(bool condition, const std::string& text);
// Fails and names the first difference unless the bytes are the same.
void checkSame(const std::string& expected, const std::string& actual, const std::string& text);

void basics();
void roundTrip();
void validation(const std::string& expectedPath);
void texts();
void document();
void randomMaps();
void drawing();

}

#endif
