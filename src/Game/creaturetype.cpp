#include "creaturetablerows.h"
#include "expansion.h"
#include "va.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "creaturegenerator.h"
#include "creaturetype.h"

#include "resourcemanager.h"
#include "textresource.h"
#include "town.h"

namespace {
// The loader fills in the remaining traits from CRTRAITS.TXT.
TCreatureTypeTraits g_creatureTypeTraitsStorage[kNumCreatureAndSiegeWeaponTypes] = {
    { eTownCastle, 0, "pike", "cpkman.def", creatureAlive },
    { eTownCastle, 0, "halb", "chalbd.def", creatureAlive },
    { eTownCastle, 1, "lcrs", "clcbow.def", creatureShootingArmy | creatureAlive },
    { eTownCastle, 1, "hcrs", "chcbow.def",
        creatureShootingArmy | creatureAlive | creatureTwoAttacks },
    { eTownCastle, 2, "grif", "cgriff.def",
        creatureDoubleWide | creatureFlyingArmy | creatureAlive },
    { eTownCastle, 2, "rgrf", "crgrif.def",
        creatureDoubleWide | creatureFlyingArmy | creatureAlive },
    { eTownCastle, 3, "swrd", "csword.def", creatureAlive },
    { eTownCastle, 3, "crus", "ccrusd.def", creatureAlive | creatureTwoAttacks },
    { eTownCastle, 4, "monk", "cmonkk.def", creatureShootingArmy | creatureAlive },
    { eTownCastle, 4, "zelt", "czealt.def",
        creatureShootingArmy | creatureAlive | creatureNoMeleePenalty },
    { eTownCastle, 5, "cava", "ccavlr.def", creatureDoubleWide | creatureAlive },
    { eTownCastle, 5, "chmp", "cchamp.def", creatureDoubleWide | creatureAlive },
    { eTownCastle, 6, "angl", "cangel.def",
        creatureFlyingArmy | creatureAlive | creatureKing2 },
    { eTownCastle, 6, "aagl", "crangl.def",
        creatureDoubleWide | creatureFlyingArmy | creatureAlive | creatureKing2 },
    { eTownRampart, 0, "cntr", "ccentr.def", creatureDoubleWide | creatureAlive },
    { eTownRampart, 0, "ecnt", "cecent.def", creatureDoubleWide | creatureAlive },
    { eTownRampart, 1, "dwrf", "cdwarf.def", creatureAlive },
    { eTownRampart, 1, "bdrf", "cbdwar.def", creatureAlive },
    { eTownRampart, 2, "welf", "celf.def", creatureShootingArmy | creatureAlive },
    { eTownRampart, 2, "gelf", "cgrelf.def",
        creatureShootingArmy | creatureAlive | creatureTwoAttacks },
    { eTownRampart, 3, "pega", "cpegas.def",
        creatureDoubleWide | creatureFlyingArmy | creatureAlive },
    { eTownRampart, 3, "apeg", "capegs.def",
        creatureDoubleWide | creatureFlyingArmy | creatureAlive },
    { eTownRampart, 4, "tree", "ctree.def", creatureAlive },
    { eTownRampart, 4, "btre", "cbtree.def", creatureAlive },
    { eTownRampart, 5, "unic", "cunico.def", creatureDoubleWide | creatureAlive },
    { eTownRampart, 5, "wunc", "cwunic.def", creatureDoubleWide | creatureAlive },
    { eTownRampart, 6, "grdr", "cgdrag.def",
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack
        | creatureAlive | creatureKing1 | creatureDragon },
    { eTownRampart, 6, "godr", "cddrag.def",
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack
        | creatureAlive | creatureKing1 | creatureDragon },
    { eTownTower, 0, "agrm", "cgrema.def", creatureAlive },
    { eTownTower, 0, "mgrm", "cgremm.def", creatureShootingArmy | creatureAlive },
    { eTownTower, 1, "sgrg", "cgargo.def", creatureFlyingArmy },
    { eTownTower, 1, "ogrg", "cogarg.def", creatureFlyingArmy },
    { eTownTower, 2, "sglm", "csgole.def", creatureImmuneToMindSpells | creatureNoMorale },
    { eTownTower, 2, "iglm", "cigole.def", creatureImmuneToMindSpells | creatureNoMorale },
    { eTownTower, 3, "mage", "cmage.def",
        creatureShootingArmy | creatureAlive | creatureNoMeleePenalty },
    { eTownTower, 3, "amag", "camage.def",
        creatureShootingArmy | creatureAlive | creatureShootsRay | creatureNoMeleePenalty },
    { eTownTower, 4, "geni", "cgenie.def", creatureFlyingArmy | creatureAlive },
    { eTownTower, 4, "calf", "csulta.def", creatureFlyingArmy | creatureAlive },
    { eTownTower, 5, "nsen", "cnaga.def",
        creatureDoubleWide | creatureAlive | creatureFreeAttack },
    { eTownTower, 5, "ngrd", "cnagag.def",
        creatureDoubleWide | creatureAlive | creatureFreeAttack },
    { eTownTower, 6, "ltit", "cltita.def",
        creatureAlive | creatureKing3 | creatureImmuneToMindSpells },
    { eTownTower, 6, "gtit", "cgtita.def",
        creatureShootingArmy | creatureAlive | creatureKing3 | creatureImmuneToMindSpells
        | creatureNoMeleePenalty },
    { eTownInferno, 0, "impp", "cimp.def", creatureAlive },
    { eTownInferno, 0, "fmlr", "cfamil.def", creatureAlive },
    { eTownInferno, 1, "gogg", "cgog.def", creatureShootingArmy | creatureAlive },
    { eTownInferno, 1, "mgog", "cmagog.def",
        creatureShootingArmy | creatureAlive | creatureFireballAttack },
    { eTownInferno, 2, "hhnd", "chhoun.def", creatureDoubleWide | creatureAlive },
    { eTownInferno, 2, "cerb", "ccerbu.def",
        creatureDoubleWide | creatureAlive | creatureFreeAttack | creatureMultiHeaded },
    { eTownInferno, 3, "shdm", "cohdem.def", creatureAlive },
    { eTownInferno, 3, "dhdm", "cthdem.def", creatureAlive },
    { eTownInferno, 4, "pfnd", "cpfien.def", creatureAlive },
    { eTownInferno, 4, "pfoe", "cpfoe.def", creatureAlive },
    { eTownInferno, 5, "efrt", "cefree.def",
        creatureFlyingArmy | creatureAlive | creatureImmuneToFireSpells },
    { eTownInferno, 5, "esul", "cefres.def",
        creatureFlyingArmy | creatureAlive | creatureImmuneToFireSpells },
    { eTownInferno, 6, "devl", "cdevil.def",
        creatureAlive | creatureKing2 | creatureFreeAttack },
    { eTownInferno, 6, "advl", "cadevl.def",
        creatureAlive | creatureKing2 | creatureFreeAttack },
    { eTownNecropolis, 0, "skel", "cskele.def",
        creatureImmuneToMindSpells | creatureNoMorale | creatureUndead },
    { eTownNecropolis, 0, "sklw", "cwskel.def",
        creatureImmuneToMindSpells | creatureNoMorale | creatureUndead },
    { eTownNecropolis, 1, "zomb", "czombi.def",
        creatureImmuneToMindSpells | creatureNoMorale | creatureUndead },
    { eTownNecropolis, 1, "zmbl", "czomlo.def",
        creatureImmuneToMindSpells | creatureNoMorale | creatureUndead },
    { eTownNecropolis, 2, "wght", "cwight.def",
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureNoMorale
        | creatureUndead },
    { eTownNecropolis, 2, "wrth", "cwrait.def",
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureNoMorale
        | creatureUndead },
    { eTownNecropolis, 3, "vamp", "cvamp.def",
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureFreeAttack
        | creatureNoMorale | creatureUndead },
    { eTownNecropolis, 3, "nosf", "cnosfe.def",
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureFreeAttack
        | creatureNoMorale | creatureUndead },
    { eTownNecropolis, 4, "lich", "clich.def",
        creatureShootingArmy | creatureImmuneToMindSpells | creatureNoMorale
        | creatureUndead | creatureFireballAttack },
    { eTownNecropolis, 4, "plch", "cplich.def",
        creatureShootingArmy | creatureImmuneToMindSpells | creatureNoMorale
        | creatureUndead | creatureFireballAttack },
    { eTownNecropolis, 5, "bknt", "cbknig.def",
        creatureDoubleWide | creatureImmuneToMindSpells | creatureNoMorale
        | creatureUndead },
    { eTownNecropolis, 5, "blrd", "cblord.def",
        creatureDoubleWide | creatureImmuneToMindSpells | creatureNoMorale
        | creatureUndead },
    { eTownNecropolis, 6, "bodr", "cndrgn.def",
        creatureDoubleWide | creatureFlyingArmy | creatureKing1
        | creatureImmuneToMindSpells | creatureNoMorale | creatureUndead | creatureDragon },
    { eTownNecropolis, 6, "ghdr", "chdrgn.def",
        creatureDoubleWide | creatureFlyingArmy | creatureKing1
        | creatureImmuneToMindSpells | creatureNoMorale | creatureUndead | creatureDragon },
    { eTownDungeon, 0, "trog", "ctrogl.def", creatureAlive },
    { eTownDungeon, 0, "itrg", "citrog.def", creatureAlive },
    { eTownDungeon, 1, "harp", "charpy.def", creatureFlyingArmy | creatureAlive },
    { eTownDungeon, 1, "hhag", "charph.def",
        creatureFlyingArmy | creatureAlive | creatureFreeAttack },
    { eTownDungeon, 2, "bhdr", "cbehol.def",
        creatureShootingArmy | creatureAlive | creatureShootsRay | creatureNoMeleePenalty },
    { eTownDungeon, 2, "evli", "ceveye.def",
        creatureShootingArmy | creatureAlive | creatureShootsRay | creatureNoMeleePenalty },
    { eTownDungeon, 3, "medu", "cmedus.def",
        creatureDoubleWide | creatureShootingArmy | creatureAlive | creatureNoMeleePenalty },
    { eTownDungeon, 3, "medq", "cmeduq.def",
        creatureDoubleWide | creatureShootingArmy | creatureAlive | creatureNoMeleePenalty },
    { eTownDungeon, 4, "mino", "cminot.def", creatureAlive },
    { eTownDungeon, 4, "mink", "cminok.def", creatureAlive },
    { eTownDungeon, 5, "mant", "cmcore.def",
        creatureDoubleWide | creatureFlyingArmy | creatureAlive },
    { eTownDungeon, 5, "scrp", "ccmcor.def",
        creatureDoubleWide | creatureFlyingArmy | creatureAlive },
    { eTownDungeon, 6, "rddr", "crdrgn.def",
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack
        | creatureAlive | creatureKing1 | creatureDragon },
    { eTownDungeon, 6, "bkdr", "cbdrgn.def",
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack
        | creatureAlive | creatureKing1 | creatureImmuneToMindSpells | creatureDragon },
    { eTownStronghold, 0, "gbln", "cgobli.def", creatureAlive },
    { eTownStronghold, 0, "hgob", "chgobl.def", creatureAlive },
    { eTownStronghold, 1, "gwrd", "cbwlfr.def", creatureDoubleWide | creatureAlive },
    { eTownStronghold, 1, "hgwr", "cuwlfr.def",
        creatureDoubleWide | creatureAlive | creatureTwoAttacks },
    { eTownStronghold, 2, "oorc", "corc.def", creatureShootingArmy | creatureAlive },
    { eTownStronghold, 2, "orcc", "corcch.def", creatureShootingArmy | creatureAlive },
    { eTownStronghold, 3, "ogre", "cogre.def", creatureAlive },
    { eTownStronghold, 3, "ogrm", "cogmag.def", creatureAlive },
    { eTownStronghold, 4, "rocc", "croc.def",
        creatureDoubleWide | creatureFlyingArmy | creatureAlive },
    { eTownStronghold, 4, "tbrd", "ctbird.def",
        creatureDoubleWide | creatureFlyingArmy | creatureAlive },
    { eTownStronghold, 5, "ccyc", "ccyclr.def",
        creatureShootingArmy | creatureAlive | creatureCatapult },
    { eTownStronghold, 5, "cycl", "ccycllor.def",
        creatureShootingArmy | creatureAlive | creatureCatapult },
    { eTownStronghold, 6, "ybmh", "cybehe.def",
        creatureDoubleWide | creatureAlive | creatureKing1 },
    { eTownStronghold, 6, "bmth", "cabehe.def",
        creatureDoubleWide | creatureAlive | creatureKing1 },
    { eTownFortress, 0, "gnol", "cgnoll.def", creatureAlive },
    { eTownFortress, 0, "gnlm", "cgnolm.def", creatureAlive },
    { eTownFortress, 1, "pliz", "cpliza.def", creatureShootingArmy | creatureAlive },
    { eTownFortress, 1, "aliz", "caliza.def", creatureShootingArmy | creatureAlive },
    { eTownFortress, 4, "cgor", "ccgorg.def", creatureDoubleWide | creatureAlive },
    { eTownFortress, 4, "bgor", "cbgog.def", creatureDoubleWide | creatureAlive },
    { eTownFortress, 2, "dfly", "cdrfly.def", creatureFlyingArmy | creatureAlive },
    { eTownFortress, 2, "fdfl", "cdrfir.def", creatureFlyingArmy | creatureAlive },
    { eTownFortress, 3, "basl", "cbasil.def", creatureDoubleWide | creatureAlive },
    { eTownFortress, 3, "gbas", "cgbasi.def", creatureDoubleWide | creatureAlive },
    { eTownFortress, 5, "wyvn", "cwyver.def",
        creatureDoubleWide | creatureFlyingArmy | creatureAlive },
    { eTownFortress, 5, "wyvm", "cwyvmn.def",
        creatureDoubleWide | creatureFlyingArmy | creatureAlive },
    { eTownFortress, 6, "hydr", "chydra.def",
        creatureDoubleWide | creatureAlive | creatureKing1 | creatureFreeAttack
        | creatureMultiHeaded },
    { eTownFortress, 6, "chyd", "cchydr.def",
        creatureDoubleWide | creatureAlive | creatureKing1 | creatureFreeAttack
        | creatureMultiHeaded },
    { eTownConflux, 1, "aelm", "caelem.def", creatureImmuneToMindSpells | creatureNoMorale },
    { eTownConflux, 4, "eelm", "ceelem.def", creatureImmuneToMindSpells | creatureNoMorale },
    { eTownConflux, 3, "felm", "cfelem.def",
        creatureImmuneToMindSpells | creatureImmuneToFireSpells | creatureNoMorale },
    { eTownConflux, 2, "welm", "cwelem.def",
        creatureDoubleWide | creatureImmuneToMindSpells | creatureNoMorale },
    { eTownNeutral, 4, "gglm", "cggole.def", creatureImmuneToMindSpells | creatureNoMorale },
    { eTownNeutral, 5, "dglm", "cdgole.def", creatureImmuneToMindSpells | creatureNoMorale },
    { eTownConflux, 0, "pixi", "cpixie.def", creatureFlyingArmy | creatureAlive },
    { eTownConflux, 0, "sprt", "csprite.def",
        creatureFlyingArmy | creatureAlive | creatureFreeAttack },
    { eTownConflux, 5, "psyc", "CpsyEl.def",
        creatureImmuneToMindSpells | creatureFreeAttack | creatureNoMorale
        | creatureMultiHeaded },
    { eTownConflux, 5, "mgel", "CmagEl.def",
        creatureImmuneToMindSpells | creatureFreeAttack | creatureNoMorale
        | creatureMultiHeaded },
    { eTownConflux, -1, "bad1", "bad1", 0 },
    { eTownConflux, 3, "icel", "cicee.def",
        creatureDoubleWide | creatureShootingArmy | creatureImmuneToMindSpells
        | creatureNoMorale },
    { eTownConflux, -1, "bad2", "bad2", 0 },
    { eTownConflux, 2, "magm", "cstone.def", creatureImmuneToMindSpells | creatureNoMorale },
    { eTownConflux, -1, "bad3", "bad3", 0 },
    { eTownConflux, 1, "stor", "cstorm.def",
        creatureShootingArmy | creatureImmuneToMindSpells | creatureNoMorale },
    { eTownConflux, -1, "bad4", "bad4", 0 },
    { eTownConflux, 4, "ener", "cnrg.def",
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureImmuneToFireSpells
        | creatureNoMorale },
    { eTownConflux, 6, "firb", "cfbird.def",
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack
        | creatureAlive | creatureKing1 | creatureImmuneToFireSpells },
    { eTownConflux, 6, "phoe", "cphx.def",
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack
        | creatureAlive | creatureKing1 | creatureImmuneToFireSpells },
    { eTownNeutral, 6, "azur", "CADRGN.def",
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack
        | creatureAlive | creatureKing1 | creatureDragon },
    { eTownNeutral, 6, "crys", "Ccdrgn.def",
        creatureDoubleWide | creatureAlive | creatureKing1 | creatureDragon },
    { eTownNeutral, 6, "faer", "CFDRGN.def",
        creatureDoubleWide | creatureFlyingArmy | creatureAlive | creatureKing1
        | creatureDragon },
    { eTownNeutral, 6, "rust", "CRsDgn.def",
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack
        | creatureAlive | creatureKing1 | creatureDragon },
    { eTownNeutral, 5, "ench", "cench.def",
        creatureShootingArmy | creatureAlive | creatureNoMeleePenalty },
    { eTownNeutral, 3, "hcrs", "csharp.def", creatureShootingArmy | creatureAlive },
    { eTownNeutral, 0, "half", "chalf.def", creatureShootingArmy | creatureAlive },
    { eTownNeutral, 0, "psnt", "cpeas.def", creatureAlive },
    { eTownNeutral, 1, "boar", "cboar.def", creatureDoubleWide | creatureAlive },
    { eTownNeutral, 2, "mumy", "cmummy.def",
        creatureImmuneToMindSpells | creatureNoMorale | creatureUndead },
    { eTownNeutral, 2, "nmad", "cnomad.def", creatureDoubleWide | creatureAlive },
    { eTownNeutral, 1, "agrm", "crogue.def", creatureAlive },
    { eTownNeutral, 4, "trll", "ctroll.def", creatureAlive },
    { eTownNeutral, 0, "cata", "smcata.def",
        creatureDoubleWide | creatureShootingArmy | creatureCatapult | creatureSiegeWeapon
        | creatureImmuneToMindSpells | creatureNoMorale },
    { eTownNeutral, 4, "ball", "smbal.def",
        creatureDoubleWide | creatureShootingArmy | creatureSiegeWeapon
        | creatureImmuneToMindSpells | creatureNoMeleePenalty | creatureFreeAttack
        | creatureNoMorale },
    { eTownNeutral, 0, "faid", "smtent.def",
        creatureDoubleWide | creatureSiegeWeapon | creatureImmuneToMindSpells
        | creatureNoMorale },
    { eTownNeutral, 0, "cart", "smcart.def",
        creatureSiegeWeapon | creatureImmuneToMindSpells | creatureNoMorale },
    { eTownNeutral, 0, "", "",
        creatureShootingArmy | creatureSiegeWeapon | creatureImmuneToMindSpells
        | creatureNoMorale },
};
}

namespace Era {
TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes] = g_creatureTypeTraitsStorage;
}

const TCreatureTypeTraits (&akCreatureTypeTraits)[kNumCreatureAndSiegeWeaponTypes] = g_creatureTypeTraitsStorage;

// Each single-creature dwelling subtype has its own entry. Several
// subtypes offer the same creature.
const TCreatureType gCreatureGenerator1Types[ERA_CREATURE_GENERATOR_1_TYPE_COUNT] = {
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
// identifiers, zero-based tiers and most abilities come from the WoG
// roster. Use CRTRAITS ammunition for ranged attacks. Both commander
// sides use the same nine animations. Sound effects come from a
// corresponding unit in the installed game.
struct ExpansionUnit {
    const char* sprite;
    int sample;
    int tier;
    unsigned long flags;
};

static const ExpansionUnit expansionUnits[] = {
    { "zm150z.def", 13, 7, creatureAlive | creatureDoubleWide | creatureFlyingArmy | creatureKing2 | creatureFreeAttack },
    { "zm151z.def", 27, 7, creatureAlive | creatureDoubleWide | creatureFlyingArmy | creatureKing1 | creatureDragon | creatureHasExtendedAttack },
    { "zm152z.def", 41, 7, creatureAlive | creatureTwoAttacks | creatureNoMeleePenalty | creatureImmuneToMindSpells | creatureKing3 },
    { "zm153z.def", 55, 7, creatureAlive | creatureKing2 | creatureFreeAttack },
    { "zm154z.def", 69, 7, creatureUndead | creatureNoMorale | creatureImmuneToMindSpells | creatureDoubleWide | creatureFlyingArmy | creatureDragon | creatureKing1 },
    { "zm155z.def", 83, 7, creatureAlive | creatureDoubleWide | creatureFlyingArmy | creatureKing1 | creatureDragon | creatureHasExtendedAttack | creatureFreeAttack },
    { "zm156z.def", 97, 7, creatureAlive | creatureDoubleWide | creatureKing1 | creatureFlyingArmy },
    { "zm157z.def", 111, 7, creatureAlive | creatureDoubleWide | creatureKing1 | creatureMultiHeaded | creatureFreeAttack },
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
    { "zm168dg.def", 111, 6, creatureAlive | creatureDoubleWide | creatureKing1 | creatureMultiHeaded | creatureDragon | creatureFlyingArmy | creatureFreeAttack },
    { "zm169zl.def", 9, 4, creatureAlive | creatureNoMeleePenalty | creatureTwoAttacks },
    { "zm170sw.def", 137, 3, creatureAlive },
    { "zm171sr.def", 137, 3, creatureAlive },
    { "zm172n.def", 53, 5, creatureAlive | creatureDoubleWide | creatureHasExtendedAttack | creatureImmuneToMindSpells },
    { "zm173m.def", 29, 0, creatureAlive },
    { "zm174npc.def", 7, 0, creatureAlive },
    { "zm175npc.def", 19, 0, creatureAlive },
    { "zm176npc.def", 35, 0, creatureAlive },
    { "zm177npc.def", 47, 0, creatureAlive },
    { "zm178npc.def", 65, 0, creatureUndead | creatureNoMorale },
    { "zm179npc.def", 77, 0, creatureAlive },
    { "zm180npc.def", 91, 0, creatureAlive },
    { "zm181npc.def", 105, 0, creatureAlive },
    { "zm182npc.def", 129, 0, creatureAlive },
    { "zm192z.def", 15, 2, creatureAlive | creatureTwoAttacks },
    { "zm193z.def", 136, 4, creatureAlive },
    { "zm194z.def", 99, 3, creatureAlive },
    { "zm195z.def", 53, 5, creatureAlive | creatureDoubleWide | creatureHasExtendedAttack | creatureImmuneToFireSpells },
    { "zm196z.def", 65, 7, creatureDragon | creatureDoubleWide | creatureUndead | creatureNoMorale | creatureImmuneToMindSpells | creatureFlyingArmy | creatureFireballAttack }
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
            // WoG initializes the Santa Gremlin after reading CRTRAITS.
            // These are the values returned by MA:F/I/G before the first
            // turn in ERA 2.306, including games without henchmen.
            if (id == eCreatureSantaGremlin) {
                t.baseFightValue = 300;
                t.AI_value = 300;
                t.growthRate = 16;
            }
            if (t.numShots > 0)
                t.attributes |= creatureShootingArmy;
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
    // Retail bug: The war machine rows run from 180 through 184.
    if (traitsSheet->GetNumberOfRows() < CREATURE_SHEET_MIN_ROWS) {
        ResourceManager::Dispose(traitsSheet);
        return false;
    }

    int i;
    int row = 0;
    int id = 0;
    row += CREATURE_SHEET_HEADER_ROWS;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (i = 0; i < ORIGINAL_NEUTRAL_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (i = 0; i < TOWN_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += CREATURE_SHEET_GROUP_GAP;
    for (i = 0; i < EXPANSION_NEUTRAL_CREATURE_ROWS; i++) {
        InitializeCreatureTypeTraits(id, traitsSheet->GetRow(row));
        id++;
        row++;
    }
    row += CREATURE_SHEET_GROUP_GAP;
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

    traits.cost[WOOD] = atoi(resource[2]);
    traits.cost[MERCURY] = atoi(resource[3]);
    traits.cost[ORE] = atoi(resource[4]);
    traits.cost[SULFUR] = atoi(resource[5]);
    traits.cost[CRYSTAL] = atoi(resource[6]);
    traits.cost[GEMS] = atoi(resource[7]);
    traits.cost[GOLD] = atoi(resource[8]);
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
