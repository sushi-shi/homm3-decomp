#include "va.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "creaturetype.h"

#include "resourcemanager.h"
#include "textresource.h"
#include "town.h"

namespace {

// Original akCreatureTypeTraits references these 150 writable rows. Retail
// initializers retain sprite/sample names and flags before crtraits.txt loads.
DATA(0x006703b8)
TCreatureTypeTraits g_creatureTypeTraitsStorage[150] = {
    { TOWN_CASTLE, 0, "pike", "cpkman.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CASTLE, 0, "halb", "chalbd.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CASTLE, 1, "lcrs", "clcbow.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CASTLE, 1, "hcrs", "chcbow.def", 0x8014, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CASTLE, 2, "grif", "cgriff.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CASTLE, 2, "rgrf", "crgrif.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CASTLE, 3, "swrd", "csword.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CASTLE, 3, "crus", "ccrusd.def", 0x8010, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CASTLE, 4, "monk", "cmonkk.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CASTLE, 4, "zelt", "czealt.def", 0x1014, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CASTLE, 5, "cava", "ccavlr.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CASTLE, 5, "chmp", "cchamp.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CASTLE, 6, "angl", "cangel.def", 0x112, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CASTLE, 6, "aagl", "crangl.def", 0x113, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 0, "cntr", "ccentr.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 0, "ecnt", "cecent.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 1, "dwrf", "cdwarf.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 1, "bdrf", "cbdwar.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 2, "welf", "celf.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 2, "gelf", "cgrelf.def", 0x8014, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 3, "pega", "cpegas.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 3, "apeg", "capegs.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 4, "tree", "ctree.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 4, "btre", "cbtree.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 5, "unic", "cunico.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 5, "wunc", "cwunic.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 6, "grdr", "cgdrag.def", 0x8000009b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_RAMPART, 6, "godr", "cddrag.def", 0x8000009b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 0, "agrm", "cgrema.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 0, "mgrm", "cgremm.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 1, "sgrg", "cgargo.def", 0x2, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 1, "ogrg", "cogarg.def", 0x2, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 2, "sglm", "csgole.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 2, "iglm", "cigole.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 3, "mage", "cmage.def", 0x1014, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 3, "amag", "camage.def", 0x1814, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 4, "geni", "cgenie.def", 0x12, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 4, "calf", "csulta.def", 0x12, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 5, "nsen", "cnaga.def", 0x10011, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 5, "ngrd", "cnagag.def", 0x10011, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 6, "ltit", "cltita.def", 0x610, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_TOWER, 6, "gtit", "cgtita.def", 0x1614, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 0, "impp", "cimp.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 0, "fmlr", "cfamil.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 1, "gogg", "cgog.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 1, "mgog", "cmagog.def", 0x100014, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 2, "hhnd", "chhoun.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 2, "cerb", "ccerbu.def", 0x90011, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 3, "shdm", "cohdem.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 3, "dhdm", "cthdem.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 4, "pfnd", "cpfien.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 4, "pfoe", "cpfoe.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 5, "efrt", "cefree.def", 0x4012, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 5, "esul", "cefres.def", 0x4012, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 6, "devl", "cdevil.def", 0x10110, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_INFERNO, 6, "advl", "cadevl.def", 0x10110, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 0, "skel", "cskele.def", 0x60400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 0, "sklw", "cwskel.def", 0x60400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 1, "zomb", "czombi.def", 0x60400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 1, "zmbl", "czomlo.def", 0x60400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 2, "wght", "cwight.def", 0x60402, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 2, "wrth", "cwrait.def", 0x60402, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 3, "vamp", "cvamp.def", 0x70402, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 3, "nosf", "cnosfe.def", 0x70402, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 4, "lich", "clich.def", 0x160404, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 4, "plch", "cplich.def", 0x160404, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 5, "bknt", "cbknig.def", 0x60401, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 5, "blrd", "cblord.def", 0x60401, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 6, "bodr", "cndrgn.def", 0x80060483, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_NECROPOLIS, 6, "ghdr", "chdrgn.def", 0x80060483, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 0, "trog", "ctrogl.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 0, "itrg", "citrog.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 1, "harp", "charpy.def", 0x12, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 1, "hhag", "charph.def", 0x10012, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 2, "bhdr", "cbehol.def", 0x1814, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 2, "evli", "ceveye.def", 0x1814, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 3, "medu", "cmedus.def", 0x1015, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 3, "medq", "cmeduq.def", 0x1015, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 4, "mino", "cminot.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 4, "mink", "cminok.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 5, "mant", "cmcore.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 5, "scrp", "ccmcor.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 6, "rddr", "crdrgn.def", 0x8000009b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_DUNGEON, 6, "bkdr", "cbdrgn.def", 0x8000049b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 0, "gbln", "cgobli.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 0, "hgob", "chgobl.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 1, "gwrd", "cbwlfr.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 1, "hgwr", "cuwlfr.def", 0x8011, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 2, "oorc", "corc.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 2, "orcc", "corcch.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 3, "ogre", "cogre.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 3, "ogrm", "cogmag.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 4, "rocc", "croc.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 4, "tbrd", "ctbird.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 5, "ccyc", "ccyclr.def", 0x34, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 5, "cycl", "ccycllor.def", 0x34, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 6, "ybmh", "cybehe.def", 0x91, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_STRONGHOLD, 6, "bmth", "cabehe.def", 0x91, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 0, "gnol", "cgnoll.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 0, "gnlm", "cgnolm.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 1, "pliz", "cpliza.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 1, "aliz", "caliza.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 4, "cgor", "ccgorg.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 4, "bgor", "cbgog.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 2, "dfly", "cdrfly.def", 0x12, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 2, "fdfl", "cdrfir.def", 0x12, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 3, "basl", "cbasil.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 3, "gbas", "cgbasi.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 5, "wyvn", "cwyver.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 5, "wyvm", "cwyvmn.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 6, "hydr", "chydra.def", 0x90091, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_FORTRESS, 6, "chyd", "cchydr.def", 0x90091, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 1, "aelm", "caelem.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 4, "eelm", "ceelem.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 3, "felm", "cfelem.def", 0x24400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 2, "welm", "cwelem.def", 0x20401, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 4, "gglm", "cggole.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 5, "dglm", "cdgole.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 0, "pixi", "cpixie.def", 0x12, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 0, "sprt", "csprite.def", 0x10012, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 5, "psyc", "CpsyEl.def", 0xb0400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 5, "mgel", "CmagEl.def", 0xb0400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, -1, "bad1", "bad1", 0x0, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 3, "icel", "cicee.def", 0x20405, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, -1, "bad2", "bad2", 0x0, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 2, "magm", "cstone.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, -1, "bad3", "bad3", 0x0, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 1, "stor", "cstorm.def", 0x20404, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, -1, "bad4", "bad4", 0x0, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 4, "ener", "cnrg.def", 0x24402, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 6, "firb", "cfbird.def", 0x409b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { TOWN_CONFLUX, 6, "phoe", "cphx.def", 0x409b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 6, "azur", "CADRGN.def", 0x8000009b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 6, "crys", "Ccdrgn.def", 0x80000091, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 6, "faer", "CFDRGN.def", 0x80000093, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 6, "rust", "CRsDgn.def", 0x8000009b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 5, "ench", "cench.def", 0x1014, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 3, "hcrs", "csharp.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 0, "half", "chalf.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 0, "psnt", "cpeas.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 1, "boar", "cboar.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 2, "mumy", "cmummy.def", 0x60400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 2, "nmad", "cnomad.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 1, "agrm", "crogue.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 4, "trll", "ctroll.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 0, "cata", "smcata.def", 0x20465, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 4, "ball", "smbal.def", 0x31445, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 0, "faid", "smtent.def", 0x20441, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 0, "cart", "smcart.def", 0x20440, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 0, "", "", 0x20444, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
};

}

DATA(0x006747b0)
const TCreatureTypeTraits (&akCreatureTypeTraits)[150] = g_creatureTypeTraitsStorage;

// The creature generators' 80 creature types. Retail places the table first
// in creaturetype.obj's .rdata, in the game (0x63d570, between command's
// and cursor's) and in both editors (h3maped 0x531cc4, h3ccmped 0x488a1c,
// where nothing reads it), which link no game.cpp.
DATA(0x0063d570) const TCreatureType g_creatureGenerator1Types[80] = { eCreatureBasilisk, eCreatureBehemoth, eCreatureBeholder, eCreatureBlackKnight, eCreatureBoneDragon, eCreatureCavalier, eCreatureCentaur, eCreatureAirElemental, eCreatureAngel, eCreatureCyclops, eCreatureDevil, eCreatureSerpentFly, eCreatureDwarf, eCreatureEarthElemental, eCreatureEfreeti, eCreatureWoodElf, eCreatureFireElemental, eCreatureStoneGargoyle, eCreatureGenie, eCreatureWolfRider, eCreatureGnoll, eCreatureGoblin, eCreatureGog, eCreatureGorgon, eCreatureGreenDragon, eCreatureGriffin, eCreatureHarpy, eCreatureHellHound, eCreatureHydra, eCreatureImp, eCreatureLizardman, eCreatureMage, eCreatureManticore, eCreatureMedusa, eCreatureMinotaur, eCreatureMonk, eCreatureNagaSentinel, eCreatureDemon, eCreatureOgre, eCreatureOrc, eCreaturePitFiend, eCreatureRedDragon, eCreatureRoc, eCreatureGremlin, eCreatureGiant, eCreatureDendroidGuard, eCreatureTroglodyte, eCreatureWaterElemental, eCreatureWight, eCreatureWyvern, eCreaturePegasus, eCreatureUnicorn, eCreatureLich, eCreatureVampire, eCreatureSkeleton, eCreatureWalkingDead, eCreaturePikeman, eCreatureArcher, eCreatureSwordsman, eCreaturePixie, eCreaturePsychicElemental, eCreatureFirebird, eCreatureAzureDragon, eCreatureCrystalDragon, eCreatureFaerieDragon, eCreatureRustDragon, eCreatureEnchanter, eCreatureSharpshooter, eCreatureUnicorn, eCreatureAirElemental, eCreatureEarthElemental, eCreatureFireElemental, eCreatureWaterElemental, eCreatureHalfling, eCreaturePeasant, eCreatureBoar, eCreatureMummy, eCreatureNomad, eCreatureRogue, eCreatureTroll };

// Retail places this table right behind akCreatureTypeTraits' reference
// cell in creaturetype.obj's .data, in the game (0x6747b4) and in both
// editors (h3maped 0x58129c, h3ccmped 0x4b6884), which link no town.cpp;
// IsBaseCreature, UpgradedCreatureType and downgradedCreatureType read it.
// Original gDwellingType has fourteen entries per town; Complete adds Conflux.
DATA(0x006747b4) TCreatureType g_dwellingType[kNumTownTypes][TOWN_DWELLING_SLOTS] = {
    { TCreatureType(0), TCreatureType(2), TCreatureType(4), TCreatureType(6), TCreatureType(8), TCreatureType(10), TCreatureType(12),
      TCreatureType(1), TCreatureType(3), TCreatureType(5), TCreatureType(7), TCreatureType(9), TCreatureType(11), TCreatureType(13) },
    { TCreatureType(14), TCreatureType(16), TCreatureType(18), TCreatureType(20), TCreatureType(22), TCreatureType(24), TCreatureType(26),
      TCreatureType(15), TCreatureType(17), TCreatureType(19), TCreatureType(21), TCreatureType(23), TCreatureType(25), TCreatureType(27) },
    { TCreatureType(28), TCreatureType(30), TCreatureType(32), TCreatureType(34), TCreatureType(36), TCreatureType(38), TCreatureType(40),
      TCreatureType(29), TCreatureType(31), TCreatureType(33), TCreatureType(35), TCreatureType(37), TCreatureType(39), TCreatureType(41) },
    { TCreatureType(42), TCreatureType(44), TCreatureType(46), TCreatureType(48), TCreatureType(50), TCreatureType(52), TCreatureType(54),
      TCreatureType(43), TCreatureType(45), TCreatureType(47), TCreatureType(49), TCreatureType(51), TCreatureType(53), TCreatureType(55) },
    { TCreatureType(56), TCreatureType(58), TCreatureType(60), TCreatureType(62), TCreatureType(64), TCreatureType(66), TCreatureType(68),
      TCreatureType(57), TCreatureType(59), TCreatureType(61), TCreatureType(63), TCreatureType(65), TCreatureType(67), TCreatureType(69) },
    { TCreatureType(70), TCreatureType(72), TCreatureType(74), TCreatureType(76), TCreatureType(78), TCreatureType(80), TCreatureType(82),
      TCreatureType(71), TCreatureType(73), TCreatureType(75), TCreatureType(77), TCreatureType(79), TCreatureType(81), TCreatureType(83) },
    { TCreatureType(84), TCreatureType(86), TCreatureType(88), TCreatureType(90), TCreatureType(92), TCreatureType(94), TCreatureType(96),
      TCreatureType(85), TCreatureType(87), TCreatureType(89), TCreatureType(91), TCreatureType(93), TCreatureType(95), TCreatureType(97) },
    { TCreatureType(98), TCreatureType(100), TCreatureType(104), TCreatureType(106), TCreatureType(102), TCreatureType(108), TCreatureType(110),
      TCreatureType(99), TCreatureType(101), TCreatureType(105), TCreatureType(107), TCreatureType(103), TCreatureType(109), TCreatureType(111) },
    { TCreatureType(118), TCreatureType(112), TCreatureType(115), TCreatureType(114), TCreatureType(113), TCreatureType(120), TCreatureType(130),
      TCreatureType(119), TCreatureType(127), TCreatureType(123), TCreatureType(129), TCreatureType(125), TCreatureType(121), TCreatureType(131) }
};

static void initializeCreatureTypeTraits(int id,
    const std::vector<char*, std::allocator<char*> >& resource);

// Provisional name: Mac retains this source helper immediately before
// IsBaseCreature, and all three following queries call it there; inlined
// on Windows.
MAC_ADDRESS(0x0888d0, 0x70)
static int getCreatureDwellingIndex(TCreatureType type)
{
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[type];
    int townType = traits.townType;
    if (townType == -1)
        return -1;

    int creatureIndex = traits.level;
    if (type == g_dwellingType[townType][creatureIndex])
        return creatureIndex;
    creatureIndex += TOWN_DWELLING_COUNT;
    if (type == g_dwellingType[townType][creatureIndex])
        return creatureIndex;
    return -1;
}

VA(0x0047b120, 0x5D)
DC_ADDRESS(0x0718fc, 0x36)
MAC_ADDRESS(0x088940, 0x3c)
int IsBaseCreature(TCreatureType monType)
{
    int creatureIndex = getCreatureDwellingIndex(monType);
    return creatureIndex >= 0 && creatureIndex < TOWN_DWELLING_COUNT;
}

VA(0x0047b180, 0x16)
DC_ADDRESS(0x071934, 0x12)
MAC_ADDRESS(0x08897c, 0x24)
unsigned char IsSiegeWeapon(TCreatureType creature)
{
    if (creature >= eCreatureCatapult && creature <= eCreatureAmmoCart)
        return 1;
    return 0;
}

VA(0x0047b1a0, 0x71)
DC_ADDRESS(0x071948, 0x20)
MAC_ADDRESS(0x0889a0, 0x6c)
TCreatureType UpgradedCreatureType(TCreatureType type)
{
    int creatureIndex = getCreatureDwellingIndex(type);
    if (creatureIndex < 0 || creatureIndex >= TOWN_DWELLING_COUNT)
        return eCreatureNone;
    return g_dwellingType[akCreatureTypeTraits[type].townType][creatureIndex + TOWN_DWELLING_COUNT];
}

VA(0x0047B220, 0x6D)
MAC_ADDRESS(0x088a0c, 0x64)
TCreatureType downgradedCreatureType(TCreatureType type)
{
    int creatureIndex = getCreatureDwellingIndex(type);
    if (creatureIndex < TOWN_DWELLING_COUNT)
        return eCreatureNone;
    return g_dwellingType[akCreatureTypeTraits[type].townType][creatureIndex - TOWN_DWELLING_COUNT];
}

VA(0x0047b290, 0x1E9)
DC_ADDRESS(0x071968, 0x1d8)
MAC_ADDRESS(0x088a70, 0x37c)
unsigned char InitializeCreatureTypeTraitsTable()
{
    TSpreadsheetResource* traitsSheet = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00675514, creatureTraitsSpreadsheetName,
                     "crtraits.txt"));
    if (!traitsSheet)
        return 0;
    if (traitsSheet->GetNumberOfRows() < 179) {
        ResourceManager::Dispose(traitsSheet);
        return 0;
    }

    int id = 0;
    int row = 2;
    for (; id < 14; id++, row++)
        initializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
    row += 3;
    { for (int i = 0; i < 14; i++, id++, row++)
            initializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
    }
    row += 3;
    { for (int i = 0; i < 14; i++, id++, row++)
            initializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
    }
    row += 3;
    { for (int i = 0; i < 14; i++, id++, row++)
            initializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
    }
    row += 3;
    { for (int i = 0; i < 14; i++, id++, row++)
            initializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
    }
    row += 3;
    { for (int i = 0; i < 14; i++, id++, row++)
            initializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
    }
    row += 3;
    { for (int i = 0; i < 14; i++, id++, row++)
            initializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
    }
    row += 3;
    { for (int i = 0; i < 14; i++, id++, row++)
            initializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
    }
    row += 3;
    { for (int i = 0; i < 6; i++, id++, row++)
            initializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
    }
    row += 3;
    { for (int i = 0; i < 14; i++, id++, row++)
            initializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
    }
    row += 3;
    { for (int i = 0; i < 13; i++, id++, row++)
            initializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
    }
    row += 3;
    { for (int i = 0; i < 5; i++, id++, row++)
            initializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
    }
    ResourceManager::Dispose(traitsSheet);
    return 1;
}

namespace {

// CodeView field pStr; each loader owns its own private string class.
class TAutoStrPtr {
public:

    // E:\gamedcs\creaturetype.cpp:399
    DC_ADDRESS(0x071eec, 0x8)
    TAutoStrPtr() : m_string(NULL) {}

    // E:\gamedcs\creaturetype.cpp:402
    // Identical private copies fold to this COMDAT.
    VA(0x0047b7b0, 0xA)
    DC_ADDRESS(0x071ef4, 0x18)
    ~TAutoStrPtr() { delete[] m_string; }

    // E:\gamedcs\creaturetype.cpp:404
    DC_ADDRESS(0x071f0c, 0x4)
    void set(char* pStr) { m_string = pStr; }

    // E:\gamedcs\creaturetype.cpp:406
    DC_ADDRESS(0x071f10, 0x4)
    char* get() const { return m_string; }

private:
    char* m_string;
};

}

// neighbouring column takes a dword.
VA(0x0047b480, 0x322)
DC_ADDRESS(0x071b40, 0x350)
MAC_ADDRESS(0x088dec, 0x320)
static void initializeCreatureTypeTraits(int id,
    const std::vector<char*, std::allocator<char*> >& resource)
{
    assert(id >= 0 && id <= g_creatureTypeLast);
    assert(resource.size() >= 24);
    TCreatureTypeTraits& traits = g_creatureTypeTraitsStorage[id];

    DATA_COMPGEN_GUARD(0x00696640, creatureTypeStringsGuard,
                       creatureTypeNames)
    VA_COMPGEN(0x0047b800, 0x17, STATIC_DTOR, creatureTypeNames)
    DATA(0x006963e8)
    static TAutoStrPtr creatureTypeNames[150];

    creatureTypeNames[id].set(new char[strlen(resource[0]) + 1]);
    strcpy(creatureTypeNames[id].get(), resource[0]);
    traits.m_name = creatureTypeNames[id].get();

    VA_COMPGEN(0x0047b7e0, 0x17, STATIC_DTOR, creatureTypePluralNames)
    DATA(0x00696644)
    static TAutoStrPtr creatureTypePluralNames[150];

    creatureTypePluralNames[id].set(new char[strlen(resource[1]) + 1]);
    strcpy(creatureTypePluralNames[id].get(), resource[1]);
    traits.m_plural_name = creatureTypePluralNames[id].get();

    traits.cost[0] = atoi(resource[2]);
    traits.cost[1] = atoi(resource[3]);
    traits.cost[2] = atoi(resource[4]);
    traits.cost[3] = atoi(resource[5]);
    traits.cost[4] = atoi(resource[6]);
    traits.cost[5] = atoi(resource[7]);
    traits.cost[6] = atoi(resource[8]);
    traits.baseFightValue = atoi(resource[9]);
    traits.AI_value = atoi(resource[10]);
    traits.growthRate = atoi(resource[11]);
    traits.horde_growth_rate = atoi(resource[12]);
    traits.hitPoints = atoi(resource[13]);
    traits.speed = atoi(resource[14]);
    traits.attackSkill = atoi(resource[15]);
    traits.defenseSkill = atoi(resource[16]);
    traits.damageLowBound = atoi(resource[17]);
    traits.damageHighBound = atoi(resource[18]);
    traits.numShots = atoi(resource[19]);
    traits.m_hasSpell = atoi(resource[20]);
    traits.wanderingLow = atoi(resource[21]);
    traits.wanderingHigh = atoi(resource[22]);

    VA_COMPGEN(0x0047b7c0, 0x17, STATIC_DTOR, creatureTypeAbilities)
    DATA(0x00696190)
    static TAutoStrPtr creatureTypeAbilities[150];

    creatureTypeAbilities[id].set(new char[strlen(resource[23]) + 1]);
    strcpy(creatureTypeAbilities[id].get(), resource[23]);
    traits.special_ability = creatureTypeAbilities[id].get();
}
