#include "creaturetablerows.h"
#include "expansion.h"
#include "va.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "creaturetype.h"

#include "resourcemanager.h"
#include "textresource.h"
#include "town.h"

namespace {
// The loader fills in the remaining traits from CRTRAITS.TXT.
TCreatureTypeTraits g_creatureTypeTraitsStorage[kNumCreatureAndSiegeWeaponTypes] = {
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

namespace Era {
TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes] = g_creatureTypeTraitsStorage;
}

const TCreatureTypeTraits (&akCreatureTypeTraits)[kNumCreatureAndSiegeWeaponTypes] = g_creatureTypeTraitsStorage;

// Each single-creature dwelling subtype has its own entry. Several
// subtypes offer the same creature.
const TCreatureType gCreatureGenerator1Types[101] = {
    eCreatureBasilisk, eCreatureYoungBehemoth, eCreatureBeholder,
    eCreatureBlackKnight, eCreatureBoneDragon, eCreatureCavalier, eCreatureCentaur,
    eCreatureAirElemental, eCreatureAngel, eCreatureCyclops, eCreatureDevil,
    eCreatureSerpentFly, eCreatureDwarf, eCreatureEarthElemental, eCreatureEfreet,
    eCreatureWoodElf, eCreatureFireElemental, eCreatureStoneGargoyle, eCreatureGenie,
    eCreatureGoblinWolfRider, eCreatureGnoll, eCreatureGoblin, eCreatureGog,
    eCreatureCopperGorgon, eCreatureGreenDragon, eCreatureGriffin, eCreatureHarpy,
    eCreatureHellHound, eCreatureHydra, eCreatureImp, eCreaturePrimitiveLizardman,
    eCreatureMage, eCreatureManticore, eCreatureMedusa, eCreatureMinotaur,
    eCreatureMonk, eCreatureNagaSentinel, eCreatureSingleHornedDemon, eCreatureOgre,
    eCreatureOrc, eCreaturePitFiend, eCreatureRedDragon, eCreatureRoc,
    eCreatureApprenticeGremlin, eCreatureLesserTitan, eCreatureTreefolk,
    eCreatureTroglodyte, eCreatureWaterElemental, eCreatureWight, eCreatureWyvern,
    eCreaturePegasus, eCreatureUnicorn, eCreatureLich, eCreatureVampire,
    eCreatureSkeleton, eCreatureZombie, eCreaturePikeman, eCreatureLightCrossbowman,
    eCreatureSwordsman, eCreaturePixie, eCreaturePsychicElemental, eCreatureFirebird,
    eCreatureAzureDragon, eCreatureCrystalDragon, eCreatureFaerieDragon,
    eCreatureRustDragon, eCreatureEnchanter, eCreatureSharpshooter, eCreatureUnicorn,
    eCreatureAirElemental, eCreatureEarthElemental, eCreatureFireElemental,
    eCreatureWaterElemental, eCreatureHalfling, eCreaturePeasant, eCreatureBoar,
    eCreatureMummy, eCreatureNomad, eCreatureRogue, eCreatureTroll,
    eCreatureSupremeArchangel, eCreatureDiamondDragon, eCreatureLordOfThunder,
    eCreatureHellBaron, eCreatureBloodDragon, eCreatureDarknessDragon,
    eCreatureGhostBehemoth, eCreatureHellHydra, eCreatureSacredPhoenix,
    eCreatureLavaSharpshooter, eCreatureArcticSharpshooter, eCreatureGorynych,
    eCreatureNightmare, eCreatureAirMessenger, eCreatureWarZealot, eCreatureSantaGremlin,
    eCreatureSylvanCentaur, eCreatureSorceress, eCreatureWerewolf, eCreatureHellSteed,
    eCreatureDracolich,
};

// Each town lists its seven base creatures followed by their upgrades
// in the same order.
TCreatureType gDwellingType[kNumTownTypes][TOWN_DWELLING_SLOTS] = {
    {   // Castle
        eCreaturePikeman, eCreatureLightCrossbowman, eCreatureGriffin,
        eCreatureSwordsman, eCreatureMonk, eCreatureCavalier, eCreatureAngel,
        eCreatureHalberdier, eCreatureHeavyCrossbowman, eCreatureRoyalGriffin,
        eCreatureCrusader, eCreatureZealot, eCreatureChampion, eCreatureArchangel,
    },
    {   // Rampart
        eCreatureCentaur, eCreatureDwarf, eCreatureWoodElf, eCreaturePegasus,
        eCreatureTreefolk, eCreatureUnicorn, eCreatureGreenDragon,
        eCreatureEliteCentaur, eCreatureBattleDwarf, eCreatureGrandElf,
        eCreatureSilverPegasus, eCreatureBriarTreefolk, eCreatureWarUnicorn,
        eCreatureGoldDragon,
    },
    {   // Tower
        eCreatureApprenticeGremlin, eCreatureStoneGargoyle, eCreatureStoneGolem,
        eCreatureMage, eCreatureGenie, eCreatureNagaSentinel, eCreatureLesserTitan,
        eCreatureMasterGremlin, eCreatureObsidianGargoyle, eCreatureIronGolem,
        eCreatureArchMage, eCreatureCaliph, eCreatureNagaGuardian,
        eCreatureGreaterTitan,
    },
    {   // Inferno
        eCreatureImp, eCreatureGog, eCreatureHellHound, eCreatureSingleHornedDemon,
        eCreaturePitFiend, eCreatureEfreet, eCreatureDevil,
        eCreatureFamiliar, eCreatureMagog, eCreatureCerberus,
        eCreatureDualHornedDemon, eCreaturePitFoe, eCreatureEfreetSultan,
        eCreatureArchDevil,
    },
    {   // Necropolis
        eCreatureSkeleton, eCreatureZombie, eCreatureWight, eCreatureVampire,
        eCreatureLich, eCreatureBlackKnight, eCreatureBoneDragon,
        eCreatureSkeletonWarrior, eCreatureZombieLord, eCreatureWraith,
        eCreatureNosferatu, eCreaturePowerLich, eCreatureBlackLord,
        eCreatureGhostDragon,
    },
    {   // Dungeon
        eCreatureTroglodyte, eCreatureHarpy, eCreatureBeholder, eCreatureMedusa,
        eCreatureMinotaur, eCreatureManticore, eCreatureRedDragon,
        eCreatureInfernalTroglodyte, eCreatureHarpyHag, eCreatureEvilEye,
        eCreatureMedusaQueen, eCreatureMinotaurKing, eCreatureScorpicore,
        eCreatureBlackDragon,
    },
    {   // Stronghold
        eCreatureGoblin, eCreatureGoblinWolfRider, eCreatureOrc, eCreatureOgre,
        eCreatureRoc, eCreatureCyclops, eCreatureYoungBehemoth,
        eCreatureHobgoblin, eCreatureHobgoblinWolfRider, eCreatureOrcChieftain,
        eCreatureOgreMage, eCreatureThunderbird, eCreatureCyclopsLord,
        eCreatureAncientBehemoth,
    },
    {   // Fortress
        eCreatureGnoll, eCreaturePrimitiveLizardman, eCreatureSerpentFly,
        eCreatureBasilisk, eCreatureCopperGorgon, eCreatureWyvern, eCreatureHydra,
        eCreatureGnollMarauder, eCreatureAdvancedLizardman, eCreatureDragonFly,
        eCreatureGreaterBasilisk, eCreatureBronzeGorgon, eCreatureWyvernMonarch,
        eCreatureChaosHydra,
    },
    {   // Conflux
        eCreaturePixie, eCreatureAirElemental, eCreatureWaterElemental,
        eCreatureFireElemental, eCreatureEarthElemental, eCreaturePsychicElemental,
        eCreatureFirebird,
        eCreatureSprite, eCreatureStormElemental, eCreatureIceElemental,
        eCreatureEnergyElemental, eCreatureMagmaElemental, eCreatureMagicElemental,
        eCreaturePhoenix,
    },
};

static void InitializeCreatureTypeTraits(int id,
    const TSpreadsheetResource::TStringVector& resource);

// A base creature and its upgrade share a zero-based dwelling level.
//
//    Conflux level          1       2       3       4
//    base                   Air     Water   Fire    Earth
//    upgrade                Storm   Ice     Energy  Magma
//    upgrade's trait level  1       3       4       2
//
// Retail bug: Ice, Energy and Magma Elementals look in the wrong
// column for their dwelling. They return no base creature, even
// though their base forms find the correct upgrade.
int get_dwelling_number(TCreatureType type)
{
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[type];
    TTownType townType = traits.townType;
    if (townType == eTownNeutral || traits.level < 0 || traits.level >= kNumCreatureTypesPerTown)
        return -1;

    int creatureIndex = traits.level;
    if (type == gDwellingType[townType][creatureIndex])
        return creatureIndex;
    creatureIndex += kNumCreatureTypesPerTown;
    if (type == gDwellingType[townType][creatureIndex])
        return creatureIndex;
    return -1;
}

bool IsBaseCreature(TCreatureType monType)
{
    int creatureIndex = get_dwelling_number(monType);
    return creatureIndex >= 0 && creatureIndex < kNumCreatureTypesPerTown;
}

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

TCreatureType UpgradedCreatureType(TCreatureType type)
{
    int creatureIndex = get_dwelling_number(type);
    if (creatureIndex < 0 || creatureIndex >= kNumCreatureTypesPerTown)
        return eCreatureNone;
    TTownType townType = akCreatureTypeTraits[type].townType;
    return gDwellingType[townType][creatureIndex + kNumCreatureTypesPerTown];
}

TCreatureType get_base_creature(TCreatureType type)
{
    int creatureIndex = get_dwelling_number(type);
    if (creatureIndex < kNumCreatureTypesPerTown)
        return eCreatureNone;
    TTownType townType = akCreatureTypeTraits[type].townType;
    return gDwellingType[townType][creatureIndex - kNumCreatureTypesPerTown];
}

// WoG adds 47 contiguous rows after the Arrow Tower. Combat sprite
// identifiers, zero-based tiers and traits are not numerical columns of
// CRTRAITS. Both commander sides use the same nine animations. Sound
// effects come from a corresponding unit in the installed game.
struct ExpansionUnit {
    const char* sprite;
    int sample;
    int tier;
    unsigned long flags;
};

static const ExpansionUnit expansionUnits[] = {
    { "zm150z.def", 13, 7, creatureAlive | creatureDoubleWide | creatureFlyingArmy | creatureKing2 | creatureFreeAttack },
    { "zm151z.def", 27, 7, creatureAlive | creatureDoubleWide | creatureFlyingArmy | creatureKing1 | creatureDragon | creatureHasExtendedAttack },
    { "zm152z.def", 41, 7, creatureAlive | creatureShootingArmy | creatureTwoAttacks | creatureNoMeleePenalty | creatureImmuneToMindSpells | creatureKing3 },
    { "zm153z.def", 55, 7, creatureAlive | creatureFlyingArmy | creatureKing2 | creatureFreeAttack },
    { "zm154z.def", 69, 7, creatureUndead | creatureNoMorale | creatureImmuneToMindSpells | creatureDoubleWide | creatureFlyingArmy | creatureDragon | creatureKing1 },
    { "zm155z.def", 83, 7, creatureAlive | creatureDoubleWide | creatureFlyingArmy | creatureKing1 | creatureDragon | creatureHasExtendedAttack | creatureFreeAttack },
    { "zm156z.def", 97, 7, creatureAlive | creatureDoubleWide | creatureKing1 | creatureFlyingArmy },
    { "zm157z.def", 111, 7, creatureAlive | creatureDoubleWide | creatureKing1 | creatureMultiHeaded | creatureShootingArmy | creatureFreeAttack },
    { "zm158z.def", 131, 7, creatureAlive | creatureImmuneToFireSpells | creatureDoubleWide | creatureFlyingArmy | creatureKing1 | creatureHasExtendedAttack },
    { "zm159g.def", 61, 2, creatureUndead | creatureNoMorale | creatureImmuneToMindSpells | creatureFlyingArmy },
    { "zm160g.def", 136, 6, creatureAlive },
    { "zm161g.def", 136, 6, creatureAlive },
    { "zm162g.def", 136, 6, creatureAlive },
    { "zm163g.def", 136, 6, creatureAlive },
    { "zm164gd.def", 114, 4, creatureImmuneToMindSpells | creatureNoMorale | creatureImmuneToFireSpells },
    { "zm165gd.def", 113, 4, creatureImmuneToMindSpells | creatureNoMorale },
    { "zm166gd.def", 112, 4, creatureImmuneToMindSpells | creatureNoMorale },
    { "zm167gd.def", 115, 4, creatureImmuneToMindSpells | creatureNoMorale },
    { "zm168dg.def", 111, 6, creatureAlive | creatureDoubleWide | creatureKing1 | creatureMultiHeaded | creatureDragon },
    { "zm169zl.def", 9, 4, creatureAlive | creatureShootingArmy | creatureNoMeleePenalty },
    { "zm170sw.def", 137, 3, creatureAlive | creatureShootingArmy },
    { "zm171sr.def", 137, 3, creatureAlive | creatureShootingArmy },
    { "zm172n.def", 53, 5, creatureAlive | creatureDoubleWide },
    { "zm173m.def", 29, 0, creatureAlive },
    { "zm174npc.def", 7, 0, creatureAlive | creatureShootingArmy },
    { "zm175npc.def", 19, 0, creatureAlive | creatureShootingArmy },
    { "zm176npc.def", 35, 0, creatureAlive | creatureShootingArmy },
    { "zm177npc.def", 47, 0, creatureAlive | creatureShootingArmy },
    { "zm178npc.def", 65, 0, creatureUndead | creatureNoMorale | creatureShootingArmy },
    { "zm179npc.def", 77, 0, creatureAlive | creatureShootingArmy },
    { "zm180npc.def", 91, 0, creatureAlive | creatureShootingArmy },
    { "zm181npc.def", 105, 0, creatureAlive | creatureShootingArmy },
    { "zm182npc.def", 129, 0, creatureAlive | creatureShootingArmy },
    { "zm192z.def", 15, 2, creatureAlive | creatureShootingArmy | creatureTwoAttacks },
    { "zm193z.def", 136, 4, creatureAlive | creatureShootingArmy },
    { "zm194z.def", 99, 3, creatureAlive },
    { "zm195z.def", 53, 5, creatureAlive | creatureDoubleWide },
    { "zm196z.def", 65, 7, creatureDragon | creatureDoubleWide | creatureUndead | creatureNoMorale | creatureImmuneToMindSpells }
};

static void initializeExpansionUnits()
{
    TSpreadsheetResource* sheet = ResourceManager::ExpansionSheet("crtraits.txt");
    if (!sheet)
        return;
    if (sheet->GetNumberOfRows() >= 232) {
        for (int id = eCreatureSupremeArchangel; id <= eCreatureDracolich; ++id) {
            int row = id + 35;
            if (sheet->GetNumberOfColumns(row) < 24)
                continue;
            const ExpansionUnit& unit = expansionUnits[id - eCreatureSupremeArchangel
                - (id >= eCreatureCommanderDefender ? kNumTownTypes : 0)];
            TCreatureTypeTraits& t = g_creatureTypeTraitsStorage[id];
            t.townType = eTownNeutral;
            t.level = unit.tier;
            t.cSamplePrefix = g_creatureTypeTraitsStorage[unit.sample].cSamplePrefix;
            t.m_sprite_name = unit.sprite;
            t.attributes = unit.flags;
            InitializeCreatureTypeTraits(id, sheet->GetRow(row));
        }
    }
    delete sheet;
}

bool InitializeCreatureTypeTraitsTable()
{
    TSpreadsheetResource* traitsSheet = ResourceManager::GetSpreadsheet(
        "crtraits.txt");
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
    initializeExpansionUnits();
    return true;
}

namespace {
// Keep each string alive after the traits sheet is released.
class TAutoStrPtr {
public:

    TAutoStrPtr() : m_string(NULL) {}

    ~TAutoStrPtr() { delete[] m_string; }

    void set(char* pStr) { m_string = pStr; }

    char* get() const { return m_string; }

private:
    char* m_string;
};
}

// Copy the two creature names and the special ability text. The columns
// between them give the cost, combat statistics and wandering group size.
static void InitializeCreatureTypeTraits(int id,
    const TSpreadsheetResource::TStringVector& resource)
{
    assert(id >= 0 && id < kNumCreatureAndSiegeWeaponTypes);
    assert(resource.size() >= 24);
    TCreatureTypeTraits& traits = g_creatureTypeTraitsStorage[id];

    static TAutoStrPtr aNameAutoStrs[kNumCreatureAndSiegeWeaponTypes];

    aNameAutoStrs[id].set(new char[strlen(resource[0]) + 1]);
    strcpy(aNameAutoStrs[id].get(), resource[0]);
    traits.m_name = aNameAutoStrs[id].get();

    static TAutoStrPtr aPluralAutoStrs[kNumCreatureAndSiegeWeaponTypes];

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

    static TAutoStrPtr special_ability_strings[kNumCreatureAndSiegeWeaponTypes];

    special_ability_strings[id].set(new char[strlen(resource[23]) + 1]);
    strcpy(special_ability_strings[id].get(), resource[23]);
    traits.special_ability = special_ability_strings[id].get();
}
