// The headers supply all the startup code in this file. They initialize
// the string library and a private copy of the ten terrain masks.

// Evidence: the ten terrain masks at 0x59b2c0 and the string guard at
// 0x59b690 belong to a separate unit between soundmgr and spellbookwindow
// in the initializer list. The object count and 40 bytes of mask storage
// agree. No functions or original file name are known.
#include "va.h"

#include <string>

#include "terrain.h"
