// MapFileVersion.cpp - the map file's format version per edition. The
// original file name is unknown: this name is the tree's.
//
// The table is an object of its own in both editors. Each retail editor
// holds it between two objects that never read it, where only the
// alphabetical link order puts a source between them: h3maped 0x541460,
// behind RandomGeneratorPropsDlg's vtable and before
// ResourcePropsGeneralPage's message map; h3ccmped 0x48a0a0, behind
// NewCampaignDlg's CListBox vtable and before ScenarioPropsCrossoverPage's
// message map (unreferenced: the campaign editor reads no map file
// version). The Armageddon's Blade editors (1999) already hold its
// two-entry form in the same two places. Both retail Rich headers count
// exactly one C2 8447 C++ object more than the link without it
// (h3ccmped 154, h3maped 285), and nothing else of either image is
// missing a home. Loki's h3maped keeps no copy (g++ folds its readers).
#include "Editor/stdafx.h"

#include "va.h"
#include "gameversion.h"

// It reads no header beyond the precompiled one: retail runs no static
// initializer for this object (<string>, which Editor/common.h and
// Editor/GameMap.h bring, would add its ctype<wchar_t>::id guard), so the
// definition gives itself external linkage instead of following
// GameMap.h's declaration.
extern const int akMapFileVersion[GAME_VERSION_SOD + 1] = { 14, 21, 28 };
