#ifndef HOMM3_ERA_PROFILE_H
#define HOMM3_ERA_PROFILE_H

#include "platform.h"

namespace Era {

// Called before resource loading or preferences. The launcher supplies
// a directory for this process. Manual starts keep the ordinary layout.
bool setupProfile();
bool preflightProfile();
const char* profileDirectory();
const char* profileConfig();

// Headers store the short game directory (games, maps, random_maps).
// Resolve it only at the filesystem boundary.
const char* fileDirectory(const char* directory);
bool savePath(char (&path)[MAX_PATH], const char* filename);

}

#endif
