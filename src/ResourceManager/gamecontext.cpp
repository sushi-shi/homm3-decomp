// Provisional compiland name. Retail has a separate game-context data unit
// between inputmgr and kb; no Dreamcast source filename survives for it.
// inputmgr's final body ends at 0x4eccca and its locale-id guard is 0x4eccd0.
// This unit initializes the context selector at 0x4eccf0 and the feature
// table at 0x4ecd00, then emits bitset<4>::set at 0x4ecde0 and its own
// locale-id guard at 0x4ece40. kb's terrain initializers start at 0x4ece60.
#include "va.h"

#include <windows.h>
#include <string>

#include "gamecontext.h"
#include "log.h"

// The context reference is bound once by the retail startup body at 0x4eccf0.
// Its backing int at 0x67f554 starts at Complete's context ordinal, 3.
// A named int reference emits exactly that eleven-byte store/return in VC6;
// a pointer initializer is static data, and a literal-bound const reference
// emits an additional backing-value store. All reviewed consumers load the
// binding before reading its int; none rebind it. SoD 3.1 (replaced in
// Complete): it starts at 2 and the Armageddon's Blade file probe
// (initLogFile below) raises it to 3.
DATA(0x0067f554)
static int g_defaultGameContext = 2;

// The Armageddon's Blade file names the installed-game probe looks for,
// stored XOR-scrambled (h3blade.exe, data\h3ab_bmp.lod, data\h3ab_spr.lod,
// data\h3ab_ahd.snd, data\h3ab_ahd.vid). toggleBladeFileNames applies the
// same keys again, so each call flips them between scrambled and plain.
// The names here are descriptive; no native spelling survives.
//
// Evidence: Chinese SoD 3.1 data 0x80ece0-0x80ed3a and the toggle at
// 0x589ff0; English SoD 3.1 toggles its copy at 0x4ed1e0.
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
int& g_installedGameContext = g_defaultGameContext;

// Four unsigned-long bitsets with successive masks 1, 3, 5 and 15. Game and
// single-selection readers index this table by the context selector and
// test individual feature bits. Each entry is a TGameContextFeatures built
// from an explicit bitset temporary, as is artifact's slot table; readers
// use each entry as the bitset. Only <bitset> is included, not <iostream>.
// Mac's table is built by a different compiland's initializer.
VA_COMPGEN(0x004ecd00, 0xd4, STATIC_CTOR, g_gameContextFeatures)
DATA(0x00699240)
const TGameContextFeatures g_gameContextFeatures[4] = {
    std::bitset<4>(1ul),
    std::bitset<4>(3ul),
    std::bitset<4>(5ul),
    std::bitset<4>(15ul)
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

// The release log hook is this unit's one function. In h3maped its body
// (0x4e3ca0, a lone ret on a 16-byte boundary) lies inside this object's
// run of COMDATs: behind the feature table's initializer (0x4e3ba0, ending
// at 0x4e3ca0) and before bitset<4>::set (0x4e3cb0), _Xran and the object's
// <string> guard (0x4e3df0); it is the image's only call target there
// (InitInstance, 0x45c9d1). Mac keeps the body outside kb's code region,
// between the gzfile initializer and a separate initialization block. In
// the game the body is folded into the shared empty function (0x5bc690),
// which EarlySetup calls with the current-directory string. The logging
// name is inferred; Dreamcast kb.cpp:648 calls the older
// CLogFile::InitLogFile(). The map editor passes its established directory.
// The Polish 2004 link of the game (docs/reference/link-layout.md, "The four
// that were left") keeps a body at this place, 0x4ec9b0 there: it appends
// five file names to the directory it is given (h3blade.exe,
// data\h3ab_bmp.lod, data\h3ab_spr.lod, data\h3ab_ahd.snd,
// data\h3ab_ahd.vid), asks GetFileAttributesA for each and, when all
// exist, stores 3 into the context default, which that build initializes
// to 2. So the hook is the installed-game detection, which Complete
// compiles empty; the name here has not been changed for it.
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
void initLogFile(const char* path)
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
    g_defaultGameContext = 3;
}

VA_COMPGEN(0x004ecde0, 0x60, BITSET_SET, bitset4)
