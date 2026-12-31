#ifndef HOMM3_ERA_LANG_H
#define HOMM3_ERA_LANG_H
#include "era_language.h"

namespace Era {
// What mods write about the places of a map, in "Lang\*.json" and "Mods\<mod>\Lang\*.json".
// ERA puts the names of a value together with dots:
//
//     {"RMG": {"objectGeneration": {"104": {"1": {"skills": {"allowed": [7, 14]}}}}}}
//
//     RMG.objectGeneration.104.1.skills.allowed.0    7
//     RMG.objectGeneration.104.1.skills.allowed.1    14
//
// The texts of places that the released mods have are in the port; the files are for places
// that somebody adds to a map.
// A subtype of -1 addresses settings for the type as a whole.
std::string placeKey(int type, int subtype);
const char* placeText(int type, int subtype, const char* what, const char* otherwise);
// False: no file has a number there.
bool placeNumber(int type, int subtype, const char* what, int& value);
// "name" of a place, or the game's name of its type.
const char* placeName(int type, int subtype);
}

#endif
