// The map file's format version per edition.
#include "Editor/stdafx.h"

#include "va.h"
#include "gameversion.h"
#include "mapformat.h"

extern const int akMapFileVersion[GAME_VERSION_SOD + 1] = {
    MAP_FORMAT_RESTORATION_OF_ERATHIA,
    MAP_FORMAT_ARMAGEDDONS_BLADE,
    MAP_FORMAT_SHADOW_OF_DEATH
};
