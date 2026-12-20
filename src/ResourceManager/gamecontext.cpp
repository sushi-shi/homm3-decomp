// Evidence: The Windows object follows inputmgr and precedes kb.
// The source file name is inferred.
#include "va.h"

#include <windows.h>
#include <string>

#include "gamecontext.h"

// The game starts at the SoD level. Finding all the Armageddon's Blade
// files enables the full set of features.
DATA(0x0067f554)
static t_install_level g_defaultGameContext = GAME_CONTEXT_SOD;

// The installation check needs the executable, two LODs, sound and video.
// The names are readable only during the check.
//
// Evidence: Chinese SoD 3.1 stores these names at 0x80ece0 and toggles
// them at 0x589ff0. English SoD 3.1 has the same operation at 0x4ed1e0.
static char g_bladeExecutable[12] = {
    0x3b, 0x6f, 0x3e, 0x61, 0x32, 0x38, 0x39, 0x23,
    0x36, 0x24, 0x39, 0x0d,
};
static char g_bladeBitmaps[18] = {
    0x2b, 0x2f, 0x2b, 0x6c, 0x13, 0x26, 0x6c, 0x6c,
    0x2d, 0x11, 0x3d, 0x60, 0x3f, 0x60, 0x33, 0x62,
    0x2b, 0x4e,
};
static char g_bladeSprites[18] = {
    0x2b, 0x2f, 0x13, 0x6c, 0x13, 0x26, 0x54, 0x6c,
    0x2d, 0x11, 0x14, 0x7d, 0x3d, 0x60, 0x0b, 0x62,
    0x2b, 0x4e,
};
static char g_bladeSounds[18] = {
    0x37, 0x3d, 0x28, 0x2e, 0x12, 0x37, 0x3e, 0x32,
    0x3e, 0x03, 0x2e, 0x26, 0x3b, 0x23, 0x20, 0x32,
    0x38, 0x4f,
};
static char g_bladeVideos[18] = {
    0x2b, 0x38, 0x26, 0x00, 0x0c, 0x3d, 0x3e, 0x2e,
    0x3b, 0x0d, 0x00, 0x38, 0x31, 0x23, 0x39, 0x30,
    0x36, 0x61,
};

void toggleBladeFileNames()
{
    g_bladeExecutable[0] ^= 'S'; g_bladeExecutable[1] ^= '\\'; g_bladeExecutable[2] ^= '\\'; g_bladeExecutable[3] ^= '\r';
    g_bladeExecutable[4] ^= 'S'; g_bladeExecutable[5] ^= '\\'; g_bladeExecutable[6] ^= '\\'; g_bladeExecutable[7] ^= '\r';
    g_bladeExecutable[8] ^= 'S'; g_bladeExecutable[9] ^= '\\'; g_bladeExecutable[10] ^= '\\'; g_bladeExecutable[11] ^= '\r';
    g_bladeBitmaps[0] ^= 'O'; g_bladeBitmaps[1] ^= 'N'; g_bladeBitmaps[2] ^= '_'; g_bladeBitmaps[3] ^= '\r';
    g_bladeBitmaps[4] ^= 'O'; g_bladeBitmaps[5] ^= 'N'; g_bladeBitmaps[6] ^= '_'; g_bladeBitmaps[7] ^= '\r';
    g_bladeBitmaps[8] ^= 'O'; g_bladeBitmaps[9] ^= 'N'; g_bladeBitmaps[10] ^= '_'; g_bladeBitmaps[11] ^= '\r';
    g_bladeBitmaps[12] ^= 'O'; g_bladeBitmaps[13] ^= 'N'; g_bladeBitmaps[14] ^= '_'; g_bladeBitmaps[15] ^= '\r';
    g_bladeBitmaps[16] ^= 'O'; g_bladeBitmaps[17] ^= 'N';
    g_bladeSprites[0] ^= 'O'; g_bladeSprites[1] ^= 'N'; g_bladeSprites[2] ^= 'g'; g_bladeSprites[3] ^= '\r';
    g_bladeSprites[4] ^= 'O'; g_bladeSprites[5] ^= 'N'; g_bladeSprites[6] ^= 'g'; g_bladeSprites[7] ^= '\r';
    g_bladeSprites[8] ^= 'O'; g_bladeSprites[9] ^= 'N'; g_bladeSprites[10] ^= 'g'; g_bladeSprites[11] ^= '\r';
    g_bladeSprites[12] ^= 'O'; g_bladeSprites[13] ^= 'N'; g_bladeSprites[14] ^= 'g'; g_bladeSprites[15] ^= '\r';
    g_bladeSprites[16] ^= 'O'; g_bladeSprites[17] ^= 'N';
    g_bladeSounds[0] ^= 'S'; g_bladeSounds[1] ^= '\\'; g_bladeSounds[2] ^= '\\'; g_bladeSounds[3] ^= 'O';
    g_bladeSounds[4] ^= 'N'; g_bladeSounds[5] ^= '_'; g_bladeSounds[6] ^= '\r'; g_bladeSounds[7] ^= 'S';
    g_bladeSounds[8] ^= '\\'; g_bladeSounds[9] ^= '\\'; g_bladeSounds[10] ^= 'O'; g_bladeSounds[11] ^= 'N';
    g_bladeSounds[12] ^= '_'; g_bladeSounds[13] ^= '\r'; g_bladeSounds[14] ^= 'S'; g_bladeSounds[15] ^= '\\';
    g_bladeSounds[16] ^= '\\'; g_bladeSounds[17] ^= 'O';
    g_bladeVideos[0] ^= 'O'; g_bladeVideos[1] ^= 'Y'; g_bladeVideos[2] ^= 'R'; g_bladeVideos[3] ^= 'a';
    g_bladeVideos[4] ^= 'P'; g_bladeVideos[5] ^= 'U'; g_bladeVideos[6] ^= '\r'; g_bladeVideos[7] ^= 'O';
    g_bladeVideos[8] ^= 'Y'; g_bladeVideos[9] ^= 'R'; g_bladeVideos[10] ^= 'a'; g_bladeVideos[11] ^= 'P';
    g_bladeVideos[12] ^= 'U'; g_bladeVideos[13] ^= '\r'; g_bladeVideos[14] ^= 'O'; g_bladeVideos[15] ^= 'Y';
    g_bladeVideos[16] ^= 'R'; g_bladeVideos[17] ^= 'a';
}

VA_COMPGEN(0x004eccf0, 0xb, STATIC_CTOR, g_installedGameContext)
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

static const char* const g_bladeFiles[5] = {
    g_bladeExecutable,
    g_bladeBitmaps,
    g_bladeSprites,
    g_bladeSounds,
    g_bladeVideos,
};

// Holds the file names in plain text for one scope.
class TBladeFileNames {
public:
    TBladeFileNames() { toggleBladeFileNames(); }
    ~TBladeFileNames() { toggleBladeFileNames(); }
};

// Stop at the first missing file. The scoped names are restored on
// every exit, including an early return.
//
// Evidence: Chinese SoD 3.1 constructs the guard at 0x58a830 and destroys
// it at 0x58a860. The inferred function name fits the linker jump to
// 0x58a6e0.
MAC_ADDRESS(0x221ee0, 0x4)
void detect_current_install_level(const char* path)
{
    TBladeFileNames names;

    for (unsigned int i = 0; i < 5; i++) {
        std::string file(path);
        if (file[file.size() - 1] != '\\')
            file += '\\';
        file += g_bladeFiles[i];
        if (GetFileAttributesA(file.c_str()) == -1)
            return;
    }
    g_defaultGameContext = GAME_CONTEXT_COMPLETE;
}

VA_COMPGEN(0x004ecde0, 0x60, BITSET_SET, bitset4)
