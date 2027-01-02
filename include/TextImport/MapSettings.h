#ifndef HOMM3_TEXT_IMPORT_MAP_SETTINGS_H
#define HOMM3_TEXT_IMPORT_MAP_SETTINGS_H

#include "Platform/Settings.h"

namespace textimport {

// Shared by all programs that read maps. Only the game changes a choice.
struct MapSettings : platform::Settings {
    explicit MapSettings(const char* fileName);
    NumberTable mapImports;
};

}

#endif
