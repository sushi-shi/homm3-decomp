// PLACEHOLDER NAME. Retail links a functionless object between soundmgr and
// spellbookwindow: the ten terrain.h masks 0x59b2c0..0x59b68f and the
// <string> guard 0x59b690, behind soundmgr's guard 0x59b2a0 and ahead of
// spellbookwindow's masks 0x59b6b0. The initializer table runs them as an
// object of their own and retail's Rich header counts the object. It left no
// code, no .data and no .rdata: retail's .bss has room for exactly one
// 40-byte mask set between soundmgr's last object (0x6a3498) and
// spellbookwindow's first (0x6a34dc), so the source's surviving content is
// its includes. Its name sorted between "soundmgr" and "spellbookwindow";
// Dreamcast's roster has nothing there (a source added after it) and no
// editor source sorts there either. This file is named for the retail
// address of its first initializer until the real name is found.
#include "va.h"

#include <string>

#include "terrain.h"
