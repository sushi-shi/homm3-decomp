#include "creaturetablerows.h"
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
    { eTownCastle, 0, "pike", "cpkman.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownCastle, 0, "halb", "chalbd.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownCastle, 1, "lcrs", "clcbow.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownCastle, 1, "hcrs", "chcbow.def", 0x8014, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownCastle, 2, "grif", "cgriff.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownCastle, 2, "rgrf", "crgrif.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownCastle, 3, "swrd", "csword.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownCastle, 3, "crus", "ccrusd.def", 0x8010, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownCastle, 4, "monk", "cmonkk.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownCastle, 4, "zelt", "czealt.def", 0x1014, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownCastle, 5, "cava", "ccavlr.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownCastle, 5, "chmp", "cchamp.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownCastle, 6, "angl", "cangel.def", 0x112, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownCastle, 6, "aagl", "crangl.def", 0x113, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 0, "cntr", "ccentr.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 0, "ecnt", "cecent.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 1, "dwrf", "cdwarf.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 1, "bdrf", "cbdwar.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 2, "welf", "celf.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 2, "gelf", "cgrelf.def", 0x8014, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 3, "pega", "cpegas.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 3, "apeg", "capegs.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 4, "tree", "ctree.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 4, "btre", "cbtree.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 5, "unic", "cunico.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 5, "wunc", "cwunic.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 6, "grdr", "cgdrag.def", 0x8000009b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownRampart, 6, "godr", "cddrag.def", 0x8000009b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 0, "agrm", "cgrema.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 0, "mgrm", "cgremm.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 1, "sgrg", "cgargo.def", 0x2, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 1, "ogrg", "cogarg.def", 0x2, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 2, "sglm", "csgole.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 2, "iglm", "cigole.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 3, "mage", "cmage.def", 0x1014, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 3, "amag", "camage.def", 0x1814, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 4, "geni", "cgenie.def", 0x12, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 4, "calf", "csulta.def", 0x12, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 5, "nsen", "cnaga.def", 0x10011, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 5, "ngrd", "cnagag.def", 0x10011, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 6, "ltit", "cltita.def", 0x610, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownTower, 6, "gtit", "cgtita.def", 0x1614, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 0, "impp", "cimp.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 0, "fmlr", "cfamil.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 1, "gogg", "cgog.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 1, "mgog", "cmagog.def", 0x100014, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 2, "hhnd", "chhoun.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 2, "cerb", "ccerbu.def", 0x90011, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 3, "shdm", "cohdem.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 3, "dhdm", "cthdem.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 4, "pfnd", "cpfien.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 4, "pfoe", "cpfoe.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 5, "efrt", "cefree.def", 0x4012, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 5, "esul", "cefres.def", 0x4012, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 6, "devl", "cdevil.def", 0x10110, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownInferno, 6, "advl", "cadevl.def", 0x10110, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 0, "skel", "cskele.def", 0x60400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 0, "sklw", "cwskel.def", 0x60400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 1, "zomb", "czombi.def", 0x60400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 1, "zmbl", "czomlo.def", 0x60400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 2, "wght", "cwight.def", 0x60402, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 2, "wrth", "cwrait.def", 0x60402, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 3, "vamp", "cvamp.def", 0x70402, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 3, "nosf", "cnosfe.def", 0x70402, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 4, "lich", "clich.def", 0x160404, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 4, "plch", "cplich.def", 0x160404, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 5, "bknt", "cbknig.def", 0x60401, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 5, "blrd", "cblord.def", 0x60401, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 6, "bodr", "cndrgn.def", 0x80060483, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNecropolis, 6, "ghdr", "chdrgn.def", 0x80060483, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 0, "trog", "ctrogl.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 0, "itrg", "citrog.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 1, "harp", "charpy.def", 0x12, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 1, "hhag", "charph.def", 0x10012, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 2, "bhdr", "cbehol.def", 0x1814, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 2, "evli", "ceveye.def", 0x1814, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 3, "medu", "cmedus.def", 0x1015, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 3, "medq", "cmeduq.def", 0x1015, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 4, "mino", "cminot.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 4, "mink", "cminok.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 5, "mant", "cmcore.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 5, "scrp", "ccmcor.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 6, "rddr", "crdrgn.def", 0x8000009b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownDungeon, 6, "bkdr", "cbdrgn.def", 0x8000049b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 0, "gbln", "cgobli.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 0, "hgob", "chgobl.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 1, "gwrd", "cbwlfr.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 1, "hgwr", "cuwlfr.def", 0x8011, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 2, "oorc", "corc.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 2, "orcc", "corcch.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 3, "ogre", "cogre.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 3, "ogrm", "cogmag.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 4, "rocc", "croc.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 4, "tbrd", "ctbird.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 5, "ccyc", "ccyclr.def", 0x34, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 5, "cycl", "ccycllor.def", 0x34, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 6, "ybmh", "cybehe.def", 0x91, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownStronghold, 6, "bmth", "cabehe.def", 0x91, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 0, "gnol", "cgnoll.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 0, "gnlm", "cgnolm.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 1, "pliz", "cpliza.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 1, "aliz", "caliza.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 4, "cgor", "ccgorg.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 4, "bgor", "cbgog.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 2, "dfly", "cdrfly.def", 0x12, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 2, "fdfl", "cdrfir.def", 0x12, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 3, "basl", "cbasil.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 3, "gbas", "cgbasi.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 5, "wyvn", "cwyver.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 5, "wyvm", "cwyvmn.def", 0x13, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 6, "hydr", "chydra.def", 0x90091, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownFortress, 6, "chyd", "cchydr.def", 0x90091, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 1, "aelm", "caelem.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 4, "eelm", "ceelem.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 3, "felm", "cfelem.def", 0x24400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 2, "welm", "cwelem.def", 0x20401, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 4, "gglm", "cggole.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 5, "dglm", "cdgole.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 0, "pixi", "cpixie.def", 0x12, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 0, "sprt", "csprite.def", 0x10012, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 5, "psyc", "CpsyEl.def", 0xb0400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 5, "mgel", "CmagEl.def", 0xb0400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, -1, "bad1", "bad1", 0x0, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 3, "icel", "cicee.def", 0x20405, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, -1, "bad2", "bad2", 0x0, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 2, "magm", "cstone.def", 0x20400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, -1, "bad3", "bad3", 0x0, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 1, "stor", "cstorm.def", 0x20404, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, -1, "bad4", "bad4", 0x0, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 4, "ener", "cnrg.def", 0x24402, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 6, "firb", "cfbird.def", 0x409b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownConflux, 6, "phoe", "cphx.def", 0x409b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 6, "azur", "CADRGN.def", 0x8000009b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 6, "crys", "Ccdrgn.def", 0x80000091, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 6, "faer", "CFDRGN.def", 0x80000093, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 6, "rust", "CRsDgn.def", 0x8000009b, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 5, "ench", "cench.def", 0x1014, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 3, "hcrs", "csharp.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 0, "half", "chalf.def", 0x14, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 0, "psnt", "cpeas.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 1, "boar", "cboar.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 2, "mumy", "cmummy.def", 0x60400, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 2, "nmad", "cnomad.def", 0x11, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 1, "agrm", "crogue.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 4, "trll", "ctroll.def", 0x10, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 0, "cata", "smcata.def", 0x20465, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 4, "ball", "smbal.def", 0x31445, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 0, "faid", "smtent.def", 0x20441, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 0, "cart", "smcart.def", 0x20440, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { eTownNeutral, 0, "", "", 0x20444, NULL, NULL, NULL, { 0, 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
};

}

DATA(0x006747b0)
const TCreatureTypeTraits (&akCreatureTypeTraits)[150] = g_creatureTypeTraitsStorage;

// The creature generators' 80 creature types. Retail places the table first
// in creaturetype.obj's .rdata, in the game (0x63d570, between command's
// and cursor's) and in both editors (h3maped 0x531cc4, h3ccmped 0x488a1c,
// where nothing reads it), which link no game.cpp.
DATA(0x0063d570) const TCreatureType gCreatureGenerator1Types[80] = { eCreatureBasilisk, eCreatureBehemoth, eCreatureBeholder, eCreatureBlackKnight, eCreatureBoneDragon, eCreatureCavalier, eCreatureCentaur, eCreatureAirElemental, eCreatureAngel, eCreatureCyclops, eCreatureDevil, eCreatureSerpentFly, eCreatureDwarf, eCreatureEarthElemental, eCreatureEfreeti, eCreatureWoodElf, eCreatureFireElemental, eCreatureStoneGargoyle, eCreatureGenie, eCreatureWolfRider, eCreatureGnoll, eCreatureGoblin, eCreatureGog, eCreatureGorgon, eCreatureGreenDragon, eCreatureGriffin, eCreatureHarpy, eCreatureHellHound, eCreatureHydra, eCreatureImp, eCreatureLizardman, eCreatureMage, eCreatureManticore, eCreatureMedusa, eCreatureMinotaur, eCreatureMonk, eCreatureNagaSentinel, eCreatureDemon, eCreatureOgre, eCreatureOrc, eCreaturePitFiend, eCreatureRedDragon, eCreatureRoc, eCreatureGremlin, eCreatureGiant, eCreatureDendroidGuard, eCreatureTroglodyte, eCreatureWaterElemental, eCreatureWight, eCreatureWyvern, eCreaturePegasus, eCreatureUnicorn, eCreatureLich, eCreatureVampire, eCreatureSkeleton, eCreatureWalkingDead, eCreaturePikeman, eCreatureArcher, eCreatureSwordsman, eCreaturePixie, eCreaturePsychicElemental, eCreatureFirebird, eCreatureAzureDragon, eCreatureCrystalDragon, eCreatureFaerieDragon, eCreatureRustDragon, eCreatureEnchanter, eCreatureSharpshooter, eCreatureUnicorn, eCreatureAirElemental, eCreatureEarthElemental, eCreatureFireElemental, eCreatureWaterElemental, eCreatureHalfling, eCreaturePeasant, eCreatureBoar, eCreatureMummy, eCreatureNomad, eCreatureRogue, eCreatureTroll };

// Retail places this table right behind akCreatureTypeTraits' reference
// cell in creaturetype.obj's .data, in the game (0x6747b4) and in both
// editors (h3maped 0x58129c, h3ccmped 0x4b6884), which link no town.cpp;
// IsBaseCreature, UpgradedCreatureType and downgradedCreatureType read it.
// Original gDwellingType has fourteen entries per town; Complete adds Conflux.
DATA(0x006747b4) TCreatureType gDwellingType[kNumTownTypes][TOWN_DWELLING_SLOTS] = {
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

static void InitializeCreatureTypeTraits(int id,
    const std::vector<char*, std::allocator<char*> >& resource);

// Provisional name: Mac retains this source helper immediately before
// IsBaseCreature, and all three following queries call it there; inlined
// on Windows. It has external linkage.
//
// Evidence: SoD 0x4d6130 has an incremental jump (slot 1527, buckets
// 1176..1178). This name hashes to 3952, so the original spelling differs.
MAC_ADDRESS(0x0888d0, 0x70)
int getCreatureDwellingIndex(TCreatureType type)
{
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[type];
    int townType = traits.townType;
    if (townType == -1)
        return -1;

    int creatureIndex = traits.level;
    if (type == gDwellingType[townType][creatureIndex])
        return creatureIndex;
    creatureIndex += TOWN_DWELLING_COUNT;
    if (type == gDwellingType[townType][creatureIndex])
        return creatureIndex;
    return -1;
}

VA(0x0047b120, 0x5D)
DC_ADDRESS(0x0718fc, 0x36)
MAC_ADDRESS(0x088940, 0x3c)
OD_ADDRESS(0x4d61d0, 0x3e)
DC_LOC(213, 11)
bool IsBaseCreature(TCreatureType monType)
{
    int creatureIndex = getCreatureDwellingIndex(monType);
    return creatureIndex >= 0 && creatureIndex < TOWN_DWELLING_COUNT;
}

VA(0x0047b180, 0x16)
DC_ADDRESS(0x071934, 0x12)
MAC_ADDRESS(0x08897c, 0x24)
DC_LOC(228, 10)
bool IsSiegeWeapon(TCreatureType creature)
{
    switch (creature) {
        case eCreatureCatapult:
        case eCreatureBallista:
        case eCreatureFirstAidTent:
        case eCreatureAmmoCart:
            return true;
        default:
            return false;
    }
}

// SoD 3.1 /Od 0x4d6260 form: the town type local.
VA(0x0047b1a0, 0x71)
DC_ADDRESS(0x071948, 0x20)
MAC_ADDRESS(0x0889a0, 0x6c)
OD_ADDRESS(0x4d6260, 0x52)
DC_LOC(246, 5)
TCreatureType UpgradedCreatureType(TCreatureType type)
{
    int creatureIndex = getCreatureDwellingIndex(type);
    if (creatureIndex < 0 || creatureIndex >= TOWN_DWELLING_COUNT)
        return eCreatureNone;
    int townType = akCreatureTypeTraits[type].townType;
    return gDwellingType[townType][creatureIndex + TOWN_DWELLING_COUNT];
}

// SoD 3.1 /Od 0x4d62d0 form: the town type local.
VA(0x0047B220, 0x6D)
MAC_ADDRESS(0x088a0c, 0x64)
OD_ADDRESS(0x4d62d0, 0x4c)
TCreatureType downgradedCreatureType(TCreatureType type)
{
    int creatureIndex = getCreatureDwellingIndex(type);
    if (creatureIndex < TOWN_DWELLING_COUNT)
        return eCreatureNone;
    int townType = akCreatureTypeTraits[type].townType;
    return gDwellingType[townType][creatureIndex - TOWN_DWELLING_COUNT];
}

VA(0x0047b290, 0x1E9)
DC_ADDRESS(0x071968, 0x1d8)
MAC_ADDRESS(0x088a70, 0x37c)
DC_LOC(259, 130)
bool InitializeCreatureTypeTraitsTable()
{
    TSpreadsheetResource* traitsSheet = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00675514, creatureTraitsSpreadsheetName,
                     "crtraits.txt"));
    if (!traitsSheet)
        return false;
    if (traitsSheet->GetNumberOfRows() < 179) {
        ResourceManager::Dispose(traitsSheet);
        return false;
    }

    int i;
    int row = 0;
    int id = 0;
    row += 2;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += 3;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += 3;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += 3;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += 3;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += 3;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += 3;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += 3;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += 3;
    for (i = 0; i < ORIGINAL_NEUTRAL_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += 3;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += 3;
    for (i = 0; i < EXPANSION_NEUTRAL_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += 3;
    for (i = 0; i < WAR_MACHINE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    ResourceManager::Dispose(traitsSheet);
    return true;
}

namespace {

// CodeView field pStr; each loader owns its own private string class.
class TAutoStrPtr {
public:

    DC_ADDRESS(0x071eec, 0x8)
    DC_LOC(399, 3)
    TAutoStrPtr() : m_string(NULL) {}

    // Identical private copies fold to this COMDAT.
    VA(0x0047b7b0, 0xA)
    DC_ADDRESS(0x071ef4, 0x18)
    DC_LOC(402, 1)
    ~TAutoStrPtr() { delete[] m_string; }

    DC_ADDRESS(0x071f0c, 0x4)
    DC_LOC(404, 1)  // DC stub
    void set(char* pStr) { m_string = pStr; }

    DC_ADDRESS(0x071f10, 0x4)
    DC_LOC(406, 1)  // DC stub
    char* get() const { return m_string; }

private:
    char* m_string;
};

}

// neighbouring column takes a dword.
VA(0x0047b480, 0x322)
DC_ADDRESS(0x071b40, 0x350)
MAC_ADDRESS(0x088dec, 0x320)
OD_ADDRESS(0x4d6850, 0x475)
DC_LOC(416, 54)
static void InitializeCreatureTypeTraits(int id,
    const std::vector<char*, std::allocator<char*> >& resource)
{
    assert(id >= 0 && id <= g_creatureTypeLast);
    assert(resource.size() >= 24);
    TCreatureTypeTraits& traits = g_creatureTypeTraitsStorage[id];

    // The three string owners carry Dreamcast's local-static names
    // (aNameAutoStrs, aPluralAutoStrs, special_ability_strings).
    DATA_COMPGEN_GUARD(0x00696640, creatureTypeStringsGuard,
                       aNameAutoStrs)
    VA_COMPGEN(0x0047b800, 0x17, STATIC_DTOR, aNameAutoStrs)
    DATA(0x006963e8)
    static TAutoStrPtr aNameAutoStrs[150];

    aNameAutoStrs[id].set(new char[strlen(resource[0]) + 1]);
    strcpy(aNameAutoStrs[id].get(), resource[0]);
    traits.m_name = aNameAutoStrs[id].get();

    VA_COMPGEN(0x0047b7e0, 0x17, STATIC_DTOR, aPluralAutoStrs)
    DATA(0x00696644)
    static TAutoStrPtr aPluralAutoStrs[150];

    aPluralAutoStrs[id].set(new char[strlen(resource[1]) + 1]);
    strcpy(aPluralAutoStrs[id].get(), resource[1]);
    traits.m_plural_name = aPluralAutoStrs[id].get();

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
    traits.m_numSpells = atoi(resource[20]);
    traits.wanderingLow = atoi(resource[21]);
    traits.wanderingHigh = atoi(resource[22]);

    VA_COMPGEN(0x0047b7c0, 0x17, STATIC_DTOR, special_ability_strings)
    DATA(0x00696190)
    static TAutoStrPtr special_ability_strings[150];

    special_ability_strings[id].set(new char[strlen(resource[23]) + 1]);
    strcpy(special_ability_strings[id].get(), resource[23]);
    traits.special_ability = special_ability_strings[id].get();
}
