#ifndef HOMM3_ERA_RULE_HOST_H
#define HOMM3_ERA_RULE_HOST_H

#include "rule_api.h"
#include <string>
#include <vector>

class TAbstractFile;
namespace Era {
// The tables that the features of the running game define, see "Content" in
// AUTHORING.md. A cell as text, "" for a group of rows, NULL for nothing.
const char* content(const std::string& path);
const char* contentRow(const char* table, int id);
// The same for the features chosen in the menu, before a game runs.
const char* menuContent(const std::string& path);
std::vector<std::string> menuContentNames(const std::string& path);

namespace Rules {

const Api* active();
const Api* catalogue();  // menu selection between maps, authoritative selection during play
unsigned generation();
// A saved game carries the mark of its rules, and only the same pack with the
// same features can go on with it.
bool writeMark(TAbstractFile* out);
bool readMark(TAbstractFile* in);

}
}
#endif
