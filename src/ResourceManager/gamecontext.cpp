// Evidence: The Windows object follows inputmgr and precedes kb.
// The source file name is inferred.
#include "va.h"

#include "gamecontext.h"

// The installed game determines which archives and maps are available.
//
// Evidence: At 0x4eccf0 startup binds a reference to the level at 0x67f554.
DATA(0x0067f554)
static t_install_level g_defaultGameContext = GAME_CONTEXT_COMPLETE;

VA_COMPGEN(0x004eccf0, 0xb, STATIC_CTOR, g_installedGameContext)
VA_COMPGEN_AT(h3maped, 0x004e3b80, 0xb, STATIC_CTOR, g_installedGameContext)
VA_COMPGEN_AT(h3ccmped, 0x0044a660, 0xb, STATIC_CTOR, g_installedGameContext)
DATA(0x0069923c)
const t_install_level& g_installedGameContext = g_defaultGameContext;

// Each row gives the feature bits for one installation.
//
//                    RoE   AB   SoD   bit 3
//     RoE             +    .     .       .
//     AB              +    +     .       .
//     SoD             +    .     +       .
//     Complete        +    +     +       +
VA_COMPGEN(0x004ecd00, 0xd4, STATIC_CTOR, g_gameContextFeatures)
DATA(0x00699240)
const t_install_level_traits g_gameContextFeatures[GAME_CONTEXT_COUNT] = {
    std::bitset<GAME_CONTEXT_COUNT>(1ul),
    std::bitset<GAME_CONTEXT_COUNT>(3ul),
    std::bitset<GAME_CONTEXT_COUNT>(5ul),
    std::bitset<GAME_CONTEXT_COUNT>(15ul)
};

// Complete enables all four feature bits at startup.
//
// SoD 3.1 (replaced in Complete): The game starts at the SoD level and
// enables Complete when the Armageddon's Blade executable and all four
// of its data archives are installed.
//
// Evidence: The map editor at 0x45c9d1 passes the directory to the empty
// function at 0x4e3ca0. EarlySetup calls the folded return at 0x5bc690.
// The Mac caller at 0x10f294 reaches 0x221ee0. The inferred name fits
// Chinese SoD's linker jump to 0x58a6e0.
MAC_ADDRESS(0x221ee0, 0x4)
VA_AT(h3maped, 0x004e3ca0, 0x1)
void detect_current_install_level(const char* path)
{
}

VA_COMPGEN(0x004ecde0, 0x60, BITSET_SET, bitset4)
