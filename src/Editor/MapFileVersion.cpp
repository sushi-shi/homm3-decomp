// The map file's format version per edition.
//
// Evidence: The original file name is unknown; this name is the tree's.
// The table is an object of its own in both editors, between two objects
// that never read it, where only the alphabetical link order puts a source
// between them: h3maped 0x541460, behind RandomGeneratorPropsDlg's vtable
// and before ResourcePropsGeneralPage's message map; h3ccmped 0x48a0a0,
// behind NewCampaignDlg's CListBox vtable and before
// ScenarioPropsCrossoverPage's message map (the campaign editor never
// reads it). The Armageddon's Blade editors (1999) hold its two-entry form
// in the same two places. Both Rich headers count exactly one C2 8447 C++
// object more than the link without it (h3ccmped 154, h3maped 285). Loki's
// h3maped keeps no copy (g++ folds its readers).
#include "Editor/stdafx.h"

#include "va.h"
#include "gameversion.h"
#include "mapformat.h"

// Evidence: It reads no header beyond the precompiled one: no static
// initializer runs for this object (<string>, which Editor/common.h and
// Editor/GameMap.h bring, would add its ctype<wchar_t>::id guard), so the
// definition gives itself external linkage instead of following
// GameMap.h's declaration.
extern const int akMapFileVersion[GAME_VERSION_SOD + 1] = {
    MAP_FORMAT_RESTORATION_OF_ERATHIA,
    MAP_FORMAT_ARMAGEDDONS_BLADE,
    MAP_FORMAT_SHADOW_OF_DEATH
};
