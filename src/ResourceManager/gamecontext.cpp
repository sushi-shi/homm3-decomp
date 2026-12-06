// This unit initializes the context selector and the feature table, then
// emits bitset<4>::set and its own locale-id guard. kb's terrain initializers
// start.

#include "gamecontext.h"
#include "log.h"

// The context reference is bound once by the startup body. Its backing int
// starts at Complete's context ordinal, 3. All reviewed consumers load the
// binding before reading its int; none rebind it.
static int g_defaultGameContext = 3;

int& g_installedGameContext = g_defaultGameContext;

// Four unsigned-long bitsets with successive masks 1, 3, 5 and 15. Game and
// single-selection readers index this table by the context selector and
// test individual feature bits. Each entry is a TGameContextFeatures built
// from an explicit bitset temporary, as is artifact's slot table; readers
// use each entry as the bitset. Only <bitset> is included, not <iostream>.
TGameContextFeatures g_gameContextFeatures[4] = {
    TGameContextFeatures(std::bitset<4>(1ul)),
    TGameContextFeatures(std::bitset<4>(3ul)),
    TGameContextFeatures(std::bitset<4>(5ul)),
    TGameContextFeatures(std::bitset<4>(15ul))
};

// The release log hook is this unit's one function. _Xran and the object's
// <string> guard; it is the image's only call target there. The map editor
// passes its established directory.
void initLogFile(const char* path)
{
}
