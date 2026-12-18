// Provisional compiland name. Retail has a separate game-context data unit
// between inputmgr and kb; no Dreamcast source filename survives for it.
// inputmgr's final body ends at 0x4eccca and its locale-id guard is 0x4eccd0.
// This unit initializes the context selector at 0x4eccf0 and the feature
// table at 0x4ecd00, then emits bitset<4>::set at 0x4ecde0 and its own
// locale-id guard at 0x4ece40. kb's terrain initializers start at 0x4ece60.
#include "va.h"

#include "gamecontext.h"

// The context reference is bound once by the retail startup body at 0x4eccf0.
// Its backing int at 0x67f554 starts at Complete's context ordinal, 3.
// A named reference emits exactly that eleven-byte store/return in VC6;
// a pointer initializer is static data, and a literal-bound const reference
// emits an additional backing-value store. All reviewed consumers load the
// binding before reading its level; none rebind it. SoD 3.1 (replaced in
// Complete): it starts at 2 and the Armageddon's Blade file probe
// (detect_current_install_level below) raises it to 3.
DATA(0x0067f554)
static t_install_level g_defaultGameContext = GAME_CONTEXT_COMPLETE;

VA_COMPGEN(0x004eccf0, 0xb, STATIC_CTOR, g_installedGameContext)
VA_COMPGEN_AT(h3maped, 0x004e3b80, 0xb, STATIC_CTOR, g_installedGameContext)
VA_COMPGEN_AT(h3ccmped, 0x0044a660, 0xb, STATIC_CTOR, g_installedGameContext)
DATA(0x0069923c)
const t_install_level& g_installedGameContext = g_defaultGameContext;

// Four unsigned-long bitsets with successive masks 1, 3, 5 and 15. Game and
// single-selection readers index this table by the context selector and
// test individual feature bits. Each entry is a t_install_level_traits built
// from an explicit bitset temporary, as is artifact's slot table; readers
// use each entry as the bitset. Only <bitset> is included, not <iostream>.
// Mac's table is built by a different compiland's initializer.
VA_COMPGEN(0x004ecd00, 0xd4, STATIC_CTOR, g_gameContextFeatures)
DATA(0x00699240)
const t_install_level_traits g_gameContextFeatures[4] = {
    std::bitset<4>(1ul),
    std::bitset<4>(3ul),
    std::bitset<4>(5ul),
    std::bitset<4>(15ul)
};

// The map editor passes its game directory. The game passes the current
// directory. Complete already enables all four features at startup.
//
// Evidence: the map editor retains a separate ret at 0x4e3ca0 between
// the feature table initializer and bitset<4>::set. Its only caller,
// InitInstance (0x45c9d1), pushes the directory and pops it after the call.
// EarlySetup passes the directory in ECX to the folded ret at 0x5bc690.
// Mac 0x10f294 calls a blr at 0x221ee0. The name is inferred. Chinese
// SoD's incremental jump 3677 bounds the original symbol to 2946-2947,
// and detect_current_install_level(const char*) under cdecl gives 2947.
//
// SoD 3.1 (replaced in Complete): the context default starts at 2 and this
// function detects an installed Armageddon's Blade. A scoped object
// unscrambles the five file names (stored XOR-scrambled in .data, with a
// const table of the five pointers) and scrambles them again on exit. For
// each name it copies the path into a std::string, appends a backslash when
// the path does not end in one, appends the name and returns at the first
// GetFileAttributesA failure; when all five exist it stores 3 into the
// context default. Complete starts the default at 3 and has no names, no
// table and no toggle. See docs/versions/sod-3.1-chs.md, "Installed-game
// detection".
//
// Evidence: Chinese SoD 3.1 toggle 0x589ff0, probe 0x58a6e0, scope object
// 0x58a830/0x58a860, table 0x7c69f4, names 0x80ece0, default 0x80ecdc = 2;
// the SoD hunk compiles all fifteen gamecontext bodies exact at /ZI.
MAC_ADDRESS(0x221ee0, 0x4)
VA_AT(h3maped, 0x004e3ca0, 0x1)
void detect_current_install_level(const char* path)
{
}

VA_COMPGEN(0x004ecde0, 0x60, BITSET_SET, bitset4)
