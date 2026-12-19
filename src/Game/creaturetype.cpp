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

// The loader fills in the remaining traits from CRTRAITS.TXT.
//
// Evidence: Loki exports akCreatureTypeTraits at 0x841a140. Its private rows at
// 0x8417380 have one code reference in InitializeCreatureTypeTraits.
DATA(0x006703b8)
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

DATA(0x006747b0)
const TCreatureTypeTraits (&akCreatureTypeTraits)[kNumCreatureAndSiegeWeaponTypes] = g_creatureTypeTraitsStorage;

// Each single-creature dwelling subtype has its own entry. Several
// subtypes offer the same creature.
//
// Evidence: This table opens creaturetype.obj's read-only data in the
// game and both editors (h3maped 0x531cc4, h3ccmped 0x488a1c).
DATA(0x0063d570)
const TCreatureType gCreatureGenerator1Types[80] = {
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
};

// Each town lists its seven base creatures followed by their upgrades
// in the same order.
//
// Evidence: The table immediately follows the akCreatureTypeTraits
// reference here and in both editors (h3maped 0x58129c, h3ccmped 0x4b6884).
DATA(0x006747b4) TCreatureType gDwellingType[kNumTownTypes][TOWN_DWELLING_SLOTS] = {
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
//
// Evidence: Complete 0x47b23e and SoD 3.1 0x4d6130 test only the
// trait level and level + 7. The mismatch is present in both tables
// (Complete 0x6703b8/0x6747b4, SoD 3.1 0x801c98/0x806094).
// On Mac this helper precedes IsBaseCreature and all three queries
// call it. The SoD jump interval supports the name and external linkage.
MAC_ADDRESS(0x0888d0, 0x70)
int get_dwelling_number(TCreatureType type)
{
    const TCreatureTypeTraits& traits = akCreatureTypeTraits[type];
    TTownType townType = traits.townType;
    if (townType == eTownNeutral)
        return -1;

    int creatureIndex = traits.level;
    if (type == gDwellingType[townType][creatureIndex])
        return creatureIndex;
    creatureIndex += kNumCreatureTypesPerTown;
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
    int creatureIndex = get_dwelling_number(monType);
    return creatureIndex >= 0 && creatureIndex < kNumCreatureTypesPerTown;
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
    int creatureIndex = get_dwelling_number(type);
    if (creatureIndex < 0 || creatureIndex >= kNumCreatureTypesPerTown)
        return eCreatureNone;
    TTownType townType = akCreatureTypeTraits[type].townType;
    return gDwellingType[townType][creatureIndex + kNumCreatureTypesPerTown];
}

// SoD 3.1 /Od 0x4d62d0 form: the town type local.
VA(0x0047B220, 0x6D)
MAC_ADDRESS(0x088a0c, 0x64)
OD_ADDRESS(0x4d62d0, 0x4c)
TCreatureType get_base_creature(TCreatureType type)
{
    int creatureIndex = get_dwelling_number(type);
    if (creatureIndex < kNumCreatureTypesPerTown)
        return eCreatureNone;
    TTownType townType = akCreatureTypeTraits[type].townType;
    return gDwellingType[townType][creatureIndex - kNumCreatureTypesPerTown];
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

// Keep each string alive after the traits sheet is released.
class TAutoStrPtr {
public:

    DC_ADDRESS(0x071eec, 0x8)
    DC_LOC(399, 3)
    TAutoStrPtr() : m_string(NULL) {}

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

// Copy the two creature names and the special ability text. The columns
// between them give the cost, combat statistics and wandering group size.
VA(0x0047b480, 0x322)
DC_ADDRESS(0x071b40, 0x350)
MAC_ADDRESS(0x088dec, 0x320)
OD_ADDRESS(0x4d6850, 0x475)
DC_LOC(416, 54)
static void InitializeCreatureTypeTraits(int id,
    const TSpreadsheetResource::TStringVector& resource)
{
    // Loki CreatureType.cpp:413..414 checks 23 columns. Complete
    // also reads resource[23] for the special ability.
    assert(id >= 0 && id < kNumCreatureAndSiegeWeaponTypes);
    assert(resource.size() >= 24);
    TCreatureTypeTraits& traits = g_creatureTypeTraitsStorage[id];

    DATA_COMPGEN_GUARD(0x00696640, creatureTypeStringsGuard,
                       aNameAutoStrs)
    VA_COMPGEN(0x0047b800, 0x17, STATIC_DTOR, aNameAutoStrs)
    DATA(0x006963e8)
    static TAutoStrPtr aNameAutoStrs[kNumCreatureAndSiegeWeaponTypes];

    aNameAutoStrs[id].set(new char[strlen(resource[0]) + 1]);
    strcpy(aNameAutoStrs[id].get(), resource[0]);
    traits.m_name = aNameAutoStrs[id].get();

    VA_COMPGEN(0x0047b7e0, 0x17, STATIC_DTOR, aPluralAutoStrs)
    DATA(0x00696644)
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

    VA_COMPGEN(0x0047b7c0, 0x17, STATIC_DTOR, special_ability_strings)
    DATA(0x00696190)
    static TAutoStrPtr special_ability_strings[kNumCreatureAndSiegeWeaponTypes];

    special_ability_strings[id].set(new char[strlen(resource[23]) + 1]);
    strcpy(special_ability_strings[id].get(), resource[23]);
    traits.special_ability = special_ability_strings[id].get();
}
