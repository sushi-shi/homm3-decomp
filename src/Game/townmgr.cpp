#include "prefs.h"
#include "text.h"
#include "va.h"
#include "includes.h"

#include <stdio.h>
#include <string.h>

#include "townmgr.h"

#include "advmgr.h"
#include "bitmap816.h"
#include "border.h"
#include "buildinginfo.h"
#include "button.h"
#include "castle.h"
#include "creaturetype.h"
#include "exec.h"
#include "forcefeedback.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "platform.h"
#include "quickherowindow.h"
#include "quicktownwindow.h"
#include "recruit.h"
#include "remote.h"
#include "resourcemanager.h"
#include "resourcedisplay.h"
#include "sacrifice_window.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "strip.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "town.h"
#include "towngatewindow.h"
#include "tradpost.h"
#include "university_window.h"
#include "widget.h"
#include "winmgr.h"

// townManager::Main maps each resource widget to its help-text index.
// The hall window has a separate copy of the same eight indices.
DATA(0x00642e70) const int g_resourceHelpIndices[8] = { 19, 20, 21, 22, 23, 24, 18, 25 };
// The war machine each town's blacksmith sells, as a creature type
// (146 Ballista, 147 First Aid Tent, 148 Ammo Cart). All seven references
// to the table land inside townmgr's bracket, so this compiland owns it.
DATA(0x00642e90) static const int g_blacksmithMachines[kNumTownTypes] = {
    eCreatureBallista, eCreatureFirstAidTent, eCreatureAmmoCart,
    eCreatureAmmoCart, eCreatureFirstAidTent, eCreatureBallista,
    eCreatureAmmoCart, eCreatureFirstAidTent, eCreatureBallista
};
// Retail initial data; dimensions follow the typed table consumers.
DATA(0x00642eb4) const signed char g_townBuildingDrawOrder[kNumTownTypes][MAX_BUILDING_TYPE] = {
    {
    26, 23, 7, 8, 9, 0, 1, 2,
    3, 14, 15, 36, 43, 30, 37, 31,
    38, 32, 39, 18, 19, 33, 40, 21,
    35, 42, 6, 20, 34, 41, 17, 10,
    11, 12, 13, 5, 16, 22, -1, -1,
    -1, -1, -1, -1
},
    {
    7, 8, 9, 36, 43, 26, 16, 32,
    39, 35, 42, 33, 40, 31, 38, 18,
    19, 22, 34, 41, 24, 25, 0, 1,
    2, 3, 4, 10, 11, 12, 13, 28,
    5, 30, 37, 23, 27, 29, 14, 15,
    17, 21, -1, -1
},
    {
    7, 8, 9, 26, 30, 37, 31, 38,
    18, 19, 21, 36, 43, 32, 39, 34,
    41, 0, 1, 2, 3, 4, 22, 33,
    40, 23, 35, 42, 10, 11, 12, 13,
    16, 5, 14, 15, 17, -1, -1, -1,
    -1, -1, -1, -1
},
    {
    26, 10, 11, 12, 13, 32, 24, 39,
    25, 36, 43, 0, 1, 2, 3, 4,
    23, 21, 7, 8, 9, 22, 33, 40,
    34, 41, 31, 38, 35, 42, 5, 14,
    15, 30, 18, 37, 19, 16, -1, -1,
    -1, -1, -1, -1
},
    {
    35, 42, 21, 0, 1, 2, 3, 4,
    17, 7, 8, 9, 36, 43, 10, 11,
    12, 13, 26, 15, 14, 5, 33, 40,
    34, 41, 31, 38, 30, 18, 37, 19,
    22, 6, 20, 29, 28, 16, 27, 23,
    32, 39, -1, -1
},
    {
    35, 42, 33, 40, 41, 7, 8, 9,
    34, 5, 16, 14, 15, 17, 0, 1,
    2, 3, 4, 21, 10, 11, 12, 13,
    36, 43, 32, 39, 30, 18, 37, 19,
    31, 38, 22, 23, 26, -1, -1, -1,
    -1, -1, -1, -1
},
    {
    34, 41, 36, 43, 35, 42, 27, 23,
    0, 1, 2, 7, 8, 9, 17, 10,
    11, 12, 13, 33, 40, 30, 37, 18,
    19, 32, 39, 31, 38, 14, 15, 21,
    5, 16, 22, 26, -1, -1, -1, -1,
    -1, -1, -1, -1
},
    {
    23, 22, 7, 8, 9, 21, 16, 15,
    14, 30, 18, 37, 19, 34, 41, 0,
    1, 2, 32, 39, 35, 42, 17, 31,
    38, 10, 11, 12, 13, 33, 40, 5,
    26, 36, 43, 6, 20, -1, -1, -1,
    -1, -1, -1, -1
},
    {
    22, 7, 8, 9, 36, 43, 31, 38,
    23, 27, 28, 34, 41, 26, 6, 20,
    33, 40, 16, 5, 15, 21, 0, 1,
    2, 3, 4, 32, 39, 14, 17, 10,
    11, 12, 13, 29, 35, 42, 30, 37,
    18, 19, -1, -1
}
};
// townmgr's initialized .data tables stood ahead of its .rdata name tables:
// VC6 emits a unit's data from its last definition backwards, each table's
// literals as it reaches it, and retail's townmgr .data opens with the
// .rdata tables' names (StrongHold, necroTown, the TbEl* sprites .. TBCs,
// 0x688ffc..0x68a2d3) ahead of its own .data (g_playerCrestNames
// 0x68a2d4), whose names close the object (.. PRRed.pcx, 0x68c1b0).
// SetupThievesGuild's per-player crest sprite names (PRRed.pcx ..
// PRRose.pcx, read from the image); its other name table, the personality
// display names playerData::personality indexes, is text.cpp's 0x6a7794.
DATA(0x0068a2d4) const char* g_playerCrestNames[kNumPlayers] = { "PRRed.pcx", "PRBlue.pcx", "PRTan.pcx", "PRGreen.pcx", "PROrange.pcx", "PRPurple.pcx", "PRTeal.pcx", "PRRose.pcx" };
// The fort page's creature-slot background per town type, with a
// NEUTRAL row in front: TCastleWindow indexes it with `type + 1`, and
// both of its loads fold the +1 into the reloc (`[4*eax + 0x68a2f8]`),
// which is what proves the extra leading element rather than a
// nine-long table read one short. Ten pointers close exactly on
// the mage guild backgrounds below. Both references are this compiland's.
DATA(0x0068a2f4) static const char* g_fortCreatureBackgroundNames[10] = {
    "TPCasNeu.pcx", "TPCasCas.pcx", "TPCasRam.pcx", "TPCasTow.pcx",
    "TPCasInf.pcx", "TPCasNec.pcx", "TPCasDun.pcx", "TPCasStr.pcx",
    "TPCasFor.pcx", "TPCasEle.pcx"
};
// The mage guild background for each town type, indexed by town::type.
// The table's ONE image-wide reference is the load inside
// TMageGuildWindow's constructor, so this compiland owns it.
DATA(0x0068a31c) static const char* g_mageGuildBackgroundNames[kNumTownTypes] = {
    "TPMageCs.pcx", "TPMageRm.pcx", "TPMageTw.pcx", "TPMageIn.pcx",
    "TPMageNc.pcx", "TPMageDn.pcx", "TPMageSt.pcx", "TPMageFr.pcx",
    "TPMageEl.pcx"
};
// The nine boat pictures the shipyard dialog shows, indexed by town
// type; the five towns with no boat of their own share the empty
// rollover string. The table's ONE image-wide reference is the load
// inside TShipWindow's constructor, so this compiland owns it.
DATA(0x0068a340) static const char* g_shipyardBoatSpriteNames[kNumTownTypes] = {
    "AB02_.def",       "", "",
    "", "AB01_.def",       "",
    "", "AB03_.def",       "AB01_.def"
};
// Per-town-type dwelling slots for the two horde-building pairs,
// [type][id - HORDE_ID] and [type][id - HORDE_2_ID]: Castle's Griffin
// Bastion is dwelling 2/9, Rampart's dwarves 1/8 and dendroids 4/11, and so
// on.
//
// Retail .data 0x68a364 / 0x68a378. Values read from the pinned image:
// {2,9},{1,8},{1,8},{0,7}x6 and {0,0},{4,11},{0,0},{2,9},{0,0}x5.
// SetCommandAndText's HORDE arms fold the -HORDE_ID bias into the
// relocation (0x68a352 / 0x68a360). DC publishes hordeDwelling and
// hordeDwelling2; their original eight rows match exactly.
DATA(0x0068a364) unsigned char hordeDwelling[kNumTownTypes][2] = {
    { 2, 9 },
    { 1, 8 },
    { 1, 8 },
    { 0, 7 },
    { 0, 7 },
    { 0, 7 },
    { 0, 7 },
    { 0, 7 },
    { 0, 7 }
};
DATA(0x0068a378) unsigned char hordeDwelling2[kNumTownTypes][2] = {
    { 0, 0 },
    { 4, 11 },
    { 0, 0 },
    { 2, 9 },
    { 0, 0 },
    { 0, 0 },
    { 0, 0 },
    { 0, 0 },
    { 0, 0 }
};
// Initial contents recovered from the pinned Complete image.
// The two townObject tables, indexed together by town type and building
// slot. Their EXTENTS chain, which is what fixes the position record's
// shape: 396 name pointers at 0x68a38c end exactly on 0x68a9bc, and 396
// six-byte position records from there end exactly on 0x68b304, which is
// the first byte of the string pool the name table points into. So the
// record is THREE shorts and the constructor reads the SECOND and THIRD of
// them - the first is read nowhere in the image (the only two references to
// either table are the constructor's own). Names are provisional.
DATA(0x0068a38c) const char* g_townObjectMaskNames[kNumTownTypes][MAX_BUILDING_TYPE] = {
    { "TOCsMag1", "TOCsMag2", "TOCsM301", "TOCsM401", "", "TOCsTav1", "TOCsDkNN", "TOCsCas1", "TOCsCas2", "TOCsCas3", "TOCsH101",
      "TOCsH201", "TOCsH301", "TOCsH401", "TOCsMrk1", "TOCsMrk2", "TOCsBlak", "TOCsLt01", "TOCsGr1H", "TOCsGr2H", "TOCsDkNS", "TOCsCavM",
      "TOCsTav2", "", "", "", "TOCsHoly", "", "", "", "TOCsPik1", "TOCsCrs1", "TOCsGr1N",
      "TOCsSwd1", "TOCsMon1", "TOCsCav1", "TOCsAng1", "TOCsPik2", "TOCsCrs2", "TOCsGr2N", "TOCsSwd2", "TOCsMon2", "TOCsCav2", "TOCsAng2" },
    { "TOrmag1", "TOrmag2", "TOrmag3", "TOrmag4", "TOrmag5", "TOrtav", "", "TOrcas1", "TOrcas2", "TOrcas3", "TOrhal1",
      "TOrhal2", "TOrhal3", "TOrhal4", "TOrmrk1", "TOrmrk2", "TOraid", "TOrgar1a", "TOrdwf1h", "TOrdwf2h", "", "TOrgar2a",
      "TOrdwft", "", "TOrtre1h", "TOrtre2h", "TOrholy", "", "", "", "TOrcen1a", "TOrdwf1", "TOrelf1",
      "TOrpeg1a", "TOrtre1", "TOruni1", "TOrdr1aa", "TOrcen2a", "TOrdwf2", "TOrelf2", "TOrpeg2a", "TOrtre2", "TOruni2", "TOrdr2aa" },
    { "TOTGld1", "TOTGld2", "TOTGld3", "TOTGld4", "TOTGld5", "TOTTav", "", "TOTCas1", "TOtcas2", "TOTCas3", "TOTHal1",
      "TOTHal2", "TOTHal3", "TOTHal4", "TOTMrk", "TOTMrkS", "TOTBlkA", "TOTMrkA", "TOTGar1H", "TOTGar2H", "", "TOTCasW",
      "TOTGldL", "TOTGldW", "", "", "TOTHolyA", "", "", "", "TOTGrm1A", "TOTGar1", "TOTGol1A",
      "TOTMag1", "TOTGen1", "TOTNag1", "TOTTit1", "TOTGrm2A", "TOTGar2", "TOTGol2A", "TOTMag2", "TOTGen2", "TOTNag2", "TOTTit2" },
    { "TOimag1a", "TOimag2a", "TOimag3a", "TOimag4a", "TOimag5a", "TOitav", "", "TOicas1a", "TOicas2a", "TOicas3a", "TOihal1",
      "TOihal2", "TOihal3", "TOihal4", "TOimar1", "TOimar2", "TOiblka", "", "TOimp1ha", "TOimp2ha", "", "TOicab1a",
      "TOicasga", "TOipain", "TOihnd1h", "TOihnd2h", "TOiholy", "", "", "", "TOimp1a", "TOigog1a", "TOihnd1",
      "TOidmn1", "TOipit1", "TOiefr1", "TOidvl1", "TOimp2a", "TOigog2a", "TOihnd2", "TOidmn2", "TOipit2", "TOiefr2", "TOidvl2" },
    { "TONMag1", "TONMag2", "TONMag3", "TONMag4", "TONMag5", "TONTav", "TONshpNa", "TONCas1", "TONCas2", "TONCas3", "TONHal1",
      "TONHal2", "TONHal3", "TONHal4", "TONMrk1", "TOnmrk2", "TONsmita", "TOnshrda", "TONSke1H", "TONSke2H", "TONshpBa", "TOnnecra",
      "TONSkelT", "", "", "", "TONholya", "", "", "", "TONSkel1", "TONzomb1", "TONwigh1",
      "TONVam1", "TONLich1", "TONBkn1", "TONBon1", "TONSkel2", "TONzomb2", "TONwigh2", "TONVam2", "TONLich2", "TOnbkn2", "TONBon2" },
    { "TODmag1", "TODmag2", "TODmag3", "TODmag4", "TODmag5", "TODtav", "", "TODcas1", "TODcas2", "TODcas3", "TODhall1",
      "TODhall2", "TODhall3", "TODhall4", "TODmark", "TODsilo", "TODsmith", "TODart", "TODtr1Ha", "TODtr2Ha", "", "TODvor1a",
      "TODportA", "TODacad", "", "", "TODHoly", "", "", "", "TODtrg1a", "TODhar1", "TODbeh1a",
      "TODMed1", "TODmin1", "TODman1", "TODdra1a", "TODtrg2a", "TODhar2", "TODbeh2a", "TODMed2", "TODmin2", "TODman2", "TODdra2a" },
    { "TOSMag1", "TOSMag2", "TOSMag3", "", "", "TOSTav", "", "TOSCa1", "TOSCa2", "TOSCa3", "TOSHal1a",
      "TOSHal2a", "TOSHal3a", "TOSHal4a", "TOSMrk1", "TOSMrk2", "TOSBlk1", "TOSCa1Ea", "TOSGob1H", "TOSGob2H", "", "TOSMrk1C",
      "TOSBlk2", "TOSVah", "", "", "TOSHolya", "", "", "", "TOSGob1", "TOSWol1", "TOSOrc1",
      "TOSOgr1", "TOSRoc1", "TOSCyc1", "TOSBeh1a", "TOSGob2", "TOSWol2", "TOSOrc2", "TOSOgr2", "TOSRoc2", "TOSCyc2a", "TOSBeh2a" },
    { "TOFMag1A", "TOFMag2A", "TOFMag3A", "", "", "TOFTavA", "TOFDck2", "TOFCas1", "TOFCas2", "TOFCas3", "TOFHal1",
      "TOFHal2", "TOFHal3", "TOFHal4", "TOFMrkAA", "TOFMrk2A", "TOFAidA", "TOFCage", "TOFGnl1H", "TOFGnl2H", "TOFDck1", "TOFCasD",
      "TOFCasA", "", "", "", "TOFHlyAA", "", "", "", "TOFGnl1", "TOFLiz1", "TOFFly1a",
      "TOFBas1", "TOFGor1", "TOFWyv1", "TOFHyd1A", "TOFGnl2", "TOFLiz2", "TOFFly2a", "TOFBas2", "TOFGor2", "TOFWyv2", "TOFHyd2A" },
    { "TOElmage", "TOElmag2", "TOElmag3", "TOElmag4", "TOElmag5", "TOElTvrn", "ToElDock", "TOElCstl", "TOElcas2", "TOElcas3", "TOElhall",
      "TOElhal2", "TOElhal3", "ToElhal4", "ToElmark", "ToElsilo", "ToElBlak", "ToElSpec", "ToElHrd1", "ToElHrd2", "ToElBoat", "ToElExt6",
      "", "", "", "", "ToElHoly", "", "", "", "ToElDw_0", "ToElDw_1", "ToElDw_2",
      "ToElDw_3", "ToElDw_4", "ToElDw_5", "ToElDw_6", "ToElUp_0", "ToElUp_1", "ToElUp_2", "ToElUp_3", "ToElUp_4", "ToElUp_5", "ToElUp_6" }
};
DATA(0x0068a9bc) short g_townObjectPositions[kNumTownTypes][MAX_BUILDING_TYPE][3] = {
    {
        { 0, 707, 166 },
        { 0, 707, 135 },
        { 11, 704, 107 },
        { 11, 704, 76 },
        { 0, 707, 166 },
        { 0, 0, 230 },
        { 2, 478, 134 },
        { 0, 595, 66 },
        { 0, 478, 66 },
        { 0, 478, 37 },
        { 10, 0, 218 },
        { 10, 0, 176 },
        { 10, 0, 164 },
        { 10, 0, 154 },
        { 0, 413, 264 },
        { 0, 488, 228 },
        { 0, 213, 251 },
        { 20, 533, 71 },
        { 0, 76, 53 },
        { 0, 76, 35 },
        { 2, 478, 134 },
        { 0, 384, 193 },
        { 0, 0, 198 },
        { 10, 46, 119 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 0, 456, 109 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 0, 304, 92 },
        { 0, 360, 130 },
        { 0, 76, 57 },
        { 0, 176, 101 },
        { 0, 563, 211 },
        { 10, 174, 190 },
        { 0, 303, 0 },
        { 0, 304, 65 },
        { 0, 360, 115 },
        { 0, 76, 35 },
        { 0, 176, 85 },
        { 0, 563, 173 },
        { 10, 160, 190 },
        { 0, 303, 0 }
    },
    {
        { 0, 454, 200 },
        { 0, 438, 178 },
        { 0, 418, 153 },
        { 0, 406, 129 },
        { 0, 384, 104 },
        { 0, 181, 229 },
        { 0, 0, 0 },
        { 0, 79, 31 },
        { 0, 79, 18 },
        { 0, 79, 18 },
        { 0, 565, 216 },
        { 0, 538, 187 },
        { 0, 538, 187 },
        { 0, 534, 187 },
        { 0, 129, 301 },
        { 0, 245, 324 },
        { 0, 558, 105 },
        { 10, 555, 297 },
        { 0, 0, 154 },
        { 0, 0, 143 },
        { 0, 0, 0 },
        { 20, 555, 297 },
        { 0, 0, 181 },
        { 0, 327, 236 },
        { 0, 47, 142 },
        { 0, 47, 142 },
        { 0, 0, 54 },
        { 0, 293, 235 },
        { 0, 295, 191 },
        { 0, 260, 171 },
        { 6, 0, 236 },
        { 0, 0, 154 },
        { 0, 668, 101 },
        { 10, 287, 73 },
        { 0, 68, 146 },
        { 0, 362, 90 },
        { 40, 502, 27 },
        { 6, 0, 236 },
        { 0, 0, 143 },
        { 0, 665, 101 },
        { 10, 287, 28 },
        { 0, 63, 146 },
        { 0, 362, 90 },
        { 39, 502, 5 }
    },
    {
        { 0, 597, 82 },
        { 0, 593, 65 },
        { 0, 593, 48 },
        { 0, 593, 31 },
        { 0, 593, 14 },
        { 0, 375, 278 },
        { 0, 0, 0 },
        { 0, 304, 0 },
        { 0, 301, 0 },
        { 0, 301, 0 },
        { 0, 0, 260 },
        { 0, 0, 220 },
        { 0, 0, 82 },
        { 0, 0, 82 },
        { 0, 614, 292 },
        { 0, 763, 214 },
        { 20, 478, 211 },
        { 0, 674, 276 },
        { 0, 0, 47 },
        { 0, 0, 28 },
        { 0, 0, 0 },
        { 0, 409, 82 },
        { 0, 702, 115 },
        { 0, 593, 189 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 20, 236, 14 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 20, 453, 221 },
        { 0, 4, 47 },
        { 20, 209, 177 },
        { 0, 613, 95 },
        { 0, 511, 75 },
        { 0, 681, 208 },
        { 0, 75, 144 },
        { 20, 446, 221 },
        { 0, 4, 28 },
        { 20, 209, 177 },
        { 0, 613, 74 },
        { 0, 511, 8 },
        { 0, 681, 157 },
        { 0, 75, 91 }
    },
    {
        { 10, 667, 127 },
        { 10, 667, 101 },
        { 10, 667, 83 },
        { 10, 667, 56 },
        { 10, 667, 35 },
        { 0, 105, 219 },
        { 0, 0, 0 },
        { 10, 222, 44 },
        { 10, 222, 44 },
        { 10, 222, 18 },
        { 0, 0, 174 },
        { 0, 0, 174 },
        { 0, 0, 174 },
        { 0, 0, 131 },
        { 0, 511, 301 },
        { 0, 496, 337 },
        { 10, 684, 253 },
        { 0, 0, 0 },
        { 5, 614, 256 },
        { 5, 614, 221 },
        { 0, 0, 0 },
        { 10, 297, 0 },
        { 10, 227, 174 },
        { 0, 593, 104 },
        { 0, 9, 301 },
        { 0, 9, 273 },
        { 0, 24, 10 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 5, 614, 256 },
        { 10, 187, 248 },
        { 0, 9, 325 },
        { 0, 414, 204 },
        { 0, 359, 296 },
        { 0, 220, 350 },
        { 0, 420, 152 },
        { 5, 614, 221 },
        { 10, 187, 212 },
        { 0, 9, 273 },
        { 0, 414, 203 },
        { 0, 359, 244 },
        { 0, 220, 282 },
        { 0, 420, 105 }
    },
    {
        { 0, 341, 116 },
        { 0, 341, 97 },
        { 0, 341, 78 },
        { 0, 340, 62 },
        { 0, 343, 35 },
        { 0, 508, 189 },
        { 10, 617, 265 },
        { 0, 138, 66 },
        { 0, 139, 66 },
        { 0, 34, 18 },
        { 0, 468, 76 },
        { 0, 482, 56 },
        { 0, 478, 26 },
        { 0, 481, 26 },
        { 0, 347, 215 },
        { 0, 276, 185 },
        { 10, 382, 252 },
        { 20, 18, 0 },
        { 0, 80, 222 },
        { 0, 64, 222 },
        { 10, 617, 265 },
        { 9, 307, 61 },
        { 0, 247, 275 },
        { 0, 25, 279 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 5, 410, 88 },
        { 0, 0, 251 },
        { 0, 321, 255 },
        { 0, 475, 257 },
        { 0, 80, 222 },
        { 0, 502, 223 },
        { 0, 0, 187 },
        { 0, 607, 211 },
        { 0, 206, 207 },
        { 0, 0, 31 },
        { 0, 663, 25 },
        { 0, 64, 222 },
        { 0, 498, 224 },
        { 0, 0, 179 },
        { 0, 615, 193 },
        { 0, 222, 171 },
        { 0, 0, 30 },
        { 0, 662, 23 }
    },
    {
        { 0, 164, 119 },
        { 0, 164, 97 },
        { 0, 164, 77 },
        { 0, 164, 61 },
        { 0, 164, 15 },
        { 0, 211, 297 },
        { 0, 0, 0 },
        { 0, 363, 87 },
        { 0, 363, 87 },
        { 0, 363, 87 },
        { 0, 0, 234 },
        { 0, 0, 223 },
        { 0, 0, 223 },
        { 0, 0, 203 },
        { 0, 590, 318 },
        { 0, 624, 335 },
        { 0, 544, 248 },
        { 0, 746, 294 },
        { 8, 0, 326 },
        { 8, 0, 300 },
        { 0, 0, 0 },
        { 20, 131, 26 },
        { 10, 687, 177 },
        { 0, 313, 298 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 0, 562, 24 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 8, 0, 326 },
        { 0, 0, 26 },
        { 10, 118, 308 },
        { 0, 300, 29 },
        { 0, 551, 186 },
        { 0, 270, 253 },
        { 10, 550, 0 },
        { 8, 0, 300 },
        { 0, 0, 26 },
        { 10, 118, 256 },
        { 0, 300, 29 },
        { 0, 519, 172 },
        { 0, 270, 253 },
        { 10, 550, 0 }
    },
    {
        { 0, 473, 67 },
        { 0, 474, 37 },
        { 0, 473, 1 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 0, 170, 280 },
        { 0, 0, 0 },
        { 0, 402, 148 },
        { 0, 402, 114 },
        { 0, 402, 114 },
        { 20, 0, 259 },
        { 20, 0, 225 },
        { 20, 0, 201 },
        { 20, 0, 148 },
        { 0, 397, 308 },
        { 0, 458, 248 },
        { 0, 660, 286 },
        { 20, 550, 229 },
        { 0, 373, 239 },
        { 0, 373, 220 },
        { 0, 0, 0 },
        { 0, 473, 282 },
        { 0, 617, 286 },
        { 0, 313, 13 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 10, 321, 105 },
        { 20, 23, 20 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 0, 373, 239 },
        { 0, 266, 246 },
        { 0, 566, 232 },
        { 0, 197, 204 },
        { 0, 137, 30 },
        { 0, 622, 160 },
        { 10, 604, 0 },
        { 0, 373, 220 },
        { 0, 266, 225 },
        { 0, 566, 158 },
        { 0, 197, 137 },
        { 0, 129, 15 },
        { 10, 616, 93 },
        { 10, 604, 0 }
    },
    {
        { 0, 0, 200 },
        { 0, 0, 177 },
        { 21, 0, 135 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 21, 634, 219 },
        { 0, 197, 294 },
        { 0, 368, 118 },
        { 0, 368, 98 },
        { 21, 368, 55 },
        { 0, 166, 128 },
        { 0, 166, 97 },
        { 0, 166, 51 },
        { 0, 166, 2 },
        { 41, 382, 219 },
        { 7, 448, 210 },
        { 0, 360, 160 },
        { 0, 703, 36 },
        { 0, 641, 121 },
        { 0, 641, 68 },
        { 8, 197, 294 },
        { 0, 341, 174 },
        { 0, 349, 79 },
        { 20, 372, 227 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 0, 468, 260 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 0, 641, 168 },
        { 0, 141, 178 },
        { 21, 192, 88 },
        { 0, 0, 293 },
        { 0, 15, 127 },
        { 0, 0, 4 },
        { 21, 612, 291 },
        { 0, 641, 107 },
        { 0, 125, 163 },
        { 21, 159, 19 },
        { 21, 0, 257 },
        { 0, 15, 69 },
        { 0, 0, 4 },
        { 20, 587, 263 }
    },
    {
        { 0, 206, 58 },
        { 0, 206, 58 },
        { 0, 206, 58 },
        { 0, 206, 58 },
        { 0, 206, 58 },
        { 0, 553, 203 },
        { 0, 239, 215 },
        { 0, 349, 101 },
        { 0, 349, 101 },
        { 0, 349, 101 },
        { 0, 0, 164 },
        { 0, 0, 164 },
        { 0, 0, 164 },
        { 0, 0, 164 },
        { 0, 347, 216 },
        { 0, 372, 171 },
        { 0, 449, 151 },
        { 0, 284, 246 },
        { 8, 689, 250 },
        { 8, 689, 250 },
        { 0, 239, 215 },
        { 20, 104, 170 },
        { 10, 682, 183 },
        { 0, 23, 218 },
        { 0, 0, 0 },
        { 0, 0, 0 },
        { 0, 307, 2 },
        { 0, 232, 205 },
        { 0, 516, 223 },
        { 0, 0, 252 },
        { 8, 689, 250 },
        { 0, 630, 50 },
        { 10, 709, 210 },
        { 0, 108, 131 },
        { 0, 264, 168 },
        { 0, 394, 283 },
        { 10, 34, 16 },
        { 8, 689, 250 },
        { 0, 630, 50 },
        { 10, 709, 210 },
        { 0, 108, 131 },
        { 0, 264, 168 },
        { 0, 394, 283 },
        { 10, 43, 0 }
    }
};
DATA(0x00643040) const char* const g_townBackgroundPrefix[kNumTownTypes] = { "TBCs", "TBRm", "TBTw", "TBIn", "TBNc", "TBDn", "TBSt", "TBFr", "TBEl" };
DATA(0x00643064) const char* const g_townBuildingSprites[kNumTownTypes][MAX_BUILDING_TYPE] = {
    {
    "TBCsmage", "TBCsmag2", "TBCsmag3", "TBCsmag4", "TBCsmag5", "TBCstvrn", "TBCsdock", "TBCscstl",
    "TBCscas2", "TBCscas3", "TBCshall", "TBCshal2", "TBCshal3", "TBCshal4", "TBCsmark", "TBCssilo",
    "TBCsblak", "TBCsspec", "TBCshrd1", "TBCshrd2", "TBCsboat", "TBCsext0", "TBCsext1", "TBCsext2",
    "TBCshrd3", "TBCshrd4", "TBCsholy", "TBCsext3", "TBCsext4", "TBCsext5", "TBCsdw_0", "TBCsdw_1",
    "TBCsdw_2", "TBCsdw_3", "TBCsdw_4", "TBCsdw_5", "TBCsdw_6", "TBCsup_0", "TBCsup_1", "TBCsup_2",
    "TBCsup_3", "TBCsup_4", "TBCsup_5", "TBCsup_6"
},
    {
    "TBRmmage", "TBRmmag2", "TBRmmag3", "TBRmmag4", "TBRmmag5", "TBRmtvrn", "TBRmdock", "TBRmcstl",
    "TBRmcas2", "TBRmcas3", "TBRmhall", "TBRmhal2", "TBRmhal3", "TBRmhal4", "TBRmmark", "TBRmsilo",
    "TBRmblak", "TBRmspec", "TBRmhrd1", "TBRmhrd2", "TBRmboat", "TBRmext0", "TBRmext1", "TBRmext2",
    "TBRmhrd3", "TBRmhrd4", "TBRmholy", "TBRmext3", "TBRmext4", "TBRmext5", "TBRmdw_0", "TBRmdw_1",
    "TBRmdw_2", "TBRmdw_3", "TBRmdw_4", "TBRmdw_5", "TBRmdw_6", "TBRmup_0", "TBRmup_1", "TBRmup_2",
    "TBRmup_3", "TBRmup_4", "TBRmup_5", "TBRmup_6"
},
    {
    "TBTwmage", "TBTwmag2", "TBTwmag3", "TBTwmag4", "TBTwmag5", "TBTwtvrn", "TBTwdock", "TBTwcstl",
    "TBTwcas2", "TBTwcas3", "TBTwhall", "TBTwhal2", "TBTwhal3", "TBTwhal4", "TBTwmark", "TBTwsilo",
    "TBTwblak", "TBTwspec", "TBTwhrd1", "TBTwhrd2", "TBTwboat", "TBTwext0", "TBTwext1", "TBTwext2",
    "TBTwhrd3", "TBTwhrd4", "TBTwholy", "TBTwext3", "TBTwext4", "TBTwext5", "TBTwdw_0", "TBTwdw_1",
    "TBTwdw_2", "TBTwdw_3", "TBTwdw_4", "TBTwdw_5", "TBTwdw_6", "TBTwup_0", "TBTwup_1", "TBTwup_2",
    "TBTwup_3", "TBTwup_4", "TBTwup_5", "TBTwup_6"
},
    {
    "TBInmage", "TBInmag2", "TBInmag3", "TBInmag4", "TBInmag5", "TBIntvrn", "TBIndock", "TBIncstl",
    "TBIncas2", "TBIncas3", "TBInhall", "TBInhal2", "TBInhal3", "TBInhal4", "TBInmark", "TBInsilo",
    "TBInblak", "TBInspec", "TBInhrd1", "TBInhrd2", "TBInboat", "TBInext0", "TBInext1", "TBInext2",
    "TBInhrd3", "TBInhrd4", "TBInholy", "TBInext3", "TBInext4", "TBInext5", "TBIndw_0", "TBIndw_1",
    "TBIndw_2", "TBIndw_3", "TBIndw_4", "TBIndw_5", "TBIndw_6", "TBInup_0", "TBInup_1", "TBInup_2",
    "TBInup_3", "TBInup_4", "TBInup_5", "TBInup_6"
},
    {
    "TBNcmage", "TBNcmag2", "TBNcmag3", "TBNcmag4", "TBNcmag5", "TBNctvrn", "TBNcdock", "TBNccstl",
    "TBNccas2", "TBNccas3", "TBNchall", "TBNchal2", "TBNchal3", "TBNchal4", "TBNcmark", "TBNcsilo",
    "TBNcblak", "TBNcspec", "TBNchrd1", "TBNchrd2", "TBNcboat", "TBNcext0", "TBNcext1", "TBNcext2",
    "TBNchrd3", "TBNchrd4", "TBNcholy", "TBNcext3", "TBNcext4", "TBNcext5", "TBNcdw_0", "TBNcdw_1",
    "TBNcdw_2", "TBNcdw_3", "TBNcdw_4", "TBNcdw_5", "TBNcdw_6", "TBNcup_0", "TBNcup_1", "TBNcup_2",
    "TBNcup_3", "TBNcup_4", "TBNcup_5", "TBNcup_6"
},
    {
    "TBDnmage", "TBDnmag2", "TBDnmag3", "TBDnmag4", "TBDnmag5", "TBDntvrn", "TBDndock", "TBDncstl",
    "TBDncas2", "TBDncas3", "TBDnhall", "TBDnhal2", "TBDnhal3", "TBDnhal4", "TBDnmark", "TBDnsilo",
    "TBDnblak", "TBDnspec", "TBDnhrd1", "TBDnhrd2", "TBDnboat", "TBDnext0", "TBDnext1", "TBDnext2",
    "TBDnhrd3", "TBDnhrd4", "TBDnholy", "TBDnext3", "TBDnext4", "TBDnext5", "TBDndw_0", "TBDndw_1",
    "TBDndw_2", "TBDndw_3", "TBDndw_4", "TBDndw_5", "TBDndw_6", "TBDnup_0", "TBDnup_1", "TBDnup_2",
    "TBDnup_3", "TBDnup_4", "TBDnup_5", "TBDnup_6"
},
    {
    "TBStmage", "TBStmag2", "TBStmag3", "TBStmag4", "TBStmag5", "TBSttvrn", "TBStdock", "TBStcstl",
    "TBStcas2", "TBStcas3", "TBSthall", "TBSthal2", "TBSthal3", "TBSthal4", "TBStmark", "TBStsilo",
    "TBStblak", "TBStspec", "TBSthrd1", "TBSthrd2", "TBStboat", "TBStext0", "TBStext1", "TBStext2",
    "TBSthrd3", "TBSthrd4", "TBStholy", "TBStext3", "TBStext4", "TBStext5", "TBStdw_0", "TBStdw_1",
    "TBStdw_2", "TBStdw_3", "TBStdw_4", "TBStdw_5", "TBStdw_6", "TBStup_0", "TBStup_1", "TBStup_2",
    "TBStup_3", "TBStup_4", "TBStup_5", "TBStup_6"
},
    {
    "TBFrmage", "TBFrmag2", "TBFrmag3", "TBFrmag4", "TBFrmag5", "TBFrtvrn", "TBFrdock", "TBFrcstl",
    "TBFrcas2", "TBFrcas3", "TBFrhall", "TBFrhal2", "TBFrhal3", "TBFrhal4", "TBFrmark", "TBFrsilo",
    "TBFrblak", "TBFrspec", "TBFrhrd1", "TBFrhrd2", "TBFrboat", "TBFrext0", "TBFrext1", "TBFrext2",
    "TBFrhrd3", "TBFrhrd4", "TBFrholy", "TBFrext3", "TBFrext4", "TBFrext5", "TBFrdw_0", "TBFrdw_1",
    "TBFrdw_3", "TBFrdw_4", "TBFrdw_2", "TBFrdw_5", "TBFrdw_6", "TBFrup_0", "TBFrup_1", "TBFrup_3",
    "TBFrup_4", "TBFrup_2", "TBFrup_5", "TBFrup_6"
},
    {
    "TbElmage", "TbElmag2", "TbElmag3", "TbElmag4", "TbElmag5", "TbElTvrn", "TbElDock", "TbElCstl",
    "TbElcas2", "TbElcas3", "TbElhall", "TbElhal2", "TbElhal3", "TbElhal4", "TbElmark", "TbElsilo",
    "TbElBlak", "TbElSpec", "TbElHrd1", "TbElHrd2", "TbElBoat", "TbElExt6", "TbElExt5", "TbElExt1",
    "", "", "TbElHoly", "TbElExt2", "TbElExt3", "TbElExt4", "TbElDw_0", "TbElDw_1",
    "TbElDw_2", "TbElDw_3", "TbElDw_4", "TbElDw_5", "TbElDw_6", "TbElUp_0", "TbElUp_1", "TbElUp_2",
    "TbElUp_3", "TbElUp_4", "TbElUp_5", "TbElUp_6"
}
};
// Complete's full table is
// {-1,2,2,3,7,0,6,5,4,2}; GetNativeTerrain biases town type -1 by one.
DATA(0x00643694) const TTerrainType townManager::TownNativeTerrains[10] = {
    eTerrainNone, eTerrainGrass, eTerrainGrass, eTerrainSnow, eTerrainLava,
    eTerrainDirt, eTerrainSubterranean, eTerrainRough, eTerrainSwamp,
    eTerrainGrass
};
DATA(0x006436bc) const char* const g_townMusic[kNumTownTypes] = { "CstleTown", "Rampart", "TowerTown", "InfernoTown", "necroTown", "dungeon", "StrongHold", "FortressTown", "ElemTown" };
// Retail scalar state; startup initial values come from the pinned image.
// DoTavern brackets the modal window lifetime.
DATA(0x006aa9d8) int castleOpen;
// Defined with a zero: retail lays it out behind townmgr's walk-ordered .bss
// (docs/vc6/data-layout.md); Dreamcast's townmgr.cpp keeps it in .data.
DATA(0x006aaa5c) bool townCheat = false;

// Dead in retail (never used; confirmed in Complete): seven unreferenced
// cells of townmgr's .bss. Two pairs walk: one between the Swamp mask and
// g_outlinedTownObjectId, one between blacksmithArtifactType and
// g_tavernOnMap. Three dwords follow townCheat, defined with zeros
// (tradpost's .bss begins at its Lava mask, 0x6aaa6c, as Dreamcast's
// 0x7c-byte one does).
// FLAGGED FOR CLEANUP (accepted for the image's .bss order, 2026-12-14): no
// native spelling survives; the names are chosen for their .bss buckets.
DATA(0x006aa9e4) static int g_townUnreadX;
DATA(0x006aa9e0) static int g_townUnreadY;
DATA(0x006aaa44) static int g_townUnreadStart;
DATA(0x006aaa40) static int g_townUnreadEnd;
DATA(0x006aaa60) static int g_townUnreadZeroFirst = 0;
DATA(0x006aaa64) static int g_townUnreadZeroSecond = 0;
DATA(0x006aaa68) static int g_townUnreadZeroThird = 0;

void StartMouseThread();
void StopMouseThread();
// ai_combat.h owns this pair; this compiland needs nothing else out of it.
// SetupThievesGuild and GetCategoryStats rank heroes with it.
long AI_approximate_strength(const hero* current_hero);
long AI_approximate_strength(const hero* current_hero,
                             const armyGroup& current_army);
// The scoreboard's statistics pair, defined (with their claims) after
// SetupThievesGuild in link order; declared here so the builder above
// them can call both.
void GetCategoryStats(int whichCat, long value[], signed char index[]);
void SortStats(long value[], signed char index[]);

// Shared state of the tavern chooser. DoTavern selects a recruit into the
// hero pointer; the flag distinguishes map-object hiring from town hiring.
// Roles and storage are retail-byte-proven; names are provisional.
// FLAGGED FOR CLEANUP (accepted for the image's .bss order, 2026-12-14):
// no native spelling; the name is chosen for its .bss bucket.
DATA(0x006aa628) hero* g_tavernRecruit;
// FLAGGED FOR CLEANUP (accepted for the image's .bss order, 2026-12-14):
// no native spelling; the name is chosen for its .bss bucket.
DATA(0x006aaa48) int g_tavernOnMap;

// Descriptive names: CycleOutline and SetCommandAndText publish the object
// whose outline townObject::Draw renders; DoTavern owns the modal window.
// Both cells are private to townmgr. Their original names are not recovered.
DATA(0x006aa9e8) static int g_outlinedTownObjectId;
// FLAGGED FOR CLEANUP (accepted for the image's .bss order, 2026-12-14):
// no native spelling; the name is chosen for its .bss bucket.
DATA(0x006aa9ec) static heroWindow* g_tavernDialog;

// Retail CRT initializer 0x5c2e00 default-constructs these eight groups and
// runs directly before blacksmithArtifactType' (0x5c2e20): VC6 emits a unit's
// dynamic initializers in definition order, so this definition precedes it.
// FLAGGED FOR CLEANUP (accepted for the image's .bss order, 2026-12-14):
// no native spelling; the name is chosen for its .bss bucket.
DATA(0x006aa660) armyGroup g_guildBestCreatureStacks[8];
// The artifact each blacksmith's war machine occupies once bought. advmgr's
// town-event path (0x525903) reads it too, so it is a definition rather
// than a file-static. It is a table of RECORDS, not of int pairs:
// SetRightClickText 0x5d1aa0 copies both dwords of a row into an 8-byte
// local and calls type_artifact::get_description on it, which is the
// artifact record's own member.
// const type_artifact[] in Dreamcast too.
// Retail CRT initializer 0x5c2e20 constructs these nine records, in town
// order, with the ordinary artifact constructor's -1 extra field.
DATA(0x006aa9f8) const type_artifact blacksmithArtifactType[kNumTownTypes] = {
    eArtifactBallista, eArtifactFirstAidTent, eArtifactAmmoCart,
    eArtifactAmmoCart, eArtifactFirstAidTent, eArtifactBallista,
    eArtifactAmmoCart, eArtifactFirstAidTent, eArtifactBallista
};

static char* GetBuildingInfo(const town* this_town, int buildingId,
                             bool bIncludeTitle, bool extended);
// DC DoTavern is (static); DoMapTavern calls it before its body.
static bool DoTavern();

// The selected entry of the town-locator row. Ten image-wide references,
// every one inside townmgr's bracket, so this compiland owns it; only
// the read in UpdateTownLocator is reconstructed, so the name stays
// neutral.
// FLAGGED FOR CLEANUP (accepted for the image's .bss order, 2026-12-14):
// no native spelling; the name is chosen for its .bss bucket.
DATA(0x006aaa50) static int g_activeTownSlot;

// The recruit dialog the fort page runs modally. All sixteen image-wide
// references sit inside townmgr's bracket, so this compiland owns it;
// the name follows recruit.h's own gp<Type> convention.
// FLAGGED FOR CLEANUP (accepted for the image's .bss order, 2026-12-14):
// no native spelling; the name is chosen for its .bss bucket.
DATA(0x006aaa54) static recruitUnit* g_buyCreatureWindow;

// The shipyard dialog. Six image-wide references, three in DoShipyard
// 0x5d2720 and three in townManager::Main, so this compiland owns it
// too; same naming convention.
// FLAGGED FOR CLEANUP (accepted for the image's .bss order, 2026-12-14):
// no native spelling; the name is chosen for its .bss bucket.
DATA(0x006aa9b0) static TShipWindow* g_shipyardWnd;

// The blacksmith's, on the same evidence: all three image-wide
// references to 0x6aa620 are DoBlacksmith's own new/DoModal/delete
// trio, so this compiland owns the cell.
// FLAGGED FOR CLEANUP (accepted for the image's .bss order, 2026-12-14):
// no native spelling; the name is chosen for its .bss bucket.
DATA(0x006aa620) static TBlacksmithWindow* g_blacksmithBuyWindow;

// The thieves' guild page the tavern puts up, on the same evidence
// again: every image-wide reference to 0x6aa62c is one of the four this
// compiland's tavern handler makes (new / MemError / DoModal / delete),
// so the cell is this compiland's file-static and the name follows the
// same gp<Type> convention.
// FLAGGED FOR CLEANUP (accepted for the image's .bss order, 2026-12-14):
// no native spelling; the name is chosen for its .bss bucket.
DATA(0x006aa62c) static TThievesGuildWindow* g_guildDialog;

// Dead in retail (never used; confirmed in Complete): retail keeps the cell,
// and no code reads or writes it.
// Dreamcast's townmgr.obj global (beside townManager's own multiWin
// member); no retail code reads it, and retail keeps an unreferenced cell
// where its name falls in the .bss walk.
DATA(0x006aa630) heroWindow* multiWin;

// The town screen's network dispatch. HandleGiftMsg (0x5c66b0) forwards
// to the adventure handler's gift path with the same `this` - a direct,
// non-virtual base call, so the derivation is at offset 0 - and then
// refreshes the resource bar it was constructed with. That refresh reads
// the bar through +0xc, which is exactly past CNetMsgHandler's 12-byte
// base, and the Dreamcast constructor's one parameter is that same bar.
class CTownNetMsgHandler : public CAdvMgrNetMsgHandler {
public:
    TResourceDisplay* m_resourceDisplay;  // DC: pResourceDisplay, +0x0c

    // Inlined in townManager::Open.
    DC_ADDRESS(0x181418, 0x50)
    DC_LOC(1830, 4)
    CTownNetMsgHandler(TResourceDisplay* pResourceDisplay)
    {
        SetResourceDisplay(pResourceDisplay);
    }

    // Inlined at both DoHall hand-over sites.
    DC_ADDRESS(0x181468, 0x4)
    DC_LOC(1836, 2)  // DC stub
    void SetResourceDisplay(TResourceDisplay* pResourceDisplay)
    {
        m_resourceDisplay = pResourceDisplay;
    }

protected:
    // The town page's one network hook: a gift arriving while the player is
    // inside a town is handled exactly as the adventure map handles it, and
    // then the town's own resource bar is redrawn so the new stock shows.
    // The forward is the base gift handler, called directly on this same
    // object.
    //
    // Evidence: Dreamcast's lines 1844..1849 lie inside the class, after the
    // constructor (1830) and SetResourceDisplay (1836); SoD 3.1 /Od emits
    // the constructor, SetResourceDisplay, this body, the deleting and the
    // implicit destructor in that order.
    VA(0x005c66b0, 0x20)
    DC_ADDRESS(0x18146c, 0x2c)
    MAC_ADDRESS(0x1e3208, 0x3c)
    OD_ADDRESS(0x6db460, 0x30)
    DC_LOC(1844, 6)
    virtual void HandleGiftMsg(CNetMsg* pNetMsg) OVERRIDE
    {
        CAdvMgrNetMsgHandler::HandleGiftMsg(pNetMsg);
        m_resourceDisplay->Update(true, true);
    }
};
SIZE(CTownNetMsgHandler, 0x10);

VA(0x005c2ea0, 0x147)
DC_ADDRESS(0x16a0b0, 0xf4)
MAC_ADDRESS(0x1b8d90, 0x1c4)
DC_LOC(1855, 42)
townObject::townObject(int iTownType, int iObjPos, const char* basename)
{
    char objName[15];
    char outlineName[15];

    currFrame = 0;
    objIcon = NULL;
    objBorder = NULL;
    visible = 1;

    x = g_townObjectPositions[iTownType][iObjPos][1];
    y = g_townObjectPositions[iTownType][iObjPos][2];
    int id = iObjPos;
    objId = id;

    sprintf(objName, DATA_COMPGEN(0x0068c1c4, townObjectSpriteFormat,
                                  "%s.def"), basename);
    objIcon = ResourceManager::GetSprite(objName);
    numFrames = objIcon->GetNumFrames(0);
    w = objIcon->GetWidth();
    h = objIcon->GetHeight();

    if (id != -1) {
        objBorder = new border(x, y, w, h, id, 1);
        if (!objBorder)
            MemError();
    }

    if (g_townObjectMaskNames[iTownType][iObjPos][0] != 0) {
        sprintf(outlineName, DATA_COMPGEN(0x0068c1bc, townObjectMaskFormat,
                                          "%s.pcx"),
                g_townObjectMaskNames[iTownType][iObjPos]);
        objOutline = ResourceManager::GetBitmap816(outlineName);
        outlineName[1] = 'Z';
        objHotspot = ResourceManager::GetBitmap816(outlineName);
    } else {
        objOutline = NULL;
        objHotspot = NULL;
    }
}

// The border is owned outright; the icon, outline and hotspot are shared
// ResourceManager objects. Inlined in UnloadTown.
DC_ADDRESS(0x16a1a4, 0x80)
MAC_ADDRESS(0x1b8f54, 0xcc)
DC_LOC(1900, 11)
townObject::~townObject()
{
    if (objBorder)
        delete objBorder;
    ResourceManager::Dispose(objIcon);
    if (objOutline)
        ResourceManager::Dispose(objOutline);
    // SoD 3.1 /Od 0x6d6600 calls the hotspot's Dispose slot directly.
    if (objHotspot)
        objHotspot->Dispose();
}

DC_ADDRESS(0x16a224, 0x42)
MAC_ADDRESS(0x1b9020, 0x70)
DC_LOC(1913, 4)
void townObject::DrawOutline()
{
    if (objOutline && gConfig.TownOutlines)
        objOutline->Draw(0, 0, w, h,
                           gpWindowManager->screenBitmap, x, y, true);
}

DC_ADDRESS(0x16a268, 0x48)
MAC_ADDRESS(0x1b9090, 0x74)
DC_LOC(1919, 4)
void townObject::DrawHotspot()
{
    if (objHotspot)
        objHotspot->zBufferDraw(
            0, 0, w, h,
            gpTownManager->townWindow->zBuffer,
            x, y, objId + 1);
}

// E:\gamedcs\townmgr.cpp:1925 - the panorama's per-object blitter and
// the compiland's only reader of the "Town Outlines" preference. Three
// decisions in one body: two faction-specific frame overrides taken off
// the town's own building masks, the ordinary numFrames > 2 cycle, then
// the hover outline and the hotspot's z-buffer stamp.

// Both overrides are byte-read: the Dungeon's EXTRA_0 building runs the
// second ten-frame band of its sprite once mage guild 5 is BUILT
// (`built & bitNumber[4]`, the check_included == 0 arm of HasBuilding),
// and a Castle's dock forces frame 1 or 0 off whether the Citadel is
// ACTIVE (`active & bitNumber[8]`, the check_included == 1 arm) rather
// than animating at all.
VA(0x005c2ff0, 0x31F)
DC_ADDRESS(0x16a2b0, 0x2ea)
MAC_ADDRESS(0x1b9104, 0x580)  // anchor-global 0x698784 ("Town Outlines") + anchor-callee CSprite::Draw/Bitmap816::Draw
DC_LOC(1925, 70)
void townObject::Draw(int incFrame, bool drawHotspots)
{
    if (!visible)
        return;
    if (gpTownManager->currTown->townType == eTownDungeon && objId == EXTRA_0_ID) {
        if (gpTownManager->currTown->HasBuilding(MAGE_GUILD5_ID, false)) {
            objIcon->Draw(0, GUILD_LIT_FIRST_FRAME, 0, 0,
                          objIcon->GetWidth(), objIcon->GetHeight(),
                          gpWindowManager->screenBitmap, x, y, false, true);
            if (currFrame != GUILD_LIT_FIRST_FRAME)
                objIcon->Draw(0, currFrame, 0, 0, objIcon->GetWidth(),
                              objIcon->GetHeight(),
                              gpWindowManager->screenBitmap, x, y, false, true);
            if (incFrame == 1) {
                currFrame++;
                if (currFrame == GUILD_LIT_FRAME_END)
                    currFrame = GUILD_LIT_FIRST_FRAME;
            }
        } else {
            objIcon->Draw(0, 0, 0, 0, objIcon->GetWidth(),
                          objIcon->GetHeight(),
                          gpWindowManager->screenBitmap, x, y, false, true);
            if (currFrame != 0)
                objIcon->Draw(0, currFrame, 0, 0, objIcon->GetWidth(),
                              objIcon->GetHeight(),
                              gpWindowManager->screenBitmap, x, y, false, true);
            if (incFrame == 1) {
                currFrame++;
                if (currFrame == GUILD_LIT_FIRST_FRAME)
                    currFrame = 0;
            }
        }
    } else {
        if (gpTownManager->currTown->townType == eTownCastle
            && (objId == DOCK_ID || objId == DOCK_WITH_BOAT_ID)) {
            if (gpTownManager->currTown->HasBuilding(CASTLE_CITADEL_ID, true))
                currFrame = 1;
            else
                currFrame = 0;
        }
        if (numFrames > 2) {
            objIcon->Draw(0, 0, 0, 0, objIcon->GetWidth(),
                          objIcon->GetHeight(),
                          gpWindowManager->screenBitmap, x, y, false, true);
            if (currFrame != 0)
                objIcon->Draw(0, currFrame, 0, 0, objIcon->GetWidth(),
                              objIcon->GetHeight(),
                              gpWindowManager->screenBitmap, x, y, false, true);
            if (incFrame == 1) {
                currFrame++;
                if (currFrame == numFrames)
                    currFrame = 0;
            }
        } else {
            if (numFrames == 0)
                objIcon->Draw(0, 0, 0, 0,
                              objIcon->GetWidth(), objIcon->GetHeight(),
                              gpWindowManager->screenBitmap, x, y, false, true);
            else
                objIcon->Draw(0, currFrame, 0, 0,
                              objIcon->GetWidth(), objIcon->GetHeight(),
                              gpWindowManager->screenBitmap, x, y, false, true);
        }
    }
    if (g_outlinedTownObjectId == objId)
        DrawOutline();
    if (drawHotspots)
        DrawHotspot();
}

// The manager constructor, and with it the whole class layout: two arrays
// cleared (seven creature sprites at +0x40, forty-four town objects at
// +0x5c), the -1 sentinels, and the two file-scope words.
VA(0x005c3310, 0xDF)
DC_ADDRESS(0x16a59c, 0xa8)
MAC_ADDRESS(0x1b9684, 0x154)
OD_ADDRESS(0x6d6ca0, 0x1c4)
DC_LOC(1999, 46)
townManager::townManager()
{
    currTown = NULL;
    dialogWindow = NULL;
    saveWin = NULL;
    objToBuild = -1;
    castleOpen = 0;
    townBank = NULL;
    townPopupBank = NULL;
    multiWin = NULL;
    g_tavernDialog = NULL;
    pNetMsgHandler = NULL;
    pNetMsgHandlerSave = NULL;
    panorama = NULL;
    ZeroMemory(MonPix, sizeof(MonPix));
    ZeroMemory(objects, sizeof(objects));
    numObjects = 0;
    loadedTownType = -1;
    townWindow = NULL;
    garrisonStrip = NULL;
    heroStrip = NULL;
    currStrip = NULL;
    currIndex = -1;
    srcStrip = NULL;
    srcIndex = -1;
    destStrip = NULL;
    destIndex = -1;
    lastHover = -1;
    lastQualifier = -1;
    command = -1;
    canBuyMask = 0;
    canBuildMask = 0;
}

// The town's free buildings, and the compiland's only reader of the
// flag at 0x6aaa5c. With the flag set, every building the town type is
// eligible for and has not built yet goes up at once - the loop walks
// bitNumber straight through all 44 building ids and tests both 64-bit
// masks; with it clear, only the one faction bonus each of the four
// towns that has one gets: Castle and Fortress EXTRA_2, Stronghold
// EXTRA_3, Conflux EXTRA_1, and nothing at all for the other five.
VA(0x005c33f0, 0xDC)
DC_ADDRESS(0x16a644, 0xe8)
MAC_ADDRESS(0x1b97d8, 0x174)
OD_ADDRESS(0x6d6ee0, 0x110)
DC_LOC(2047, 210)
void townManager::SetupExtraStuff()
{
    if (townCheat) {
        for (int i = 0; i < MAX_BUILDING_TYPE; i++) {
            if (!(currTown->HasBuilding(i, true))
                && (gTownEligibleBuildMask[currTown->townType] & bitNumber[i]))
                currTown->BuildBuilding(i, false, true);
        }
    } else {
        switch (currTown->townType) {
        case eTownCastle:
        case eTownFortress:
            currTown->create_building(EXTRA_2_ID);
            break;
        case eTownStronghold:
            currTown->create_building(EXTRA_3_ID);
            break;
        case eTownConflux:
            currTown->create_building(EXTRA_1_ID);
            break;
        }
    }
}

// ---------------------------------------------------------------------
VA(0x005c34d0, 0x23D2)
DC_ADDRESS(0x16a72c, 0x6c4)
MAC_ADDRESS(0x1b994c, 0x3a7c)
DC_LOC(2261, 178)
TTownScreenWindow::TTownScreenWindow()
    : heroWindow(0, 0, 800, 600, BACKDROP)
{
    topTown = gpGame->GetLocalPlayer()->FindTown(gpTownManager->currTown->id) - 1;
    if (topTown > gpGame->GetLocalPlayer()->numTowns - 3)
        topTown = gpGame->GetLocalPlayer()->numTowns - 3;
    if (topTown < 0)
        topTown = 0;

    zBuffer = new unsigned short[width * height];
    ZeroMemory(zBuffer, width * height * sizeof(zBuffer[0]));

    Widgets.reserve(96);

    Widgets.push_back(new border(0, 0, 800, 375, PANORAMA_ID, 1));
    Widgets.push_back(new bitmapBorder(0, 374, 800, 226, TOWN_BOTTOM_ID,
                                       "townscrn.pcx", 0x800));

    Widgets.push_back(new iconWidget(241, 387, 58, 64, CREST_ID, "crest58.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new bitmapBorder(241, 387, 58, 64, GARRISON_PORTRAIT_ID, NULL, 0x800));
    Widgets.push_back(new iconWidget(241, 387, 58, 64, GARRISON_PORTRAIT_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new bitmapBorder(241, 483, 58, 64, PORTRAIT_ID, NULL, 0x800));
    Widgets.push_back(new iconWidget(241, 483, 58, 64, VISITING_PORTRAIT_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(744, 430, 48, 32, TOWN_0_ID, "ITPA.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(744, 462, 48, 32, TOWN_1_ID, "ITPA.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(744, 494, 48, 32, TOWN_2_ID, "ITPA.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(744, 494, 48, 32, SELECTOR_ID, "ITPA.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(15, 387, 58, 64, TOWN_PORTRAIT_ID, "itpt.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(80, 413, 38, 38, HALL_ICON_ID, "itmtl.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(122, 413, 38, 38, CASTLE_ICON_ID, "itmcl.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(
        163, 434, 64, 18, NULL, "smalfont.fnt",
        font::PRIMARY, INCOME_TEXT_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    // Dreamcast's local bonus_location places each growth icon and its label.
    DATA(0x006436e0) static const POINT bonus_location[8] = {
        { 22, 459 }, { 77, 459 }, { 132, 459 }, { 187, 459 },
        { 22, 507 }, { 77, 507 }, { 132, 507 }, { 187, 507 }
    };
    for (int i = 0; i < 8; i++) {
        growth_bonus_icon[i] = new iconWidget(
            bonus_location[i].x, bonus_location[i].y, 32, 32, 164 + i,
            "cprsmall.def", 0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        Widgets.push_back(growth_bonus_icon[i]);
        growth_bonus_text[i] = new textWidget(
            bonus_location[i].x, bonus_location[i].y + 32, 32, 20,
            "", "smalfont.fnt", font::WHITE, 172 + i,
            font::CENTER_JUSTIFIED, 0, 8);
        Widgets.push_back(growth_bonus_text[i]);
    }

    Widgets.push_back(new iconWidget(305, 387, 58, 64, TOWN_GARRISON_0_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(367, 387, 58, 64, TOWN_GARRISON_1_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 387, 58, 64, TOWN_GARRISON_2_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(491, 387, 58, 64, TOWN_GARRISON_3_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(553, 387, 58, 64, TOWN_GARRISON_4_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(615, 387, 58, 64, TOWN_GARRISON_5_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(677, 387, 58, 64, TOWN_GARRISON_6_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(
        305, 436, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_0_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        367, 436, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_1_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        429, 436, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_2_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        491, 436, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_3_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        553, 436, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_4_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        615, 436, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_5_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        677, 436, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_6_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));

    Widgets.push_back(new iconWidget(305, 387, 58, 64, TOWN_GARRISON_0_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(367, 387, 58, 64, TOWN_GARRISON_1_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 387, 58, 64, TOWN_GARRISON_2_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(491, 387, 58, 64, TOWN_GARRISON_3_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(553, 387, 58, 64, TOWN_GARRISON_4_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(615, 387, 58, 64, TOWN_GARRISON_5_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(677, 387, 58, 64, TOWN_GARRISON_6_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(305, 483, 58, 64, HERO_ARMY_0_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(367, 483, 58, 64, HERO_ARMY_1_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 483, 58, 64, HERO_ARMY_2_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(491, 483, 58, 64, HERO_ARMY_3_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(553, 483, 58, 64, HERO_ARMY_4_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(615, 483, 58, 64, HERO_ARMY_5_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(677, 483, 58, 64, HERO_ARMY_6_ID, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(
        305, 532, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_0_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        367, 532, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_1_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        429, 532, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_2_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        491, 532, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_3_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        553, 532, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_4_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        615, 532, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_5_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        677, 532, 58, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_6_TEXT_ID, font::RIGHT_JUSTIFIED, 0, 8));

    Widgets.push_back(new iconWidget(305, 483, 58, 64, HERO_ARMY_0_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(367, 483, 58, 64, HERO_ARMY_1_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 483, 58, 64, HERO_ARMY_2_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(491, 483, 58, 64, HERO_ARMY_3_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(553, 483, 58, 64, HERO_ARMY_4_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(615, 483, 58, 64, HERO_ARMY_5_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(677, 483, 58, 64, HERO_ARMY_6_SELECTOR_ID, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new button(744, 414, 48, 16, TOWN_UP_ARROW_ID, "iam014.def",
                                 0, 1, false, 0, 2));
    Widgets.push_back(new button(744, 526, 48, 16, TOWN_DOWN_ARROW_ID, "iam015.def",
                                 0, 1, false, 0, 2));
    Widgets.push_back(new button(744, 382, 48, 30, DIVIDE_ID, "tsbtns.def",
                                 0, 1, false, 32, 2));
    button* control = new button(744, 544, 48, 30, DIALOG_RETURN_CLOSE,
                                 "tsbtns.def", 4, 5, true, 28, 2);
    control->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(control);

    Widgets.push_back(new bitmapBackedTextWidget(
        7, 555, 734, 19, NULL,
        "smalfont.fnt", "TStatBar.pcx",
        font::PRIMARY, TOWN_TEXT_ID, 1, 0));
    Widgets.push_back(new textWidget(
        85, 387, 147, 20, NULL, "medfont.fnt",
        font::PRIMARY, TOWN_NAME_ID, font::LEFT_JUSTIFIED, 0, 8));

    for (widget** it = Widgets.begin(); it != Widgets.end(); it++) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x005c58b0, 0x21, SCALAR_DELETING_DTOR, TTownScreenWindow)

VA(0x005c58e0, 0x82)
DC_ADDRESS(0x16adf0, 0x76)
MAC_ADDRESS(0x1bd3c8, 0xcc)
OD_ADDRESS(0x6d9da0, 0xd0)
DC_LOC(2444, 14)
TTownScreenWindow::~TTownScreenWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
    if (zBuffer) {
        delete[] zBuffer;
        zBuffer = NULL;
    }
}

VA(0x005c5970, 0x124)
DC_ADDRESS(0x16ae68, 0xf0)
MAC_ADDRESS(0x1bd494, 0x1c4)
OD_ADDRESS(0x6d9eb0, 0x131)
DC_LOC(2460, 44)
void TTownScreenWindow::UpdateTownLocator(int i)
{
    message msg;
    msg.id = MESSAGE_WIDGET;

    playerData* player = gpGame->GetLocalPlayer();
    msg.codeY = i + 0x9b;
    if (i >= player->numTowns) {
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.extra = 0;
        BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_ACTIVE;
        BroadcastMessage(msg);
        return;
    }

    int townId = player->towns[topTown + i];
    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_ACTIVE;
    BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.extra = gpGame->GetTown(townId)->GetPortraitFrame(true);
    BroadcastMessage(msg);

    if (topTown + i == g_activeTownSlot) {
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.codeY = 0xa3;
        msg.extra = widget::WIDGET_DRAWN;
        BroadcastMessage(msg);

        msg.codeX = widget::WIDGET_SET_Y;
        msg.extra = (i << 5) + 0x1ae;
        BroadcastMessage(msg);
    }
}

VA(0x005c5aa0, 0x95)
DC_ADDRESS(0x16af58, 0xd8)
MAC_ADDRESS(0x1bd658, 0x11c)
OD_ADDRESS(0x6da030, 0xf1)
DC_LOC(2506, 18)
void TTownScreenWindow::UpdateTownLocators()
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, 0xa3,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    for (int i = 0; i < 3; ++i)
        UpdateTownLocator(i);

    if (topTown == 0)
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, 0x98,
                         widget::WIDGET_DIMMED_NODRAW);
    else
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, 0x98,
                         widget::WIDGET_DIMMED_NODRAW);

    if (topTown >= gpGame->GetLocalPlayer()->numTowns - 3)
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, 0x99,
                         widget::WIDGET_DIMMED_NODRAW);
    else
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, 0x99,
                         widget::WIDGET_DIMMED_NODRAW);
    DrawWindow(false, 0x9b, 0xa3);
}

// Ordinary members proven by the DC declarations and calls; inlined in Main.
DC_ADDRESS(0x16b030, 0x52)
MAC_ADDRESS(0x1bd774, 0x90)
DC_LOC(2526, 16)
void TTownScreenWindow::DoTownKnob(bool up)
{
    playerData* player = gpGame->GetLocalPlayer();
    if (up) {
        if (topTown > 0)
            topTown--;
    } else {
        if (topTown < player->numTowns - 3)
            topTown++;
    }
    UpdateTownLocators();
}

// TTownScreenWindow::bonus_right_click (`(long id)`):
// the growth-bonus popup, keyed by the BONUS INDEX (0..7), which is why
// both the icon and the text row subtract their own first id.
DC_ADDRESS(0x16b084, 0x62)
MAC_ADDRESS(0x1bd804, 0xcc)
DC_LOC(2547, 10)
void TTownScreenWindow::bonus_right_click(long id)
{
    if (bonus_creatures[id] == -1)
        return;
    int popupX = growth_bonus_icon[id]->x + growth_bonus_icon[id]->width;
    int popupY = growth_bonus_icon[id]->y;
    // DC 0x16b0b2 calls widget::get_rclick_text; retail Main expands
    // the same right-click/rollover fallback at both bonus arms.
    NormalDialog(growth_bonus_icon[id]->get_rclick_text(),
        NORMAL_DIALOG_POPUP, popupX, popupY,
        RES_MONSTER, bonus_creatures[id], -1, 0, -1, 0, -1, 0);
}

// The bonus-display formatter: one growth-bonus slot per built dwelling
// plus Dungeon's summoning portal, each an icon (creature portrait), a
// "+N" text, and a right-click breakdown of every growth modifier -
// castle/citadel, the Legion artifacts, the horde building, the
// generator bonus and the Grail. DC records the locals
// help_text/right_text/iOffsetToMon/i/creature. The neighbouring
// DoTownKnob/bonus_right_click helpers serve townManager::Main.
// Only positive extra growth enters the breakdown.
VA(0x005c5b40, 0x878)
DC_ADDRESS(0x16b0e8, 0x630)
MAC_ADDRESS(0x1bd8d0, 0x95c)  // order-map(UpdateTownLocators 0x5c5aa0 .. HandleGiftMsg 0x5c66b0) + body(get_growth_rate/get_castle_growth_bonus/GetBuildingName/format_string) + arity(ret 4, town*)
DC_LOC(2562, 152)
void TTownScreenWindow::set_bonus_display(town* currTown)
{
    int count = 0;
    int slot;
    long growth;
    int iOffsetToMon;
    TCreatureType creature;
    std::string help_text;
    std::string right_text;
    const char* name;
    int i;

    memset(bonus_creatures, eCreatureNone, sizeof(bonus_creatures));

    for (i = 0; i < TOWN_DWELLING_COUNT; i++) {
        if (!currTown->HasBuilding(DWELLING_0_ID + i, true))
            continue;
        slot = i;
        if (currTown->HasBuilding(DWELLING_0_UPG_ID + i, true))
            slot = i + TOWN_DWELLING_COUNT;

        creature = gDwellingType[currTown->townType][slot];
        growth = akCreatureTypeTraits[creature].growthRate;
        iOffsetToMon = currTown->get_growth_rate(slot) - growth;
        name = GetArmyName(creature, 1);

        help_text = format_string((*GameText)[GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT], name);
        right_text = format_string((*GameText)[GENERAL_TEXT_WEEKLY_GROWTH_IS_FORMAT], name,
                                   growth + iOffsetToMon);
        if (iOffsetToMon > 0) {
            right_text += format_string((*GameText)[GENERAL_TEXT_BASIC_GROWTH_FORMAT],
                                        growth);

            if (currTown->get_castle_growth_bonus(creature) > 0) {
                const char* buildingName;
                if (currTown->HasBuilding(CASTLE_CASTLE_ID, false))
                    buildingName = GetBuildingName(currTown->townType,
                                                   CASTLE_CASTLE_ID);
                else if (currTown->HasBuilding(CASTLE_CITADEL_ID, false))
                    buildingName = GetBuildingName(currTown->townType,
                                                   CASTLE_CITADEL_ID);
                else
                    buildingName = GetBuildingName(currTown->townType,
                                                   CASTLE_FORT_ID);
                right_text += format_string(
                    DATA_COMPGEN(0x0068c1f0, signedBonusFormat, "\n%s %+d"),
                    buildingName,
                    currTown->get_castle_growth_bonus(creature));
                iOffsetToMon -= currTown->get_castle_growth_bonus(creature);
            }

            if (currTown->playerOwner >= 0) {
                long legionBonus = currTown->get_statue_of_legion_bonus(slot);
                if (legionBonus > 0) {
                    right_text += format_string(
                        DATA_COMPGEN(0x0068c1e8, plusBonusFormat, "\n%s +%d"),
                        akArtifactTraits[0x85].m_name, legionBonus);
                    iOffsetToMon -= legionBonus;
                }
                legionBonus = currTown->get_legion_bonus(slot);
                if (legionBonus > 0) {
                    // Tier n's growth artifact, eArtifactLegsOfLegion
                    // (0x76) .. eArtifactHeadOfLegion (0x7a) in DC
                    // enum order. The dispatch domain is the dwelling
                    // INDEX (tier - 1, town::get_legion_bonus's dwelling%7+1
                    // read backwards).
                    int artifact = -1;
                    switch (i) {
                    case TOWN_DWELLING_TIER_2 - 1:
                        artifact = 0x76;
                        break;
                    case TOWN_DWELLING_TIER_3 - 1:
                        artifact = 0x77;
                        break;
                    case TOWN_DWELLING_TIER_4 - 1:
                        artifact = 0x78;
                        break;
                    case TOWN_DWELLING_TIER_5 - 1:
                        artifact = 0x79;
                        break;
                    case TOWN_DWELLING_TIER_6 - 1:
                        artifact = 0x7a;
                        break;
                    }
                    right_text += format_string(
                        DATA_COMPGEN(0x0068c1e8, plusBonusFormat, "\n%s +%d"),
                        akArtifactTraits[artifact].m_name, legionBonus);
                    iOffsetToMon -= legionBonus;
                }
            }

            if (currTown->get_horde_bonus(slot) > 0) {
                int hordeBuilding = currTown->get_horde(slot);
                right_text += format_string(
                    DATA_COMPGEN(0x0068c1e8, plusBonusFormat, "\n%s +%d"),
                    GetBuildingName(currTown->townType, hordeBuilding),
                    currTown->get_horde_bonus(slot));
                iOffsetToMon -= currTown->get_horde_bonus(slot);
            }

            if (currTown->get_generator_bonus(slot) > 0) {
                right_text += format_string((*GameText)[GENERAL_TEXT_EXTERNAL_DWELLINGS_FORMAT],
                                            currTown->get_generator_bonus(slot));
                iOffsetToMon -= currTown->get_generator_bonus(slot);
            }

            if (iOffsetToMon > 0 && currTown->HasBuilding(HOLY_GRAIL_ID, true))
                right_text += format_string(
                    DATA_COMPGEN(0x0068c1f0, signedBonusFormat, "\n%s %+d"),
                    GetBuildingName(currTown->townType, HOLY_GRAIL_ID),
                    iOffsetToMon);
        }

        growth_bonus_icon[count]->SetIconFrame(creature + 2);
        growth_bonus_icon[count]->set_help_text(help_text.c_str(),
                                                right_text.c_str(), true);
        growth_bonus_icon[count]->set_visible(true);
        sprintf(gText, DATA_COMPGEN(0x006817c0, plusDecimalFormat, "+%d"),
                currTown->get_growth_rate(slot));
        growth_bonus_text[count]->SetText(gText);
        growth_bonus_text[count]->set_help_text(help_text.c_str(),
                                                right_text.c_str(), true);
        growth_bonus_text[count]->set_visible(true);
        bonus_creatures[count] = creature;
        count++;
    }

    if (currTown->townType == eTownDungeon
        && currTown->HasBuilding(EXTRA_1_ID, false)) {
        if (currTown->summoningType == eCreatureNone)
            currTown->SetSummoningGenerator();
        if (currTown->summoningType != eCreatureNone) {
            name = GetArmyName(currTown->summoningType, 1);

            help_text = format_string((*GameText)[GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT], name);
            right_text = format_string((*GameText)[GENERAL_TEXT_WEEKLY_GROWTH_IS_FORMAT], name, 0);

            growth_bonus_icon[count]->SetIconFrame(
                currTown->summoningType + 2);
            growth_bonus_icon[count]->set_help_text(help_text.c_str(),
                                                    right_text.c_str(), true);
            growth_bonus_icon[count]->set_visible(true);
            growth_bonus_text[count]->SetText(
                DATA_COMPGEN(0x006817bc, plusZeroText, "+0"));
            growth_bonus_text[count]->set_help_text(help_text.c_str(),
                                                    right_text.c_str(), true);
            growth_bonus_text[count]->set_visible(true);
            bonus_creatures[count] = currTown->summoningType;
            count++;
        }
    }

    for (; count < 8; count++) {
        growth_bonus_icon[count]->set_visible(false);
        growth_bonus_icon[count]->set_help_text("",
                                                "", true);
        growth_bonus_text[count]->set_visible(false);
        growth_bonus_text[count]->set_help_text("",
                                                "", true);
    }
}

VA(0x005c63c0, 0x2E1)
DC_ADDRESS(0x16b718, 0x2ca)
MAC_ADDRESS(0x1be22c, 0x2f4)
DC_LOC(2716, 114)
int townManager::Open(int newPriority)
{
    hero* thisHero;

    gpInputManager->Flush();
    StartMouseThread();
    gpGame->CheckHeroConsistency();
    PollSound();

    townWindow = new TTownScreenWindow;
    if (!townWindow)
        MemError();

    glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] = GameTime::Get() + 150;
    objToBuild = -1;
    dialogWindow = NULL;
    townBank = NULL;
    townPopupBank = NULL;
    multiWin = NULL;
    g_tavernDialog = NULL;
    pNetMsgHandler = NULL;
    pNetMsgHandlerSave = NULL;
    ZeroMemory(MonPix, sizeof(MonPix));
    ZeroMemory(objects, sizeof(objects));
    currIndex = -1;
    srcIndex = -1;
    destIndex = -1;
    command = -1;
    loadedTownType = -1;
    castleOpen = 0;
    lastHover = -1;
    lastQualifier = 0;
    numObjects = 0;
    saveWin = NULL;
    garrisonStrip = NULL;
    heroStrip = NULL;
    currStrip = NULL;
    srcStrip = NULL;
    destStrip = NULL;
    panorama = NULL;
    divideStatus = 0;
    strcpy(townText, "");
    g_outlinedTownObjectId = -1;

    g_activeTownSlot = gpGame->GetLocalPlayer()->FindTown(currTown->id);
    SetupExtraStuff();

    townBank = new TResourceDisplay(townWindow, false);
    SetupTown(true);
    StopMouseThread();

    id = 0x800;
    priority = newPriority;
    status = STATUS_ACTIVE;
    strcpy(cMgrName, "townManager");
    gpInputManager->Flush();

    if (currTown->garrisonHero != -1) {
        thisHero = gpGame->GetHero(currTown->garrisonHero);
        currTown->ApplySpecialBuildingEffect(thisHero);
    }
    if (currTown->occupyingHero != -1) {
        thisHero = gpGame->GetHero(currTown->occupyingHero);
        currTown->ApplySpecialBuildingEffect(thisHero);
    }

    if (gbRemoteOn) {
        pNetMsgHandler = new CTownNetMsgHandler(townBank);
        pNetMsgHandlerSave = pDPlay->GetNetMsgHandler();
        pDPlay->SetNetMsgHandler(pNetMsgHandler);
    }

    return 0;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x1bf520, 0x70, IMPLICIT_DTOR, CTownNetMsgHandler)

// DC 0x16b9f2 first evicts the console sprite cache, as in open/UnloadTown.
DC_ADDRESS(0x16b9e4, 0xac)
MAC_ADDRESS(0x1be520, 0xac)
DC_LOC(2833, 20)
void townManager::ChangeTown(bool fade)
{
    StartMouseThread();
    SetupExtraStuff();
    SetupTown(fade);
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = -1;
    SetCommandAndText(msg);
    StopMouseThread();
}

// The town page's bottom info row: the hall icon, the fort icon and the
// gold line, broadcast one after another through the SAME message
// record, and then the faction-bonus panel the page's own window owns.

// The status buffer is kb's shared gText, not a frame local: the
// sprintf writes the absolute .bss address and the broadcast passes the
// same one.
VA(0x005c66d0, 0x199)
DC_ADDRESS(0x16ba90, 0x114)
MAC_ADDRESS(0x1be5cc, 0x2bc)
OD_ADDRESS(0x6db590, 0x196)
DC_LOC(2855, 39)
void townManager::UpdateTownInfo()
{
    message msg;
    msg.id = MESSAGE_WIDGET;

    int frame = 0;
    if (currTown->HasBuilding(HALL_TOWN_ID, false))
        frame = 1;
    else if (currTown->HasBuilding(HALL_CITY_ID, false))
        frame = 2;
    else if (currTown->HasBuilding(HALL_CAPITOL_ID, false))
        frame = 3;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = 0x9e;
    msg.extra = frame;
    townWindow->BroadcastMessage(msg);

    frame = 3;
    if (currTown->HasBuilding(CASTLE_FORT_ID, false))
        frame = 0;
    else if (currTown->HasBuilding(CASTLE_CITADEL_ID, false))
        frame = 1;
    else if (currTown->HasBuilding(CASTLE_CASTLE_ID, false))
        frame = 2;
    msg.codeY = 0x9f;
    msg.extra = frame;
    townWindow->BroadcastMessage(msg);

    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
            currTown->get_gold_income(true));
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 0xa0;
    msg.extra = reinterpret_cast<int>(gText);
    townWindow->BroadcastMessage(msg);

    townWindow->set_bonus_display(currTown);
}

// Putting a town on the screen. The page's five text/icon widgets are
// refreshed first, and then the body forks on ONE test - whether the
// faction of the town being shown differs from the faction the page is
// already built for. A different faction rebuilds the panorama from
// scratch (old town unloaded, new background border, forty-four object
// slots walked in the faction's own draw order); the same faction keeps
// every object and only re-syncs its visibility and frame. Both arms
// end in the same place, which is why the fade-in block appears twice
// rather than once after the join.

// The fork is on loadedTownType, the faction the page currently holds,
// and the -1 in front of UnloadTown is the "nothing loaded yet" sentinel the
// constructor seeds it with.

// GetLocalPlayer is called for its side effect and its result dropped -
// retail's own dead call, one statement ahead of the palette broadcast
// that uses GetLocalPlayerGamePos instead. Transcribed faithfully, the
// dead-call rule.

// The building masks are tested straight off town.h's bitNumber table: the
// panorama arm tests `built`, the dwelling sweep `active`.

// The last sweep is the fort page's seven creature pictures. Each row
// shows the UPGRADED dwelling's creature when the town has that upgrade
// built, which is what the +7 slot shift is, and the picture itself
// comes from the creature-traits table's sprite name.

// DC records one function-local `objToLoad`, reused by both building loops.
VA(0x005c6870, 0x59F)
DC_ADDRESS(0x16bba4, 0x540)
MAC_ADDRESS(0x1be888, 0x738)  // anchor-caller(Open 0x5c63c0 + Main) + anchor-callee(UnloadTown/NewStrips/RedrawTownScreen) + anchor-string %sBack.pcx
DC_LOC(2897, 163)
void townManager::SetupTown(bool fade)
{
    int i;
    message msg;
    msg.id = MESSAGE_WIDGET;

    g_turnDuration.Pause();
    currTown->update_shipyard();

    sprintf(gText, gpGame->GetTownName(currTown->id));
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 149;
    msg.extra = reinterpret_cast<int>(gText);
    townWindow->BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TOWN_SCREEN]);
    msg.codeY = 151;
    msg.extra = reinterpret_cast<int>(gText);
    townWindow->BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = 150;
    msg.extra = currTown->GetPortraitFrame(false);
    townWindow->BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_DIMMED_NODRAW;
    msg.codeY = 154;
    townWindow->BroadcastMessage(msg);

    // Dead in retail (never used; SoD 3.1 /Od 0x6db8bf, unconfirmed in
    // Complete): the local player, read into a local nothing reads.
    playerData* thisPlayer = gpGame->GetLocalPlayer();
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 148;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    townWindow->BroadcastMessage(msg);

    if (!fade)
        townWindow->DrawWindow(false, 148, 150);

    if (loadedTownType != currTown->townType) {
        if (loadedTownType != -1)
            UnloadTown();

        townBank->Update(true, false);
        sprintf(gText, "%sBack.pcx", g_townBackgroundPrefix[currTown->townType]);
        panorama = new bitmapBorder16(0, 0, 800, 374, 147, gText, 0x800);
        numObjects = 0;
        for (i = 0; i < MAX_BUILDING_TYPE; i++) {
            int objToLoad = g_townBuildingDrawOrder[currTown->townType][i];
            if (objToLoad != -1) {
                objects[numObjects] = new townObject(
                    currTown->townType, objToLoad,
                    g_townBuildingSprites[currTown->townType][objToLoad]);
                if (!objects[numObjects])
                    MemError();
                if (objects[numObjects]->objBorder) {
                    if (!(currTown->HasBuilding(objToLoad, false))) {
                        objects[numObjects]->objBorder->status
                            &= ~widget::WIDGET_ACTIVE;
                        objects[numObjects]->visible = 0;
                    }
                    townWindow->AddWidget(
                        objects[numObjects]->objBorder, -1);
                }
                numObjects++;
            }
        }
        if (fade && !gpWindowManager->isWaitingForFadeIn)
            gpWindowManager->FadeScreen(1, 4, true);
        gpWindowManager->AddWindow(townWindow, 0, true);
    } else {
        numObjects = 0;
        for (i = 0; i < MAX_BUILDING_TYPE; i++) {
            int objToLoad = g_townBuildingDrawOrder[currTown->townType][i];
            if (objToLoad != -1) {
                if (objects[numObjects]->objBorder) {
                    if (!(currTown->HasBuilding(objToLoad, false))) {
                        objects[numObjects]->objBorder->status
                            &= ~widget::WIDGET_ACTIVE;
                        objects[numObjects]->visible = 0;
                    } else {
                        objects[numObjects]->objBorder->status
                            |= widget::WIDGET_ACTIVE;
                        objects[numObjects]->visible = 1;
                    }
                }
                objects[numObjects]->currFrame = 0;
                numObjects++;
            }
        }
        if (fade && !gpWindowManager->isWaitingForFadeIn)
            gpWindowManager->FadeScreen(1, 4, true);
        if (heroStrip)
            delete heroStrip;
        heroStrip = NULL;
        if (garrisonStrip)
            delete garrisonStrip;
        garrisonStrip = NULL;
    }

    townWindow->UpdateTownLocators();
    gpSoundManager->StartMP3(g_townMusic[currTown->townType], 0, true);
    NewStrips();

    loadedTownType = currTown->townType;
    destStrip = NULL;
    srcStrip = NULL;
    currStrip = NULL;
    destIndex = -2;
    srcIndex = -2;
    currIndex = -2;

    for (i = 0; i < TOWN_DWELLING_COUNT; i++) {
        if (currTown->HasBuilding(DWELLING_0_UPG_ID + i, true))
            currentDwellingIDOff[i] = i + TOWN_DWELLING_COUNT;
        else
            currentDwellingIDOff[i] = i;
        MonPix[i] = ResourceManager::GetSprite(
            akCreatureTypeTraits[gDwellingType[currTown->townType][currentDwellingIDOff[i]]]
                .m_sprite_name);
    }

    RedrawTownScreen();
    if (fade)
        gpWindowManager->FadeScreen(0, 4, false);
    g_turnDuration.Resume();
}

// The garrison strip's icon set is 0xa1 when nobody is standing in the
// slot and 0xa2 when somebody is, and the icon FRAME is the town's
// owner in the first case and the hero's portrait in the second - the
// two arms differ in exactly those two arguments plus the group they
// draw. The visiting strip's ids start at 0x7c rather than 0x64, and
// its empty arm draws no group at all.
VA(0x005c6e10, 0x29B)
DC_ADDRESS(0x16c0e4, 0x1f4)
MAC_ADDRESS(0x1befc0, 0x308)  // MAC_ABSTRACTION_FROM(tokens1:dfa462667662,13.7887): HasBuilding preserves the get_building_mask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
OD_ADDRESS(0x6dc180, 0x34a)
DC_LOC(3062, 79)
void townManager::NewStrips()
{
    if (currTown->garrisonHero != -1) {
        hero* garrisonHero = gpGame->GetHero(currTown->garrisonHero);
        garrisonStrip = new strip(
            241, 387, 0, 0xa2,
            gpGame->GetHero(currTown->garrisonHero)->portrait,
            currTown->playerOwner,
            garrisonHero, &garrisonHero->heroArmy,
            0x64, false, townWindow);
        if (!garrisonStrip)
            MemError();
    } else {
        garrisonStrip = new strip(
            241, 387, 0, 0xa1,
            currTown->playerOwner, currTown->playerOwner, NULL,
            &currTown->get_army(),
            0x64, false, townWindow);
        if (!garrisonStrip)
            MemError();
    }

    if (currTown->occupyingHero != -1) {
        hero* visitingHero = gpGame->GetHero(currTown->occupyingHero);
        heroStrip = new strip(
            241, 483, 1, 0xa2,
            visitingHero->portrait, visitingHero->playerOwner,
            visitingHero, &visitingHero->heroArmy,
            0x7c, false, townWindow);
        if (!heroStrip)
            MemError();
        if (currTown->HasBuilding(MAGE_GUILD_ID, true))
            currTown->GiveSpells(NULL);
    } else {
        heroStrip = new strip(
            241, 483, 1, 0xa2, -1,
            gpGame->GetLocalPlayerGamePos(), NULL, NULL, -1, false, townWindow);
        if (!heroStrip)
            MemError();
    }

    destStrip = NULL;
    srcStrip = NULL;
    destIndex = -1;
    srcIndex = -1;
}

// Each panorama object is unhooked from the town window BEFORE it is
// freed, and the unhook reads the border straight out of the object, so
// the window is left holding no dangling widget. The count is re-read
// from the manager every iteration.
VA(0x005c70b0, 0xFA)
DC_ADDRESS(0x16c2d8, 0x110)
MAC_ADDRESS(0x1bf2c8, 0x13c)
DC_LOC(3143, 29)
void townManager::UnloadTown()
{
    int i;

    for (i = 0; i < TOWN_DWELLING_COUNT; i++) {
        if (MonPix[i])
            ResourceManager::Dispose(MonPix[i]);
    }

    if (heroStrip)
        delete heroStrip;
    heroStrip = NULL;
    if (garrisonStrip)
        delete garrisonStrip;
    garrisonStrip = NULL;

    for (i = 0; i < numObjects; i++) {
        townWindow->RemoveWidget(objects[i]->objBorder);
        delete objects[i];
        objects[i] = NULL;
    }

    if (panorama) {
        delete panorama;
        panorama = NULL;
    }
}

// The manager's Close, slot 1 of vtable 0x643720 and the second of its
// three virtuals. UnloadTown 0x5c70b0 drops the town itself; what is
// left here is the two windows the manager owns, the fade back to the
// adventure map, and the network arm that hands the dialog pump's
// helper back before dropping the popup it was driving.
VA(0x005c71b0, 0x9C)
DC_ADDRESS(0x16c3e8, 0x130)
MAC_ADDRESS(0x1bf404, 0x11c)
OD_ADDRESS(0x6dc7f0, 0x144)
DC_LOC(3175, 35)
void townManager::Close()
{
    UnloadTown();
    if (townWindow) {
        gpWindowManager->RemoveWindow(townWindow);
        delete townWindow;
    }
    townWindow = NULL;
    if (townBank) {
        delete townBank;
        townBank = NULL;
    }
    gpWindowManager->FadeScreen(1, 4, true);
    if (gbRemoteOn && pNetMsgHandler) {
        pDPlay->SetNetMsgHandler(pNetMsgHandlerSave);
        delete pNetMsgHandler;
        pNetMsgHandler = NULL;
    }
    status = 0;
}

// The status line for a hero-to-hero drag on the town page, and the
// command that goes with it. The two strips the page is dragging
// between are srcStrip and destStrip; the town's two hero ids pick
// the heroes out of the game.

// Four outcomes, and the command number is what distinguishes them:
// 4 when both ends are the same strip (a click, not a drag), 8 and 7
// for a drop onto an empty far end - 8 dropping onto the visiting
// slot, 7 onto the garrison - and 9 for a genuine two-hero exchange.
// Anything that fails the ownership test takes the refusal line and
// leaves the command alone.
VA(0x005c7250, 0x1AB)
DC_ADDRESS(0x16c518, 0x18e)
MAC_ADDRESS(0x1bf590, 0x1ec)
DC_LOC(3213, 59)
void townManager::SetHeroCommand()
{
    if (!srcStrip || !destStrip)
        return;

    hero* visitingHero = gpGame->GetHero(currTown->occupyingHero);
    hero* garrisonHero = gpGame->GetHero(currTown->garrisonHero);

    if (srcStrip == destStrip) {
        if (!srcStrip->m_pos)
            sprintf(townText, cTownCommand[4], garrisonHero->name);
        else
            sprintf(townText, cTownCommand[4], visitingHero->name);
        command = 4;
    } else if (!srcStrip->m_pos) {
        if (currTown->occupyingHero == -1) {
            sprintf(townText, cTownCommand[6], garrisonHero->name);
            command = 8;
        } else if (garrisonHero->playerOwner == visitingHero->playerOwner) {
            sprintf(townText, cTownCommand[7], garrisonHero->name,
                    visitingHero->name);
            command = 9;
        } else {
            strcpy(townText, cTownCommand[9]);
        }
    } else {
        if (visitingHero->playerOwner == currTown->playerOwner) {
            if (currTown->garrisonHero == -1) {
                sprintf(townText, cTownCommand[6], visitingHero->name);
                command = 7;
            } else {
                sprintf(townText, cTownCommand[7], visitingHero->name,
                        garrisonHero->name);
                command = 9;
            }
        } else {
            strcpy(townText, cTownCommand[9]);
        }
    }
}

VA(0x005c7400, 0x391)
DC_ADDRESS(0x16c6a8, 0x296)
MAC_ADDRESS(0x1bf77c, 0x454)
DC_LOC(3274, 104)
void townManager::SetArmyCommand(int splitEnabled, bool join_dialog)
{
    command = -1;
    bool restricted = false;
    if (srcStrip->m_group->GetNumArmies() == 1) {
        if (currTown) {
            if (srcStrip == heroStrip || currTown->garrisonHero != -1) {
                if (destStrip != srcStrip)
                    restricted = true;
            }
        } else if (srcStrip == heroStrip && destStrip != srcStrip) {
            restricted = true;
        }
    }

    if (srcStrip == destStrip && srcIndex == destIndex) {
        sprintf(townText, cTownCommand[4],
                GetArmyName(srcStrip->m_group->armies[srcIndex], 2));
        command = 1;
        return;
    }

    if (srcStrip->m_owner != giCurPlayer) {
        select_army(destStrip, destIndex, join_dialog);
        return;
    }

    int sameStack = 0;
    if (destStrip->m_group->armies[destIndex]
            == srcStrip->m_group->armies[srcIndex]
        && srcStrip->m_owner == destStrip->m_owner)
        sameStack = 1;
    if (sameStack) {
        if (splitEnabled) {
            sprintf(townText, cTownCommand[0],
                    GetArmyName(srcStrip->m_group->armies[srcIndex], 1));
            command = 5;
            return;
        }
        if (restricted) {
            strcpy(townText, cTownCommand[1]);
            return;
        }
        sprintf(townText, cTownCommand[2],
                GetArmyName(srcStrip->m_group->armies[srcIndex], 1));
        command = 2;
        return;
    }

    if (splitEnabled && destStrip->m_group->armies[destIndex] == eCreatureNone
        && srcStrip->m_owner == giCurPlayer) {
        sprintf(townText, cTownCommand[3],
                GetArmyName(srcStrip->m_group->armies[srcIndex], 1));
        command = 5;
        return;
    }

    if (destStrip->m_group->armies[destIndex] == eCreatureNone) {
        if (restricted) {
            strcpy(townText, cTownCommand[5]);
            return;
        }
        sprintf(townText, cTownCommand[6],
                GetArmyName(srcStrip->m_group->armies[srcIndex], 2));
        command = 3;
        return;
    }

    if (destStrip->m_owner != srcStrip->m_owner) {
        select_army(destStrip, destIndex, join_dialog);
        return;
    }
    sprintf(townText, cTownCommand[7],
            GetArmyName(srcStrip->m_group->armies[srcIndex], 2),
            GetArmyName(destStrip->m_group->armies[destIndex], 2));
    command = 3;
}

// The town page's rollover-and-command line: one arm per thing under
// the cursor. codeY 0..MAX-1 is a panorama click, remapped through the
// town screen's zBuffer word under the mouse (hotspot id, minus one)
// and re-checked against the same band; the remap result feeds the
// immersion pop and g_outlinedTownObjectId, -1 on either failure.
// The switch then runs on the merged code - building ids up to the
// dwelling band, TTownScreenWindow widget ids above it - and every
// plain arm picks a rollover cell for the shared strcpy; the hero,
// army, divide and town-locator arms format or dispatch instead
// (SetHeroCommand / SetArmyCommand / select_army). The tail is the
// ordinary ShowText helper, inlined here.
VA(0x005c77a0, 0x8DD)
DC_ADDRESS(0x16c940, 0x572)
MAC_ADDRESS(0x1bfbd0, 0x9e0)  // order-map + anchor-callee(SetHeroCommand 0x5c7250) + arity(ret 4, message&)
DC_LOC(3383, 296)
void townManager::SetCommandAndText(message& msg)
{
    int code = msg.codeY;
    if (code >= 0 && code <= DWELLING_6_UPG_ID) {
        code = townWindow->zBuffer[msg.mouseY * 800 + msg.mouseX] - 1;
        if (code >= 0 && code <= DWELLING_6_UPG_ID) {
            g_outlinedTownObjectId = code;
            force_feedback::start_effect(DATA_COMPGEN(0x0068c210, guiPopEffectName, "GuiPop"), 1);
        } else {
            g_outlinedTownObjectId = -1;
        }
    } else {
        g_outlinedTownObjectId = -1;
    }

    command = -2;
    switch (code) {
    case DIALOG_RETURN_CLOSE:
        strcpy(townText, cTownCommand[8]);
        break;
    case TTownScreenWindow::TOWN_HOTSPOT_NONE:
    case TTownScreenWindow::PANORAMA_ID:
        strcpy(townText, "");
        break;
    case TTownScreenWindow::CREST_ID:
    case TTownScreenWindow::GARRISON_PORTRAIT_ID:
    case TTownScreenWindow::GARRISON_PORTRAIT_SELECTOR_ID:
        if (srcIndex == -1) {
            destStrip = garrisonStrip;
            destIndex = -1;
            SetHeroCommand();
        } else {
            currStrip = garrisonStrip;
            currIndex = -1;
            if (currTown->garrisonHero == -1) {
                strcpy(townText, cTownCommand[11]);
                command = -2;
            } else {
                sprintf(townText, cTownCommand[12],
                        gpGame->GetHero(currTown->garrisonHero)->name);
                command = 0;
            }
        }
        break;
    case TTownScreenWindow::TOWN_GARRISON_0_SELECTOR_ID:
    case TTownScreenWindow::TOWN_GARRISON_1_SELECTOR_ID:
    case TTownScreenWindow::TOWN_GARRISON_2_SELECTOR_ID:
    case TTownScreenWindow::TOWN_GARRISON_3_SELECTOR_ID:
    case TTownScreenWindow::TOWN_GARRISON_4_SELECTOR_ID:
    case TTownScreenWindow::TOWN_GARRISON_5_SELECTOR_ID:
    case TTownScreenWindow::TOWN_GARRISON_6_SELECTOR_ID:
        ArmyCommand(garrisonStrip,
                    code - TTownScreenWindow::TOWN_GARRISON_0_SELECTOR_ID,
                    msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS, false);
        break;
    case TTownScreenWindow::PORTRAIT_ID:
    case TTownScreenWindow::VISITING_PORTRAIT_SELECTOR_ID:
        if (srcIndex == -1
            && heroStrip->m_owner == gpGame->GetLocalPlayerGamePos()) {
            destStrip = heroStrip;
            destIndex = -1;
            SetHeroCommand();
        } else if (currTown->occupyingHero == -1) {
            strcpy(townText, cTownCommand[11]);
        } else {
            currStrip = heroStrip;
            currIndex = -1;
            sprintf(townText, cTownCommand[32],
                    gpGame->GetHero(currTown->occupyingHero)->name);
            command = 0;
        }
        break;
    case TTownScreenWindow::HERO_ARMY_0_SELECTOR_ID:
    case TTownScreenWindow::HERO_ARMY_1_SELECTOR_ID:
    case TTownScreenWindow::HERO_ARMY_2_SELECTOR_ID:
    case TTownScreenWindow::HERO_ARMY_3_SELECTOR_ID:
    case TTownScreenWindow::HERO_ARMY_4_SELECTOR_ID:
    case TTownScreenWindow::HERO_ARMY_5_SELECTOR_ID:
    case TTownScreenWindow::HERO_ARMY_6_SELECTOR_ID:
        ArmyCommand(heroStrip,
                    code - TTownScreenWindow::HERO_ARMY_0_SELECTOR_ID,
                    msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS, false);
        break;
    case MAGE_GUILD_ID:
    case MAGE_GUILD2_ID:
    case MAGE_GUILD3_ID:
    case MAGE_GUILD4_ID:
    case MAGE_GUILD5_ID:
        strcpy(townText, cTownCommand[14]);
        break;
    case TAVERN_ID:
        strcpy(townText, cTownCommand[16]);
        break;
    case DOCK_ID:
    case DOCK_WITH_BOAT_ID:
        strcpy(townText, cTownCommand[17]);
        break;
    case CASTLE_FORT_ID:
        strcpy(townText, cTownCommand[28]);
        break;
    case CASTLE_CITADEL_ID:
        strcpy(townText, cTownCommand[29]);
        break;
    case CASTLE_CASTLE_ID:
        strcpy(townText, cTownCommand[18]);
        break;
    case BLACKSMITH_ID:
        strcpy(townText, cTownCommand[19]);
        break;
    case HALL_VILLAGE_ID:
        strcpy(townText, cTownCommand[20]);
        break;
    case HALL_TOWN_ID:
        strcpy(townText, cTownCommand[22]);
        break;
    case HALL_CITY_ID:
        strcpy(townText, cTownCommand[23]);
        break;
    case HALL_CAPITOL_ID:
        strcpy(townText, cTownCommand[24]);
        break;
    case TTownScreenWindow::TOWN_WIDGET_50_ID:
        strcpy(townText, cTownCommand[25]);
        break;
    case MARKETPLACE_ID:
        strcpy(townText, cTownCommand[26]);
        break;
    case MARKETPLACE_SILO_ID:
        strcpy(townText, cTownCommand[27]);
        break;
    case TTownScreenWindow::DIVIDE_ID:
        if (srcIndex == -2 || srcIndex < 0)
            strcpy(townText, cTownCommand[3]);
        else
            sprintf(townText, cTownCommand[0],
                    GetArmyName(srcStrip->m_group->armies[srcIndex], 2));
        break;
    case SPECIAL_BUILDING_ID:
    case EXTRA_0_ID:
    case EXTRA_1_ID:
    case EXTRA_2_ID:
    case HOLY_GRAIL_ID:
        strcpy(townText,
               gSpecialBuildingNames[currTown->townType][code - SPECIAL_BUILDING_ID]);
        break;
    case HORDE_ID:
    case HORDE_UPG_ID:
        sprintf(townText, cTownCommand[21],
                GetArmyName(gDwellingType[currTown->townType][hordeDwelling[currTown->townType][code - HORDE_ID]], 2));
        break;
    case HORDE_2_ID:
    case HORDE_2_UPG_ID:
        sprintf(townText, cTownCommand[21],
                GetArmyName(gDwellingType[currTown->townType][hordeDwelling2[currTown->townType][code - HORDE_2_ID]], 2));
        break;
    case DWELLING_0_ID:
    case DWELLING_1_ID:
    case DWELLING_2_ID:
    case DWELLING_3_ID:
    case DWELLING_4_ID:
    case DWELLING_5_ID:
    case DWELLING_6_ID:
    case DWELLING_0_UPG_ID:
    case DWELLING_1_UPG_ID:
    case DWELLING_2_UPG_ID:
    case DWELLING_3_UPG_ID:
    case DWELLING_4_UPG_ID:
    case DWELLING_5_UPG_ID:
    case DWELLING_6_UPG_ID:
        sprintf(townText, cTownCommand[21],
                GetArmyName(gDwellingType[currTown->townType][code - DWELLING_0_ID], 2));
        break;
    case TTownScreenWindow::TOWN_0_ID:
    case TTownScreenWindow::TOWN_1_ID:
    case TTownScreenWindow::TOWN_2_ID:
        sprintf(townText, cTownCommand[4],
                gpGame->GetTownName(gpGame->GetLocalPlayer()->towns[
                    townWindow->topTown
                    + code - TTownScreenWindow::TOWN_0_ID]));
        break;
    case TTownScreenWindow::BONUS_0_ID:
    case TTownScreenWindow::BONUS_1_ID:
    case TTownScreenWindow::BONUS_2_ID:
    case TTownScreenWindow::BONUS_3_ID:
    case TTownScreenWindow::BONUS_4_ID:
    case TTownScreenWindow::BONUS_5_ID:
    case TTownScreenWindow::BONUS_6_ID:
        strcpy(townText,
               townWindow
                   ->growth_bonus_icon[code - TTownScreenWindow::BONUS_0_ID]
                   ->get_help_text());
        break;
    case TTownScreenWindow::BONUS_0_TEXT_ID:
    case TTownScreenWindow::BONUS_1_TEXT_ID:
    case TTownScreenWindow::BONUS_2_TEXT_ID:
    case TTownScreenWindow::BONUS_3_TEXT_ID:
    case TTownScreenWindow::BONUS_4_TEXT_ID:
    case TTownScreenWindow::BONUS_5_TEXT_ID:
    case TTownScreenWindow::BONUS_6_TEXT_ID:
        strcpy(townText,
               townWindow
                   ->growth_bonus_icon[code
                                       - TTownScreenWindow::BONUS_0_TEXT_ID]
                   ->get_help_text());
        break;
    case TResourceDisplay::WOOD_ICON_ID:
    case TResourceDisplay::MERCURY_ICON_ID:
    case TResourceDisplay::ORE_ICON_ID:
    case TResourceDisplay::SULFUR_ICON_ID:
    case TResourceDisplay::CRYSTAL_ICON_ID:
    case TResourceDisplay::GEMS_ICON_ID:
    case TResourceDisplay::GOLD_ICON_ID:
        strcpy(townText,
               gAdventureWindowHelp[g_resourceHelpIndices[
                   code - TResourceDisplay::WOOD_ICON_ID]].Rollover);
        break;
    case TResourceDisplay::WOOD_ID:
    case TResourceDisplay::MERCURY_ID:
    case TResourceDisplay::ORE_ID:
    case TResourceDisplay::SULFUR_ID:
    case TResourceDisplay::CRYSTAL_ID:
    case TResourceDisplay::GEMS_ID:
    case TResourceDisplay::GOLD_ID:
    case TResourceDisplay::DAY_ID:
        strcpy(townText,
               gAdventureWindowHelp[g_resourceHelpIndices[
                   code - TResourceDisplay::WOOD_ID]].Rollover);
        break;
    case TTownScreenWindow::HALL_ICON_ID:
        if (currTown->HasBuilding(HALL_VILLAGE_ID, false))
            strcpy(townText, cTownCommand[20]);
        else if (currTown->HasBuilding(HALL_TOWN_ID, false))
            strcpy(townText, cTownCommand[22]);
        else if (currTown->HasBuilding(HALL_CITY_ID, false))
            strcpy(townText, cTownCommand[23]);
        else
            strcpy(townText, cTownCommand[24]);
        break;
    case TTownScreenWindow::CASTLE_ICON_ID:
        if (currTown->HasBuilding(CASTLE_FORT_ID, false))
            strcpy(townText, cTownCommand[28]);
        else if (currTown->HasBuilding(CASTLE_CITADEL_ID, false))
            strcpy(townText, cTownCommand[29]);
        else if (currTown->HasBuilding(CASTLE_CASTLE_ID, false))
            strcpy(townText, cTownCommand[18]);
        else
            strcpy(townText, "");
        break;
    case TTownScreenWindow::INCOME_TEXT_ID:
        strcpy(townText, (*GameText)[GENERAL_TEXT_DAILY_INCOME]);
        break;
    default:
        strcpy(townText, "");
        break;
    }

    ShowText();
}

// Latches which troop slot the page has selected and writes the status
// line that goes with it. The strip and the slot are remembered on the
// manager; the line names the creature in that slot, singular or
// plural by its own count, and the format is picked by which of the
// two armies the strip is showing and by whether the click was on the
// owner cell. An empty strip or an empty slot takes the "nothing here"
// line and parks the command at -2 instead of 0.

// Slot ids past 150 fall back to the empty rollover string, which is
// the same clamp the creature-traits table's own extent gives.

// DC townmgr.cpp:3802 names GetArmyName.
VA(0x005c8080, 0x108)
DC_ADDRESS(0x16d0dc, 0x104)
MAC_ADDRESS(0x1c05b0, 0x154)
DC_LOC(3787, 35)
void townManager::select_army(strip* whichStrip, long i,
                              bool join_dialog)
{
    currStrip = whichStrip;
    currIndex = i;

    if (!currStrip->m_group || currStrip->m_group->armies[currIndex] < 0) {
        strcpy(townText, cTownCommand[11]);
        command = -2;
        return;
    }

    int creature = currStrip->m_group->armies[currIndex];
    int count = currStrip->m_group->numTroops[currIndex];
    const char* name = GetArmyName(creature, count);

    if (join_dialog) {
        if (!whichStrip->m_pos)
            sprintf(townText, cTownCommand[33], name);
        else
            sprintf(townText, cTownCommand[34], name);
    } else {
        if (!whichStrip->m_pos)
            sprintf(townText, cTownCommand[12], name);
        else
            sprintf(townText, cTownCommand[32], name);
    }
    command = 0;
}

// DC townmgr.cpp:3825..3838 proves this ordinary member; inlined in both
// SetCommandAndText slot arms.
DC_ADDRESS(0x16d1e0, 0x5a)
MAC_ADDRESS(0x1c0704, 0x88)
DC_LOC(3825, 14)
void townManager::ArmyCommand(strip* whichStrip, int i, int shift,
                              bool join_dialog)
{
    if (whichStrip->m_group) {
        if (srcIndex >= 0 && srcStrip->m_owner == giCurPlayer) {
            destStrip = whichStrip;
            destIndex = i;
            SetArmyCommand(divideStatus || shift, join_dialog);
        } else {
            select_army(whichStrip, i, join_dialog);
        }
    }
}

// Complete's status bar occupies (7,555,734,19).
DC_ADDRESS(0x16d23c, 0x5a)
MAC_ADDRESS(0x1c078c, 0xd0)
DC_LOC(3841, 14)
void townManager::ShowText()
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 0x97;
    msg.extra = reinterpret_cast<int>(townText);
    townWindow->BroadcastMessage(msg);
    townWindow->DrawWindow(false, 0x97, 0x97);
    gpWindowManager->UpdateScreen(7, 555, 734, 19);
}

VA(0x005c8190, 0x14C8)
DC_ADDRESS(0x16d298, 0xbf8)
MAC_ADDRESS(0x1c085c, 0x21f4)
OD_ADDRESS(0x6de260, 0x1500)
DC_LOC(3859, 78)
TThievesGuildWindow::TThievesGuildWindow(int num_guilds)
    : CAdvPopup(0, 0, 800, 600, SAVEBACK)
{
    Widgets.reserve(30);

    bitmapBorder* backgroundBorder = new bitmapBorder(0, 0, 800, 600, 0,
                                                "TPRank.pcx", 0x800);
    backgroundBorder->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    Widgets.push_back(new iconWidget(317, 7, 66, 540, 700, "PRStrips.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(383, 7, 66, 540, 701, "PRStrips.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(449, 7, 66, 540, 702, "PRStrips.def",
                                     2, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(515, 7, 66, 540, 703, "PRStrips.def",
                                     3, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(581, 7, 66, 540, 704, "PRStrips.def",
                                     4, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(647, 7, 66, 540, 705, "PRStrips.def",
                                     5, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(713, 7, 66, 540, 706, "PRStrips.def",
                                     6, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new bitmapBorder(253, 334, 62, 109, 900, "PRRed.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(319, 334, 62, 109, 901, "PRRed.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(385, 334, 62, 109, 902, "PRRed.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(451, 334, 62, 109, 903, "PRRed.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(517, 334, 62, 109, 904, "PRRed.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(583, 334, 62, 109, 905, "PRRed.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(649, 334, 62, 109, 906, "PRRed.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(715, 334, 62, 109, 907, "PRRed.pcx", 0x800));

    Widgets.push_back(new textWidget(253, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 800,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(319, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 801,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(385, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 802,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(451, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 803,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(517, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 804,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(583, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 805,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(649, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 806,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(715, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 807,
                                     font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new textWidget(26, 42, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 604,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(26, 74, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 605,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(26, 106, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 606,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(26, 138, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 607,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(26, 170, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 608,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(26, 202, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 609,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(26, 234, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 610,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(26, 266, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 611,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(26, 299, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 612,
                                     font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new textWidget(26, 392, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 620,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(26, 450, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 621,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(26, 500, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 622,
                                     font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(9, 556, 734, 18, 40,
                                       "TStatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(9, 556, 734, 18, NULL, "smalfont.fnt",
                                     font::PRIMARY, 41,
                                     font::CENTER_JUSTIFIED, 0, 8));

    button* mageButton = new button(747, 556, 48, 40, DIALOG_RETURN_CLOSE,
                                    "TPMage1.def", 0, 1, true, 28, 2);
    mageButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(mageButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    SetWinText(this, 14);
    SetupThievesGuild(num_guilds);
}

VA_COMPGEN(0x005c9660, 0x21, SCALAR_DELETING_DTOR, TThievesGuildWindow)

VA(0x005c9690, 0x7B)
DC_ADDRESS(0x16de90, 0x7c)
MAC_ADDRESS(0x1c2a50, 0xd0)
OD_ADDRESS(0x6dfcf0, 0xd8)
DC_LOC(3939, 10)
TThievesGuildWindow::~TThievesGuildWindow()
{
    delete m_resourceDisplay;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// Eight player columns shared by the guild builder, rollover and click handler.
// Retail folds HERO_P0/CREATURE_P0 into biased bases 0x6a9e00/0x6a98ec;
// rebasing the widget id exposes the actual arrays at 0x6aa9b8/0x6aa634.
// FLAGGED FOR CLEANUP (accepted for the image's .bss order, 2026-12-14):
// no native spelling; the name is chosen for its .bss bucket.
DATA(0x006aa9b8) int g_guildBestHeroIndex[8];
// FLAGGED FOR CLEANUP (accepted for the image's .bss order, 2026-12-14):
// no native spelling; the name is chosen for its .bss bucket.
DATA(0x006aa634) int g_guildBestStackIndices[8];
// GetBuildingInfo's 400-byte buffer ends at the next datum, 0x6aa9b0.
DATA(0x006aa820) char g_buildingInfoText[400];

VA(0x005c9710, 0x21F)
DC_ADDRESS(0x16e2f4, 0x148)
MAC_ADDRESS(0x1c2b20, 0x230)  // anchor-caller(WindowHandler 0x5c9930 hover arm) + body(sprintf rollover text + adventureRolloverEmptyText) + arity(ret 4)
DC_LOC(4070, 82)
void TThievesGuildWindow::SetRolloverText(int codeY)
{
    switch (codeY) {
    case HERO_P0: case HERO_P1: case HERO_P2: case HERO_P3:
    case HERO_P4: case HERO_P5: case HERO_P6: case HERO_P7:
        strcpy(gText, gpGame->GetHero(g_guildBestHeroIndex[codeY - HERO_P0])->name);
        break;
    case CREATURE_P0: case CREATURE_P1: case CREATURE_P2: case CREATURE_P3:
    case CREATURE_P4: case CREATURE_P5: case CREATURE_P6: case CREATURE_P7:
        strcpy(gText, GetArmyName(
            g_guildBestCreatureStacks[codeY - CREATURE_P0].armies[
                g_guildBestStackIndices[codeY - CREATURE_P0]], 2));
        break;
    case BEST_HERO_ATTACK_P0: case BEST_HERO_ATTACK_P1: case BEST_HERO_ATTACK_P2: case BEST_HERO_ATTACK_P3:
    case BEST_HERO_ATTACK_P4: case BEST_HERO_ATTACK_P5: case BEST_HERO_ATTACK_P6: case BEST_HERO_ATTACK_P7:
        sprintf(gText, gStatNames[0]);
        break;
    case BEST_HERO_DEFENSE_P0: case BEST_HERO_DEFENSE_P1: case BEST_HERO_DEFENSE_P2: case BEST_HERO_DEFENSE_P3:
    case BEST_HERO_DEFENSE_P4: case BEST_HERO_DEFENSE_P5: case BEST_HERO_DEFENSE_P6: case BEST_HERO_DEFENSE_P7:
        sprintf(gText, gStatNames[1]);
        break;
    case BEST_HERO_POWER_P0: case BEST_HERO_POWER_P1: case BEST_HERO_POWER_P2: case BEST_HERO_POWER_P3:
    case BEST_HERO_POWER_P4: case BEST_HERO_POWER_P5: case BEST_HERO_POWER_P6: case BEST_HERO_POWER_P7:
        sprintf(gText, gStatNames[2]);
        break;
    case BEST_HERO_KNOWLEDGE_P0: case BEST_HERO_KNOWLEDGE_P1: case BEST_HERO_KNOWLEDGE_P2: case BEST_HERO_KNOWLEDGE_P3:
    case BEST_HERO_KNOWLEDGE_P4: case BEST_HERO_KNOWLEDGE_P5: case BEST_HERO_KNOWLEDGE_P6: case BEST_HERO_KNOWLEDGE_P7:
        sprintf(gText, gStatNames[3]);
        break;
    case DIALOG_RETURN_CLOSE:
        strcpy(gText, (*GameText)[GENERAL_TEXT_EXIT]);
        break;
    default:
        strcpy(gText, "");
        break;
    }

    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x29,
                     reinterpret_cast<int>(gText));
    DrawWindow(false, 0x28, 0x29);
    gpWindowManager->UpdateScreen(x + 8, y + 556, 736, 18);
}

// The thieves' guild's message handler. Right-clicks (WIDGET_RIGHT_SELECT)
// on a rank cell open a NormalDialog headed by the matching gStatDesc column;
// right-clicks on
// a hero or creature portrait open that unit's detail view, but only for the
// local player's own column (owners[player] == GetLocalPlayerGamePos()). Mouse
// moves refresh the rollover line through the window manager's hover latch.
// The creature row hands game::ViewArmy a whole armyGroup out of the same
// storage SetRolloverText reads one slot from.
VA(0x005c9930, 0x2AC)
DC_ADDRESS(0x16e43c, 0x28e)
MAC_ADDRESS(0x1c2d50, 0x300)  // anchor-vtable 0x643764 slot 9 + anchor-callee(SetRolloverText 0x5c9710 + ViewArmy/HeroView/ConvertToHover) + arity(ret 4)
DC_LOC(4154, 143)
int TThievesGuildWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            switch (msg.codeY) {
            case HERO_P0: case HERO_P1: case HERO_P2: case HERO_P3:
            case HERO_P4: case HERO_P5: case HERO_P6: case HERO_P7:
                if (gpGame->GetLocalPlayerGamePos() == m_owners[msg.codeY - HERO_P0])
                    HeroView(g_guildBestHeroIndex[msg.codeY - HERO_P0], 1, 0, true);
                break;
            case CREATURE_P0: case CREATURE_P1: case CREATURE_P2:
            case CREATURE_P3: case CREATURE_P4: case CREATURE_P5:
            case CREATURE_P6: case CREATURE_P7:
                if (gpGame->GetLocalPlayerGamePos() == m_owners[msg.codeY - CREATURE_P0])
                    gpGame->ViewArmy(g_guildBestCreatureStacks[msg.codeY - CREATURE_P0],
                                     g_guildBestStackIndices[msg.codeY - CREATURE_P0],
                                     NULL, NULL, 0x77, 0x14, false, true);
                break;
            case BEST_HERO_ATTACK_P0: case BEST_HERO_ATTACK_P1: case BEST_HERO_ATTACK_P2: case BEST_HERO_ATTACK_P3:
            case BEST_HERO_ATTACK_P4: case BEST_HERO_ATTACK_P5: case BEST_HERO_ATTACK_P6: case BEST_HERO_ATTACK_P7:
                NormalDialog(gStatDesc[0], NORMAL_DIALOG_POPUP, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            case BEST_HERO_DEFENSE_P0: case BEST_HERO_DEFENSE_P1: case BEST_HERO_DEFENSE_P2: case BEST_HERO_DEFENSE_P3:
            case BEST_HERO_DEFENSE_P4: case BEST_HERO_DEFENSE_P5: case BEST_HERO_DEFENSE_P6: case BEST_HERO_DEFENSE_P7:
                NormalDialog(gStatDesc[1], NORMAL_DIALOG_POPUP, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            case BEST_HERO_POWER_P0: case BEST_HERO_POWER_P1: case BEST_HERO_POWER_P2: case BEST_HERO_POWER_P3:
            case BEST_HERO_POWER_P4: case BEST_HERO_POWER_P5: case BEST_HERO_POWER_P6: case BEST_HERO_POWER_P7:
                NormalDialog(gStatDesc[2], NORMAL_DIALOG_POPUP, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            case BEST_HERO_KNOWLEDGE_P0: case BEST_HERO_KNOWLEDGE_P1: case BEST_HERO_KNOWLEDGE_P2: case BEST_HERO_KNOWLEDGE_P3:
            case BEST_HERO_KNOWLEDGE_P4: case BEST_HERO_KNOWLEDGE_P5: case BEST_HERO_KNOWLEDGE_P6: case BEST_HERO_KNOWLEDGE_P7:
                NormalDialog(gStatDesc[3], NORMAL_DIALOG_POPUP, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
            }
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY == gpWindowManager->lastHover)
            return MESSAGE_DISPATCH_CONSUME;
        gpWindowManager->lastHover = msg.codeY;
        SetRolloverText(msg.codeY);
    }
    return MESSAGE_DISPATCH_CONSUME;
}

VA(0x005c9be0, 0x2CF0)
DC_ADDRESS(0x16e6cc, 0x19f4)
MAC_ADDRESS(0x1c3050, 0x351c)
OD_ADDRESS(0x6e0430, 0x3236)
DC_LOC(4302, 160)
THallWindow::THallWindow(int which)
    : CAdvPopup(0, 0, 800, 600, 0)
{
    const int slotX[7] = { 34, 131, 228, 325, 422, 519, 616 };
    const int slotY[5] = { 37, 141, 245, 349, 453 };
    const int hallX[kNumTownTypes][CASTLE_HALL_SLOT_COUNT] = {
        { 0, 2, 4, 6, 1, 3, 5, 3, 4, 5, 1, 2, 0, 6, 4, 2, 0, 0 },
        { 0, 2, 4, 6, 1, 3, 5, 3, 4, 1, 2, 0, 6, 5, 3, 1, 5, 0 },
        { 0, 2, 4, 6, 1, 3, 5, 2, 4, 4, 0, 2, 0, 6, 5, 3, 6, 1 },
        { 0, 2, 4, 6, 1, 3, 5, 2, 4, 0, 2, 0, 6, 3, 6, 1, 4, 5 },
        { 0, 2, 4, 6, 1, 3, 5, 2, 4, 6, 0, 2, 0, 6, 5, 4, 3, 1 },
        { 0, 2, 4, 6, 1, 3, 5, 2, 4, 0, 2, 0, 6, 5, 1, 4, 6, 3 },
        { 0, 2, 4, 6, 1, 3, 5, 2, 4, 0, 2, 0, 6, 5, 1, 3, 4, 6 },
        { 0, 2, 4, 6, 1, 3, 5, 3, 4, 5, 1, 2, 0, 6, 5, 3, 1, 0 },
        { 0, 2, 4, 6, 1, 3, 5, 3, 4, 5, 1, 2, 0, 6, 5, 3, 1, 0 }
    };
    const int hallY[kNumTownTypes][CASTLE_HALL_SLOT_COUNT] = {
        { 3, 3, 3, 3, 4, 4, 4, 1, 0, 1, 1, 0, 0, 0, 2, 2, 0, 0 },
        { 3, 3, 3, 3, 4, 4, 4, 1, 0, 1, 0, 0, 0, 2, 2, 2, 1, 0 },
        { 3, 3, 3, 3, 4, 4, 4, 1, 0, 1, 1, 0, 0, 0, 2, 2, 1, 2 },
        { 3, 3, 3, 3, 4, 4, 4, 1, 0, 1, 0, 0, 0, 2, 1, 2, 1, 2 },
        { 3, 3, 3, 3, 4, 4, 4, 1, 0, 1, 1, 0, 0, 0, 2, 1, 2, 2 },
        { 3, 3, 3, 3, 4, 4, 4, 1, 0, 1, 0, 0, 0, 2, 2, 1, 1, 2 },
        { 3, 3, 3, 3, 4, 4, 4, 1, 0, 1, 0, 0, 0, 2, 2, 2, 1, 1 },
        { 3, 3, 3, 3, 4, 4, 4, 1, 0, 1, 1, 0, 0, 0, 2, 2, 2, 0 },
        { 3, 3, 3, 3, 4, 4, 4, 1, 0, 1, 1, 0, 0, 0, 2, 2, 2, 0 }
    };

    int i;

    Widgets.reserve(77);

    switch (which) {
    case eTownCastle:
        Widgets.push_back(new bitmapBorder(0, 0, 800, 600, 0,
                                          "TPTHBkCs.pcx", 0x800));
        for (i = 0; i < 16; i++) {
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17,
                400 + i, "TPTHBar.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            // Retail: only Castle's labels sit at slotX; the eight other
            // towns place them one pixel left, beside the bar.
            Widgets.push_back(new textWidget(
                slotX[hallX[which][i]], slotY[hallY[which][i]] + 71, 150, 17, NULL,
                "smalfont.fnt", font::PRIMARY, 600 + i,
                font::CENTER_JUSTIFIED, 0, 8));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]], slotY[hallY[which][i]], 150, 70,
                700 + i, "hallcstl.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] + 135, slotY[hallY[which][i]] + 54, 16, 16,
                800 + i, "TPTHChk.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
        }
        break;
    case eTownRampart:
        Widgets.push_back(new bitmapBorder(0, 0, 800, 600, 0,
                                          "TPTHBkRm.pcx", 0x800));
        for (i = 0; i < 17; i++) {
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17,
                400 + i, "TPTHBar.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new textWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17, NULL,
                "smalfont.fnt", font::PRIMARY, 600 + i,
                font::CENTER_JUSTIFIED, 0, 8));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]], slotY[hallY[which][i]], 150, 70,
                700 + i, "hallramp.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] + 135, slotY[hallY[which][i]] + 54, 16, 16,
                800 + i, "TPTHChk.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
        }
        break;
    case eTownTower:
        Widgets.push_back(new bitmapBorder(0, 0, 800, 600, 0,
                                          "TPTHBkTw.pcx", 0x800));
        for (i = 0; i < CASTLE_HALL_SLOT_COUNT; i++) {
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17,
                400 + i, "TPTHBar.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new textWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17, NULL,
                "smalfont.fnt", font::PRIMARY, 600 + i,
                font::CENTER_JUSTIFIED, 0, 8));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]], slotY[hallY[which][i]], 150, 70,
                700 + i, "halltowr.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] + 135, slotY[hallY[which][i]] + 54, 16, 16,
                800 + i, "TPTHChk.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
        }
        break;
    case eTownInferno:
        Widgets.push_back(new bitmapBorder(0, 0, 800, 600, 0,
                                          "TPTHBkTw.pcx", 0x800));
        for (i = 0; i < CASTLE_HALL_SLOT_COUNT; i++) {
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17,
                400 + i, "TPTHBar.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new textWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17, NULL,
                "smalfont.fnt", font::PRIMARY, 600 + i,
                font::CENTER_JUSTIFIED, 0, 8));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]], slotY[hallY[which][i]], 150, 70,
                700 + i, "hallinfr.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] + 135, slotY[hallY[which][i]] + 54, 16, 16,
                800 + i, "TPTHChk.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
        }
        break;
    case eTownNecropolis:
        Widgets.push_back(new bitmapBorder(0, 0, 800, 600, 0,
                                          "TPTHBkTw.pcx", 0x800));
        for (i = 0; i < CASTLE_HALL_SLOT_COUNT; i++) {
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17,
                400 + i, "TPTHBar.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new textWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17, NULL,
                "smalfont.fnt", font::PRIMARY, 600 + i,
                font::CENTER_JUSTIFIED, 0, 8));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]], slotY[hallY[which][i]], 150, 70,
                700 + i, "hallnecr.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] + 135, slotY[hallY[which][i]] + 54, 16, 16,
                800 + i, "TPTHChk.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
        }
        break;
    case eTownDungeon:
        Widgets.push_back(new bitmapBorder(0, 0, 800, 600, 0,
                                          "TPTHBkTw.pcx", 0x800));
        for (i = 0; i < CASTLE_HALL_SLOT_COUNT; i++) {
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17,
                400 + i, "TPTHBar.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new textWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17, NULL,
                "smalfont.fnt", font::PRIMARY, 600 + i,
                font::CENTER_JUSTIFIED, 0, 8));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]], slotY[hallY[which][i]], 150, 70,
                700 + i, "halldung.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] + 135, slotY[hallY[which][i]] + 54, 16, 16,
                800 + i, "TPTHChk.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
        }
        break;
    case eTownStronghold:
        Widgets.push_back(new bitmapBorder(0, 0, 800, 600, 0,
                                          "TPTHBkTw.pcx", 0x800));
        for (i = 0; i < CASTLE_HALL_SLOT_COUNT; i++) {
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17,
                400 + i, "TPTHBar.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new textWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17, NULL,
                "smalfont.fnt", font::PRIMARY, 600 + i,
                font::CENTER_JUSTIFIED, 0, 8));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]], slotY[hallY[which][i]], 150, 70,
                700 + i, "hallstrn.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] + 135, slotY[hallY[which][i]] + 54, 16, 16,
                800 + i, "TPTHChk.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
        }
        break;
    case eTownFortress:
        Widgets.push_back(new bitmapBorder(0, 0, 800, 600, 0,
                                          "TPTHBkRm.pcx", 0x800));
        for (i = 0; i < 17; i++) {
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17,
                400 + i, "TPTHBar.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new textWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17, NULL,
                "smalfont.fnt", font::PRIMARY, 600 + i,
                font::CENTER_JUSTIFIED, 0, 8));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]], slotY[hallY[which][i]], 150, 70,
                700 + i, "hallfort.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] + 135, slotY[hallY[which][i]] + 54, 16, 16,
                800 + i, "TPTHChk.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
        }
        break;
    case eTownConflux:
        Widgets.push_back(new bitmapBorder(0, 0, 800, 600, 0,
                                          "TPTHBkRm.pcx", 0x800));
        for (i = 0; i < 17; i++) {
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17,
                400 + i, "TPTHBar.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new textWidget(
                slotX[hallX[which][i]] - 1, slotY[hallY[which][i]] + 71, 150, 17, NULL,
                "smalfont.fnt", font::PRIMARY, 600 + i,
                font::CENTER_JUSTIFIED, 0, 8));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]], slotY[hallY[which][i]], 150, 70,
                700 + i, "hallelem.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            Widgets.push_back(new iconWidget(
                slotX[hallX[which][i]] + 135, slotY[hallY[which][i]] + 54, 16, 16,
                800 + i, "TPTHChk.def", 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
        }
        break;
    }

    Widgets.push_back(new bitmapBorder(3, 555, 741, 18, 501,
                                       "TStatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(3, 555, 741, 18, NULL, "smalfont.fnt",
                                     font::PRIMARY, 502,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(0, 0, 800, 30,
                                     (*GameText)[GENERAL_TEXT_HALL],
                                     "bigfont.fnt", font::PRIMARY, 503,
                                     font::CENTER_JUSTIFIED,
                                     0, 8));

    button* exitButton = new button(748, 556, 48, 40, DIALOG_RETURN_CLOSE,
                                    "TPMage1.def", 0, 1, true, 28, 2);
    exitButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(exitButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x005cc8e0, 0x21, SCALAR_DELETING_DTOR, THallWindow)

VA(0x005cc910, 0x6B)
DC_ADDRESS(0x1700c0, 0x68)
MAC_ADDRESS(0x1c656c, 0xb0)
OD_ADDRESS(0x6e4350, 0xa8)
DC_LOC(4465, 8)
THallWindow::~THallWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x005cc980, 0x179F)
DC_ADDRESS(0x170128, 0xe90)
MAC_ADDRESS(0x1c661c, 0x2804)
OD_ADDRESS(0x6e4430, 0x17a6)
DC_LOC(4476, 128)
TMageGuildWindow::TMageGuildWindow()
    : CAdvPopup(0, 0, 800, 600, 0)
{
    Widgets.reserve(77);

    Widgets.push_back(new bitmapBorder16(0, 0, 800, 600, 0,
                                         "TPMage.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(
        332, 76, 141, 217, 1,
        g_mageGuildBackgroundNames[gpTownManager->currTown->townType], 0x800));

    Widgets.push_back(new iconWidget(222, 445, 83, 61, 10, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(312, 445, 83, 61, 11, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(402, 445, 83, 61, 12, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(520, 445, 83, 61, 13, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(610, 445, 83, 61, 14, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(700, 445, 83, 61, 15, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(48, 53, 83, 61, 16, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(48, 147, 83, 61, 17, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(48, 241, 83, 61, 18, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(48, 335, 83, 61, 19, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(48, 429, 83, 61, 20, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(570, 82, 83, 61, 22, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(672, 82, 83, 61, 23, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(570, 157, 83, 61, 24, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(672, 157, 83, 61, 25, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(183, 42, 83, 61, 28, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(183, 148, 83, 61, 29, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(183, 253, 83, 61, 30, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(491, 325, 83, 61, 34, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(591, 325, 83, 61, 35, "TPMageS.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(222, 445, 83, 61, 40, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(312, 445, 83, 61, 41, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(402, 445, 83, 61, 42, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(520, 445, 83, 61, 43, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(610, 445, 83, 61, 44, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(700, 445, 83, 61, 45, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(48, 53, 83, 61, 46, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(48, 147, 83, 61, 47, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(48, 241, 83, 61, 48, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(48, 335, 83, 61, 49, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(48, 429, 83, 61, 50, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(570, 82, 83, 61, 52, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(672, 82, 83, 61, 53, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(570, 157, 83, 61, 54, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(672, 157, 83, 61, 55, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(183, 42, 83, 61, 58, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(183, 148, 83, 61, 59, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(183, 253, 83, 61, 60, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(491, 325, 83, 61, 64, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(591, 325, 83, 61, 65, "spellscr.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new bitmapBorder(9, 556, 734, 18, 2,
                                       "TStatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(8, 556, 736, 18, NULL, "smalfont.fnt",
                                     font::PRIMARY, 3,
                                     font::CENTER_JUSTIFIED, 0, 8));

    button* exitButton = new button(747, 556, 48, 40, DIALOG_RETURN_CLOSE,
                                    "TPMage1.def", 0, 1, true, 28, 2);
    exitButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(exitButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x005ce120, 0x21, SCALAR_DELETING_DTOR, TMageGuildWindow)

VA(0x005ce150, 0x6B)
DC_ADDRESS(0x170fb8, 0x68)
MAC_ADDRESS(0x1c8e20, 0xb0)
OD_ADDRESS(0x6e6210, 0xa8)
DC_LOC(4607, 7)
TMageGuildWindow::~TMageGuildWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// The mage guild page's rollover line. The page lays its thirty spell
// cells out twice - the scroll frames on one widget run and the scrolls
// themselves on another, which is the split SetupMage fills - so the id
// arrives on either run and the body folds both onto one 0-based index
// before dividing it into a guild level and a slot. Only the first
// twenty-six cells of each run (ids 10..35 and 40..65) are tested.
VA(0x005ce1c0, 0x1AB)
DC_ADDRESS(0x171020, 0xf8)
MAC_ADDRESS(0x1c8ed0, 0x21c)
DC_LOC(4617, 33)
void TMageGuildWindow::SetRolloverText(int codeY)
{
    int level, spell, slot;
    int cell = -1;
    if (codeY >= 10 && codeY < 36)
        cell = codeY - 10;
    if (codeY >= 40 && codeY < 66)
        cell = codeY - 40;

    if (cell != -1) {
        town* thisTown = gpTownManager->currTown;
        level = cell / 6;
        slot = cell % 6;
        if (thisTown->townType == eTownConflux
            && (thisTown->HasBuilding(HOLY_GRAIL_ID, true))) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_ARTIFACT_MAKES_ALL_SPELLS_AVAILABLE_FORMAT],
                    GetBuildingName(eTownConflux, HOLY_GRAIL_ID));
        } else if (slot >= thisTown->maxTownSpellAvailable[level]) {
            strcpy(gText, "");
        } else {
            spell = thisTown->townSpells[level][slot];
            strcpy(gText, akSpellTraits[spell].m_name);
        }
    } else if (codeY == DIALOG_RETURN_CLOSE) {
        strcpy(gText, (*GameText)[GENERAL_TEXT_EXIT_MAGE_GUILD]);
    } else {
        strcpy(gText, "");
    }

    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 3,
                     reinterpret_cast<int>(gText));
    DrawWindow(false, 2, 3);
    gpWindowManager->UpdateScreen(8, 556, 736, 18);
}

// The mage guild page's handler. The click arm folds the page's TWO
// widget runs onto one slot number - the frame run 10..35 and the scroll
// run 40..65 are the same twenty-six spell slots - and then splits that slot into
// a guild level and a column with one signed division by six, which
// retail emits BEFORE it decides which of the two answers to give.

// The two answers are the page's whole behaviour: Conflux with the Grail
// standing shows the Grail building's own line instead of a spell (the
// faction whose Grail is a spell fountain), and every other slot inside
// this level's width shows that spell's description with its own
// picture. A slot past the level's width says nothing at all.

// The hover latch is the WINDOW MANAGER's lastHover, not a member of
// this dialog - the mage guild has no state of its own past CAdvPopup's
// 0x60, which is what the constructor already proves.

// The dialog TYPE is the qualifier: NORMAL_DIALOG_POPUP (4) on a
// right-click, NORMAL_DIALOG_DEFAULT (1) otherwise, and
// retail computes it with the `neg / sbb / and 3 / inc` chain off the
// masked qualifier at both sites.

// Both natives put the widget operation before hover; DC 4691 and 4706
// return immediately for an invalid spell column and unchanged hover (Mac
// 0x1c937c/0x1c93a4 preserves those early exits). Keep get_building_mask
// inside HasBuilding and the pre-Grail division/remainder order observed at
// Mac 0x1c91c4..0x1c91f4. DC 4686 encloses the spell locals in the
// valid-slot branch; retain that scope.
// Failed probe (measured before the body matched): repeating the manager
// town query instead of keeping thisTown loses.
VA(0x005ce370, 0x1F0)
DC_ADDRESS(0x171118, 0x1ac)
MAC_ADDRESS(0x1c90ec, 0x2f0)  // anchor-vtable 0x6437dc slot 9 + anchor-callee(SetRolloverText 0x5ce1c0, whose sole caller this is) + arity(ret 4)
DC_LOC(4652, 66)
int TMageGuildWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
        case widget::WIDGET_RIGHT_SELECT: {
            int column, spell, level, slot;
            int qualifier = msg.qualifier & MESSAGE_MODIFIER_RIGHT;
            slot = -1;
            if (msg.codeY >= 10 && msg.codeY < 36)
                slot = msg.codeY - 10;
            if (msg.codeY >= 40 && msg.codeY < 66)
                slot = msg.codeY - 40;
            if (slot != -1) {
                town* thisTown = gpTownManager->currTown;
                level = slot / 6;
                column = slot % 6;
                if (thisTown->townType == eTownConflux
                    && thisTown->HasBuilding(HOLY_GRAIL_ID, true)) {
                    NormalDialog(
                        format_string(
                            (*GameText)[GENERAL_TEXT_ARTIFACT_MAKES_ALL_SPELLS_AVAILABLE_FORMAT],
                            GetBuildingName(eTownConflux, HOLY_GRAIL_ID))
                            .c_str(),
                        qualifier ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT,
                        -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    return 1;
                }
                if (column >= gpTownManager->currTown->maxTownSpellAvailable[level])
                    return 1;
                spell = gpTownManager->currTown->townSpells[level][column];
                NormalDialog(akSpellTraits[spell].m_description[0],
                             qualifier ? NORMAL_DIALOG_POPUP
                                       : NORMAL_DIALOG_DEFAULT,
                             -1, -1, RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
                return 1;
            }
        }
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY == gpWindowManager->lastHover)
            return 1;
        gpWindowManager->lastHover = msg.codeY;
        SetRolloverText(msg.codeY);
        break;
    }
    return 1;
}

DC_ADDRESS(0x1712c4, 0x5a)
MAC_ADDRESS(0x1c93dc, 0xa4)
DC_LOC(4728, 9)
void townManager::create_popup_bank(heroWindow* parent)
{
    if (townPopupBank) {
        delete townPopupBank;
        townPopupBank = NULL;
    }
    townPopupBank = new TResourceDisplay(parent, true);
    townPopupBank->Update(true, false);
}

// The town page's mage guild button, and the spellbook toll in front of
// it. The hero it asks about is the VISITING slot first and the garrison
// slot second, and everything below the offer is skipped when there is no
// hero, when the hero already carries a spellbook, or when the acting
// player is not local.

// The scripted refusal above the offer reuses hero::CheckLevel's
// campaign/hero pair, and finding the SAME (campaign 14, hero 45) pair
// in a second, unrelated body is corroboration for that identification
// rather than a coincidence: this page refuses to sell that hero a book
// in that campaign at all.
VA(0x005ce560, 0x2CC)
DC_ADDRESS(0x171320, 0x234)
MAC_ADDRESS(0x1c9480, 0x380)
DC_LOC(4740, 60)
void townManager::handle_mage_guild_click()
{
    hero* currentHero = NULL;
    if (currTown->occupyingHero != -1)
        currentHero = gpGame->GetHero(currTown->occupyingHero);
    else if (currTown->garrisonHero != -1)
        currentHero = gpGame->GetHero(currTown->garrisonHero);

    if (currentHero && !currentHero->HasArtifact(eArtifactSpellbook) && gpCurPlayer->IsLocalHuman()) {
        if (gbInCampaign
            && currentHero->id == eHeroSolmyr
            && gpGame->sCampaign.getCurrentCampaign()
                   == CAMPAIGN_YOG) {
            NormalDialog((*GameText)[GENERAL_TEXT_YOG_REJECTS_MAGIC],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
        if (gpCurPlayer->resources[GOLD] < 500) {
            NormalDialog(
                (*GameText)[GENERAL_TEXT_SPELLBOOK_CANNOT_AFFORD],
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_ARTIFACT, 0, -1, 0, -1, 0,
                -1, 0);
            return;
        }
        NormalDialog(
            (*GameText)[GENERAL_TEXT_SPELLBOOK_PURCHASE_PROMPT],
            NORMAL_DIALOG_YESNO, -1, -1, RES_ARTIFACT, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;
        type_artifact artifact(eArtifactSpellbook);
        currentHero->GiveArtifact(artifact, true, true);
        gpCurPlayer->resources[GOLD] -= 500;
    }

    dialogWindow = new TMageGuildWindow();
    if (!dialogWindow)
        MemError();
    SetupMage(dialogWindow);

    create_popup_bank(dialogWindow);
    // The popup resource bar goes into the active network handler after
    // the helper returns (SoD 3.1 /Od 0x6e6960 and DoHall 0x6ec1d0 call
    // SetResourceDisplay in the caller).
    if (pNetMsgHandler)
        pNetMsgHandler->SetResourceDisplay(townPopupBank);

    dialogWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    gpWindowManager->UpdateScreen();
    dialogWindow->DoModal(false);

    if (pNetMsgHandler)
        pNetMsgHandler->SetResourceDisplay(townBank);
    delete townPopupBank;
    townPopupBank = NULL;
    delete dialogWindow;
}

VA(0x005ce830, 0x1D20)
DC_ADDRESS(0x171554, 0x1530)
MAC_ADDRESS(0x1c9800, 0x2d70)
DC_LOC(4806, 124)
type_garrison_base_window::type_garrison_base_window(hero* inHero,
                                                     int garrison_owner,
                                                     armyGroup& garrison_army)
    : CAdvPopup(125, 102, 549, 392,
                SAVEBACK | DROP_SHADOW)
{
    thisHero = inHero;
    is_join_dialog = false;
    Widgets.reserve(51);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, BACKGROUND_ID,
                                       "garrison.pcx", 0x800));

    Widgets.push_back(new iconWidget(28, 126, 58, 64, 100, "crest58.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new bitmapBorder(28, 222, 58, 64, 124, NULL, 0x800));

    Widgets.push_back(new iconWidget(92, 126, 58, 64, 101, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(154, 126, 58, 64, 102, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(216, 126, 58, 64, 103, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(278, 126, 58, 64, 104, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(340, 126, 58, 64, 105, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(402, 126, 58, 64, 106, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(464, 126, 58, 64, 107, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(92, 175, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 108,
                                     font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(154, 175, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 109,
                                     font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(216, 175, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 110,
                                     font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(278, 175, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 111,
                                     font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(340, 175, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 112,
                                     font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(402, 175, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 113,
                                     font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(464, 175, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 114,
                                     font::RIGHT_JUSTIFIED, 0, 8));

    Widgets.push_back(new iconWidget(92, 126, 58, 64, 115, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(154, 126, 58, 64, 116, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(216, 126, 58, 64, 117, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(278, 126, 58, 64, 118, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(340, 126, 58, 64, 119, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(402, 126, 58, 64, 120, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(464, 126, 58, 64, 121, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new iconWidget(92, 222, 58, 64, 126, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(154, 222, 58, 64, 127, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(216, 222, 58, 64, 128, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(278, 222, 58, 64, 129, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(340, 222, 58, 64, 130, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(402, 222, 58, 64, 131, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(464, 222, 58, 64, 132, "twcrport.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(92, 271, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 133,
                                     font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(154, 271, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 134,
                                     font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(216, 271, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 135,
                                     font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(278, 271, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 136,
                                     font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(340, 271, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 137,
                                     font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(402, 271, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 138,
                                     font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(464, 271, 58, 20, "",
                                     "Verd10B.fnt", font::WHITE, 139,
                                     font::RIGHT_JUSTIFIED, 0, 8));

    Widgets.push_back(new iconWidget(92, 222, 58, 64, 140, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(154, 222, 58, 64, 141, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(216, 222, 58, 64, 142, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(278, 222, 58, 64, 143, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(340, 222, 58, 64, 144, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(402, 222, 58, 64, 145, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(464, 222, 58, 64, 146, "twcrport.def",
                                     1, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new bitmapBorder(7, 369, 535, 19, ROLLOVER_BACK_ID,
                                       "TStatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(0, 369, 549, 19, "",
                                     "smalfont.fnt", font::WHITE, ROLLOVER_TEXT_ID,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new button(88, 314, 64, 32, DIVIDE_BUTTON_ID,
                                 "iDv6432.def", 0, 1, false, 32, 2));

    button* okButton = new button(399, 314, 64, 30, DIALOG_RETURN_OK,
                                  "iOK6432.def", 0, 1, true, 28, 2);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = BACKGROUND_ID;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    BroadcastMessage(msg);

    gpTownManager->divideStatus = 0;
    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_DIMMED_NODRAW;
    msg.codeY = DIVIDE_BUTTON_ID;
    BroadcastMessage(msg);

    gpTownManager->garrisonStrip = new strip(x + 28, y + 126, 0, 161,
                                         garrison_owner, garrison_owner, NULL,
                                         &garrison_army, 100, false, this);
    if (!gpTownManager->garrisonStrip)
        MemError();
    gpTownManager->heroStrip = new strip(x + 28, y + 222, 1, 162,
                                         inHero->portrait, inHero->playerOwner,
                                         inHero, &inHero->heroArmy, 124, false, this);
    if (!gpTownManager->heroStrip)
        MemError();

    gpTownManager->currTown = NULL;
    gpTownManager->destStrip = NULL;
    gpTownManager->srcStrip = NULL;
    gpTownManager->currStrip = NULL;
    gpTownManager->destIndex = -2;
    gpTownManager->srcIndex = -2;
    gpTownManager->currIndex = -2;
}

VA_COMPGEN(0x005d0550, 0x21, SCALAR_DELETING_DTOR, type_garrison_base_window)

VA(0x005d0580, 0x6B)
DC_ADDRESS(0x172a84, 0x6a)
MAC_ADDRESS(0x1cc570, 0xb0)
OD_ADDRESS(0x6e9190, 0xa8)
DC_LOC(4932, 6)
type_garrison_base_window::~type_garrison_base_window()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// The garrison dialog's status line, and the town page's command with
// it: every arm either writes the manager's own `statusText` buffer or
// hands the decision to one of the three townManager writers, and every
// arm converges on the same broadcast/redraw/blit tail over the dialog's
// 0x217x0x13 status strip.

// The command slot is cleared to -2 on the way IN, before the dispatch,
// so an arm that sets nothing leaves the page with no command.

// Both seven-slot runs call the DC-proven ArmyCommand member. Complete
// expands its group/ownership gates and retains SetArmyCommand/select_army.
// The message code is read once into a local for the dispatch and both
// slot computations.
// DC 0x172bfa passes count 2 to GetArmyName in the divide status arm.
// Mac 0x1cc788 and retail use the plural traits field (+0x18), not the
// singular field (+0x14).
// DC declares message&; Complete passes the same one-word address.
VA(0x005d05f0, 0x31B)
DC_ADDRESS(0x172af0, 0x178)
MAC_ADDRESS(0x1cc620, 0x1ac)  // anchor-caller(the page's WindowHandler 0x5d0910, its only caller) + anchor-callee(SetArmyCommand/select_army) + arity(ret 4)
DC_LOC(4940, 56)
void type_garrison_base_window::SetCommandAndText(message& msg)
{
    int code = msg.codeY;
    gpTownManager->command = -2;

    switch (code) {
    case DIALOG_RETURN_CLOSE:
        strcpy(gpTownManager->townText, cTownCommand[8]);
        break;

    case TOP_SLOT_FIRST_ID + 0:
    case TOP_SLOT_FIRST_ID + 1:
    case TOP_SLOT_FIRST_ID + 2:
    case TOP_SLOT_FIRST_ID + 3:
    case TOP_SLOT_FIRST_ID + 4:
    case TOP_SLOT_FIRST_ID + 5:
    case TOP_SLOT_FIRST_ID + 6:
        gpTownManager->ArmyCommand(gpTownManager->garrisonStrip,
            code - TOP_SLOT_FIRST_ID,
            msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS, is_join_dialog);
        break;

    case BOTTOM_OWNER_ID:
        gpTownManager->destStrip = gpTownManager->heroStrip;
        gpTownManager->destIndex = -1;
        gpTownManager->command = TOWN_COMMAND_VIEW_HERO;
        break;

    case BOTTOM_SLOT_FIRST_ID + 0:
    case BOTTOM_SLOT_FIRST_ID + 1:
    case BOTTOM_SLOT_FIRST_ID + 2:
    case BOTTOM_SLOT_FIRST_ID + 3:
    case BOTTOM_SLOT_FIRST_ID + 4:
    case BOTTOM_SLOT_FIRST_ID + 5:
    case BOTTOM_SLOT_FIRST_ID + 6:
        gpTownManager->ArmyCommand(gpTownManager->heroStrip,
            code - BOTTOM_SLOT_FIRST_ID,
            msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS, is_join_dialog);
        break;

    case DIVIDE_BUTTON_ID:
        if (gpTownManager->srcIndex == -2)
            strcpy(gpTownManager->townText, cTownCommand[3]);
        else
            sprintf(gpTownManager->townText, cTownCommand[0],
                    GetArmyName(gpTownManager->srcStrip->m_group
                                    ->armies[gpTownManager->srcIndex],
                                2));
        break;

    default:
        strcpy(gpTownManager->townText, "");
        break;
    }

    ShowText();
}

DC_ADDRESS(0x172c68, 0x38)
MAC_ADDRESS(0x1cc7cc, 0xe0)
DC_LOC(4998, 12)
void type_garrison_base_window::ShowText()
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = ROLLOVER_TEXT_ID;
    msg.extra = reinterpret_cast<int>(gpTownManager->townText);
    BroadcastMessage(msg);
    DrawWindow(false, ROLLOVER_BACK_ID, ROLLOVER_TEXT_ID);
    gpWindowManager->UpdateScreen(x + 7, y + 369, 535, 19);
}

DC_ADDRESS(0x172ca0, 0x52)
MAC_ADDRESS(0x1cc8ac, 0x78)
DC_LOC(5012, 13)
void type_garrison_base_window::ViewArmy()
{
    strip* thisStrip = gpTownManager->currStrip;
    if (thisStrip->m_group->armies[gpTownManager->currIndex] != eCreatureNone) {
        hero* stripHero = thisStrip->m_thisHero;
        gpGame->ViewArmy(*thisStrip->m_group, gpTownManager->currIndex,
                         stripHero, NULL, 119, 20, false, true);
    }
}

// The garrison dialog's handler. It reads its window out of the MESSAGE
// rather than out of `this` - every member access below goes through
// `msg.window`, and the only use of the real `this` is the forward to
// CAdvPopup - which is what puts the hover pair at the message's window
// and not at the receiver.

// A left click on a troop slot does not act on it here: it re-runs the
// manager's dispatch on whatever command the last SetCommandAndText
// left in m_command, then rewrites the line. A RIGHT click is the info
// panel - the slot is latched into the manager's currStrip/currIndex
// pair and handed to game::ViewArmy with the strip's own hero.

// The divide button's deselect commits the split: it lights the divide
// latch and repaints BOTH strips with the creature that is being divided.

// E:\gamedcs\townmgr.cpp
VA(0x005d0910, 0x228)
DC_ADDRESS(0x172cf4, 0x240)
MAC_ADDRESS(0x1cc924, 0x25c)  // anchor-vtable 0x643818 slot 9 + anchor-callee(SetCommandAndText 0x5d05f0 + DoCommand) + arity(ret 4)
DC_LOC(5027, 101)
int type_garrison_base_window::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    type_garrison_base_window* win =
        static_cast<type_garrison_base_window*>(msg.window);

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case TOP_SLOT_FIRST_ID + 0:
            case TOP_SLOT_FIRST_ID + 1:
            case TOP_SLOT_FIRST_ID + 2:
            case TOP_SLOT_FIRST_ID + 3:
            case TOP_SLOT_FIRST_ID + 4:
            case TOP_SLOT_FIRST_ID + 5:
            case TOP_SLOT_FIRST_ID + 6:
            case BOTTOM_OWNER_ID - 1:
            case BOTTOM_OWNER_ID:
            case BOTTOM_OWNER_ID + 1:
            case BOTTOM_SLOT_FIRST_ID + 0:
            case BOTTOM_SLOT_FIRST_ID + 1:
            case BOTTOM_SLOT_FIRST_ID + 2:
            case BOTTOM_SLOT_FIRST_ID + 3:
            case BOTTOM_SLOT_FIRST_ID + 4:
            case BOTTOM_SLOT_FIRST_ID + 5:
            case BOTTOM_SLOT_FIRST_ID + 6:
                gpTownManager->DoCommand(gpTownManager->command, true, win);
                win->SetCommandAndText(msg);
            }
            break;

        case widget::WIDGET_RIGHT_SELECT:
            switch (msg.codeY) {
            case TOP_SLOT_FIRST_ID + 0:
            case TOP_SLOT_FIRST_ID + 1:
            case TOP_SLOT_FIRST_ID + 2:
            case TOP_SLOT_FIRST_ID + 3:
            case TOP_SLOT_FIRST_ID + 4:
            case TOP_SLOT_FIRST_ID + 5:
            case TOP_SLOT_FIRST_ID + 6:
                gpTownManager->currStrip = gpTownManager->garrisonStrip;
                gpTownManager->currIndex = msg.codeY - TOP_SLOT_FIRST_ID;
                win->ViewArmy();
                break;

            case BOTTOM_SLOT_FIRST_ID + 0:
            case BOTTOM_SLOT_FIRST_ID + 1:
            case BOTTOM_SLOT_FIRST_ID + 2:
            case BOTTOM_SLOT_FIRST_ID + 3:
            case BOTTOM_SLOT_FIRST_ID + 4:
            case BOTTOM_SLOT_FIRST_ID + 5:
            case BOTTOM_SLOT_FIRST_ID + 6:
                gpTownManager->currStrip = gpTownManager->heroStrip;
                gpTownManager->currIndex = msg.codeY - BOTTOM_SLOT_FIRST_ID;
                win->ViewArmy();
                break;

            case BOTTOM_OWNER_ID:
                gpTownManager->DoCommand(gpTownManager->command, true, win);
                win->SetCommandAndText(msg);
            }
            break;

        case widget::WIDGET_DESELECT:
            if (msg.codeY == DIVIDE_BUTTON_ID) {
                TCreatureType creature;
                armyGroup* group = gpTownManager->srcStrip->m_group;
                creature = group->armies[gpTownManager->srcIndex];
                gpTownManager->divideStatus = 1;
                gpTownManager->garrisonStrip->Draw(creature);
                gpTownManager->heroStrip->Draw(creature);
            }
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY == win->lastHover
            && msg.qualifier == win->lastQualifier)
            return 1;
        win->lastHover = msg.codeY;
        win->lastQualifier = msg.qualifier;
        win->SetCommandAndText(msg);
    }
    return 1;
}

// DC line 5149 names GetArmyName. With no occupied slot the scan ends at
// i == 7 and the title reads one slot past both arrays (retail).

// The third parameter is the mine-guard mode (see townmgr.h).
//
// Evidence: the armyGroup reference and the bool mode fit the SoD 3.1 jump
// table, for this constructor and for do_monster_join_dialog below.

VA(0x005d0b40, 0x21F)
DC_ADDRESS(0x172f34, 0x184)
MAC_ADDRESS(0x1ccb80, 0x284)  // anchor-vtable 0x643854 + ??_G call edge + arity
OD_ADDRESS(0x6e9990, 0x1bc)
DC_LOC(5136, 21)
type_monster_join_window::type_monster_join_window(hero* inHero,
                                                   armyGroup& monsters,
                                                   bool leaveGuards)
    : type_garrison_base_window(inHero, inHero->playerOwner, monsters)
{
    widget* new_widget;
    std::string title;
    is_join_dialog = true;
    if (leaveGuards) {
        title = (*GameText)[GENERAL_TEXT_LEAVE_GUARDS];
    } else {
        int i;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            if (monsters.armies[i] != eCreatureNone)
                break;
        }

        title = format_string(
            (*GameText)[GENERAL_TEXT_JOIN_MAKE_ROOM_FORMAT],
            GetArmyName(monsters.armies[i], monsters.numTroops[i]));
    }

    new_widget = new textWidget(0, 20, width, 30, title.c_str(),
                                       "medfont.fnt", font::HEADING,
                                       203, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(new_widget);
    AddWidget(new_widget, -1);
}

VA_COMPGEN(0x005d0d60, 0x21, SCALAR_DELETING_DTOR, type_monster_join_window)

// CodeView marks this destructor compiler-generated (dc 0x181638).
VA_COMPGEN(0x005d0d90, 0x6B, IMPLICIT_DTOR, type_monster_join_window)
MAC_COMPGEN_ADDRESS(0x1cd1b4, 0x60, IMPLICIT_DTOR, type_monster_join_window)

VA(0x005d0e00, 0x28C)
DC_ADDRESS(0x1730b8, 0x154)
MAC_ADDRESS(0x1cce04, 0x238)
OD_ADDRESS(0x6e9c40, 0x164)
DC_LOC(5164, 14)
TGarrisonWindow::TGarrisonWindow(hero* inHero, int garrison_owner,
                                 armyGroup& garrison_army)
    : type_garrison_base_window(inHero, garrison_owner, garrison_army)
{
    widget* new_widget = new textWidget(0, 20, width, 30,
                                       (*GameText)[GENERAL_TEXT_TOWN_GARRISON],
                                       "bigfont.fnt", font::HEADING,
                                       203, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(new_widget);
    AddWidget(new_widget, -1);

    new_widget = new iconWidget(190, 50, 128, 64, 202, "AVCgar10.def",
                               0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
    Widgets.push_back(new_widget);
    AddWidget(new_widget, -1);
}

VA_COMPGEN(0x005d1090, 0x21, SCALAR_DELETING_DTOR, TGarrisonWindow)

// CodeView marks this destructor compiler-generated (dc 0x181684).
VA_COMPGEN(0x005d10c0, 0x6B, IMPLICIT_DTOR, TGarrisonWindow)
MAC_COMPGEN_ADDRESS(0x1cd0ac, 0x60, IMPLICIT_DTOR, TGarrisonWindow)

// Three modal entry points that build one of the two garrison windows on
// the stack, run it, and let the local's destructor - the empty derived
// one two rows up, base inlined - tear it down.
VA(0x005d1130, 0x96)
DC_ADDRESS(0x17320c, 0x2c)
MAC_ADDRESS(0x1cd03c, 0x70)
OD_ADDRESS(0x6e9e80, 0x85)
DC_LOC(5180, 5)
void DoEventGarrison(hero* inHero, garrison* thisGarrison)
{
    int owner = thisGarrison->playerOwner;
    if (!thisGarrison->m_removableTroops)
        owner = -1;
    TGarrisonWindow garrisonWindow(inHero, owner, thisGarrison->garrisonArmy);
    garrisonWindow.DoModal(false);
}

VA(0x005d11d0, 0xDA)
DC_ADDRESS(0x173238, 0x70)
MAC_ADDRESS(0x1cd10c, 0xa8)
OD_ADDRESS(0x6e9f30, 0xab)
DC_LOC(5187, 12)
void do_monster_join_dialog(hero* inHero, TCreatureType type, int amount)
{
    armyGroup monsters;
    monsters.Initialize();
    monsters.Add(type, amount, -1);

    type_monster_join_window monster_window(inHero, monsters, false);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    gpMouseManager->ShowPointer(true);
    monster_window.DoModal(false);
}

VA(0x005d12b0, 0xA5)
DC_ADDRESS(0x1732a8, 0x3e)
MAC_ADDRESS(0x1cd214, 0x84)
OD_ADDRESS(0x6ea010, 0x82)
DC_LOC(5201, 7)
void do_monster_join_dialog(hero* inHero, armyGroup& monsters, bool leaveGuards)
{
    type_monster_join_window monster_window(inHero, monsters, leaveGuards);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    gpMouseManager->ShowPointer(true);
    monster_window.DoModal(false);
}

VA(0x005d1360, 0x69A)
DC_ADDRESS(0x1732e8, 0x734)
MAC_ADDRESS(0x1cd298, 0xc54)
DC_LOC(5214, 71)
TBlacksmithWindow::TBlacksmithWindow(int heroID, int townType)
    : CAdvPopup(235, 106, 329, 388,
                SAVEBACK | DROP_SHADOW)
{
    int machine = g_blacksmithMachines[townType];
    int cost = akCreatureTypeTraits[machine].cost[6];
    m_townType = townType;
    Widgets.reserve(12);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 0,
                                       "TPSmith.pcx", 0x800));

    sprintf(gText, (*GameText)[GENERAL_TEXT_BUILD_NEW_FORMAT],
            akCreatureTypeTraits[g_blacksmithMachines[m_townType]].m_name);
    Widgets.push_back(new textWidget(0, 15, width, 30, gText, "bigfont.fnt",
                                     font::HEADING, 1,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(0, 210, width, 30, NULL, "medfont.fnt",
                                     font::PRIMARY, 2,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        129, 284, 69, 17, format_string("%d", cost).c_str(), "smalfont.fnt",
        font::PRIMARY, 3, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
        0, 8));
    Widgets.push_back(new iconWidget(147, 244, 32, 32, 4, "resource.def",
                                     6, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new bitmapBorder(64, 50, 200, 150, 5,
                                       "tpsmitbk.pcx", 0x800));
    m_machineIcon = new iconWidget(
        64, 50, 200, 150, 6,
        akCreatureTypeTraits[g_blacksmithMachines[m_townType]].m_sprite_name,
        0, 2, false, 0, iconWidget::ICON_STYLE_CREATURE);
    Widgets.push_back(m_machineIcon);

    Widgets.push_back(new bitmapBorder(8, 363, 312, 17, 7,
                                       "StatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(8, 363, 312, 17, NULL, "smalfont.fnt",
                                     font::PRIMARY, 8,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new button(42, 312, 64, 30, DIALOG_RETURN_OK,
                                 "iBUY30.def", 0, 1, true, 28, 2));
    Widgets.push_back(new button(224, 312, 64, 30, DIALOG_RETURN_CANCEL,
                                 "iCancel.def", 0, 1, true, 1, 2));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    if (!gpCurPlayer->IsLocalHuman())
        GetWidget(DIALOG_RETURN_OK)->enable(false);
    SetWinText(this, 25);

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    BroadcastMessage(msg);

    hero* visitor = gpGame->GetHero(gpTownManager->currTown->occupyingHero);
    if (gpGame->player[gpGame->GetLocalPlayerGamePos()].resources[GOLD] < cost
        || visitor->HasArtifact(blacksmithArtifactType[m_townType].type)) {
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.codeY = DIALOG_RETURN_OK;
        msg.extra = widget::WIDGET_DIMMED_NODRAW;
        BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_ACTIVE;
        BroadcastMessage(msg);
    }

    m_field68 = 0;
    glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] = GameTime::Get() + 100;
}

VA_COMPGEN(0x005d1a00, 0x21, SCALAR_DELETING_DTOR, TBlacksmithWindow)

VA(0x005d1a30, 0x6B)
DC_ADDRESS(0x173a1c, 0x6a)
MAC_ADDRESS(0x1cdeec, 0xb0)
OD_ADDRESS(0x6eab90, 0xa8)
DC_LOC(5287, 7)
TBlacksmithWindow::~TBlacksmithWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x005d1aa0, 0xB3)
DC_ADDRESS(0x173a88, 0x78)
MAC_ADDRESS(0x1cdf9c, 0x9c)
OD_ADDRESS(0x6eac70, 0xa0)
DC_LOC(5296, 4)
void TBlacksmithWindow::SetRightClickText(int codeY)
{
    type_artifact artifact = blacksmithArtifactType[m_townType];
    NormalDialog(artifact.get_description().c_str(), NORMAL_DIALOG_POPUP, -1, 28,
                 -1, 0, -1, 0, -1, 0, -1, 0);
}

// The status-bar line, the shipyard dialog's rollover to the statement:
// one text per button, the empty string for everything else, then the
// same broadcast/redraw/blit tail over the same 0x138x0x11 status strip
// at the same offset inside the same 329x388 popup.
VA(0x005d1b60, 0xF6)
DC_ADDRESS(0x173b00, 0xc8)
MAC_ADDRESS(0x1ce038, 0x148)
DC_LOC(5302, 19)
void TBlacksmithWindow::SetRolloverText(int codeY)
{
    switch (codeY) {
    case DIALOG_RETURN_OK:
        sprintf(gText, (*GameText)[GENERAL_TEXT_BUILD_FORMAT],
                akCreatureTypeTraits[g_blacksmithMachines[m_townType]].m_name);
        break;
    case DIALOG_RETURN_CANCEL:
        sprintf(gText, (*GameText)[GENERAL_TEXT_DO_NOT_BUILD_FORMAT],
                akCreatureTypeTraits[g_blacksmithMachines[m_townType]].m_name);
        break;
    default:
        strcpy(gText, "");
        break;
    }
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 8,
                     reinterpret_cast<int>(gText));
    DrawWindow(false, 7, 8);
    gpWindowManager->UpdateScreen(x + 8, y + 363, 312, 17);
}

// The blacksmith's handler, and the third member of the compiland's
// WindowHandler family (TBuyBuildWindow's and the fort page's are the
// other two). Same three jobs in the same order: forward to CAdvPopup,
// then one rollover line and one right-click line, then the war
// machine's idle animation on every message that got that far.

VA(0x005d1c60, 0xC2)
DC_ADDRESS(0x173bc8, 0x116)
MAC_ADDRESS(0x1ce180, 0x158)  // anchor-vtable 0x6438cc slot 9 + arity + the two text call edges
OD_ADDRESS(0x6eae90, 0x11d)
DC_LOC(5323, 35)
int TBlacksmithWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            SetRightClickText(msg.codeY);
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY != m_lastHover) {
            m_lastHover = msg.codeY;
            SetRolloverText(msg.codeY);
        }
        return 1;
    }

    unsigned long now = GameTime::Get();
    if (static_cast<long>(now - glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT]) >= 0) {
        long elapsed = now - glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT];
        glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] +=
            max(100, elapsed);
        m_machineIcon->SetIconFrame(m_machineIcon->Frame + 1);
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    }
    return 1;
}

// The blacksmith, opened from the town page only: townManager::Main's
// BLACKSMITH_ID arm, and Stronghold's Ballista Works (type 0). `heroId`
// is the buyer; -1 means nobody is standing here, and the dialog is a
// one-line refusal.

// The purchase is settled by the DIALOG RETURN, not by the handler: the
// window closes, and only then does this function look at the window
// manager's dialogReturn for the buy button's id. The artifact record
// goes to the hero whole - the address of the table row is what
// hero::GiveArtifact takes.

// Retail bug: the price loop walks all seven entries of the machine's
// cost row but subtracts every one of them from GOLD, never from the
// matching resource. It is harmless because a war machine costs gold and
// nothing else, so the other six terms are zero.
//
// Dreamcast lines 5364 and 5378 prove a text lookup and game::GetHero call.

VA(0x005d1d30, 0x1BE)
DC_ADDRESS(0x173ce0, 0x202)
MAC_ADDRESS(0x1ce2d8, 0x238)  // anchor-callee(TBlacksmithWindow ctor 0x5d1360) + arity
DC_LOC(5361, 30)
void DoBlacksmith(int heroID, int type)
{
    if (heroID == -1) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_VISITING_HERO_ONLY_FORMAT], gNeutralBuildingNames[16]);
        NormalDialog(gText,
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    g_blacksmithBuyWindow = new TBlacksmithWindow(heroID, type);
    if (!g_blacksmithBuyWindow)
        MemError();
    g_blacksmithBuyWindow->DoModal(false);
    delete g_blacksmithBuyWindow;

    if (gpCurPlayer->IsLocalHuman()
        && gpWindowManager->dialogReturn
               == DIALOG_RETURN_OK) {
        gpGame->GetHero(heroID)->GiveArtifact(
            blacksmithArtifactType[type], true, true);
        int i;
        const int* cost =
            akCreatureTypeTraits[g_blacksmithMachines[type]].cost;
        for (i = 0; i <= GOLD; i++)
            gpCurPlayer->resources[GOLD] -= cost[i];
        sprintf(gText, cTownCommand[31],
                akCreatureTypeTraits[g_blacksmithMachines[type]].m_name);
        NormalDialog(gText,
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

// The shipyard dialog, same recipe as TBuyBuildWindow's (below).

VA(0x005d1ef0, 0x60C)
DC_ADDRESS(0x173ee4, 0x704)
MAC_ADDRESS(0x1ce510, 0xd18)  // anchor-vtable 0x643908 + anchor-string TPShip.pcx
DC_LOC(5394, 56)
TShipWindow::TShipWindow(int townType)
    : CAdvPopup(235, 106, 329, 388,
                SAVEBACK | DROP_SHADOW)
{
    m_boatFrame = 0;
    Widgets.reserve(12);

    bitmapBorder* backgroundBorder = new bitmapBorder(0, 0, width, height, 0,
                                                "TPShip.pcx", 0x800);
    backgroundBorder->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    Widgets.push_back(new textWidget(0, 15, width, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 1,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(0, 210, width, 30, NULL, "medfont.fnt",
                                     font::PRIMARY, 2,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(84, 285, 66, 20, "1000", "smalfont.fnt",
                                     font::PRIMARY, 3,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(179, 285, 66, 20, "10", "smalfont.fnt",
                                     font::PRIMARY, 4,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new iconWidget(101, 245, 32, 32, -1, "resource.def",
                                     6, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(196, 245, 32, 32, -1, "resource.def",
                                     0, 0, false, 0,
                                     iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new bitmapBorder(100, 69, 128, 96, 5,
                                       "tpshipbk.pcx", 0x800));
    m_boatIcon = new iconWidget(116, 85, 96, 64, 6, g_shipyardBoatSpriteNames[townType],
                              0, 7, false, 0, iconWidget::ICON_STYLE_PLAIN);
    Widgets.push_back(m_boatIcon);

    Widgets.push_back(new bitmapBorder(8, 363, 312, 17, 7,
                                       "StatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(8, 363, 312, 17, NULL, "smalfont.fnt",
                                     font::PRIMARY, 8,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new button(42, 312, 64, 30, DIALOG_RETURN_OK,
                                 "iBUY30.def", 0, 1, true, 28, 2));
    Widgets.push_back(new button(224, 312, 64, 30, DIALOG_RETURN_CANCEL,
                                 "iCancel.def", 0, 1, true, 1, 2));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    if (!gpCurPlayer->IsLocalHuman())
        GetWidget(DIALOG_RETURN_OK)->enable(false);
    SetWinText(this, 12);

    if (!(gpGame->player[gpGame->GetLocalPlayerGamePos()].resources[GOLD] >= 1000
        && gpGame->player[gpGame->GetLocalPlayerGamePos()].resources[0] >= 10)) {
        // Built inline rather than through heroWindow's Widget*Status
        // pair; only codeX and extra are re-stored for the second broadcast.
        message msg;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.codeY = DIALOG_RETURN_OK;
        msg.extra = widget::WIDGET_DIMMED_NODRAW;
        BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_ACTIVE;
        BroadcastMessage(msg);
    }
}

VA_COMPGEN(0x005d2500, 0x21, SCALAR_DELETING_DTOR, TShipWindow)

VA(0x005d2530, 0x6B)
DC_ADDRESS(0x1745e8, 0x6a)
MAC_ADDRESS(0x1cf228, 0xb0)
OD_ADDRESS(0x6ebd10, 0xa8)
DC_LOC(5452, 7)
TShipWindow::~TShipWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

DC_ADDRESS(0x174654, 0x4)
MAC_ADDRESS(0x1cf2d8, 0x4)
DC_LOC(5461, 2)  // DC stub
void TShipWindow::SetRightClickText(int)
{
}

DC_ADDRESS(0x174658, 0x84)
MAC_ADDRESS(0x1cf2dc, 0x100)
DC_LOC(5465, 19)
void TShipWindow::SetRolloverText(int codeY)
{
    switch (codeY) {
    // The text-to-button pairing is retail's, traced through the
    // dispatch rather than assumed: `sub esi,0x7801 / je L1` sends
    // CANCEL to the block that reads [rows + 0x960] = row 600, and
    // `dec esi / je L2` sends BUY to [rows + 0x95c] = row 599. The
    // arms are laid out in the REVERSE of their case values, which
    // is this sunk-body switch's own convention; the SoD 3.1 /Od body
    // (0x6ebe10) puts BUY first in source.
    case DIALOG_RETURN_OK:
        strcpy(gText, (*GameText)[GENERAL_TEXT_BUILD_SHIP]);
        break;
    case DIALOG_RETURN_CANCEL:
        strcpy(gText, (*GameText)[GENERAL_TEXT_DO_NOT_BUILD_SHIP]);
        break;
    default:
        strcpy(gText, "");
        break;
    }
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 8,
                     reinterpret_cast<int>(gText));
    DrawWindow(false, 7, 8);
    gpWindowManager->UpdateScreen(x + 8, y + 363, 312, 17);
}

// And the hover cell is the WINDOW MANAGER's lastHover, not a member of
// its own - the blacksmith keeps its own at +0x60, this dialog uses the
// global one.

VA(0x005d25a0, 0x17A)
DC_ADDRESS(0x1746dc, 0x11e)
MAC_ADDRESS(0x1cf3dc, 0x1c8)  // anchor-vtable 0x643908 slot 9 + arity + boatIcon/boatFrame edges
OD_ADDRESS(0x6ebf20, 0x154)
DC_LOC(5486, 41)
int TShipWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            SetRightClickText(msg.codeY);
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY != gpWindowManager->lastHover) {
            gpWindowManager->lastHover = msg.codeY;
            SetRolloverText(msg.codeY);
        }
        return 1;
    }

    unsigned long now = GameTime::Get();
    if (static_cast<long>(now - glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT]) >= 0) {
        long elapsed = now - glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT];
        glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] +=
            max(100, elapsed);
        m_boatFrame++;
        if (m_boatFrame >= m_boatIcon->Sprite->GetNumFrames(7))
            m_boatFrame = 0;
        m_boatIcon->SetIconFrame(m_boatFrame);
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    }
    return 1;
}

// The shipyard dialog, opened from the adventure map handler (0x49e2e0)
// and the town dock command. `type` is the town faction whose dock art
// the window loads, and it is the one argument the constructor takes.
VA(0x005d2720, 0x84)
DC_ADDRESS(0x1747fc, 0x4e)
MAC_ADDRESS(0x1cf5a4, 0x98)
OD_ADDRESS(0x6ec0d0, 0xc3)
DC_LOC(5530, 7)
void DoShipyard(int type)
{
    g_shipyardWnd = new TShipWindow(type);
    if (!g_shipyardWnd)
        MemError();
    g_shipyardWnd->DoModal(false);
    delete g_shipyardWnd;
}

VA(0x005d27b0, 0x195)
DC_ADDRESS(0x17484c, 0x144)
MAC_ADDRESS(0x1cf63c, 0x188)
DC_LOC(5540, 39)
void townManager::DoHall()
{
    dialogWindow = new THallWindow(currTown->townType);
    if (!dialogWindow)
        MemError();
    SetupCastle(dialogWindow, 0);

    create_popup_bank(dialogWindow);
    if (pNetMsgHandler)
        pNetMsgHandler->SetResourceDisplay(townPopupBank);

    dialogWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    gpWindowManager->UpdateScreen();
    dialogWindow->DoModal(false);

    delete dialogWindow;
    delete townPopupBank;
    townPopupBank = NULL;
    if (pNetMsgHandler)
        pNetMsgHandler->SetResourceDisplay(townBank);

    RedrawTownScreen();
    if (objToBuild != -1)
        BuildObj(objToBuild);
    townWindow->UpdateTownLocators();
    RedrawTownScreen();
}

// The Portal of Summoning: Dungeon's external dwelling. The generator is
// rolled lazily - if the town has no summoned creature yet,
// SetSummoningGenerator picks one of the owner's generators at random -
// and if there is still none
// afterwards, the page says so and stops. Otherwise it is exactly the
// fort page's summoning row: the generic recruit dialog over the town's
// own garrison, with the portal's creature and its stock as slot one.

VA(0x005d2950, 0xEF)
DC_ADDRESS(0x174bfc, 0x120)
MAC_ADDRESS(0x1cf7c4, 0x12c)
OD_ADDRESS(0x6ec460, 0x129)
DC_LOC(5685, 18)
void townManager::DoPortalOfSummoning()
{
    if (currTown->summoningType == eCreatureNone)
        currTown->SetSummoningGenerator();

    if (currTown->summoningType != eCreatureNone) {
        g_buyCreatureWindow = new recruitUnit(&currTown->get_army(), true,
                                        currTown->summoningType,
                                        &currTown->summoningPopulation,
                                        eCreatureNone, NULL, eCreatureNone, NULL,
                                        eCreatureNone, NULL);
        if (!g_buyCreatureWindow)
            MemError();
        gpExec->DoDialog(g_buyCreatureWindow);
        delete g_buyCreatureWindow;
    } else {
        NormalDialog(cTownCommand[30],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

VA(0x005d2a40, 0x335)
DC_ADDRESS(0x174f78, 0x1e8)
MAC_ADDRESS(0x1cf8f0, 0x208)
DC_LOC(5789, 61)
static char* GetBuildingInfo(const town* this_town, int buildingId, bool bIncludeTitle, bool extended)
{
    char buffer[400];
    int type = this_town->townType;

    if (buildingId < SPECIAL_BUILDING_ID) {
        if (buildingId == BLACKSMITH_ID)
            strcpy(buffer, cBuildingInfoNeutral[type + 19]);
        else if (buildingId == MARKETPLACE_SILO_ID)
            strcpy(buffer, gBuildingInfoSpecial[type][10]);
        else
            strcpy(buffer, cBuildingInfoNeutral[buildingId]);
    } else if (buildingId < DWELLING_0_ID) {
        strcpy(buffer, gBuildingInfoSpecial[type][buildingId - SPECIAL_BUILDING_ID]);
        if (type == eTownRampart && extended) {
            if (buildingId == EXTRA_0_ID) {
                strcat(buffer, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                strcat(buffer, gBuildingInfoSpecial[type][0]);
            }
            if (buildingId == EXTRA_0_ID || buildingId == SPECIAL_BUILDING_ID) {
                strcat(buffer, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                if (this_town->pond_amount == 0) {
                    strcat(buffer, (*GameText)[GENERAL_TEXT_MYSTIC_POND_EMPTY]);
                } else {
                    strcat(buffer, format_string(
                                       (*GameText)[GENERAL_TEXT_MYSTIC_POND_REWARD_FORMAT],
                                       this_town->pond_amount,
                                       gResourceNames[this_town->pond_resource])
                                       .c_str());
                }
            }
        }
    } else {
        strcpy(g_buildingInfoText, gDwellingInfo[type][buildingId - DWELLING_0_ID]);
        return g_buildingInfoText;
    }

    if (bIncludeTitle) {
        sprintf(g_buildingInfoText, DATA_COMPGEN(0x0068c3b8, buildingTitleFormat, "{%s}\n\n"),
                GetBuildingName(type, buildingId));
        strcat(g_buildingInfoText, buffer);
    } else {
        strcpy(g_buildingInfoText, buffer);
    }
    return g_buildingInfoText;
}

// Inlined in doUniversity and the two EXTRA_0 arms.
MAC_ADDRESS(0x1cfaf8, 0xd4)
void townManager::showBuildingInfo(int buildingId, bool rightClick)
{
    int dialogType;
    if (rightClick)
        dialogType = NORMAL_DIALOG_POPUP;
    else
        dialogType = NORMAL_DIALOG_DEFAULT;
    std::string info(GetBuildingInfo(currTown, buildingId, true, true));
    NormalDialog(info.c_str(), dialogType, -1, -1,
                 currTown->townType + 0x16, buildingId,
                 -1, 0, -1, 0, -1, 0);
}

VA(0x005d2d80, 0x1E)
MAC_ADDRESS(0x1cfbcc, 0x24)
OD_ADDRESS(0x6eca20, 0x3d)
type_university* type_university::initializeMagicSkills()
{
    skills[0] = eSecSkillSchoolOfFireMagic;
    skills[1] = eSecSkillSchoolOfAirMagic;
    skills[2] = eSecSkillSchoolOfWaterMagic;
    skills[3] = eSecSkillSchoolOfEarthMagic;
    return this;
}

VA(0x005d2da0, 0x1E8)
MAC_ADDRESS(0x1cfbf0, 0x174)  // anchor-callee(GetBuildingInfo 0x5d2a40 + university window 0x5ef500) + anchor-caller(Main 0x5d3af1) + arity(bare ret), retail-only
OD_ADDRESS(0x6eca70, 0x121)
void townManager::doUniversity()
{
    hero* townHero = NULL;
    if (currTown->occupyingHero >= 0)
        townHero = gpGame->GetHero(currTown->occupyingHero);
    else if (currTown->garrisonHero >= 0)
        townHero = gpGame->GetHero(currTown->garrisonHero);

    if (srcStrip && srcStrip == garrisonStrip && currTown->garrisonHero >= 0)
        townHero = gpGame->GetHero(currTown->garrisonHero);

    if (!townHero) {
        showBuildingInfo(EXTRA_0_ID, false);
    } else {
        type_university townUniversity;
        townUniversity.initializeMagicSkills();
        type_university_window universityWin(townHero, &townUniversity, true);
        universityWin.DoModal(false);
    }
}

// The Skeleton Transformer, Necropolis' creature converter. The dialog
// works on ONE army: the visiting hero's if the town has one, the town
// garrison's otherwise - and the garrison's regardless when the page's
// selected strip is the town's own, which is the second, overriding
// test. The window is a plain stack local.

// Coming back, the page's whole selection is dropped: both remembered
// strips have their current slot parked at -2, both live strips redraw
// with nothing divided out, and the four selection members go back to
// their idle values before the status widget is dimmed.
// Dreamcast townmgr.cpp:5709..5722 records the structure below: the
// if/else arms are single unbraced statements (5709 -> 5710 and 5712, scope
// depth 1 -> 2), the strip test is one braced `if` (5713 -> 5715, depth
// 1 -> 3) and the window sits in its own block (5719..5722 at depth 1, the
// destructor on 5722). Dreamcast's PollSound on 5726 is console code.
// Open: retail keeps this body out of line in Main, whose budget at the site
// is 8332, so C1 did not save it: Complete's body cost 175 tuples or more.
// This form costs 167 and Main expands it (99.47 -> 96.51), so Complete's
// body held at least 8 tuples that Dreamcast's does not and that leave no
// bytes here or on Mac (exact with this form). Dreamcast-consistent
// spellings measured: `srcStrip != NULL &&` 169, nested unbraced strip ifs
// 170, a NULL initialiser 171, the first and third together 173. None is
// evidenced, none reaches 175, none is adopted.
// 2026-12-05: release checks of currTown at entry and transformGroup before
// the window (184) keep the call and give Main 99.47%, not 100%: Main's
// calls then equal retail's, but its code is four bytes short (every jump
// table 4 lower) and the HALL_ICON HasBuilding expansions pick the other
// operand order (retail `mov eax,esi; and eax,[mask]`). Not adopted.
// 2026-12-06: retail expands the other small bodies with a destructible
// local at their sites in this unit (showBuildingInfo cb 119 twice in Main,
// create_popup_bank 158), so the save limit, not exception state, is what
// keeps this one a call. Dreamcast's rows leave no room for another
// statement: 5706..5708, 5714, 5716..5718, 5720 and 5723 are the opening
// brace, the declaration, blank lines and block braces, and its only memory
// local is skeleton_window. The 167 tuples are 10 for the prologue, 12 + 22
// + 4 + 16 for the hero/town choice, 21 + 13 + 1 for the strip override,
// 4 + 25 + 13 + 3 for the window block, 8 + 8 for the two calls and 7 for
// the exit. By that listing a member read is 4 tuples and a member call 7,
// so three reads through accessors would reach 176; no native build names
// a townManager or town accessor used here, and none was tried.
// 2026-12-06 (lane OA): keeping this body out of line (auto_inline diagnostic)
// gives Main 99.47: calls agree; jump tables 4 lower and the hall chain's
// first two HasBuilding tests take regalloc.md's form B in retail.
// 2026-12-07 (lane FW): the NULL initialiser, `srcStrip != NULL` and braces
// around the two choice arms cost 177 and keep the call (Main 99.47, the same
// residue). Not adopted: Dreamcast records those arms unbraced and the
// spelling does not finish Main.
// 2026-12-10: the /Od build (od 0x6ecbe0) initialises transformGroup to
// NULL; with it this body costs 171 (`vc6 states --knob inline`), four
// short of the 175 that keeps it out of line in Main.
// 2026-12-11: `long` town hero ids would add 2 here but turn
// type_AI_player::buy_creatures into 90.87, so the ids stay int.
// FLAGGED FOR CLEANUP (accepted for 100%): the braces around the two choice
// arms (2026-12-11). They cost 2 tuples each and bring the body to exactly
// 175, which keeps it a call in Main; with the sized bitNumber declaration
// Main is then 100%. Dreamcast records both arms unbraced; the /Od build
// cannot show braces. Cleanup target: what Complete's body really holds
// for those four tuples.
VA(0x005d2f90, 0x132)
DC_ADDRESS(0x174d1c, 0x84)
MAC_ADDRESS(0x1cfd64, 0xd4)
OD_ADDRESS(0x6ecbe0, 0xe8)
DC_LOC(5705, 23)
void townManager::DoSkeletonTransformer()
{
    armyGroup* transformGroup = NULL;
    if (currTown->occupyingHero >= 0) {
        transformGroup = &gpGame->GetHero(currTown->occupyingHero)->heroArmy;
    } else {
        transformGroup = &currTown->get_army();
    }

    if (srcStrip && srcStrip == garrisonStrip) {
        transformGroup = &currTown->get_army();
    }

    {
        type_skeleton_window skeleton_window(transformGroup);
        skeleton_window.DoModal(false);
    }

    ResetStrips();
    RedrawTownScreen();
}

// The town hall button, and the Grail offer that stands in front of it.
// A hero carrying the Holy Grail into a town that has not built it, on a
// LOCAL HUMAN player's turn, is asked whether to put it down here; every
// other case falls through to the hall page.

// Accepting the offer does NOT open the hall. The confirm arm consumes
// the artifact, builds the Grail and returns - the grail-win check
// tail-calls CheckEndGame(0) and both arms leave through the plain epilogue, so
// DoHall is unreachable from inside it. Only the refuse arm, the
// already-built arm and the not-a-grail-carrier arm reach the page.

// The town that cannot legally take the Grail gets a different message
// and gets it ONCE: gpGame->bGrailAsked is the shown-once latch, read
// before the dialog and set after it.
VA(0x005d30d0, 0x168)
DC_ADDRESS(0x174da0, 0x1be)
MAC_ADDRESS(0x1cfe38, 0x254)
DC_LOC(5733, 43)
void townManager::handle_hall_click()
{
    hero* townHero = NULL;
    if (currTown->occupyingHero != -1)
        townHero = gpGame->GetHero(currTown->occupyingHero);
    else if (currTown->garrisonHero != -1)
        townHero = gpGame->GetHero(currTown->garrisonHero);

    if (townHero && townHero->HasArtifact(eArtifactHolyGrail)
        && !(currTown->HasBuilding(HOLY_GRAIL_ID, false))
        && gpCurPlayer->IsLocalHuman()) {
        if (currTown->is_legal_building(HOLY_GRAIL_ID)) {
            NormalDialog((*GameText)[GENERAL_TEXT_GRAIL_HOME_PROMPT],
                NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                townHero->remove_artifact(eArtifactHolyGrail);
                BuildObj(HOLY_GRAIL_ID);
                if (gpGame->sMapHeader.m_victoryCondition.CheckForGrailBuildingWin())
                    CheckEndGame(0);
                return;
            }
        } else if (!gpGame->bGrailAsked) {
            NormalDialog(
                (*GameText)[GENERAL_TEXT_GRAIL_TOWN_LACKS_FAITH],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            gpGame->bGrailAsked = true;
        }
    }
    DoHall();
}

// ExitTownManager (original spelling) is an ordinary
// free function called by both Main head checks. Retail merges its two
// expansions into the return-2 block at 0x5d32c7; absence of a retained
// body does not change the proven external declaration into a static.
// Mac retains the body at 0:0x1d008c and calls it at both head checks.
DC_ADDRESS(0x174f60, 0x18)
MAC_ADDRESS(0x1d008c, 0x34)
DC_LOC(5778, 6)
int ExitTownManager(message& msg)
{
    gpWindowManager->dialogReturn = DIALOG_RETURN_CLOSE;
    msg.id = MESSAGE_EXECUTIVE;
    msg.codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
    msg.codeY = 0xa;
    return MESSAGE_DISPATCH_FORWARD;
}

// Retail 0x5d3bd0 retains DoSkeletonTransformer (depth-1 site, budget 8377;
// the helper's callee cost must exceed C1's 175 save limit, see its comment).
// Locals keep their DC CodeView names (cTemp, thisPlayer, msgReceived,
// infowin). The resource-border help row resolves as
// akSpellEffectTraits+0xa4 in retail.
// The hall- and castle-icon HasBuilding chains take retail's AND forms (the
// cached mask as destination in hall tests one and two) with town.h's sized
// `bitNumber[64]` declaration; see "Which AND operand a HasBuilding chain
// overwrites" in docs/vc6/regalloc.md. No HasBuilding body variant moved
// them.
// 2026-12-10: the body is the /Od build's (od 0x6ecf70, byte-equal at /ZI):
// cTemp, exitFlag, rclick, i, code and building declared at the top, rclick
// set by if/else, the cheat loop on its own counter, the panorama interval
// subtracted in place and named for max, code shared by the widget and
// hover arms, the building popups passing code, the quick windows and town
// knobs built straight from their getters, a dead boatBuilt on a failed
// CreateBoat, CastleBank deleted without a test, the close arm first in the
// deselect switch, exitFlag counted up, the garrison command falling through
// to the end. With DoSkeletonTransformer out of line (its flagged braces
// above) and the sized bitNumber declaration: 96.51 -> 100.
VA(0x005d3240, 0x19CF)
DC_ADDRESS(0x175160, 0x14d2)
MAC_ADDRESS(0x1d00c0, 0x19e4)  // anchor-caller(the three pure managers Open/Close/Main) + order-map(handle_hall_click 0x5d30d0 .. DoCommand 0x5d4c10) + anchor-callee(service_sounds/IsExpired/GetLocalPlayer) + arity(ret 4, message&)
DC_LOC(5854, 708)
int townManager::Main(message& msg)
{
    char cTemp[400];
    int exitFlag = 0;
    int rclick;
    int i;
    int code;
    int building;
    playerData* thisPlayer = gpGame->GetLocalPlayer();
    bool msgReceived;

    gpSoundManager->service_sounds();
    if (g_turnDuration.IsExpired())
        return ExitTownManager(msg);
    if (gbRemoteOn) {
        msgReceived = false;
        CNetMsgHandler* handler = pDPlay->GetNetMsgHandler();
        if (handler) {
            handler->CheckHandleNet(true, &msgReceived);
            if (msgReceived) {
                if (handler->GetAbortPopupMsg())
                    return ExitTownManager(msg);
            }
        }
    }

    if (msg.qualifier & 0x200)
        rclick = 1;
    else
        rclick = 0;
    if (giDebugBuildingToBuild != -1) {
        int build = giDebugBuildingToBuild;
        giDebugBuildingToBuild = -1;
        if (build == TTownScreenWindow::TOWN_CHEAT_BUILD_ALL) {
            for (i = 0; i < MAX_BUILDING_TYPE; i++) {
                if ((gTownEligibleBuildMask[currTown->townType]
                     & (1 << i))
                    || i == TTownScreenWindow::TOWN_CHEAT_BUILD_EXTRA)
                    BuildObj(i);
            }
        } else if ((gTownEligibleBuildMask[currTown->townType]
                    & (1 << build))
                   || build == TTownScreenWindow::TOWN_CHEAT_BUILD_EXTRA) {
            BuildObj(build);
        }
    }

    // DC 5917 calls Get on its own line at function scope; 5918 and 5920
    // each subtract the timer from it again, so the difference is unnamed.
    // The /Od build subtracts here (no Elapsed call) and names the
    // interval it hands max.
    unsigned long now = GameTime::Get();
    if (static_cast<long>(now - glTimers[0]) >= 0) {
        // DC townmgr.cpp:5920 calls max; retail 0x5d33c2 selects
        // the larger interval, keeping panorama updates 150 ms apart.
        long interval = now - glTimers[0];
        glTimers[0] += max(150, interval);
        DrawTown(1, 1, false);
    }

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
        case widget::WIDGET_RIGHT_SELECT:
            if (msg.codeY >= 0 && msg.codeY <= DWELLING_6_UPG_ID)
                code = townWindow
                           ->zBuffer[msg.mouseY * 800 + msg.mouseX] - 1;
            else
                code = msg.codeY;
            g_outlinedTownObjectId = -1;
            switch (code) {
            case DWELLING_0_ID:
            case DWELLING_1_ID:
            case DWELLING_2_ID:
            case DWELLING_3_ID:
            case DWELLING_4_ID:
            case DWELLING_5_ID:
            case DWELLING_6_ID:
            case DWELLING_0_UPG_ID:
            case DWELLING_1_UPG_ID:
            case DWELLING_2_UPG_ID:
            case DWELLING_3_UPG_ID:
            case DWELLING_4_UPG_ID:
            case DWELLING_5_UPG_ID:
            case DWELLING_6_UPG_ID:
                if (rclick) {
                    QuickViewRecruit(currTown, code - DWELLING_0_ID);
                    break;
                }
                g_buyCreatureWindow = new recruitUnit(
                    currTown, code - DWELLING_0_ID, 1);
                if (!g_buyCreatureWindow)
                    MemError();
                gpExec->DoDialog(g_buyCreatureWindow);
                delete g_buyCreatureWindow;
                RedrawTownScreen();
                break;
            case HORDE_ID:
            case HORDE_UPG_ID:
                if (rclick) {
                    QuickViewRecruit(
                        currTown,
                        hordeDwelling[currTown->townType]
                                          [code - HORDE_ID]);
                    break;
                }
                g_buyCreatureWindow = new recruitUnit(
                    currTown,
                    hordeDwelling[currTown->townType]
                                      [code - HORDE_ID],
                    1);
                if (!g_buyCreatureWindow)
                    MemError();
                gpExec->DoDialog(g_buyCreatureWindow);
                delete g_buyCreatureWindow;
                RedrawTownScreen();
                break;
            case HORDE_2_ID:
            case HORDE_2_UPG_ID:
                if (rclick) {
                    QuickViewRecruit(
                        currTown,
                        hordeDwelling2[currTown->townType]
                                           [code - HORDE_2_ID]);
                    break;
                }
                g_buyCreatureWindow = new recruitUnit(
                    currTown,
                    hordeDwelling2[currTown->townType]
                                       [code - HORDE_2_ID],
                    1);
                if (!g_buyCreatureWindow)
                    MemError();
                gpExec->DoDialog(g_buyCreatureWindow);
                delete g_buyCreatureWindow;
                RedrawTownScreen();
                break;
            case HALL_VILLAGE_ID:
            case HALL_TOWN_ID:
            case HALL_CITY_ID:
            case HALL_CAPITOL_ID:
                if (rclick)
                    goto building_popup;
                else {
                    handle_hall_click();
                }
                break;
            case MAGE_GUILD_ID:
            case MAGE_GUILD2_ID:
            case MAGE_GUILD3_ID:
            case MAGE_GUILD4_ID:
            case MAGE_GUILD5_ID:
                if (rclick)
                    goto building_popup;
                else {
                    handle_mage_guild_click();
                    currTown->GiveSpells(NULL);
                    RedrawTownScreen();
                }
                break;
            case CASTLE_FORT_ID:
            case CASTLE_CITADEL_ID:
            case CASTLE_CASTLE_ID:
                if (rclick)
                    goto building_popup;
                else {
                    TCastleWindow* castleWin = new TCastleWindow;
                    if (!castleWin)
                        MemError();
                    SetupWell(castleWin);
                    castleWin->CastleBank =
                        new TResourceDisplay(castleWin, true);
                    castleWin->CastleBank->Update(true, false);
                    castleWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                          heroWindow::MAX_WIDGET_ID);
                    glTimers[0] = GameTime::Get() + 100;
                    if (pNetMsgHandler)
                        pNetMsgHandler->SetResourceDisplay(
                            castleWin->CastleBank);
                    castleWin->DoModal(false);
                    if (pNetMsgHandler)
                        pNetMsgHandler->SetResourceDisplay(townBank);
                    castleOpen = 0;
                    delete castleWin->CastleBank;
                    delete castleWin;
                    RedrawTownScreen();
                }
                break;
            case TAVERN_ID:
                if (rclick)
                    goto building_popup;
                else {
                    DoTownTavern();
                    RedrawTownScreen();
                }
                break;
            case DOCK_ID:
                if (rclick)
                    goto building_popup;
                else {
                    int boatBuilt;
                    gpWindowManager->BroadcastMessage(
                        MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                        DIALOG_RETURN_CLOSE, 0x4008);
                    if (gpGame->GetBoatsBuilt() < MAX_BUILT_BOATS) {
                        DoShipyard(currTown->townType);
                        townBank->Update(true, true);
                        if (gpWindowManager->dialogReturn
                            == DIALOG_RETURN_OK) {
                            if (gpGame->CreateBoat(
                                    currTown->boatX,
                                    currTown->boatY,
                                    currTown->mapZ,
                                    gpGame->GetLocalPlayerGamePos(), false, 1)
                                != -1) {
                                BuildObj(DOCK_WITH_BOAT_ID);
                                gpGame->player[
                                    gpGame->GetLocalPlayerGamePos()]
                                    .resources[6] -= 1000;
                                gpGame->player[
                                    gpGame->GetLocalPlayerGamePos()]
                                    .resources[0] -= 10;
                                townBank->Update(true, true);
                            } else {
                                boatBuilt = 0;
                            }
                        }
                    } else {
                        NormalDialog((*GameText)[GENERAL_TEXT_BOAT_BUILD_BLOCKED], 1, 208, 40,
                                     -1, 0, -1, 0, -1, 0, -1, 0);
                    }
                    gpWindowManager->BroadcastMessage(
                        MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                        DIALOG_RETURN_CLOSE, 0x4008);
                }
                break;
            case DOCK_WITH_BOAT_ID:
                break;
            case MARKETPLACE_ID:
                if (rclick)
                    goto building_popup;
                else if (gpCurPlayer->IsLocalHuman()
                           && currTown->playerOwner == giCurPlayer) {
                    DoMarketplace();
                    townBank->Update(true, true);
                    ResetStrips();
                }
                break;
            case MARKETPLACE_SILO_ID:
                if (rclick)
                    goto building_popup;
                else {
                    sprintf(cTemp,
                            GetBuildingInfo(currTown, code, true, true));
                    NormalDialog(cTemp, 1, -1, -1, currTown->townType + 0x16,
                                 code, -1, 0, -1, 0, -1, 0);
                }
                break;
            case BLACKSMITH_ID:
                if (rclick)
                    goto building_popup;
                else {
                    DoBlacksmith(currTown->occupyingHero,
                                 currTown->townType);
                    townBank->Update(true, true);
                }
                break;
            case EXTRA_0_ID:
                if (rclick) {
                    showBuildingInfo(code, true);
                } else {
                    switch (currTown->townType) {
                    case eTownStronghold:
                        DoFreelancersGuild(currTown);
                        townBank->Update(true, true);
                        ResetStrips();
                        break;
                    case eTownConflux:
                        doUniversity();
                        townBank->Update(true, true);
                        break;
                    default:
                        showBuildingInfo(code, false);
                        break;
                    }
                }
                break;
            case EXTRA_1_ID:
                if (rclick)
                    goto building_popup;
                else {
                    switch (currTown->townType) {
                    case eTownCastle:
                        DoTownTavern();
                        RedrawTownScreen();
                        break;
                    case eTownInferno:
                        if (currTown->occupyingHero == -1)
                            NormalDialog((*GameText)[GENERAL_TEXT_TOWN_GATE_VISITING_HERO_ONLY], 1,
                                         -1, -1, -1, 0, -1, 0, -1, 0,
                                         -1, 0);
                        else
                            DoTownGate();
                        break;
                    case eTownStronghold:
                        DoBlacksmith(currTown->occupyingHero, 0);
                        townBank->Update(true, true);
                        break;
                    case eTownNecropolis:
                        DoSkeletonTransformer();
                        break;
                    case eTownDungeon:
                        DoPortalOfSummoning();
                        RedrawTownScreen();
                        break;
                    case eTownRampart:
                    case eTownTower:
                    case eTownFortress:
                        strcpy(cTemp,
                               GetBuildingInfo(currTown, code, true, true));
                        NormalDialog(cTemp, 1, -1, -1,
                                     currTown->townType + 0x16, code,
                                     -1, 0, -1, 0, -1, 0);
                        break;
                    }
                }
                break;
            case EXTRA_2_ID:
                switch (currTown->townType) {
                case eTownTower:
                case eTownInferno:
                case eTownDungeon:
                case eTownStronghold:
                    if (rclick)
                        goto building_popup;
                    else {
                        strcpy(cTemp,
                               GetBuildingInfo(currTown, code, true, true));
                        NormalDialog(cTemp, 1, -1, -1,
                                     currTown->townType + 0x16, code,
                                     -1, 0, -1, 0, -1, 0);
                    }
                    break;
                }
                break;
            case SPECIAL_BUILDING_ID:
                if (rclick)
                    goto building_popup;
                else {
                    switch (currTown->townType) {
                    case eTownTower:
                    case eTownDungeon:
                    case eTownConflux:
                        DoArtifactMerchants();
                        townBank->Update(true, true);
                        ResetStrips();
                        break;
                    default:
                        strcpy(cTemp,
                               GetBuildingInfo(currTown, code, true, true));
                        NormalDialog(cTemp, 1, -1, -1,
                                     currTown->townType + 0x16,
                                     code, -1, 0, -1, 0, -1, 0);
                        break;
                    }
                }
                break;
            case HOLY_GRAIL_ID:
                if (rclick) {
building_popup:
                    strcpy(cTemp, GetBuildingInfo(currTown, code, true, true));
                    NormalDialog(cTemp, 4, -1, -1, currTown->townType + 0x16,
                                 code, -1, 0, -1, 0, -1, 0);
                } else {
                    strcpy(cTemp, GetBuildingInfo(currTown, code, true, true));
                    NormalDialog(cTemp, 1, -1, -1, currTown->townType + 0x16,
                                 code, -1, 0, -1, 0, -1, 0);
                }
                break;
            case TTownScreenWindow::TOWN_0_ID:
            case TTownScreenWindow::TOWN_1_ID:
            case TTownScreenWindow::TOWN_2_ID:
                if (rclick) {
                    TQuickTownWindow infowin(
                        gpGame->GetTown(gpCurPlayer->towns[
                            townWindow->topTown
                            + msg.codeY - TTownScreenWindow::TOWN_0_ID]),
                        TQuickTownWindow::ViewAll);
                    infowin.x = 0x208;
                    infowin.y = 0x172;
                    infowin.QuickWindowWait();
                } else {
                    int index =
                        townWindow
                            ->topTown
                        + msg.codeY - TTownScreenWindow::TOWN_0_ID;
                    if (g_activeTownSlot != index) {
                        g_activeTownSlot = index;
                        currTown = gpGame->GetTown(
                            thisPlayer->towns[g_activeTownSlot]);
                        ChangeTown(true);
                    }
                }
                break;
            case TTownScreenWindow::BONUS_0_ID:
            case TTownScreenWindow::BONUS_1_ID:
            case TTownScreenWindow::BONUS_2_ID:
            case TTownScreenWindow::BONUS_3_ID:
            case TTownScreenWindow::BONUS_4_ID:
            case TTownScreenWindow::BONUS_5_ID:
            case TTownScreenWindow::BONUS_6_ID:
                if (rclick)
                    townWindow->bonus_right_click(
                        code - TTownScreenWindow::BONUS_0_ID);
                break;
            // Mac 0x1d1034/0x1d104c emits the two bonus arms back to back;
            // CodeWarrior keeps case arms in source order.
            case TTownScreenWindow::BONUS_0_TEXT_ID:
            case TTownScreenWindow::BONUS_1_TEXT_ID:
            case TTownScreenWindow::BONUS_2_TEXT_ID:
            case TTownScreenWindow::BONUS_3_TEXT_ID:
            case TTownScreenWindow::BONUS_4_TEXT_ID:
            case TTownScreenWindow::BONUS_5_TEXT_ID:
            case TTownScreenWindow::BONUS_6_TEXT_ID:
                if (rclick)
                    townWindow->bonus_right_click(
                        code - TTownScreenWindow::BONUS_0_TEXT_ID);
                break;
            case TResourceDisplay::WOOD_ICON_ID:
            case TResourceDisplay::MERCURY_ICON_ID:
            case TResourceDisplay::ORE_ICON_ID:
            case TResourceDisplay::SULFUR_ICON_ID:
            case TResourceDisplay::CRYSTAL_ICON_ID:
            case TResourceDisplay::GEMS_ICON_ID:
            case TResourceDisplay::GOLD_ICON_ID:
                strcpy(cTemp,
                       gAdventureWindowHelp[
                           g_resourceHelpIndices[
                               code
                               - TResourceDisplay::
                                     WOOD_ICON_ID]].RightClick);
                if (rclick)
                    NormalDialog(cTemp, 4, -1, -1, -1, 0, -1, 0, -1, 0,
                                 -1, 0);
                else
                    NormalDialog(cTemp, 1, -1, -1, -1, 0, -1, 0, -1, 0,
                                 -1, 0);
                break;
            case TResourceDisplay::WOOD_ID:
            case TResourceDisplay::MERCURY_ID:
            case TResourceDisplay::ORE_ID:
            case TResourceDisplay::SULFUR_ID:
            case TResourceDisplay::CRYSTAL_ID:
            case TResourceDisplay::GEMS_ID:
            case TResourceDisplay::GOLD_ID:
            case TResourceDisplay::DAY_ID:
                strcpy(cTemp,
                       gAdventureWindowHelp[
                           g_resourceHelpIndices[
                               code
                               - TResourceDisplay::WOOD_ID]].RightClick);
                if (rclick)
                    NormalDialog(cTemp, 4, -1, -1, -1, 0, -1, 0, -1, 0,
                                 -1, 0);
                else
                    NormalDialog(cTemp, 1, -1, -1, -1, 0, -1, 0, -1, 0,
                                 -1, 0);
                break;
            case TTownScreenWindow::TOWN_UP_ARROW_ID:
            case TTownScreenWindow::TOWN_DOWN_ARROW_ID:
                strcpy(cTemp,
                       gAdventureWindowHelp[code - 0x89].RightClick);
                if (rclick)
                    NormalDialog(cTemp, 4, -1, -1, -1, 0, -1, 0, -1, 0,
                                 -1, 0);
                else
                    NormalDialog(cTemp, 1, -1, -1, -1, 0, -1, 0, -1, 0,
                                 -1, 0);
                break;
            case TTownScreenWindow::HALL_ICON_ID:
                if (rclick) {
                    if (currTown->HasBuilding(HALL_VILLAGE_ID, false))
                        building = HALL_VILLAGE_ID;
                    else if (currTown->HasBuilding(HALL_TOWN_ID, false))
                        building = HALL_TOWN_ID;
                    else if (currTown->HasBuilding(HALL_CITY_ID, false))
                        building = HALL_CITY_ID;
                    else
                        building = HALL_CAPITOL_ID;
                    strcpy(cTemp,
                           GetBuildingInfo(currTown, building, true, true));
                    NormalDialog(cTemp, 4, -1, -1, currTown->townType + 0x16,
                                 building, -1, 0, -1, 0, -1, 0);
                }
                break;
            case TTownScreenWindow::CASTLE_ICON_ID:
                if (rclick) {
                    if (currTown->HasBuilding(CASTLE_FORT_ID, false)) {
                        strcpy(cTemp, GetBuildingInfo(currTown,
                                                     CASTLE_FORT_ID, true, true));
                        NormalDialog(cTemp, 4, -1, -1,
                                     currTown->townType + 0x16,
                                     CASTLE_FORT_ID, -1, 0, -1, 0, -1, 0);
                    } else if (currTown->HasBuilding(CASTLE_CITADEL_ID,
                                                       false)) {
                        strcpy(cTemp,
                               GetBuildingInfo(currTown,
                                               CASTLE_CITADEL_ID, true, true));
                        NormalDialog(cTemp, 4, -1, -1,
                                     currTown->townType + 0x16,
                                     CASTLE_CITADEL_ID, -1, 0, -1, 0,
                                     -1, 0);
                    } else if (currTown->HasBuilding(CASTLE_CASTLE_ID,
                                                       false)) {
                        strcpy(cTemp,
                               GetBuildingInfo(currTown,
                                               CASTLE_CASTLE_ID, true, true));
                        NormalDialog(cTemp, 4, -1, -1,
                                     currTown->townType + 0x16,
                                     CASTLE_CASTLE_ID, -1, 0, -1, 0,
                                     -1, 0);
                    }
                }
                break;
            case TTownScreenWindow::TOWN_GARRISON_0_SELECTOR_ID:
            case TTownScreenWindow::TOWN_GARRISON_1_SELECTOR_ID:
            case TTownScreenWindow::TOWN_GARRISON_2_SELECTOR_ID:
            case TTownScreenWindow::TOWN_GARRISON_3_SELECTOR_ID:
            case TTownScreenWindow::TOWN_GARRISON_4_SELECTOR_ID:
            case TTownScreenWindow::TOWN_GARRISON_5_SELECTOR_ID:
            case TTownScreenWindow::TOWN_GARRISON_6_SELECTOR_ID:
            case TTownScreenWindow::GARRISON_PORTRAIT_SELECTOR_ID:
            case TTownScreenWindow::PORTRAIT_ID:
            case TTownScreenWindow::VISITING_PORTRAIT_SELECTOR_ID:
            case TTownScreenWindow::HERO_ARMY_0_SELECTOR_ID:
            case TTownScreenWindow::HERO_ARMY_1_SELECTOR_ID:
            case TTownScreenWindow::HERO_ARMY_2_SELECTOR_ID:
            case TTownScreenWindow::HERO_ARMY_3_SELECTOR_ID:
            case TTownScreenWindow::HERO_ARMY_4_SELECTOR_ID:
            case TTownScreenWindow::HERO_ARMY_5_SELECTOR_ID:
            case TTownScreenWindow::HERO_ARMY_6_SELECTOR_ID:
                if (rclick) {
                    if (msg.codeY
                            == TTownScreenWindow::
                                   VISITING_PORTRAIT_SELECTOR_ID
                        && currTown->occupyingHero != -1) {
                        TQuickHeroWindow infowin(
                            gpGame->GetHero(currTown->occupyingHero),
                            TQuickHeroWindow::ViewAll);
                        infowin.x = 0x140;
                        infowin.y = 0x172;
                        infowin.QuickWindowWait();
                    } else if (msg.codeY
                                   == TTownScreenWindow::
                                          GARRISON_PORTRAIT_SELECTOR_ID
                               && currTown->garrisonHero != -1) {
                        TQuickHeroWindow infowin(
                            gpGame->GetHero(currTown->garrisonHero),
                            TQuickHeroWindow::ViewAll);
                        infowin.x = 0x140;
                        infowin.y = 0x172;
                        infowin.QuickWindowWait();
                    } else {
                        int found = 0;
                        if (msg.codeY >= TTownScreenWindow::
                                              TOWN_GARRISON_0_SELECTOR_ID
                            && msg.codeY <= TTownScreenWindow::
                                                 TOWN_GARRISON_6_SELECTOR_ID) {
                            currStrip = garrisonStrip;
                            currIndex =
                                msg.codeY
                                - TTownScreenWindow::
                                      TOWN_GARRISON_0_SELECTOR_ID;
                            found = 1;
                        }
                        if (msg.codeY >= TTownScreenWindow::
                                              HERO_ARMY_0_SELECTOR_ID
                            && msg.codeY <= TTownScreenWindow::
                                                 HERO_ARMY_6_SELECTOR_ID) {
                            currStrip = heroStrip;
                            currIndex =
                                msg.codeY
                                - TTownScreenWindow::HERO_ARMY_0_SELECTOR_ID;
                            found = 1;
                        }
                        if (found && currStrip->m_group
                            && currStrip->m_group->armies[currIndex]
                                   != eCreatureNone) {
                            gpGame->ViewArmy(*currStrip->m_group,
                                             currIndex,
                                             currStrip->m_thisHero,
                                             currTown, 0x77, 0x14, false, true);
                        }
                    }
                } else {
                    DoCommand(command, false, NULL);
                    SetCommandAndText(msg);
                }
                break;
            }
            break;
        case widget::WIDGET_DESELECT:
            // DC line 6454 and Mac 0x1d1840 put the divide arm before the
            // town arrows, and Mac 0x1d1854 the up arrow before the down.
            switch (msg.codeY) {
            case DIALOG_RETURN_CLOSE:
                if (rclick)
                    break;
                exitFlag++;
                break;
            case TTownScreenWindow::DIVIDE_ID: {
                // DC line 6454 and Mac 0x1d1820 set the split mode before
                // redrawing both strips (retail 0x5d481a).
                divideStatus = 1;
                TCreatureType creatureType =
                    srcStrip->m_group->armies[srcIndex];
                garrisonStrip->Draw(creatureType);
                heroStrip->Draw(creatureType);
                break;
            }
            case TTownScreenWindow::TOWN_UP_ARROW_ID:
                townWindow->DoTownKnob(true);
                RedrawTownScreen();
                break;
            case TTownScreenWindow::TOWN_DOWN_ARROW_ID:
                townWindow->DoTownKnob(false);
                RedrawTownScreen();
                break;
            }
            break;
        case widget::WIDGET_END_DIALOG:
            exitFlag++;
            break;
        }
        break;
    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY >= 0 && msg.codeY <= DWELLING_6_UPG_ID)
            code = townWindow
                       ->zBuffer[msg.mouseY * 800 + msg.mouseX] - 1;
        else
            code = msg.codeY;
        if (code == lastHover && msg.qualifier == lastQualifier)
            return 1;
        lastHover = code;
        lastQualifier = msg.qualifier;
        SetCommandAndText(msg);
        return 1;
    case MESSAGE_KEY_UP:
        // Mac 0x1d1950..0x1d1a68 emits keypad 8, keypad 2, then space.
        switch (msg.codeX) {
        case KEYCODE_KP_8:
            if (g_activeTownSlot > 0) {
                townWindow->DoTownKnob(true);
                g_activeTownSlot--;
                currTown = gpGame->GetTown(
                    thisPlayer->towns[g_activeTownSlot]);
                ChangeTown(true);
            }
            break;
        case KEYCODE_KP_2:
            if (g_activeTownSlot
                < gpGame->GetLocalPlayer()->numTowns - 1) {
                townWindow->DoTownKnob(false);
                g_activeTownSlot++;
                currTown = gpGame->GetTown(
                    thisPlayer->towns[g_activeTownSlot]);
                ChangeTown(true);
            }
            break;
        case KEYCODE_SPACE:
            if (currTown->occupyingHero != -1
                && currTown->garrisonHero != -1)
                DoCommand(9, false, NULL);
            break;
        }
        break;
    }
    if (exitFlag == 1) {
        msg.id = MESSAGE_EXECUTIVE;
        msg.codeX = 1;
        return 2;
    }
    return 1;
}

// The town page's command dispatch over commands 0..9 (6 unused). Every
// arm ends in townManager::ResetStrips; the selection arm broadcasts and
// stops.

// `lastHover` is cleared after the switch on every path that reaches it,
// including the arms that refuse on IsLocalHuman; the three arms that
// find no strip at all `return` outright and skip even that.

// MoveHeroToGarrison remains an ordinary townManager member, inlined here.
VA(0x005d4c10, 0x53C)
DC_ADDRESS(0x176634, 0x552)
MAC_ADDRESS(0x1d1aa4, 0x5d8)
DC_LOC(6598, 178)
void townManager::DoCommand(int inCommand, bool isGarrison,
                            type_garrison_base_window* garrisonWindow)
{
    int i;

    switch (inCommand) {
    case TOWN_COMMAND_SELECT_SLOT:
        if (!currStrip)
            return;
        srcStrip = currStrip;
        srcIndex = currIndex;
        garrisonStrip->m_current = -2;
        heroStrip->m_current = -2;
        srcStrip->m_current = srcIndex;
        garrisonStrip->Draw(eCreatureNone);
        heroStrip->Draw(eCreatureNone);
        if (srcStrip->m_owner == giCurPlayer && currIndex > -1)
            gpWindowManager->BroadcastMessage(
                MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                TTownScreenWindow::DIVIDE_ID,
                widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
        else
            gpWindowManager->BroadcastMessage(
                MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                TTownScreenWindow::DIVIDE_ID,
                widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
        break;

    case TOWN_COMMAND_VIEW_ARMY:
        if (!destStrip)
            return;
        if (isGarrison) {
            gpGame->ViewArmy(*destStrip->m_group, destIndex,
                             destStrip->m_thisHero, NULL, 0x77, 0x14,
                             !castleOpen
                                 && (destStrip != heroStrip
                                     || destStrip->m_group->GetNumArmies() > 1),
                             false);
        } else {
            gpGame->ViewArmy(*destStrip->m_group, destIndex,
                             destStrip->m_thisHero, currTown, 0x77, 0x14,
                             !castleOpen
                                 && (!destStrip->m_thisHero
                                     || destStrip->m_group->GetNumArmies() > 1),
                             false);
            townBank->Update(true, true);
        }
        ResetStrips();
        break;

    case TOWN_COMMAND_MERGE_ARMY:
        if (!srcStrip || !destStrip)
            return;
        // Dead in retail (redundant; SoD 3.1 /Od 0x6ef51d, unconfirmed in
        // Complete): the same strip test a second time.
        if (!srcStrip || !destStrip)
            return;
        if (!gpCurPlayer->IsLocalHuman())
            break;
        if (destStrip != srcStrip
            && destStrip->m_group->armies[destIndex]
                   != srcStrip->m_group->armies[srcIndex]) {
            for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
                if (destStrip->m_group->armies[i]
                    == srcStrip->m_group->armies[srcIndex])
                    break;
            }
            if (i < armyGroup::ARMY_GROUP_SLOT_COUNT)
                destIndex = i;
        }
        destStrip->m_group->numTroops[destIndex]
            += srcStrip->m_group->numTroops[srcIndex];
        srcStrip->m_group->armies[srcIndex] = eCreatureNone;
        srcStrip->m_group->numTroops[srcIndex] = 0;
        ResetStrips();
        break;

    case TOWN_COMMAND_SWAP_ARMY:
        if (!gpCurPlayer->IsLocalHuman())
            break;
        srcStrip->m_group->Swap(srcIndex, destStrip->m_group, destIndex);
        ResetStrips();
        break;

    case TOWN_COMMAND_VIEW_HERO:
        if (isGarrison) {
            HeroView(destStrip->m_thisHero->id, 1, 0, false);
            gpAdvManager->RedrawAdvScreen(false, false);
            garrisonWindow->DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                                       heroWindow::MAX_WIDGET_ID);
            gpWindowManager->UpdateScreen();
        } else if (!srcStrip->m_pos) {
            HeroView(currTown->garrisonHero, 1, 0, false);
        } else {
            HeroView(currTown->occupyingHero, 1, 0, false);
        }
        ResetStrips();
        break;

    case TOWN_COMMAND_SPLIT_ARMY:
        if (!gpCurPlayer->IsLocalHuman())
            break;
        divideStatus = 0;
        srcStrip->m_group->SplitArmy(
            srcIndex, destStrip->m_group, destIndex,
            srcStrip != garrisonStrip
                || (currTown && currTown->garrisonHero != -1),
            destStrip != garrisonStrip
                || (currTown && currTown->garrisonHero != -1));
        ResetStrips();
        break;

    case TOWN_COMMAND_MOVE_HERO_TO_GARRISON:
        if (!gpCurPlayer->IsLocalHuman())
            break;
        MoveHeroToGarrison();
        ResetStrips();
        break;

    case TOWN_COMMAND_MOVE_HERO_FROM_GARRISON:
        if (!gpCurPlayer->IsLocalHuman())
            break;
        MoveHeroFromGarrison();
        ResetStrips();
        break;

    case TOWN_COMMAND_SWAP_HEROES:
        if (!gpCurPlayer->IsLocalHuman())
            break;
        SwapHeroes();
        ResetStrips();
        break;
    }
    lastHover = -1;
}

// Mac 0x1d20a8 calls town::SwapHeroes (0x1b3910).
DC_ADDRESS(0x176b88, 0x66)
MAC_ADDRESS(0x1d207c, 0x74)
DC_LOC(6778, 12)
void townManager::SwapHeroes()
{
    if (!gpCurPlayer->IsLocalHuman())
        return;

    currTown->SwapHeroes();
    delete heroStrip;
    heroStrip = NULL;
    delete garrisonStrip;
    garrisonStrip = NULL;
    NewStrips();
}

// Moving the town's visiting hero into the garrison. Only the local
// human runs it at all - a remote or computer player reaches the same
// state through the network path - and the move can be refused, which
// is the one message this page puts up. Once the hero has actually
// moved, both troop strips are invalid, so they are dropped and NewStrips
// rebuilds them around the new arrangement.
VA(0x005d5150, 0xC2)
DC_ADDRESS(0x176bf0, 0x108)
MAC_ADDRESS(0x1d20f0, 0x108)
OD_ADDRESS(0x6efbc0, 0x112)
DC_LOC(6792, 19)
void townManager::MoveHeroToGarrison()
{
    playerData* player = &gpGame->player[currTown->playerOwner];

    if (!gpCurPlayer->IsLocalHuman())
        return;

    if (!player->add_garrison_hero(currTown)) {
        // General text 276 - the refusal this page prints when the
        // garrison will not take the hero.
        NormalDialog((*GameText)[GENERAL_TEXT_GARRISON_NO_ROOM],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    delete heroStrip;
    heroStrip = NULL;
    delete garrisonStrip;
    garrisonStrip = NULL;
    NewStrips();
}

// MoveHeroToGarrison's mirror image, and the row DoCommand's
// TOWN_COMMAND_MOVE_HERO_FROM_GARRISON arm reaches: the garrison hero comes
// OUT onto the town square. It refuses twice - the acting player is already
// at the eight-hero cap, or the hero has no troops to leave with (get_army()
// is the garrison hero's own army, which took in the town's) - and only
// then calls town::remove_garrison_hero and rebuilds the two
// strips.
VA(0x005d5220, 0x1E7)
DC_ADDRESS(0x176cf8, 0x1b8)
MAC_ADDRESS(0x1d21f8, 0x1d4)
OD_ADDRESS(0x6efd20, 0x1e2)
DC_LOC(6813, 28)
void townManager::MoveHeroFromGarrison()
{
    playerData* player = &gpGame->player[currTown->playerOwner];

    if (!gpCurPlayer->IsLocalHuman())
        return;

    if (player->numHeroes >= playerData::HERO_SLOT_COUNT) {
        std::string msg;
        msg = format_string((*GameText)[GENERAL_TEXT_TOWN_HERO_LIMIT_FORMAT], player->numHeroes);
        NormalDialog(msg.c_str(),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    if (currTown->get_army().GetNumArmies() == 0) {
        NormalDialog((*GameText)[GENERAL_TEXT_TOWN_HERO_NEEDS_ARMY],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    currTown->remove_garrison_hero();
    delete heroStrip;
    heroStrip = NULL;
    delete garrisonStrip;
    garrisonStrip = NULL;
    NewStrips();
}

// The town page repaint. It clears the window's own 800x600 16-bit
// buffer, paints the panorama, then walks every town object drawing it
// with hotspots and polling sound between each - which is what the
// per-object PollSound is for, the panorama being slow enough to
// starve the mixer. Then the status line, the two troop strips (with
// the currently selected creature divided out of whichever strip holds
// it), the town's info row, and one full-screen flush.
VA(0x005d5410, 0x11C)
DC_ADDRESS(0x176eb0, 0x72)
MAC_ADDRESS(0x1d23cc, 0x14c)  // MAC_ABSTRACTION_FROM(tokens1:09500412f306,25.3012): restore the full-screen updateScreen facade expanded at Mac 0x1d24e4..0x1d24fc; the canonical call changes the PPC frame.
OD_ADDRESS(0x6eff80, 0x107)
DC_LOC(6843, 21)
void townManager::RedrawTownScreen()
{
    DrawTown(0, 1, true);

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 0x97;
    msg.extra = reinterpret_cast<int>(townText);
    townWindow->BroadcastMessage(msg);

    // The armyGroup integer roster crosses to DrawIcons' CodeView
    // TCreatureType domain through the same four-byte representation.
    TCreatureType creature = eCreatureNone;
    if (divideStatus)
    {
        creature = srcStrip->m_group->armies[srcIndex];
    }
    townBank->Update(true, false);
    garrisonStrip->DrawIcons(false, creature);
    heroStrip->DrawIcons(false, creature);
    UpdateTownInfo();
    townWindow->DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                           heroWindow::MAX_WIDGET_ID);
    gpWindowManager->UpdateScreen();
}

// Clear both hovered troop selections; -2 means no slot is selected.
VA(0x005d5530, 0x86)
DC_ADDRESS(0x176f24, 0x120)
MAC_ADDRESS(0x1d2518, 0xac)
OD_ADDRESS(0x6f00d0, 0xc8)
DC_LOC(6866, 37)
void townManager::ResetStrips()
{
    if (srcStrip)
        srcStrip->m_current = -2;
    if (destStrip)
        destStrip->m_current = -2;
    divideStatus = 0;
    heroStrip->Draw(eCreatureNone);
    garrisonStrip->Draw(eCreatureNone);
    destStrip = NULL;
    srcStrip = NULL;
    destIndex = -2;
    srcIndex = -2;
    gpWindowManager->BroadcastMessage(
        MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, TTownScreenWindow::DIVIDE_ID,
        widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
}

// townManager::DrawTown (`(int update, int incFrame,
// bool drawHotspots)`): the panorama repaint. The DC body clears the
// zBuffer only when hotspots are drawn, paints the border, then walks
// the objects; `update` is unused there and flushes the panorama band
// here - the PC build also polls the mixer between objects.
// RedrawTownScreen dc 0x176eb0 calls DrawTown(0, 1, 1); Main's pacing tick
// is (1, 1, 0).
DC_ADDRESS(0x177044, 0x76)
MAC_ADDRESS(0x1d25c4, 0xb8)
DC_LOC(6931, 19)
void townManager::DrawTown(int update, int incFrame, bool drawHotspots)
{
    if (drawHotspots)
        ZeroMemory(townWindow->zBuffer,
                   WINDOW_SCREEN_WIDTH * WINDOW_SCREEN_HEIGHT
                       * sizeof(townWindow->zBuffer[0]));
    gpMouseManager->Disable();
    panorama->Draw2();
    PollSound();
    for (int i = 0; i < numObjects; i++) {
        objects[i]->Draw(incFrame, drawHotspots);
        PollSound();
    }
    gpMouseManager->Enable();
    if (update)
        gpWindowManager->UpdateScreen(0, 0, 800, 374);
}

VA(0x005d55c0, 0x578)
DC_ADDRESS(0x178ab8, 0x56c)
MAC_ADDRESS(0x1d267c, 0xaf8)
OD_ADDRESS(0x6f02c0, 0x6b7)
DC_LOC(7210, 50)
TBuyBuildWindow::TBuyBuildWindow(int x2, int y2, int Id)
    : CAdvPopup(x2, y2, 0x18b, 0x208,
                SAVEBACK | DROP_SHADOW)
{
    m_buildingId = Id;
    Widgets.reserve(18);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 1,
                                       "TPuBuild.pcx", 0x800));
    Widgets.push_back(new iconWidget(
        124, 49, 150, 70, 2,
        townBuildingSpriteNames[gpTownManager->currTown->townType], m_buildingId,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    sprintf(gText, (*GameText)[GENERAL_TEXT_BUILD_FORMAT],
            GetBuildingName(gpTownManager->currTown->townType, m_buildingId));
    Widgets.push_back(new textWidget(0, 20, width, 30, gText,
                                     "bigfont.fnt", font::HEADING, 3,
                                     font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new textWidget(
        32, 134, 332, 70,
        GetBuildingInfo(gpTownManager->currTown, m_buildingId, false, false),
        "medfont.fnt", font::PRIMARY, 4,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_prerequisiteText = new textWidget(
        32, 215, 332, 70, "", "smalfont.fnt", font::PRIMARY, 5,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(m_prerequisiteText);

    Widgets.push_back(new bitmapBorder(7, 494, 381, 19, 6,
                                       "StatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(7, 494, 381, 19, NULL, "smalfont.fnt",
                                     font::PRIMARY, 7,
                                     font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(44, 445, 66, 32, 8,
                                       "Box64x30.pcx", 0x800));
    Widgets.push_back(new button(45, 446, 64, 30, DIALOG_RETURN_OK,
                                 "iBUY30.def", 0, 1, true, 28, 2));
    Widgets.push_back(new bitmapBorder(289, 445, 66, 32, 9,
                                       "Box64x30.pcx", 0x800));
    Widgets.push_back(new button(290, 446, 64, 30, DIALOG_RETURN_CANCEL,
                                 "iCancel.def", 0, 1, true, 1, 2));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    if (gbRemoteOn && !gpCurPlayer->IsLocalHuman()
        || gpTownManager->currTown->playerOwner != giCurPlayer)
        GetWidget(DIALOG_RETURN_OK)->enable(false);

    set_prerequisite_text(gpTownManager->currTown, type_building_id(m_buildingId));
}

VA_COMPGEN(0x005d5b40, 0x21, SCALAR_DELETING_DTOR, TBuyBuildWindow)

VA(0x005d5b70, 0x6B)
DC_ADDRESS(0x179024, 0x6a)
MAC_ADDRESS(0x1d3174, 0xb0)
OD_ADDRESS(0x6f0b80, 0xa8)
DC_LOC(7262, 7)
TBuyBuildWindow::~TBuyBuildWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// The buy-build window's prerequisite-text formatter. It starts from the
// town's hierarchy mask for this building, drops the special free-Grail
// slot in the network-owner case, removes the buildings already active,
// and prunes every requirement transitively included by another set bit
// (skipping the two roots 18/24). What remains is the set of missing
// prerequisites: their names are assembled into gText, comma-separated and
// word-wrapped to the rollover widget's pixel width by rewriting a
// separator byte into '\n' whenever get_string_width overflows. Building 13
// (a second capitol) and 6 (a dock with no water) short-circuit to their
// own refusal lines; a building the town can never build gets the generic
// refusal; otherwise the assembled list (or GetText(220) when nothing is
// missing) becomes the rollover text.
// DC calls a text lookup for both lines; Complete keeps getText. Its
// is_legal_building check is older game logic: Complete retains a call to
// can_ever_build, which also checks dock,
// capitol and hierarchy conditions.

// The line start is reset after the heading, as in Mac.
VA(0x005d5be0, 0x34C)
DC_ADDRESS(0x179090, 0x324)
MAC_ADDRESS(0x1d3224, 0x380)  // order-map(~TBuyBuildWindow 0x5d5b70 .. BuyBuild 0x5d5f30) + anchor-callee(get_string_width/GetBuildingName) + arity(ret 8, 2 args)
DC_LOC(7272, 77)
void TBuyBuildWindow::set_prerequisite_text(const town* current_town, type_building_id building)
{
    int iPreReqCount = 0;
    __int64 mask = gHierarchyMask[current_town->townType][building];

    if (gpGame->is_tutorial && building == DWELLING_2_ID && current_town->townType == eTownCastle)
        mask &= ~bitNumber[BLACKSMITH_ID];

    // DC line 7281 retains this header helper.
    mask &= ~current_town->get_building_mask();

    int i;
    for (i = 0; i < MAX_BUILDING_TYPE; ++i) {
        if ((mask & bitNumber[i]) != 0 && i != HORDE_ID && i != HORDE_2_ID)
            mask &= ~town::included_buildings[current_town->townType][i];
    }

    char* lineStart = gText;
    char* namePos = gText;
    font* this_font = m_prerequisiteText->Font;
    for (i = 0; i < MAX_BUILDING_TYPE; ++i) {
        if ((mask & bitNumber[i]) != 0) {
            if (iPreReqCount == 0) {
                strcpy(gText, (*GameText)[GENERAL_TEXT_REQUIRES]);
                strcat(gText, DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"));
                lineStart = gText;
            } else {
                strcat(gText, DATA_COMPGEN(0x00660db4, commaText, ","));
                if (this_font->get_string_width(lineStart) > m_prerequisiteText->width) {
                    namePos[-1] = '\n';
                    lineStart = namePos;
                }
                strcat(gText, DATA_COMPGEN(0x0068c3d0, doubleSpaceText, "  "));
            }
            ++iPreReqCount;
            namePos = lineStart + strlen(lineStart);
            strcat(gText, GetBuildingName(current_town->townType, i));
            if (this_font->get_string_width(lineStart) > m_prerequisiteText->width) {
                namePos[-1] = '\n';
                lineStart = namePos;
            }
        }
    }

    if (building == HALL_CAPITOL_ID) {
        if (gpGame->player[current_town->playerOwner].HasCapitol()) {
            m_prerequisiteText->SetText(cHallInfo[0]);
            return;
        }
    }
    if (building == DOCK_ID) {
        if (!gpTownManager->currTown->CanBuildDock()) {
            m_prerequisiteText->SetText(cHallInfo[1]);
            return;
        }
    }

    if (!gpTownManager->currTown->can_ever_build(building)) {
        m_prerequisiteText->SetText(cHallInfo[2]);
        return;
    }

    if (iPreReqCount != 0)
        m_prerequisiteText->SetText(gText);
    else
        m_prerequisiteText->SetText((*GameText)[GENERAL_TEXT_BUILDING_PREREQUISITES_MET]);
}

// E:\gamedcs\townmgr.cpp:7354
// The buy-a-building transaction: put up TBuyBuildWindow, price the
// building, run the dialog and debit the player. The cost is two parallel
// arrays the town fills - one resource id and one amount per row - and
// the dialog shows an amount/icon pair per row, laid out from two stack
// tables giving the pixel x and y of the i-th of n rows. One to four rows
// sit on a single line (y 340); five, six and seven wrap onto two (303
// and 377), which is what makes the tables int[7][7].
//
// DC locals iThisWidth, resourceIcon and resources name the icon width,
// cached sprite and resource-type array. Its line 7429 calls the canonical
// ResourceManager::Dispose wrapper after adding the last icon.
// Derived widget locals reproduce retail's widget* conversion temporaries
// for vector insertion, its extra frame slot and nested construction call.
// Residual at 99.9819%: after the icon loop retail re-enters three live
// ranges in the order sprite (eax), window (esi), numResources (ebx); the
// zero-trip branch at 0x5d6279 skips all three. This compile emits window
// first. Combining GetSprite/GetWidth in one full expression (DC row 7403)
// is byte-flat; preserve the ordinary helper calls. Also byte-flat: the
// sprite and width declared at the top, a for-init counter, numResources and
// window declared at the top, pre-increment, const locals, Dispose through
// the resource* overload or nested in the CSprite* one, and the sprite and
// width assigned in the for-init after the counter (before it: 99.66%).
// `message msg` at the top lowers it to 97.73%.

// Located by arity: `ret 0xc` plus the ecx spill is thiscall with three
// arguments, matching the Dreamcast roster's four-parameter declarator,
// where the carve rows around it are `ret 8`/`ret 4`/`ret 4`.
// Corroborated by the TBuyBuildWindow(0xca, 0x28, buildingId)
// construction, town::get_build_cost's out-pair, the DoQuickView arm on
// the third argument and the tail debiting gpCurrentPlayer->resources.
// The Dreamcast call census (dc-xref-graph 0x1793b4) agrees term for
// term: MemError x3, BroadcastMessage x7, push_back/AddWidget x2 each,
// one textWidget, one iconWidget, one get_build_cost, one DoQuickView.

// The width getter and the shared ResourceManager::Dispose expand to a
// member read and a slot-1 virtual call. The icon width is read once
// before the loop, as shown by the single
// `mov ecx,[eax+0x30]` before the counted loop proves - and the row count
// is an `int`, not the `short` get_build_cost returns: retail sign-
// extends once (`movsx ebx,ax`) and stores four bytes, which is what
// took this body from 55.35 to 68.08.

// THE VENDORED <vector> IS RETAIL'S <vector>, and this is the negative
// control that forecloses the obvious hypothesis (measured 2026-08-20).
// The three synth labels retail's call multiset names here look like the
// FREE <memory> templates rather than vector members - 0x574ce0 is a
// 3-argument copy loop with the placement-new null test hoisted out
// (`uninitialized_copy`), 0x48d940 the fill twin
// (`uninitialized_fill_n`), 0x423110 a `(_Last - _First) >> 2` - and all
// three enter through `push ebp / mov ecx,[ebp+8]`, i.e. every argument
// on the stack, which is not what a __thiscall member looks like. They
// ARE the members: `vector<widget*>::_Ucopy` never touches `this`,
// because the Dinkumware allocator is an empty member at offset 0, so
// the incoming ecx is simply dead. TTownScreenWindow settles it by
// COUNT - _Ucopy 36 against 0x574ce0 36, _Ufill 18 against 0x8d940 18,
// size 37 against 0x423110 37, exact on all three.
// The experiment that proves it: rewriting the toolchain <vector>'s
// _Ucopy/_Ufill as one-line forwards to uninitialized_copy /
// uninitialized_fill_n - the shape those labels suggest - moves BuyBuild
// 68.08 -> 71.60 and breaks SEVEN townmgr rows that are currently exact
// (TThievesGuildWindow, TMageGuildWindow, TGarrisonWindow,
// TBlacksmithWindow, TShipWindow, TBuyBuildWindow, TTavernWindow), takes
// THallWindow 85.99 -> 83.46, TTownScreenWindow 95.59 -> 84.48 and the
// whole tree 94.55 -> 93.43. The pinned header is right; the BuyBuild
// gain under it is only the /Ob2 accounting moving, and confirms the
// direction below rather than the header.

// Former residual (95.12%, exact now): the multiset matched but the per-site DEPTH
// alternates - at one insert site retail expands _Ucopy's loop and CALLS
// _Construct per element (the cmp/je loop around 0x404dc0) where we call
// _Ucopy whole; at another the roles reverse. That is the /Ob2
// POSITIONAL class THallWindow documents below - a site boundary no
// pragma can move - plus the register rotation (retail edi=0 / ebx=rows
// / esi=window against our ebx=0 / esi=rows / edi=window) downstream of
// the same decisions. A third dose is NOT titrated; findpath measured
// both its extra doses losing, so stop unless the boundary moves.
// 2026-12-06 byte-flat: a separate debit counter, a for-scoped first
// counter, long counters and a long row count. A short row count, an
// unsigned counter, a short width and the width read per icon are lower.
VA(0x005d5f30, 0x8DA)
DC_ADDRESS(0x1793b4, 0x54a)
MAC_ADDRESS(0x1d35a4, 0x53c)  // arity(ret 0xc, 3 args) + anchor-callee TBuyBuildWindow ctor
OD_ADDRESS(0x6f10a0, 0x94a)
DC_LOC(7354, 132)
int townManager::BuyBuild(int buildingId, int infoOnly, int bQuickView)
{
    int resourceX[NUM_RESOURCES][NUM_RESOURCES] = {
        { 164,   0,   0,   0,   0,   0,   0 },
        { 124, 204,   0,   0,   0,   0,   0 },
        {  84, 164, 244,   0,   0,   0,   0 },
        {  44, 124, 204, 284,   0,   0,   0 },
        {  84, 164, 244, 124, 204,   0,   0 },
        {  84, 164, 244,  84, 164, 244,   0 },
        { 44, 124, 204, 284,  84, 164, 244 }
    };
    int resourceY[NUM_RESOURCES][NUM_RESOURCES] = {
        { 340,   0,   0,   0,   0,   0,   0 },
        { 340, 340,   0,   0,   0,   0,   0 },
        { 340, 340, 340,   0,   0,   0,   0 },
        { 340, 340, 340, 340,   0,   0,   0 },
        { 303, 303, 303, 377, 377,   0,   0 },
        { 303, 303, 303, 377, 377, 377,   0 },
        { 303, 303, 303, 303, 377, 377, 377 }
    };
    EGameResource resources[NUM_RESOURCES];
    int amounts[NUM_RESOURCES];
    // Dead in retail (never read; SoD 3.1 /Od 0x6f10a0, unconfirmed in
    // Complete): iOffset and iTotalWidth.
    // The /Od SoD 3.1 body (0x6f10a0) zeroes two locals nothing reads: one
    // ahead of i, one after the cost query and again before the icon is
    // loaded. Their names are inferred; i and numResources start at 0 too.
    int iOffset = 0;
    int i = 0;
    int numResources = 0;

    numResources = currTown->get_build_cost(
        (type_building_id)buildingId, resources, amounts);
    int iTotalWidth = 0;
    int iThisWidth;

    TBuyBuildWindow* window = new TBuyBuildWindow(202, 40, buildingId);
    if (window == NULL)
        MemError();

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 1;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    window->BroadcastMessage(msg);

    iTotalWidth = 0;
    CSprite* resourceIcon = ResourceManager::GetSprite("Resource.def");
    iThisWidth = resourceIcon->GetWidth();
    for (i = 0; i < numResources; i++) {
        sprintf(gText, "%d", amounts[i]);
        textWidget* amountText = new textWidget(
            resourceX[numResources - 1][i],
            resourceY[numResources - 1][i] + 40, 68, 20, gText,
            "smalfont.fnt", font::PRIMARY, -1, 1, 0, 8);
        if (amountText == NULL)
            MemError();
        window->Widgets.push_back(amountText);
        window->AddWidget(amountText, -1);

        iconWidget* icon = new iconWidget(
            resourceX[numResources - 1][i] + 18,
            resourceY[numResources - 1][i], iThisWidth, 32, -1,
            "Resource.def", resources[i], 0, false, 0, 0x10);
        if (icon == NULL)
            MemError();
        window->Widgets.push_back(icon);
        window->AddWidget(icon, -1);
    }
    ResourceManager::Dispose(resourceIcon);

    objToBuild = -1;
    if (bQuickView) {
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        msg.codeY = DIALOG_RETURN_OK;
        window->BroadcastMessage(msg);
        msg.codeY = 8;
        window->BroadcastMessage(msg);
        msg.codeY = DIALOG_RETURN_CANCEL;
        window->BroadcastMessage(msg);
        msg.codeY = 9;
        window->BroadcastMessage(msg);
        msg.codeY = 0;
        window->BroadcastMessage(msg);
        gpWindowManager->DoQuickView(window);
    } else {
        if (infoOnly) {
            msg.codeX = widget::WIDGET_SET_STATUS;
            msg.codeY = DIALOG_RETURN_OK;
            msg.extra = widget::WIDGET_DIMMED_NODRAW;
            window->BroadcastMessage(msg);
        }
        window->DoModal(false);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_OK) {
            objToBuild = buildingId;
            for (i = 0; i < numResources; i++)
                gpCurPlayer->resources[resources[i]] -= amounts[i];
        }
    }

    delete window;
    if (bQuickView)
        return 0;
    return gpWindowManager->dialogReturn == DIALOG_RETURN_OK;
}

DC_ADDRESS(0x179900, 0xb6)
MAC_ADDRESS(0x1d3ae0, 0x120)
DC_LOC(7489, 18)
void TBuyBuildWindow::SetRolloverText(int codeY)
{
    switch (codeY) {
    case DIALOG_RETURN_OK:
        sprintf(gText, (*GameText)[GENERAL_TEXT_BUILD_FORMAT],
                GetBuildingName(gpTownManager->currTown->townType,
                                m_buildingId));
        break;
    case DIALOG_RETURN_CANCEL:
        sprintf(gText, (*GameText)[GENERAL_TEXT_DO_NOT_BUILD_FORMAT],
                GetBuildingName(gpTownManager->currTown->townType,
                                m_buildingId));
        break;
    default:
        strcpy(gText, "");
        break;
    }

    // The recovered broadcast ABI carries the text address in its 32-bit
    // integer payload (DC 0x179900:7504; retail 0x5d6810). There is no
    // temporary message in this helper.
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 7,
                     reinterpret_cast<int>(gText));
    DrawWindow(true, 6, 7);
}

DC_ADDRESS(0x1799b8, 0x4)
MAC_ADDRESS(0x1d3c00, 0x4)
DC_LOC(7509, 2)  // DC stub
void TBuyBuildWindow::SetRightClickText(int)
{
}

// The buy-a-building panel's handler. It forwards to CAdvPopup's handler
// first, then does one job of its own - the hover rollover line, refreshed
// only when the widget under the cursor actually changes.

// Both rollover helpers are ordinary members, inlined at the hover-change
// calls.

VA(0x005d6810, 0xFB)
DC_ADDRESS(0x1799bc, 0xa8)
MAC_ADDRESS(0x1d3c04, 0xcc)  // anchor-vtable 0x643944 slot 9 + arity
OD_ADDRESS(0x6f1d80, 0xac)
DC_LOC(7513, 23)
int TBuyBuildWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        if (msg.codeX == widget::WIDGET_RIGHT_SELECT)
            SetRightClickText(msg.codeY);
        break;
    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY == gpWindowManager->lastHover)
            return 1;
        gpWindowManager->lastHover = msg.codeY;
        SetRolloverText(msg.codeY);
        break;
    }
    return 1;
}

// The town screen's selection animation: one object's OUTLINE bitmap
// has its palette entry 96 driven through the system palette's
// 128..134 band, the whole page repainted between steps and each step
// paced to 100 ticks, then the entry is put back and the page painted
// once more. `objectIndex` picks the object, the rectangle is the
// region to flush.
VA(0x005d6910, 0x16E)
DC_ADDRESS(0x179a64, 0xc4)
MAC_ADDRESS(0x1d3cd0, 0x10c)
OD_ADDRESS(0x6f1e60, 0x116)
DC_LOC(7539, 23)
void townManager::CycleOutline(const int objectIndex, const int x, const int y,
                               const int w, const int h)
{
    g_outlinedTownObjectId = objects[objectIndex]->objId;
    TPalette16& pal = objects[objectIndex]->objOutline->GetPalette();
    // Dead in retail (never read; SoD 3.1 /Od 0x6f1e60, unconfirmed in
    // Complete): the band's two ends, the outline's palette entry and the
    // step's delay stored into four locals that nothing reads, named constants
    // (names ours).
    const int kFirstCycleColor = 128;
    const int kEndCycleColor = 135;
    const int kOutlineColor = 96;
    unsigned short saved = pal.Palette[kOutlineColor];
    const int kCycleDelay = 100;

    for (int i = kFirstCycleColor; i < kEndCycleColor; i++) {
        unsigned long nextFrame = GameTime::Get() + kCycleDelay;
        pal.Palette[kOutlineColor] = gGamePalette->Palette[i];

        DrawTown(0, 1, true);

        gpWindowManager->UpdateScreen(x, y, w, h);
        PollSound();
        GameTime::DelayTil(nextFrame);
    }

    pal.Palette[kOutlineColor] = saved;

    DrawTown(0, 1, true);

    gpWindowManager->UpdateScreen(x, y, w, h);
}

// Commits a purchase to the town. It repaints the page once without
// hotspots, hands the id to town::BuildBuilding, re-syncs every
// panorama object's visibility and hotspot-active bit from the town's
// new `built` mask, and then fizzles the new building in over the
// rectangle it occupies while `buildtwn.82M` plays.

// Two rectangles, and the split is the point of the body. A Rampart or
// Necropolis TOWN HALL upgrade lights TWO objects - the hall itself and
// the faction's own extra that rides on it (EXTRA_3/4/5 for
// town/city/capitol) - so that arm unions the two objects' boxes with
// includes.h's min/max wrappers and fizzles with no time cap. Everything else fizzles just its own object's box over 0x42 ms.

// The first DrawTown call draws without hotspots and updates the screen;
// the later calls draw with hotspots before their respective fizzle runs.
// The extra building ID is assigned only in the three hall cases.

VA(0x005d6a80, 0x46F)
DC_ADDRESS(0x179b28, 0x34a)
MAC_ADDRESS(0x1d3ddc, 0x5e8)  // linkorder(dc row after CycleOutline) + arity(ret 4) + BuildBuilding/CycleOutline edges
DC_LOC(7564, 126)
void townManager::BuildObj(int buildingId)
{
    SAMPLE2 sample2;

    if (currTown->HasBuilding(buildingId, true))
        return;

    DrawTown(1, 1, false);

    type_building_id newBuilding = currTown->BuildBuilding(buildingId, true, true);

    int i;
    for (i = 0; i < numObjects; i++) {
        if (currTown->HasBuilding(objects[i]->objId, false)) {
            objects[i]->visible = 1;
            objects[i]->objBorder->status |= widget::WIDGET_ACTIVE;
        } else {
            objects[i]->visible = 0;
            objects[i]->objBorder->status &= ~widget::WIDGET_ACTIVE;
        }
    }

    int builtIndex = -1;
    for (i = 0; i < numObjects; i++) {
        if (objects[i]->objId == newBuilding)
            builtIndex = i;
    }

    if ((currTown->townType == eTownRampart
         || currTown->townType == eTownNecropolis)
        && buildingId > HALL_VILLAGE_ID && buildingId <= HALL_CAPITOL_ID) {
        int extraIndex = -1;
        int extraId;
        switch (newBuilding) {
        case HALL_TOWN_ID:
            extraId = EXTRA_3_ID;
            break;
        case HALL_CITY_ID:
            extraId = EXTRA_4_ID;
            break;
        case HALL_CAPITOL_ID:
            extraId = EXTRA_5_ID;
            break;
        }
        for (i = 0; i < numObjects; i++) {
            if (objects[i]->objId == extraId)
                extraIndex = i;
        }

        townObject* hall = objects[builtIndex];
        townObject* extra = objects[extraIndex];
        int boxX = min(hall->x, extra->x);
        int boxY = min(hall->y, extra->y);
        int boxW = max(hall->x + hall->w, extra->x + extra->w) - boxX;
        int boxH = max(hall->y + hall->h, extra->y + extra->h) - boxY;
        gpWindowManager->SaveFizzleSourceX(boxX, boxY, boxW, boxH);

        DrawTown(0, 1, true);

        sample2 = LoadPlaySample("buildtwn.82M");
        gpWindowManager->FizzleForwardX(boxX, boxY, boxW, boxH, -1);
        CycleOutline(builtIndex, boxX, boxY, boxW, boxH);
    } else {
        // Dungeon's Mage Guild 5 moves the Mana Vortex (EXTRA_0, draw slot
        // 19) ten frames on once the Vortex is standing.
        if (currTown->townType == eTownDungeon
            && newBuilding == MAGE_GUILD5_ID
            && (currTown->HasBuilding(EXTRA_0_ID, false)))
            objects[19]->currFrame += 10;

        gpWindowManager->SaveFizzleSourceX(objects[builtIndex]->x,
                                           objects[builtIndex]->y,
                                           objects[builtIndex]->w,
                                           objects[builtIndex]->h);

        DrawTown(0, 1, true);

        sample2 = LoadPlaySample("buildtwn.82M");
        gpWindowManager->FizzleForwardX(objects[builtIndex]->x,
                                        objects[builtIndex]->y,
                                        objects[builtIndex]->w,
                                        objects[builtIndex]->h, 0x42);
        CycleOutline(builtIndex, objects[builtIndex]->x,
                     objects[builtIndex]->y, objects[builtIndex]->w,
                     objects[builtIndex]->h);
    }

    WaitEndSample(sample2, -1);
    PollSound();
    g_outlinedTownObjectId = -1;
    objToBuild = -1;
    gpWindowManager->BroadcastMessage(MESSAGE_WIDGET,
                                      widget::WIDGET_CLEAR_STATUS,
                                      DIALOG_RETURN_CLOSE,
                                      widget::WIDGET_UPDATE
                                          | widget::WIDGET_DIMMED);

    for (i = 0; i < TOWN_DWELLING_COUNT; i++) {
        if (currTown->HasBuilding(DWELLING_0_ID + TOWN_DWELLING_COUNT + i, true))
            currentDwellingIDOff[i] = i + TOWN_DWELLING_COUNT;
        else
            currentDwellingIDOff[i] = i;
    }

    RedrawTownScreen();
}

// Fills the mage guild page. The dialog carries two parallel widget
// runs, both laid out five rows of six by TMageGuildWindow's
// constructor: ids 10..39 are the TPMageS.def frames and ids 40..69 the
// spellscr.def scrolls, and this pass sorts every slot into one of the
// three slot states and drives both runs from it.

// A guild level's width comes from town.h's .data table of base counts
// plus one for Tower's Library; a level the town cannot legally build
// has no slots at all; and a slot the town has actually rolled a spell
// into (below mageGuildSpellCounts[level]) is KNOWN. Conflux with the
// Grail is the one override: every scroll shows frame 70 rather than
// its own spell.
VA(0x005d6ef0, 0x1BD)
DC_ADDRESS(0x179e74, 0x1a8)
MAC_ADDRESS(0x1d43c4, 0x2bc)  // MAC_ABSTRACTION_FROM(tokens1:4683f38cbe85,16.7143): HasBuilding preserves the get_building_mask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
DC_LOC(7693, 103)
void townManager::SetupMage(heroWindow* mageWin)
{
    // The /Od SoD 3.1 body (0x6f2620) opens by storing six shorts that
    // nothing loads: local constants, the three slot states and the
    // frame, scroll and Grail ids below. Their names are inferred.
    const short slotStocked = 0;
    const short slotEmpty = 1;
    const short slotAbsent = 999;
    const short firstFrameId = 10;
    const short firstScrollId = 40;
    const short grailScrollFrame = 70;
    message msg;

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    mageWin->BroadcastMessage(msg);

    for (int level = 0; level < 5; level++) {
        for (int slot = 0; slot < 6; slot++) {
            int state;
            int limit = gSpellLimits[level];
            if (currTown->townType == eTownTower
                && (currTown->HasBuilding(EXTRA_1_ID, true)))
                limit++;
            if (!currTown->is_legal_building(type_building_id(level)))
                limit = 0;
            if (slot < currTown->maxTownSpellAvailable[level])
                state = slotStocked;
            else if (slot < limit)
                state = slotEmpty;
            else
                state = slotAbsent;

            msg.codeX = state == slotAbsent
                            ? widget::WIDGET_CLEAR_STATUS
                            : widget::WIDGET_SET_STATUS;
            msg.codeY = firstFrameId + level * 6 + slot;
            msg.extra = widget::WIDGET_DRAWN;
            mageWin->BroadcastMessage(msg);

            if (state == slotEmpty) {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = firstFrameId + level * 6 + slot;
                msg.extra = state;
                mageWin->BroadcastMessage(msg);
            }

            if (state) {
                msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.extra = widget::WIDGET_DRAWN;
                msg.codeY = firstScrollId + level * 6 + slot;
                mageWin->BroadcastMessage(msg);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = firstScrollId + level * 6 + slot;
                if (currTown->townType == eTownConflux
                    && (currTown->HasBuilding(HOLY_GRAIL_ID, true)))
                    msg.extra = grailScrollFrame;
                else
                    msg.extra = currTown->townSpells[level][slot];
                mageWin->BroadcastMessage(msg);
            }
        }
    }
}

VA(0x005d70b0, 0x7C8)
DC_ADDRESS(0x17a01c, 0x718)
MAC_ADDRESS(0x1d4680, 0xed0)
OD_ADDRESS(0x6f2900, 0x8db)
DC_LOC(7803, 33)
TTavernWindow::TTavernWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 0x18b, 0x1f8,
                SAVEBACK | DROP_SHADOW)
{
    m_selectedRecruit = 0;
    Widgets.reserve(18);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 0,
                                       "TPTavern.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(29, 372, 234, 36, 10,
                                       "TPTavDes.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(7, 478, 381, 19, 13,
                                       "TPTavRol.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(70, 297, 62, 68, 8,
                                       "TPTavSel.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(160, 297, 62, 68, 9,
                                       "TPTavSel.pcx", 0x800));

    Widgets.push_back(new textWidget(0, 20, width, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 1,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(35, 188, 326, 80, NULL, "smalfont.fnt",
                                     font::PRIMARY, 2,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(29, 271, 233, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 3,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(273, 320, 94, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 4,
                                     font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(29, 372, 234, 40, NULL, "smalfont.fnt",
                                     font::PRIMARY, 7,
                                     font::CENTER_JUSTIFIED, 0, 8));
    m_rolloverText = new textWidget(7, 478, 381, 20, NULL, "smalfont.fnt",
                                  font::PRIMARY, 14,
                                  font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(m_rolloverText);

    Widgets.push_back(new bitmapBorder(72, 299, 58, 64, 5, NULL, 0x800));
    Widgets.push_back(new bitmapBorder(162, 299, 58, 64, 6, NULL, 0x800));
    Widgets.push_back(new border(272, 285, 96, 54, 15, 1));
    Widgets.push_back(new button(272, 355, 96, 54, 12, "TPTav01.def",
                                 0, 1, false, 28, 2));
    Widgets.push_back(new button(22, 428, 64, 30, 11, "TPTav02.def",
                                 0, 1, false, 20, 2));
    Widgets.push_back(new button(310, 428, 64, 30, DIALOG_RETURN_CLOSE,
                                 "iCancel.def", 0, 1, true, 1, 2));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x005d7880, 0x21, SCALAR_DELETING_DTOR, TTavernWindow)

VA(0x005d78b0, 0x6B)
DC_ADDRESS(0x17a734, 0x6a)
MAC_ADDRESS(0x1d5550, 0xb0)
OD_ADDRESS(0x6f3470, 0xa8)
DC_LOC(7839, 6)
TTavernWindow::~TTavernWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x005d7920, 0x20A)
DC_ADDRESS(0x17a7a0, 0x288)
MAC_ADDRESS(0x1d5600, 0x270)
DC_LOC(7847, 54)
void TTavernWindow::SetRolloverText(int codeY)
{
    playerData* player = gpGame->GetLocalPlayer();

    switch (codeY) {
    case HIRE_BUTTON_ID:
        if (gpCurPlayer->IsLocalHuman()) {
            if (gpCurPlayer->resources[GOLD] < gHeroGoldCost) {
                strcpy(gText, cTavernInfo[0]);
            } else if (gpCurPlayer->numHeroes
                       == playerData::HERO_SLOT_COUNT) {
                sprintf(gText, cTavernInfo[1], playerData::HERO_SLOT_COUNT);
            } else if (!g_tavernOnMap
                       && gpTownManager->currTown->occupyingHero != -1) {
                strcpy(gText, cTavernInfo[2]);
            } else {
                int selected = player->recruits[m_selectedRecruit];
                if (selected == eHeroNone)
                    gText[0] = 0;
                else
                    sprintf(gText, cTavernInfo[3], gpGame->GetHero(selected)->name,
                            gpGame->GetHero(selected)->get_class_name());
            }
        }
        break;

    case RECRUIT_0_ID:
    case RECRUIT_1_ID: {
        int recruit = player->recruits[codeY - RECRUIT_0_ID];
        if (recruit == eHeroNone)
            gText[0] = 0;
        else
            sprintf(gText, cTavernInfo[4], gpGame->GetHero(recruit)->name);
        break;
    }

    case THIEVES_GUILD_BUTTON_ID:
        strcpy(gText, cTavernInfo[5]);
        break;

    case RUMOR_PANEL_ID:
        strcpy(gText, cTavernInfo[6]);
        break;

    case DIALOG_RETURN_CLOSE:
        strcpy(gText, cTavernInfo[7]);
        break;

    default:
        strcpy(gText, "");
        break;
    }

    m_rolloverText->SetText(gText);
    DrawWindow(false, 13, 14);
}

// The tavern's handler. Three jobs, in the compiland's usual order:
// forward to CAdvPopup, dispatch the widget traffic, and keep the
// background video alive on every message that reaches the bottom.

// The DESELECT arm is where the dialog ends. Ids 12 (hire) and 0x7800
// (cancel) SHARE one arm - the id itself is what goes into the window
// manager's dialogReturn, which is why the two cases can be written
// together - and the message is rewritten into an END_DIALOG for the
// caller to see. Id 11 puts the thieves' guild page up modally over the
// tavern, and the -1 it passes that constructor is the whole-map form
// of the report.

// SELECT and RIGHT_SELECT also share an arm: choosing a portrait sets
// the page's selection, lights that portrait's frame and clears the
// other one (the ids are `slot + 8` and `9 - slot`, a two-entry family
// written as arithmetic), then writes the recruit's biography line. The
// artifact count is the sum of the two hero getters and its ONLY use
// past the sprintf is the singular fixup, which rewrites the last two
// bytes of the formatted line in place rather than choosing a different
// format.

// The right-click qualifier on the same arm opens the full hero view
// over the video, and the video is reopened at the tavern's own rect
// afterwards whenever it stopped.

// E:\gamedcs\townmgr.cpp
// Earlier register-only probes missed the retained recruit and hero locals.
// Mac 0x1d59e0..0x1d5a58 keeps the recruit id across both broadcasts;
// retail does likewise. Mac 0x1d5a60..0x1d5a78 and retail retain a saved
// const hero receiver for the artifact counts (DC current_hero at line 7962).
// Selection-scope count locals and successive count accumulation are byte-flat;
// the remaining getHero expansion differs in its result-register choice.
// The Chinese build's /Od body counts both the backpack and the equipped
// artifacts through current_hero, and English SoD 3.1 has Complete's
// instructions.
// FLAGGED FOR CLEANUP (accepted for 100%): Complete's backpack count goes
// through g_tavernRecruit. Through current_hero it gives 99.19% in Complete
// (const or non-const receiver alike), the state oracle naming only a
// register-colouring tie (group k=6 on ECX) with every inline decision
// already retail's. The rest of the /Od body is this source.
// Chained initialization with g_tavernRecruit and predeclaring the DC const
// receiver are byte-flat. The punctuation references gText-2/-1 at
// 0x6973d6/0x6973d7; retail labels those same addresses as the adjacent
// gcBotViewText+0x96/+0x97. Preserve the formatted-buffer indexing.
VA(0x005d7b30, 0x2E1)
DC_ADDRESS(0x17aa28, 0x314)
MAC_ADDRESS(0x1d5870, 0x3a4)  // anchor-vtable 0x643980 slot 9 + anchor-callee(SetRolloverText 0x5d7920 + TThievesGuildWindow ctor) + arity(ret 4)
DC_LOC(7903, 131)
int TTavernWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    playerData* thisPlayer = gpGame->GetLocalPlayer();

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case THIEVES_GUILD_BUTTON_ID:
                g_guildDialog = new TThievesGuildWindow(-1);
                if (!g_guildDialog)
                    MemError();
                VideoPause();
                g_guildDialog->DoModal(false);
                VideoResume();
                delete g_guildDialog;
                break;

            case HIRE_BUTTON_ID:
            case DIALOG_RETURN_CLOSE:
                gpWindowManager->dialogReturn = msg.codeY;
                msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
                return MESSAGE_DISPATCH_FORWARD;
            }
            break;

        case widget::WIDGET_SELECT:
        case widget::WIDGET_RIGHT_SELECT:
            switch (msg.codeY) {
            case RECRUIT_0_ID:
            case RECRUIT_1_ID:
                m_selectedRecruit = msg.codeY - RECRUIT_0_ID;
                int recruitId = thisPlayer->recruits[m_selectedRecruit];
                if (recruitId != -1) {
                    msg.codeX = widget::WIDGET_SET_STATUS;
                    msg.codeY = m_selectedRecruit + 8;
                    msg.extra = widget::WIDGET_DRAWN;
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                    msg.codeY = 9 - m_selectedRecruit;
                    BroadcastMessage(msg);

                    g_tavernRecruit = gpGame->GetHero(recruitId);
                    const hero* current_hero = g_tavernRecruit;
                    int numArts = g_tavernRecruit->get_number_in_backpack(false)
                                  + current_hero->get_equipped_artifacts(false);
                    sprintf(gText, (*GameText)[GENERAL_TEXT_TAVERN_HERO_SUMMARY_FORMAT],
                            g_tavernRecruit->name, g_tavernRecruit->Level,
                            g_tavernRecruit->get_class_name(), numArts);
                    if (numArts == 1) {
                        int end = strlen(gText);
                        gText[end - 2] = '.';
                        gText[end - 1] = 0;
                    }

                    msg.codeX = widget::WIDGET_SET_TEXT;
                    msg.codeY = 7;
                    msg.extra = reinterpret_cast<int>(gText);
                    BroadcastMessage(msg);

                    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
                        VideoPause();
                        HeroView(thisPlayer->recruits[m_selectedRecruit], 1, 0, true);
                        VideoResume();
                    }
                }
                // Mac additionally calls VideoRestart at 0:0x1d5b74.
                // Windows 0x5d7dac calls VideoOpen then draws directly.
                if (!VideoPlaying())
                    VideoOpen(6, 0x110, 0x68, 0, 0, 1, true, true);
                DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                           heroWindow::MAX_WIDGET_ID);
            }
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY == m_lastHover && msg.qualifier == m_lastQualifier)
            return 1;
        m_lastHover = msg.codeY;
        m_lastQualifier = msg.qualifier;
        SetRolloverText(msg.codeY);
        return 1;
    }
    return 1;
}

VA(0x005d7e20, 0x42)
DC_ADDRESS(0x17ad3c, 0x3a)
MAC_ADDRESS(0x1d5c14, 0x84)
OD_ADDRESS(0x6f3d00, 0x51)
DC_LOC(8037, 8)
int TTavernWindow::Open(int newPriority, bool update)
{
    VideoOpen(6, 0x110, 0x68, 0, 0, 1, true, true);
    int result = heroWindow::Open(newPriority, update);
    if (result)
        VideoClose();
    return result;
}

VA(0x005d7e70, 0x1B)
DC_ADDRESS(0x17ad78, 0x12)
MAC_ADDRESS(0x1d5c98, 0x44)
DC_LOC(8048, 5)
void TTavernWindow::Close(bool update)
{
    VideoClose();
    heroWindow::Close(update);
}

// The tavern chooser: builds the tavern window over the two recruitable
// heroes the local player's tavern is currently offering
// (playerData::recruits), broadcasts their portraits, the gold price and
// the highlighted hero's name/class/artifact line, dims the recruit widget
// when the hire cannot happen, then runs the modal. g_tavernRecruit is left
// pointing at whichever hero the panel is showing so DoMapTavern/DoTownTavern
// can hire it. Returns whether the player confirmed (dialogReturn == recruit
// widget 0xc). Human-only text is gated on IsLocalHuman for network play.
VA(0x005d7ec0, 0x3EA)
DC_ADDRESS(0x17ad8c, 0x35a)
MAC_ADDRESS(0x1d5cdc, 0x4a4)  // anchor-caller(DoMapTavern 0x5d7e90) + anchor-callee(TTavernWindow ctor 0x5d70b0 + BroadcastMessage) + arity(bare ret)
DC_LOC(8055, 99)
static bool DoTavern()
{
    // Dead in retail (never used; SoD 3.1 /Od 0x6f3e11, unconfirmed in
    // Complete): cleared on entry and never read.
    int hired = 0;
    int portrait;

    castleOpen = 1;
    g_tavernDialog = new TTavernWindow(202, 48);
    if (!g_tavernDialog)
        MemError();
    SetWinText(g_tavernDialog, 0x16);

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    g_tavernDialog->BroadcastMessage(msg);

    msg.extra = reinterpret_cast<int>(gText);
    if (gpCurPlayer->IsLocalHuman()) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_TAVERN_RUMOR_FORMAT], gpGame->cCurRumour);
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = 2;
        g_tavernDialog->BroadcastMessage(msg);
    }

    playerData* player = gpGame->GetLocalPlayer();
    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"), gHeroGoldCost);
    msg.codeY = 4;
    g_tavernDialog->BroadcastMessage(msg);

    int recruit = player->recruits[0];
    if (recruit == -1) {
        g_tavernRecruit = NULL;
        g_tavernDialog->WidgetClearStatus(8, widget::WIDGET_DRAWN);
    } else {
        g_tavernRecruit = gpGame->GetHero(recruit);
        g_tavernDialog->WidgetClearStatus(9, widget::WIDGET_DRAWN);
        msg.codeX = widget::WIDGET_SET_IMAGE;
        msg.codeY = 5;
        portrait = player->recruits[0];
        portrait = gpGame->GetHero(portrait)->portrait;
        msg.extra =
            reinterpret_cast<int>(akHeroTraits[portrait].m_large_portrait_name);
        g_tavernDialog->BroadcastMessage(msg);
    }

    recruit = player->recruits[1];
    if (recruit == -1) {
        g_tavernDialog->WidgetClearStatus(9, widget::WIDGET_DRAWN);
    } else {
        msg.codeY = 6;
        portrait = player->recruits[1];
        portrait = gpGame->GetHero(portrait)->portrait;
        msg.extra =
            reinterpret_cast<int>(akHeroTraits[portrait].m_large_portrait_name);
        g_tavernDialog->BroadcastMessage(msg);
        if (g_tavernRecruit == NULL)
            g_tavernRecruit = gpGame->GetHero(recruit);
    }

    if (g_tavernRecruit) {
        int total = g_tavernRecruit->get_number_in_backpack(false)
                  + g_tavernRecruit->get_equipped_artifacts(false);
        sprintf(gText, (*GameText)[GENERAL_TEXT_TAVERN_HERO_SUMMARY_FORMAT], g_tavernRecruit->name,
                g_tavernRecruit->Level, g_tavernRecruit->get_class_name(), total);
        if (total == 1) {
            int len = strlen(gText);
            gText[len - 2] = '.';
            gText[len - 1] = 0;
        }
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = 7;
        msg.extra = reinterpret_cast<int>(gText);
        g_tavernDialog->BroadcastMessage(msg);
    }

    if (player->resources[GOLD] < gHeroGoldCost || g_tavernRecruit == NULL
        || player->numHeroes >= playerData::HERO_SLOT_COUNT
        || (g_tavernOnMap == 0
            && gpTownManager->currTown->occupyingHero != -1)) {
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.codeY = TTavernWindow::HIRE_BUTTON_ID;
        msg.extra = widget::WIDGET_DIMMED_NODRAW;
        g_tavernDialog->BroadcastMessage(msg);
    }

    // Both retail builds disable recruitment for nonlocal players.
    if (!gpCurPlayer->IsLocalHuman())
        g_tavernDialog->GetWidget(TTavernWindow::HIRE_BUTTON_ID)->enable(false);
    g_tavernDialog->DoModal(false);
    delete g_tavernDialog;
    castleOpen = 0;
    return gpWindowManager->dialogReturn == TTavernWindow::HIRE_BUTTON_ID;
}

// The town's own tavern. Same chooser as the map object's - the flag the
// two share is cleared here and set there, which is the whole difference
// the chooser sees - but the hire lands on the TOWN rather than on the
// map, and the page has to be rebuilt around the new arrival: the hero
// strip is thrown away and remade over the tavern hero's army, both
// strips redraw with no creature divided out, and the whole 494x64 band
// fizzles back in over the saved rectangle while the sample plays.

VA(0x005d7e90, 0x30)
DC_ADDRESS(0x17b0e8, 0x6c)
MAC_ADDRESS(0x1d6180, 0x48)
OD_ADDRESS(0x6f3da0, 0x3e)
DC_LOC(8157, 5)
void DoMapTavern(type_point point)
{
    g_tavernOnMap = 1;
    if (DoTavern())
        g_tavernRecruit->hire(giCurPlayer, point);
}

// The visiting hero is fetched twice - once for the strip's owner
// picture and once for the building effect at the end - and the first
// fetch is dereferenced unguarded; the hire two calls earlier is what
// makes the id non-negative.
VA(0x005d82b0, 0x1D0)
DC_ADDRESS(0x17b154, 0x1c4)
MAC_ADDRESS(0x1d61c8, 0x1f4)
DC_LOC(8164, 37)
void townManager::DoTownTavern()
{
    g_tavernOnMap = 0;
    if (DoTavern()) {
        currTown->hire(g_tavernRecruit, gpGame->GetLocalPlayerGamePos());
        RedrawTownScreen();
        gpWindowManager->SaveFizzleSourceX(0xf1, 0x1e3, 0x1ee, 0x40);

        delete heroStrip;
        heroStrip = new strip(241, 483, 1, 0xa2,
                              gpGame->GetHero(currTown->occupyingHero)->portrait,
                              gpGame->GetLocalPlayerGamePos(), g_tavernRecruit,
                              &g_tavernRecruit->heroArmy, 0x7c, false, townWindow);
        if (!heroStrip)
            MemError();

        SAMPLE2 sample = LoadPlaySample("buildtwn.82M");
        divideStatus = 0;
        townWindow->DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                               heroWindow::MAX_WIDGET_ID);
        garrisonStrip->DrawIcons(false, eCreatureNone);
        heroStrip->DrawIcons(false, eCreatureNone);
        gpWindowManager->FizzleForwardX(0xf1, 0x1e3, 0x1ee, 0x40, -1);
        WaitEndSample(sample, -1);
        currTown->ApplySpecialBuildingEffect(
            gpGame->GetHero(currTown->occupyingHero));
    }
}

// Inferno's Castle Gate: pick another Inferno town of the player's that
// has the gate built and no visiting hero, and teleport this town's
// visiting hero there. The window is towngatewindow.obj's, built with
// `adventure_spell` false because this is the town-screen entry rather
// than the adventure-map spell.

// Dreamcast calls MoveHero (dc 0x17b428) and ChangeTown (dc 0x16b9e4).

VA(0x005d8480, 0x261)
DC_ADDRESS(0x17b318, 0x10e)
MAC_ADDRESS(0x1d63bc, 0x1f8)  // anchor-callee TTownGateWindow ctor/AddTown/DoModal + arity(bare ret)
DC_LOC(8203, 38)
void townManager::DoTownGate()
{
    TTownGateWindow* gateWindow = new TTownGateWindow(false);
    if (gateWindow == NULL)
        MemError();

    playerData* thisPlayer = gpGame->GetLocalPlayer();
    SetWinText(gateWindow, 24);

    town* otherTown;
    for (int i = 0; i < thisPlayer->numTowns; i++) {
        int townId = thisPlayer->towns[i];
        otherTown = gpGame->GetTown(townId);
        if (otherTown != currTown && otherTown->townType == eTownInferno
            && (otherTown->HasBuilding(EXTRA_1_ID, true))
            && otherTown->occupyingHero < 0)
            gateWindow->AddTown(townId);
    }

    gateWindow->DoModal();
    delete gateWindow;

    if (gpWindowManager->dialogReturn != -1) {
        town* fromTown = currTown;
        currTown = gpGame->GetTown(gpWindowManager->dialogReturn);
        MoveHero(fromTown, currTown);

        ChangeTown(true);

        currTown->ApplySpecialBuildingEffect(
            gpGame->GetHero(currTown->occupyingHero));
    } else {
        RedrawTownScreen();
    }
}

DC_ADDRESS(0x17b428, 0x62)
MAC_ADDRESS(0x1d65b4, 0xb4)
DC_LOC(8243, 8)
void townManager::MoveHero(town* fromTown, town* toTown)
{
    int heroId = fromTown->occupyingHero;
    hero* movingHero = gpGame->GetHero(heroId);
    // Dead in retail (never used; SoD 3.1 /Od 0x6f4860, unconfirmed in
    // Complete): the owner's record, fetched and never read (Dreamcast
    // leaves two unrecorded lines here).
    playerData* owner = &gpGame->player[movingHero->playerOwner];
    gpAdvManager->TeleportTo(movingHero, toTown->get_location(), NULL, false, false, false);
    toTown->GiveSpells(NULL);
}

// The compiland's largest body: the fort page, eight dwelling rows of
// eleven widgets each over a faction background. Six rows are written
// out unconditionally and the fourth pair sits behind `use8` - two
// dwellings side by side when Dungeon's Portal of Summoning has an
// external dwelling to show, one centred dwelling otherwise - which is
// why every group of eight ends in the same if/else and why the else
// arm's x is the midpoint of the pair it replaces.

// Retail retains operator[] (with GetText expanded in it) at 0x5cc8d0 for
// the 54 general-text lookups below.
// A named base-widget sprite local and unsigned index are byte-flat. A
// while-form final widget traversal does not recover the insert boundary
// below. Keep push_back.
// DC 8276..8281 record the castle-type stores as if / else if / else: one
// scope for the unbraced first arm, then the else arm's nested if with its
// own two unbraced arms. Retail likewise stores castleType in each arm; a
// single value-ternary assignment scores lower (99.90%).
// DC 8622..8628, Mac retail and Windows retail all register the widgets in
// place (retail calls vector begin/end, AddWidget and MemError here), not
// through heroWindow::AddWidgetsToMessageStream. Dreamcast's scopes record
// every single-statement use8 else arm unbraced (one scope where a braced
// arm has two) and no separate summoned-type statement before the strcpy
// (8311..8314); restoring both lowers the root cb from 16062 to 16017, and
// the in-place loop then keeps retail's calls (99.6416 -> 99.9657).
// Mac retail keeps vector operator[] (0x2a0c) at all 54 text sites, DC
// records TTextResource::operator[] there and the /Od SoD 3.1 build calls
// the operator[] forwarder: `(*GameText)[id]`; the 54 retained calls are to
// operator[]'s own copy (0x5cc8d0).
// DC 8256 calls ResourceManager::del_Spr_from_Cache() first (a console
// operation; Complete's helper is empty). The /Od SoD 3.1 Windows body
// (0x6f4900) goes from the vtable store straight to Widgets.reserve(156):
// no such call on Windows, and without it the push_back at the 0x31 text
// widget expands its insert-nested begin as retail does (root cb 16001,
// inside retail's 15920..16003 window; 99.97% with the call).
VA(0x005d86f0, 0x445A)
DC_ADDRESS(0x17b48c, 0x3c68)
MAC_ADDRESS(0x1d6668, 0xa4e0)
OD_ADDRESS(0x6f4900, 0x68b2)
DC_LOC(8254, 375)
TCastleWindow::TCastleWindow()
    : CAdvPopup(0, 0, 800, 600, 0)
{
    // Complete omits DC's console scroll-offset member here.
    Widgets.reserve(156);

    if (gpTownManager->currTown->townType == eTownDungeon
        && (gpTownManager->currTown->HasBuilding(EXTRA_1_ID, false))
        && gpTownManager->currTown->summoningType == eCreatureNone)
        gpTownManager->currTown->SetSummoningGenerator();

    if (gpTownManager->currTown->townType == eTownDungeon
        && (gpTownManager->currTown->HasBuilding(EXTRA_1_ID, false))
        && gpTownManager->currTown->summoningType != eCreatureNone) {
        Widgets.push_back(new bitmapBorder(0, 0, 800, 600, 0, "TPCastl8.pcx", 0x800));
        use8 = true;
    } else {
        Widgets.push_back(new bitmapBorder(0, 0, 800, 600, 0, "TPCastl7.pcx", 0x800));
        use8 = false;
    }

    if (gpTownManager->currTown->HasBuilding(CASTLE_FORT_ID, false))
        castleType = CASTLE_FORT_ID;
    else if (gpTownManager->currTown->HasBuilding(CASTLE_CITADEL_ID, false))
        castleType = CASTLE_CITADEL_ID;
    else
        castleType = CASTLE_CASTLE_ID;

    Widgets.push_back(new textWidget(0, 0, 800, 30, gNeutralBuildingNames[castleType],
                                 "bigfont.fnt", font::PRIMARY, 0, 1, 0, 8));

    Widgets.push_back(new bitmapBorder(271, 25, 23, 121, -1, "TPCaInfo.pcx",
                                       0x800));
    Widgets.push_back(new bitmapBorder(665, 25, 23, 121, -1, "TPCaInfo.pcx",
                                       0x800));
    Widgets.push_back(new bitmapBorder(271, 158, 23, 121, -1, "TPCaInfo.pcx",
                                       0x800));
    Widgets.push_back(new bitmapBorder(665, 158, 23, 121, -1, "TPCaInfo.pcx",
                                       0x800));
    Widgets.push_back(new bitmapBorder(271, 291, 23, 121, -1, "TPCaInfo.pcx",
                                       0x800));
    Widgets.push_back(new bitmapBorder(665, 291, 23, 121, -1, "TPCaInfo.pcx",
                                       0x800));
    if (use8) {
        Widgets.push_back(new bitmapBorder(271, 424, 23, 121, -1, "TPCaInfo.pcx",
                                       0x800));
        Widgets.push_back(new bitmapBorder(665, 424, 23, 121, -1, "TPCaInfo.pcx",
                                       0x800));
    } else
        Widgets.push_back(new bitmapBorder(467, 424, 23, 121, -1, "TPCaInfo.pcx",
                                       0x800));

    int townType = gpTownManager->currTown->townType;
    strcpy(gText, g_fortCreatureBackgroundNames[townType + 1]);

    Widgets.push_back(new bitmapBorder(169, 26, 100, 120, -1, gText, 0x800));
    Widgets.push_back(new bitmapBorder(563, 26, 100, 120, -1, gText, 0x800));
    Widgets.push_back(new bitmapBorder(169, 159, 100, 120, -1, gText, 0x800));
    Widgets.push_back(new bitmapBorder(563, 159, 100, 120, -1, gText, 0x800));
    Widgets.push_back(new bitmapBorder(169, 292, 100, 120, -1, gText, 0x800));
    Widgets.push_back(new bitmapBorder(563, 292, 100, 120, -1, gText, 0x800));
    if (use8) {
        Widgets.push_back(new bitmapBorder(169, 425, 100, 120, -1, gText, 0x800));
        strcpy(gText, g_fortCreatureBackgroundNames[
                   gpGame->get_creature_alignment(
                       gpTownManager->currTown->summoningType) + 1]);
        Widgets.push_back(new bitmapBorder(563, 425, 100, 120, -1, gText, 0x800));
    } else
        Widgets.push_back(new bitmapBorder(365, 425, 100, 120, -1, gText, 0x800));

    Widgets.push_back(new textWidget(14, 115, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x9, 1, 0, 8));
    Widgets.push_back(new textWidget(408, 115, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0xa, 1, 0, 8));
    Widgets.push_back(new textWidget(14, 248, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0xb, 1, 0, 8));
    Widgets.push_back(new textWidget(408, 248, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0xc, 1, 0, 8));
    Widgets.push_back(new textWidget(14, 381, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0xd, 1, 0, 8));
    Widgets.push_back(new textWidget(408, 381, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0xe, 1, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(14, 514, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0xf, 1, 0, 8));
        Widgets.push_back(new textWidget(408, 514, 150, 20, GetBuildingName(eTownDungeon, EXTRA_1_ID), "smalfont.fnt",
                                     font::PRIMARY, 0x10, 1, 0, 8));
    } else
        Widgets.push_back(new textWidget(210, 514, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0xf, 1, 0, 8));

    Widgets.push_back(new textWidget(14, 133, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x21, 1, 0, 8));
    Widgets.push_back(new textWidget(408, 133, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x22, 1, 0, 8));
    Widgets.push_back(new textWidget(14, 266, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x23, 1, 0, 8));
    Widgets.push_back(new textWidget(408, 266, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x24, 1, 0, 8));
    Widgets.push_back(new textWidget(14, 399, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x25, 1, 0, 8));
    Widgets.push_back(new textWidget(408, 399, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x26, 1, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(14, 532, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x27, 1, 0, 8));
        Widgets.push_back(new textWidget(408, 532, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x28, 1, 0, 8));
    } else
        Widgets.push_back(new textWidget(210, 532, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x27, 1, 0, 8));

    strcpy(gText, townBuildingSpriteNames[townType]);

    Widgets.push_back(new iconWidget(14, 43, 150, 70, 1, gText, 0, 0, false, 0,
                                     0x10));
    Widgets.push_back(new iconWidget(408, 43, 150, 70, 2, gText, 0, 0, false, 0,
                                     0x10));
    Widgets.push_back(new iconWidget(14, 176, 150, 70, 3, gText, 0, 0, false, 0,
                                     0x10));
    Widgets.push_back(new iconWidget(408, 176, 150, 70, 4, gText, 0, 0, false, 0,
                                     0x10));
    Widgets.push_back(new iconWidget(14, 309, 150, 70, 5, gText, 0, 0, false, 0,
                                     0x10));
    Widgets.push_back(new iconWidget(408, 309, 150, 70, 6, gText, 0, 0, false, 0,
                                     0x10));
    if (use8) {
        Widgets.push_back(new iconWidget(14, 442, 150, 70, 7, gText, 0, 0, false, 0,
                                     0x10));
        Widgets.push_back(new iconWidget(408, 442, 150, 70, 8, gText, EXTRA_1_ID, 0, false, 0,
                                     0x10));
    } else
        Widgets.push_back(new iconWidget(210, 442, 150, 70, 7, gText, 0, 0, false, 0,
                                     0x10));

    SpriteWidget[0] = new iconWidget(169, 26, 99, 119, -1,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[0]]].m_sprite_name,
                                     0, 2, false, 0, 0x12);
    SpriteWidget[1] = new iconWidget(563, 26, 99, 119, -1,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[1]]].m_sprite_name,
                                     0, 2, false, 0, 0x12);
    SpriteWidget[2] = new iconWidget(169, 159, 99, 119, -1,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[2]]].m_sprite_name,
                                     0, 2, false, 0, 0x12);
    SpriteWidget[3] = new iconWidget(563, 159, 99, 119, -1,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[3]]].m_sprite_name,
                                     0, 2, false, 0, 0x12);
    SpriteWidget[4] = new iconWidget(169, 292, 99, 119, -1,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[4]]].m_sprite_name,
                                     0, 2, false, 0, 0x12);
    SpriteWidget[5] = new iconWidget(563, 292, 99, 119, -1,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[5]]].m_sprite_name,
                                     0, 2, false, 0, 0x12);
    if (use8) {
        SpriteWidget[6] = new iconWidget(169, 425, 99, 119, -1,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[6]]].m_sprite_name,
                                     0, 2, false, 0, 0x12);
        SpriteWidget[7] = new iconWidget(563, 425, 99, 119, -1,
                                     akCreatureTypeTraits[
                     gpTownManager->currTown->summoningType].m_sprite_name,
                                     0, 2, false, 0, 0x12);
        Widgets.push_back(SpriteWidget[7]);
    } else
        SpriteWidget[6] = new iconWidget(365, 425, 99, 119, -1,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[6]]].m_sprite_name,
                                     0, 2, false, 0, 0x12);

    for (int i = 0; i < TOWN_DWELLING_COUNT; ++i)
        Widgets.push_back(SpriteWidget[i]);

    Widgets.push_back(new textWidget(14, 24, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x19, 1, 0, 8));
    Widgets.push_back(new textWidget(408, 24, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x1a, 1, 0, 8));
    Widgets.push_back(new textWidget(14, 157, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x1b, 1, 0, 8));
    Widgets.push_back(new textWidget(408, 157, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x1c, 1, 0, 8));
    Widgets.push_back(new textWidget(14, 290, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x1d, 1, 0, 8));
    Widgets.push_back(new textWidget(408, 290, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x1e, 1, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(14, 423, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x1f, 1, 0, 8));
        Widgets.push_back(new textWidget(408, 423, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x20, 1, 0, 8));
    } else
        Widgets.push_back(new textWidget(210, 423, 150, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x1f, 1, 0, 8));

    Widgets.push_back(new border(10, 22, 386, 126, 0x11, 1));
    Widgets.push_back(new border(404, 22, 386, 126, 0x12, 1));
    Widgets.push_back(new border(10, 155, 386, 126, 0x13, 1));
    Widgets.push_back(new border(404, 155, 386, 126, 0x14, 1));
    Widgets.push_back(new border(10, 288, 386, 126, 0x15, 1));
    Widgets.push_back(new border(404, 288, 386, 126, 0x16, 1));
    if (use8) {
        Widgets.push_back(new border(10, 421, 386, 126, 0x17, 1));
        Widgets.push_back(new border(404, 421, 386, 126, 0x18, 1));
    } else
        Widgets.push_back(new border(206, 421, 386, 126, 0x17, 1));

    Widgets.push_back(new textWidget(300, 26, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x29, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 26, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x2a, 2, 0, 8));
    Widgets.push_back(new textWidget(300, 159, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x2b, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 159, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x2c, 2, 0, 8));
    Widgets.push_back(new textWidget(300, 292, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x2d, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 292, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x2e, 2, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(300, 425, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x2f, 2, 0, 8));
        Widgets.push_back(new textWidget(694, 425, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x30, 2, 0, 8));
    } else
        Widgets.push_back(new textWidget(496, 425, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x2f, 2, 0, 8));

    Widgets.push_back(new textWidget(300, 46, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x31, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 46, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x32, 2, 0, 8));
    Widgets.push_back(new textWidget(300, 179, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x33, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 179, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x34, 2, 0, 8));
    Widgets.push_back(new textWidget(300, 312, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x35, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 312, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x36, 2, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(300, 445, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x37, 2, 0, 8));
        Widgets.push_back(new textWidget(694, 445, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x38, 2, 0, 8));
    } else
        Widgets.push_back(new textWidget(496, 445, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x37, 2, 0, 8));

    Widgets.push_back(new textWidget(300, 67, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x69, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 67, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x6a, 2, 0, 8));
    Widgets.push_back(new textWidget(300, 200, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x6b, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 200, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x6c, 2, 0, 8));
    Widgets.push_back(new textWidget(300, 333, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x6d, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 333, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x6e, 2, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(300, 466, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x6f, 2, 0, 8));
        Widgets.push_back(new textWidget(694, 466, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x70, 2, 0, 8));
    } else
        Widgets.push_back(new textWidget(496, 466, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x6f, 2, 0, 8));

    Widgets.push_back(new textWidget(300, 87, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x71, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 87, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x72, 2, 0, 8));
    Widgets.push_back(new textWidget(300, 220, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x73, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 220, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x74, 2, 0, 8));
    Widgets.push_back(new textWidget(300, 353, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x75, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 353, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x76, 2, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(300, 486, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x77, 2, 0, 8));
        Widgets.push_back(new textWidget(694, 486, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x78, 2, 0, 8));
    } else
        Widgets.push_back(new textWidget(496, 486, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x77, 2, 0, 8));

    Widgets.push_back(new textWidget(300, 108, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x79, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 108, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x7a, 2, 0, 8));
    Widgets.push_back(new textWidget(300, 241, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x7b, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 241, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x7c, 2, 0, 8));
    Widgets.push_back(new textWidget(300, 374, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x7d, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 374, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x7e, 2, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(300, 507, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x7f, 2, 0, 8));
        Widgets.push_back(new textWidget(694, 507, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x80, 2, 0, 8));
    } else
        Widgets.push_back(new textWidget(496, 507, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x7f, 2, 0, 8));

    Widgets.push_back(new textWidget(300, 128, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x81, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 128, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x82, 2, 0, 8));
    Widgets.push_back(new textWidget(300, 261, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x83, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 261, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x84, 2, 0, 8));
    Widgets.push_back(new textWidget(300, 394, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x85, 2, 0, 8));
    Widgets.push_back(new textWidget(694, 394, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x86, 2, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(300, 527, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x87, 2, 0, 8));
        Widgets.push_back(new textWidget(694, 527, 91, 30, "0", "smalfont.fnt",
                                     font::PRIMARY, 0x88, 2, 0, 8));
    } else
        Widgets.push_back(new textWidget(496, 527, 91, 30, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x87, 2, 0, 8));

    Widgets.push_back(new textWidget(300, 26, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x39, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 26, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x3a, 0, 0, 8));
    Widgets.push_back(new textWidget(300, 159, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x3b, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 159, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x3c, 0, 0, 8));
    Widgets.push_back(new textWidget(300, 292, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x3d, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 292, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x3e, 0, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(300, 425, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x3f, 0, 0, 8));
        Widgets.push_back(new textWidget(694, 425, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x40, 0, 0, 8));
    } else
        Widgets.push_back(new textWidget(496, 425, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x3f, 0, 0, 8));

    Widgets.push_back(new textWidget(300, 46, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x41, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 46, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x42, 0, 0, 8));
    Widgets.push_back(new textWidget(300, 179, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x43, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 179, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x44, 0, 0, 8));
    Widgets.push_back(new textWidget(300, 312, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x45, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 312, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x46, 0, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(300, 445, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x47, 0, 0, 8));
        Widgets.push_back(new textWidget(694, 445, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x48, 0, 0, 8));
    } else
        Widgets.push_back(new textWidget(496, 445, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x47, 0, 0, 8));

    Widgets.push_back(new textWidget(300, 67, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
                                     font::PRIMARY, 0x49, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 67, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
                                     font::PRIMARY, 0x4a, 0, 0, 8));
    Widgets.push_back(new textWidget(300, 200, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
                                     font::PRIMARY, 0x4b, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 200, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
                                     font::PRIMARY, 0x4c, 0, 0, 8));
    Widgets.push_back(new textWidget(300, 333, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
                                     font::PRIMARY, 0x4d, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 333, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
                                     font::PRIMARY, 0x4e, 0, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(300, 466, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
                                     font::PRIMARY, 0x4f, 0, 0, 8));
        Widgets.push_back(new textWidget(694, 466, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
                                     font::PRIMARY, 0x50, 0, 0, 8));
    } else
        Widgets.push_back(new textWidget(496, 466, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
                                     font::PRIMARY, 0x4f, 0, 0, 8));

    Widgets.push_back(new textWidget(300, 87, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
                                     font::PRIMARY, 0x51, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 87, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
                                     font::PRIMARY, 0x52, 0, 0, 8));
    Widgets.push_back(new textWidget(300, 220, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
                                     font::PRIMARY, 0x53, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 220, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
                                     font::PRIMARY, 0x54, 0, 0, 8));
    Widgets.push_back(new textWidget(300, 353, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
                                     font::PRIMARY, 0x55, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 353, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
                                     font::PRIMARY, 0x56, 0, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(300, 486, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
                                     font::PRIMARY, 0x57, 0, 0, 8));
        Widgets.push_back(new textWidget(694, 486, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
                                     font::PRIMARY, 0x58, 0, 0, 8));
    } else
        Widgets.push_back(new textWidget(496, 486, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
                                     font::PRIMARY, 0x57, 0, 0, 8));

    Widgets.push_back(new textWidget(300, 108, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
                                     font::PRIMARY, 0x59, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 108, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
                                     font::PRIMARY, 0x5a, 0, 0, 8));
    Widgets.push_back(new textWidget(300, 241, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
                                     font::PRIMARY, 0x5b, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 241, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
                                     font::PRIMARY, 0x5c, 0, 0, 8));
    Widgets.push_back(new textWidget(300, 374, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
                                     font::PRIMARY, 0x5d, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 374, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
                                     font::PRIMARY, 0x5e, 0, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(300, 507, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
                                     font::PRIMARY, 0x5f, 0, 0, 8));
        Widgets.push_back(new textWidget(694, 507, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
                                     font::PRIMARY, 0x60, 0, 0, 8));
    } else
        Widgets.push_back(new textWidget(496, 507, 91, 30, (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
                                     font::PRIMARY, 0x5f, 0, 0, 8));

    Widgets.push_back(new textWidget(300, 128, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x61, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 128, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x62, 0, 0, 8));
    Widgets.push_back(new textWidget(300, 261, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x63, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 261, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x64, 0, 0, 8));
    Widgets.push_back(new textWidget(300, 394, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x65, 0, 0, 8));
    Widgets.push_back(new textWidget(694, 394, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x66, 0, 0, 8));
    if (use8) {
        Widgets.push_back(new textWidget(300, 527, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x67, 0, 0, 8));
        Widgets.push_back(new textWidget(694, 527, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x68, 0, 0, 8));
    } else
        Widgets.push_back(new textWidget(496, 527, 91, 30, (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
                                     font::PRIMARY, 0x67, 0, 0, 8));

    Widgets.push_back(new bitmapBorder(3, 555, 741, 18, 0x89, "TStatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(3, 555, 741, 18, NULL, "smalfont.fnt",
                                     font::PRIMARY, 0x8a, 1, 0, 8));

    button* exitButton = new button(748, 556, 48, 40, DIALOG_RETURN_CLOSE,
                                    "TPMage1.def", 0, 1, true, 28, 2);
    exitButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(exitButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x005dcb50, 0x21, SCALAR_DELETING_DTOR, TCastleWindow)

VA(0x005dcb80, 0x6B)
DC_ADDRESS(0x17f0f4, 0x6a)
MAC_ADDRESS(0x1e0b48, 0xb0)
OD_ADDRESS(0x6fcc30, 0xa8)
DC_LOC(8633, 7)
TCastleWindow::~TCastleWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// ---------------------------------------------------------------------

// After Complete's 0x60-byte CAdvPopup base, use8 is at +0x60, then
// CastleBank at +0x64 and SpriteWidget at +0x68.
// ---------------------------------------------------------------------

DC_ADDRESS(0x17f4f8, 0x54)
MAC_ADDRESS(0x1e0bf8, 0xd0)
DC_LOC(8762, 12)
void TCastleWindow::ShowText()
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 0x8a;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);
    DrawWindow(false, 0x89, 0x8a);
    gpWindowManager->UpdateScreen(10, 556, 726, 19);
}

// E:\gamedcs\townmgr.cpp:8776
// The fort page's rollover line. `msg->codeY` is the widget under the
// cursor and each band of codes names a different thing: the six cost
// columns, the seven dwelling rows (whose creature name only appears
// once the dwelling is actually built), the two town-screen building
// bands, and the exit button. Anything else clears the line.
//
// Mac 0x1e0df8..0x1e0e20 expands the plural GetArmyName guard;
// DC townmgr.cpp:8788 names that helper and the public text accessor.
// Keep both calls in the format expression, as in the retained source row.

// Complete expands the ordinary ShowText member at the shared tail.

// DC 8777..8795 tests the two low bands with if / else if; DC 8798 then
// switches on the code (jump table at dc 0x17f612): the eight resource
// texts, the seven resource borders, the exit button and a default. VC6
// turns that switch into retail's compare tree (`cmp 0x3f1 / jge`, then
// `cmp 0x7800 / je`).
// DC reads msg's codeY from the message each time (0x17f55c and again at
// 0x17f5c8 after the HasBuilding call), so there is no local copy of it, and
// line 8788 spells the dwelling lookup again inside the army-name argument.
// DC declares message&; Complete passes the same one-word address.
VA(0x005dcbf0, 0x25A)
DC_ADDRESS(0x17f54c, 0x19c)
MAC_ADDRESS(0x1e0cc8, 0x238)  // anchor-bracket + `ret 4` arity + ShowText tail
DC_LOC(8776, 55)
void TCastleWindow::SetRolloverText(message& msg)
{
    if (msg.codeY > 0x38 && msg.codeY < 0x69) {
        strcpy(gText, cCastleInfo[(msg.codeY - 0x39) / 8]);
    } else if (msg.codeY >= 0x11 && msg.codeY <= 0x17) {
        int dwelling = gpTownManager->currentDwellingIDOff[msg.codeY - 0x11];
        if (gpTownManager->currTown->HasBuilding(DWELLING_0_ID + dwelling, true)) {
            sprintf(gText, "%s %s", (*GameText)[GENERAL_TEXT_RECRUIT_TITLE],
                    GetArmyName(
                        gDwellingType[gpTownManager->currTown->townType]
                                      [gpTownManager->currentDwellingIDOff[
                                           msg.codeY - 0x11]],
                        2));
        } else {
            strcpy(gText, "");
        }
    } else {
        switch (msg.codeY) {
        case TResourceDisplay::WOOD_ICON_ID:
        case TResourceDisplay::MERCURY_ICON_ID:
        case TResourceDisplay::ORE_ICON_ID:
        case TResourceDisplay::SULFUR_ICON_ID:
        case TResourceDisplay::CRYSTAL_ICON_ID:
        case TResourceDisplay::GEMS_ICON_ID:
        case TResourceDisplay::GOLD_ICON_ID:
            strcpy(gText,
                   gAdventureWindowHelp[
                       g_resourceHelpIndices[msg.codeY - TResourceDisplay::WOOD_ICON_ID]].Rollover);
            break;
        case TResourceDisplay::WOOD_ID:
        case TResourceDisplay::MERCURY_ID:
        case TResourceDisplay::ORE_ID:
        case TResourceDisplay::SULFUR_ID:
        case TResourceDisplay::CRYSTAL_ID:
        case TResourceDisplay::GEMS_ID:
        case TResourceDisplay::GOLD_ID:
        case TResourceDisplay::DAY_ID:
            strcpy(gText,
                   gAdventureWindowHelp[
                       g_resourceHelpIndices[msg.codeY - TResourceDisplay::WOOD_ID]].Rollover);
            break;
        case DIALOG_RETURN_CLOSE:
            sprintf(gText, cCastleInfo[6], gNeutralBuildingNames[castleType]);
            break;
        default:
            strcpy(gText, "");
            break;
        }
    }

    ShowText();
}

// One dwelling row's buy button. `i` is the fort page's ROW, and the
// dwelling it currently shows is the manager's own column byte; the row
// does nothing at all unless that dwelling is active in the town.
// The dialog is built on the heap, run modally through the executive and
// freed with a plain operator delete, and then the page's resource bar and
// this row's growth count are refreshed.
VA(0x005dce50, 0x126)
DC_ADDRESS(0x17f6e8, 0x130)
MAC_ADDRESS(0x1e0f00, 0x148)  // anchor-callee(recruitUnit ctor 0x551560) + arity
OD_ADDRESS(0x6fcff0, 0x154)
DC_LOC(8833, 16)
void TCastleWindow::Recruit(int i)
{
    int dwelling = gpTownManager->currentDwellingIDOff[i];
    if (gpTownManager->currTown->HasBuilding(DWELLING_0_ID + dwelling, true)) {
        g_buyCreatureWindow = new recruitUnit(gpTownManager->currTown, dwelling, 1);
        if (!g_buyCreatureWindow)
            MemError();
        gpExec->DoDialog(g_buyCreatureWindow);
        delete g_buyCreatureWindow;
        CastleBank->Update(true, true);
        sprintf(gText, "%s %d", (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE_LABEL],
                gpTownManager->currTown->population[dwelling]);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, i + 0x21,
                         reinterpret_cast<int>(gText));
    }
}

// The fort page's handler, slot 9 of vtable 0x6439bc. Three jobs: the
// rollover line, the row clicks, and the dwelling animations.

VA(0x005dcf80, 0x401)
DC_ADDRESS(0x17f818, 0x4f0)
MAC_ADDRESS(0x1e1048, 0x538)  // anchor-vtable 0x6439bc slot 9 + arity
DC_LOC(8851, 213)
int TCastleWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        if (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            switch (msg.codeY) {
            case ROW_FRAME_ID:
            case ROW_FRAME_ID + 1:
            case ROW_FRAME_ID + 2:
            case ROW_FRAME_ID + 3:
            case ROW_FRAME_ID + 4:
            case ROW_FRAME_ID + 5:
            case ROW_FRAME_ID + 6:
                Recruit(msg.codeY - ROW_FRAME_ID);
                break;

            case ROW_STAT_LABEL_1_ID:
            case ROW_STAT_LABEL_1_ID + 1:
            case ROW_STAT_LABEL_1_ID + 2:
            case ROW_STAT_LABEL_1_ID + 3:
            case ROW_STAT_LABEL_1_ID + 4:
            case ROW_STAT_LABEL_1_ID + 5:
            case ROW_STAT_LABEL_1_ID + 6:
                Recruit(msg.codeY - ROW_STAT_LABEL_1_ID);
                break;

            case ROW_STAT_LABEL_2_ID:
            case ROW_STAT_LABEL_2_ID + 1:
            case ROW_STAT_LABEL_2_ID + 2:
            case ROW_STAT_LABEL_2_ID + 3:
            case ROW_STAT_LABEL_2_ID + 4:
            case ROW_STAT_LABEL_2_ID + 5:
            case ROW_STAT_LABEL_2_ID + 6:
                Recruit(msg.codeY - ROW_STAT_LABEL_2_ID);
                break;

            case ROW_STAT_LABEL_3_ID:
            case ROW_STAT_LABEL_3_ID + 1:
            case ROW_STAT_LABEL_3_ID + 2:
            case ROW_STAT_LABEL_3_ID + 3:
            case ROW_STAT_LABEL_3_ID + 4:
            case ROW_STAT_LABEL_3_ID + 5:
            case ROW_STAT_LABEL_3_ID + 6:
                Recruit(msg.codeY - ROW_STAT_LABEL_3_ID);
                break;

            case ROW_STAT_LABEL_4_ID:
            case ROW_STAT_LABEL_4_ID + 1:
            case ROW_STAT_LABEL_4_ID + 2:
            case ROW_STAT_LABEL_4_ID + 3:
            case ROW_STAT_LABEL_4_ID + 4:
            case ROW_STAT_LABEL_4_ID + 5:
            case ROW_STAT_LABEL_4_ID + 6:
                Recruit(msg.codeY - ROW_STAT_LABEL_4_ID);
                break;

            case ROW_STAT_LABEL_5_ID:
            case ROW_STAT_LABEL_5_ID + 1:
            case ROW_STAT_LABEL_5_ID + 2:
            case ROW_STAT_LABEL_5_ID + 3:
            case ROW_STAT_LABEL_5_ID + 4:
            case ROW_STAT_LABEL_5_ID + 5:
            case ROW_STAT_LABEL_5_ID + 6:
                Recruit(msg.codeY - ROW_STAT_LABEL_5_ID);
                break;

            case ROW_STAT_LABEL_6_ID:
            case ROW_STAT_LABEL_6_ID + 1:
            case ROW_STAT_LABEL_6_ID + 2:
            case ROW_STAT_LABEL_6_ID + 3:
            case ROW_STAT_LABEL_6_ID + 4:
            case ROW_STAT_LABEL_6_ID + 5:
            case ROW_STAT_LABEL_6_ID + 6:
                Recruit(msg.codeY - ROW_STAT_LABEL_6_ID);
                break;

            case ROW_FRAME_ID + ROW_SUMMONING_OFFSET:
            case ROW_STAT_LABEL_1_ID + ROW_SUMMONING_OFFSET:
            case ROW_STAT_LABEL_2_ID + ROW_SUMMONING_OFFSET:
            case ROW_STAT_LABEL_3_ID + ROW_SUMMONING_OFFSET:
            case ROW_STAT_LABEL_4_ID + ROW_SUMMONING_OFFSET:
            case ROW_STAT_LABEL_5_ID + ROW_SUMMONING_OFFSET:
            case ROW_STAT_LABEL_6_ID + ROW_SUMMONING_OFFSET:
                g_buyCreatureWindow = new recruitUnit(
                    &gpTownManager->currTown->get_army(), true,
                    gpTownManager->currTown->summoningType,
                    &gpTownManager->currTown->summoningPopulation,
                    eCreatureNone, NULL, eCreatureNone, NULL, eCreatureNone, NULL);
                if (!g_buyCreatureWindow)
                    MemError();
                gpExec->DoDialog(g_buyCreatureWindow);
                delete g_buyCreatureWindow;
                CastleBank->Update(true, true);
                sprintf(gText, "%s %d", (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE_LABEL],
                        gpTownManager->currTown->summoningPopulation);
                BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                 0x28, reinterpret_cast<int>(gText));
                break;

            case TResourceDisplay::WOOD_ICON_ID:
            case TResourceDisplay::MERCURY_ICON_ID:
            case TResourceDisplay::ORE_ICON_ID:
            case TResourceDisplay::SULFUR_ICON_ID:
            case TResourceDisplay::CRYSTAL_ICON_ID:
            case TResourceDisplay::GEMS_ICON_ID:
            case TResourceDisplay::GOLD_ICON_ID:
                strcpy(gText, gAdventureWindowHelp[
                           g_resourceHelpIndices[
                               msg.codeY - TResourceDisplay::WOOD_ICON_ID]].RightClick);
                if (msg.codeX == widget::WIDGET_RIGHT_SELECT)
                    NormalDialog(gText, NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1,
                        0, -1, 0, -1, 0);
                else
                    NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                        -1, 0, -1, 0, -1, 0);
                break;

            case TResourceDisplay::WOOD_ID:
            case TResourceDisplay::MERCURY_ID:
            case TResourceDisplay::ORE_ID:
            case TResourceDisplay::SULFUR_ID:
            case TResourceDisplay::CRYSTAL_ID:
            case TResourceDisplay::GEMS_ID:
            case TResourceDisplay::GOLD_ID:
            case TResourceDisplay::DAY_ID:
                strcpy(gText, gAdventureWindowHelp[
                           g_resourceHelpIndices[
                               msg.codeY - TResourceDisplay::WOOD_ID]].RightClick);
                if (msg.codeX == widget::WIDGET_RIGHT_SELECT)
                    NormalDialog(gText, NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1,
                        0, -1, 0, -1, 0);
                else
                    NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                        -1, 0, -1, 0, -1, 0);
                break;
            }
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY == gpTownManager->lastHover
            && msg.qualifier == gpTownManager->lastQualifier)
            return 1;
        gpTownManager->lastHover = msg.codeY;
        gpTownManager->lastQualifier = msg.qualifier;
        SetRolloverText(msg);
        return 1;
    }

    int i;
    unsigned long now = GameTime::Get();
    if (static_cast<long>(now - glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT]) >= 0) {
        long elapsed = now - glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT];
        glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] +=
            max(100, elapsed);
        for (i = 0; i < TOWN_DWELLING_COUNT; i++)
            SpriteWidget[i]->NextRandomFrame();
        if (use8)
            SpriteWidget[TOWN_DWELLING_COUNT]->NextRandomFrame();
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    }
    return 1;
}

// E:\gamedcs\townmgr.cpp:9067
// The fort page, filled in one pass. Every line of it is broadcast to the
// page rather than written through the manager, which is why the window
// arrives as an argument even though the manager owns the town.

// The first loop settles which dwelling each of the seven rows SHOWS -
// the upgrade when the town has built it, the base otherwise - and parks
// that id in the manager's own column byte, where ::Recruit and the two
// loops below all read it again. The second fills each row's three text
// lines; the third copies the row creature's whole traits record onto the
// stack and prints the six stat columns out of it. The summoning portal
// is the eighth row, and it is fixed: its codes are exactly the seven-row
// ones at i == 7 - except the growth column, which the portal has none of.
// DC 9118/9170 test the built dwelling through town::HasBuilding and
// 9127/9140 name each row through GetArmyName(type, 2); retail expands both.
// The row bases are const shorts (DC names BUILDING_ICON_ID, the first; the
// other names are ours) and the damage suffix is DC's cTemp.
// Dead in retail (never read; SoD 3.1 /Od 0x6fd850, unconfirmed in
// Complete): CREATURE_ID, 0x11, the base nothing here reads.
// SoD 3.1 /Od 0x6fd850 form: the bases' order and the text sent straight
// to BroadcastMessage.

VA(0x005dd390, 0x67E)
DC_ADDRESS(0x17fd08, 0x4fa)
MAC_ADDRESS(0x1e1580, 0x6c4)  // anchor-bracket + arity + townManager thiscall
OD_ADDRESS(0x6fd850, 0x689)
DC_LOC(9067, 136)
void townManager::SetupWell(TCastleWindow* wellWin)
{
    const short BUILDING_ICON_ID = 1;
    const short BUILDING_NAME_ID = 9;
    const short CREATURE_ID = 0x11;
    const short CREATURE_NAME_ID = 0x19;
    const short AVAILABLE_ID = 0x21;
    const short ATTACK_ID = 0x29;
    const short DEFENSE_ID = 0x31;
    const short DAMAGE_ID = 0x69;
    const short HEALTH_ID = 0x71;
    const short SPEED_ID = 0x79;
    const short GROWTH_ID = 0x81;
    message msg;

    castleOpen = 1;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    wellWin->BroadcastMessage(msg);

    int i;
    for (i = 0; i < TOWN_DWELLING_COUNT; i++) {
        if (currTown->HasBuilding(DWELLING_0_ID + TOWN_DWELLING_COUNT + i, true))
            currentDwellingIDOff[i] = i + TOWN_DWELLING_COUNT;
        else
            currentDwellingIDOff[i] = i;
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = i + BUILDING_ICON_ID;
        msg.extra = DWELLING_0_ID + currentDwellingIDOff[i];
        wellWin->BroadcastMessage(msg);
    }

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    for (i = 0; i < TOWN_DWELLING_COUNT; i++) {
        sprintf(gText, GetBuildingName(currTown->townType,
                                       DWELLING_0_ID + currentDwellingIDOff[i]));
        msg.codeY = i + BUILDING_NAME_ID;
        msg.extra = reinterpret_cast<int>(gText);
        wellWin->BroadcastMessage(msg);
        if (currTown->HasBuilding(DWELLING_0_ID + currentDwellingIDOff[i], true)) {
            sprintf(gText, "%s %d", (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE_LABEL],
                    currTown->population[currentDwellingIDOff[i]]);
            msg.codeY = i + AVAILABLE_ID;
            msg.extra = reinterpret_cast<int>(gText);
            wellWin->BroadcastMessage(msg);
        }
        msg.codeY = i + CREATURE_NAME_ID;
        strcpy(gText,
               GetArmyName(gDwellingType[currTown->townType]
                                         [currentDwellingIDOff[i]],
                           2));
        msg.extra = reinterpret_cast<int>(gText);
        wellWin->BroadcastMessage(msg);
    }

    if (wellWin->use8) {
        sprintf(gText, "%s %d", (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE_LABEL],
                gpTownManager->currTown->summoningPopulation);
        msg.codeY = AVAILABLE_ID + 7;
        msg.extra = reinterpret_cast<int>(gText);
        wellWin->BroadcastMessage(msg);

        msg.codeY = CREATURE_NAME_ID + 7;
        strcpy(gText,
               GetArmyName(gpTownManager->currTown->summoningType, 2));
        msg.extra = reinterpret_cast<int>(gText);
        wellWin->BroadcastMessage(msg);
    }

    char cTemp[40];
    for (i = 0; i < TOWN_DWELLING_COUNT; i++) {
        TCreatureTypeTraits sMonInfo =
            akCreatureTypeTraits[gDwellingType[currTown->townType][currentDwellingIDOff[i]]];
        sprintf(gText, "%d", sMonInfo.attackSkill);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  i + ATTACK_ID, reinterpret_cast<int>(gText));
        sprintf(gText, "%d", sMonInfo.defenseSkill);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  i + DEFENSE_ID, reinterpret_cast<int>(gText));
        sprintf(gText, "%d", sMonInfo.damageLowBound);
        if (sMonInfo.damageLowBound != sMonInfo.damageHighBound) {
            sprintf(cTemp, "-%d", sMonInfo.damageHighBound);
            strcat(gText, cTemp);
        }
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  i + DAMAGE_ID, reinterpret_cast<int>(gText));
        sprintf(gText, "%d", sMonInfo.hitPoints);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  i + HEALTH_ID, reinterpret_cast<int>(gText));
        sprintf(gText, "%d", sMonInfo.speed);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  i + SPEED_ID, reinterpret_cast<int>(gText));
        if (currTown->HasBuilding(DWELLING_0_ID + currentDwellingIDOff[i], true)) {
            int growth = currTown->get_growth_rate(currentDwellingIDOff[i]);
            sprintf(gText, "%d", growth);
            wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                      i + GROWTH_ID, reinterpret_cast<int>(gText));
        }
    }

    if (wellWin->use8) {
        TCreatureTypeTraits sMonInfo =
            akCreatureTypeTraits[gpTownManager->currTown->summoningType];
        sprintf(gText, "%d", sMonInfo.attackSkill);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  ATTACK_ID + 7, reinterpret_cast<int>(gText));
        sprintf(gText, "%d", sMonInfo.defenseSkill);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  DEFENSE_ID + 7, reinterpret_cast<int>(gText));
        sprintf(gText, "%d", sMonInfo.damageLowBound);
        if (sMonInfo.damageLowBound != sMonInfo.damageHighBound) {
            sprintf(cTemp, "-%d", sMonInfo.damageHighBound);
            strcat(gText, cTemp);
        }
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  DAMAGE_ID + 7, reinterpret_cast<int>(gText));
        sprintf(gText, "%d", sMonInfo.hitPoints);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  HEALTH_ID + 7, reinterpret_cast<int>(gText));
        sprintf(gText, "%d", sMonInfo.speed);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  SPEED_ID + 7, reinterpret_cast<int>(gText));
    }
}

// The scoreboard builder: per category a rank row of player flags
// (ties grouped side by side out of the two [8][8] layout tables the
// head spells member by member), then per alive player the crest
// column, the strongest hero's portrait and four primary-skill cells,
// the personality line, and the best creature across every town and
// hero army - each band gated on the guild count. The two layout
// tables and every coordinate below are read straight out of the
// retail image; the guild-count -> category-count ladder is the
// 9/8/6/4/2 else-if chain whose last arm VC6 lowers to sbb.

// DC records value/index, msg and the best-hero/creature workspace at
// procedure scope; retain those lifetimes across the category/player passes.
// DC also records i/index2 at procedure scope. Reuse the signed indices across
// town and hero scans: Mac 0x1e2a9c/0x1e2ac0 and Windows both use signed bounds.
// Rank grouping uses native signed game::numPlayers: retail movsx and Mac
// 0x1e1e4c/0x1e1e7c extsb agree with DC primitive 0x10. Correcting the
// canonical field gives 94.807236%; local signed casts instead gave 93.30%.
// The player-column index is signed: DC int locals, Mac 0x1e2d34 cmpwi/blt,
// and retail cmp/jl. Restoring int replaces the candidate jb (94.84%).
// DC line 9335 and Mac 0x1e1e38/0x1e2018 retain an eight-column rank loop;
// DC line 9345 and Mac 0x1e1e6c..0x1e1ec8 advance the shared tie endpoint.
// The x coordinate is derived before drawing the group (Mac 0x1e1ecc),
// rather than maintained as the source loop bound. This complete model gives
// 95.02932%; reassociating x into flagPosX + 66*rank + 0x103 gives 94.27137%.
// DC 9289..9298 write the ladder's last arm as `else if (== 2) 4; else 2`,
// not a ternary; VC6 still emits retail's sbb (95.66 -> 95.75%). DC 9376..
// 9382 and 9588 walk one player index (no separate `who` copy) and bump it
// as the body's last statement; DC 9389/9427/9500/9520 gate each guild band
// at body level (depth 3/4 scopes) and jump straight to that increment, so
// the bands are `goto nextPlayer` early-outs rather than nested ifs
// (nested 96.69%, `continue` with the bump in the for-increment 98.32%,
// goto 98.91%). The best hero resets inside the first gate (DC B80). DC 9414/
// 9415 and retail load the portrait byte before operator new: a portrait
// local, not a hero pointer (96.30%). DC 9398/9530/9550 fold the id loads
// into the GetHero/GetTown calls (byte-flat). Retail broadcasts the crest as
// WIDGET_SET_IMAGE (11), as DC 9387 does.
// 2026-12-06 (98.34 -> 100): the root cost alone decides the rest. Retail
// expands vector<widget*>::size in the rank loop's insert and, in the last
// push_back's insert, the realloc path's _Ufill construct, while calling the
// in-place path's _Ucopy construct; the call counts agree at cb 3375 but the
// positions only at cb 3419..3455 (replay), where every byte agrees.
// 2026-12-14: the body is now the /Od build's (0x6fe080): fourteen local
// short constants, the counters, value/index, msg and the best-hero and
// best-monster locals declared at entry ahead of the two layout tables and
// a dead copy of the constructor's strip x positions, one counter reused
// across the rank and player loops, the best hero copied into h for the
// skill rows, the portrait read through its own hero and int locals, the
// crest sent straight to BroadcastMessage. That puts the root at cb 3405
// (98.15%; the state oracle finds every traced inline decision already
// retail's).
// FLAGGED FOR CLEANUP (accepted for 100%, 2026-12-14): the three
// HOMM3_RELEASE_VERIFY checks in this function (the guild count, a living
// player, the rank group size), down from eleven. They emit nothing at /Od
// and leave its register rotation alone, unlike the old flag-index check
// inside the rank insert loop, which moved the /Od registers by one step.
// Residual (98.91%, before 2026-12-06): the last push_back's insert keeps one _Construct call
// retail expands; the inline replay puts the root at cb 3324 against
// retail's 3357..3444. Passing gText directly as DC 9387 does is flat.
// Keep retained text getters.
// 2026-11-29: the layout tables with their zero tails left implicit (a
// lighter initializer) change the fill code: 81.43%.
// CUR 98.91 -> 98.34%: 894b545ab's if/return getPrimarySkill costs more to inline.
// The solver now wants this root 55..142 units heavier, getPrimarySkill at
// cb 41..59 or game::GetHero at 40 or less. A scope-depth audit of DC
// 9284..9589 finds one brace difference only (the dead-player count at
// 9302/9303 is an unbraced loop body, applied: 2 units lighter, byte-flat);
// every other arm and loop body already has DC's braces, and i/index2 are
// DC's procedure-scope counters. DC statements with no retail code: the
// member clears at 9207..9212 and 9315..9322 and the byte flags at 9432,
// 9518, 9570 and 9591. DC calls no player or hero accessor here that the
// source reads as a field. getHero's else arm is needed by other callers.
// Mac 0x1e2288 calls vector operator[] for the primary-skill caption where
// GetText leaves data(); the subscript spelling is byte-flat.
// 2026-12-06 solver (root cb 3320): retail's calls need this root at
// 3369..3456, or hero::GetPrimarySkill 25..46 tuples lighter (cb 87 now),
// or GetPrimarySkill at 84 with game::GetHero at 39 (45 now). The Dreamcast
// statements without retail code are stores to console-only window members
// (9207..9212, 9315..9322, 9432, 9518, 9570, 9591), not candidates.
// Measured header forms (masked rows against retail, 62 now): GetPrimarySkill
// reading stats[skill] once into a signed char local gives retail's size
// and the first insert's size() call (41 rows) but the last push_back's
// _Construct stays a call; an int local, an else-if chain, and GetHero
// without its else, as a ternary or with the test inverted do not help.
// None was built against the other includers, so none is adopted.
VA(0x005dda10, 0x145F)
DC_ADDRESS(0x180204, 0xeaa)
MAC_ADDRESS(0x1e1c44, 0x1140)  // order-map(SetupWell 0x5dd390 .. GetCategoryStats 0x5dee70) + anchor-callee(GetNumThievesGuilds/GetLocalPlayerGamePos) + arity(ret 4)
DC_LOC(9206, 389)
void TThievesGuildWindow::SetupThievesGuild(int iThievesGuilds)
{
    // The /Od SoD 3.1 body (0x6fe080) opens by storing fourteen shorts:
    // local layout constants, most of them folded into the code below
    // (DC names SetupWell's like constants in capitals). Their names are
    // inferred.
    const short FIRST_COLUMN_X = 284;
    const short COLUMN_WIDTH = 66;
    const short FIRST_ROW_Y = 40;
    const short ROW_HEIGHT = 32;
    const short FLAG_WIDTH = 15;
    const short FLAG_HEIGHT = 20;
    const short COLUMN_HEIGHT = 60;
    const short RANK_STRIP_ID = 700;
    const short RANK_FLAG_ID = 800;
    const short PLAYER_CREST_ID = 900;
    const short HERO_ROW_Y = 360;
    const short SKILL_ROW_Y = 396;
    const short PERSONALITY_ROW_Y = 452;
    const short CREATURE_ROW_Y = 478;
    int category;
    int i;
    int playerIndex;
    int j;
    int index2;
    long value[kNumPlayers];
    signed char index[kNumPlayers];
    // DC line 9243 constructs the original `msg` before the player/stat
    // passes; nothing reads it.
    message msg;
    int numStats;
    hero* iBestHero;
    int iBestHeroValue;
    long strength;
    int iBestMonster;
    int iBestMonsterValue;
    hero* h;
    town* t;
    int flagPosX[kNumPlayers][kNumPlayers] = {
        { 18, 0, 0, 0, 0, 0, 0, 0 },
        { 12, 24, 0, 0, 0, 0, 0, 0 },
        { 6, 18, 30, 0, 0, 0, 0, 0 },
        { 0, 12, 24, 36, 0, 0, 0, 0 },
        { 0, 12, 24, 36, 18, 0, 0, 0 },
        { 0, 12, 24, 36, 18, 30, 0, 0 },
        { 0, 12, 24, 36, 6, 18, 30, 0 },
        { 0, 12, 24, 36, 6, 18, 30, 42 }
    };
    int flagPosY[kNumPlayers][kNumPlayers] = {
        { 1, 0, 0, 0, 0, 0, 0, 0 },
        { 1, 1, 0, 0, 0, 0, 0, 0 },
        { 1, 1, 1, 0, 0, 0, 0, 0 },
        { 1, 1, 1, 1, 0, 0, 0, 0 },
        { 1, 1, 1, 1, 5, 0, 0, 0 },
        { 1, 1, 1, 1, 5, 5, 0, 0 },
        { 1, 1, 1, 1, 5, 5, 5, 0 },
        { 1, 1, 1, 1, 5, 5, 5, 5 }
    };
    // Dead in retail (never read; SoD 3.1 /Od 0x6fe603, unconfirmed in
    // Complete): the rank strips' x positions, as the constructor lays
    // them out.
    int stripX[TTownScreenWindow::GUILD_PLAYER_COLUMNS - 1] = {
        317, 383, 449, 515, 581, 647, 713
    };

    int gamePos = gpGame->GetLocalPlayerGamePos();
    if (iThievesGuilds == -1)
        iThievesGuilds = gpGame->GetNumThievesGuilds(gamePos);
    HOMM3_RELEASE_VERIFY(iThievesGuilds >= 0);

    if (iThievesGuilds >= TTownScreenWindow::GUILD_COUNT_5)
        numStats = 9;
    else if (iThievesGuilds == TTownScreenWindow::GUILD_COUNT_4)
        numStats = 8;
    else if (iThievesGuilds == TTownScreenWindow::GUILD_COUNT_3)
        numStats = 6;
    else if (iThievesGuilds == TTownScreenWindow::GUILD_COUNT_2)
        numStats = 4;
    else
        numStats = 2;

    int numDeadPlayers = 0;
    for (i = 0; i < kNumPlayers; i++)
        if (gpGame->playerDead[i])
            numDeadPlayers++;
    HOMM3_RELEASE_VERIFY(numDeadPlayers < kNumPlayers);

    for (i = kNumPlayers - numDeadPlayers - 1; i < kNumPlayers - 1; i++)
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                         i + RANK_STRIP_ID, widget::WIDGET_DRAWN);
    for (i = kNumPlayers - numDeadPlayers; i < kNumPlayers; i++) {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                         i + RANK_FLAG_ID, widget::WIDGET_DRAWN);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                         i + PLAYER_CREST_ID, widget::WIDGET_DRAWN);
    }

    for (category = 0; category < numStats; category++) {
        GetCategoryStats(category, value, index);
        SortStats(value, index);

        int startIndex = 0;
        int last = 0;
        for (playerIndex = 0; playerIndex < kNumPlayers; playerIndex++) {
            if (startIndex
                == gpGame->numPlayers - numDeadPlayers)
                break;
            int group = 1;
            while (last + 1 < gpGame->numPlayers
                   && value[last + 1] == value[last]
                   && !gpGame->playerDead[index[last + 1]]) {
                group++;
                last++;
            }
            int columnX = playerIndex * COLUMN_WIDTH + 259;
            HOMM3_RELEASE_VERIFY(group >= 1 && group <= kNumPlayers);
            for (i = startIndex; i <= last; i++) {
                Widgets.push_back(new iconWidget(
                    columnX + flagPosX[group - 1][i - startIndex],
                    category * ROW_HEIGHT + flagPosY[group - 1][i - startIndex]
                        + FIRST_ROW_Y,
                    FLAG_WIDTH, FLAG_HEIGHT, -1,
                    DATA_COMPGEN(0x00660d18, itgFlagsSprite, "itgflags.def"),
                    index[i], 0, false, 0, 0x10));
                AddWidget(Widgets.back(), -1);
            }
            last++;
            startIndex = last;
        }
    }

    playerIndex = 0;
    for (i = 0; i < kNumPlayers; i++) {
        while (playerIndex < kNumPlayers && gpGame->playerDead[playerIndex])
            playerIndex++;
        if (playerIndex == TTownScreenWindow::GUILD_PLAYER_COLUMNS)
            break;

        m_owners[i] = playerIndex;
        strcpy(gText, g_playerCrestNames[playerIndex]);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_IMAGE,
                         i + PLAYER_CREST_ID, reinterpret_cast<int>(gText));

        if (iThievesGuilds < 1)
            goto nextPlayer;
        iBestHero = NULL;
        iBestHeroValue = 0;
        for (j = 0; j < gpGame->player[playerIndex].numHeroes; j++) {
            h = gpGame->GetHero(gpGame->player[playerIndex].heroes[j]);
            strength = AI_approximate_strength(h);
            if (strength > iBestHeroValue) {
                iBestHeroValue = strength;
                iBestHero = h;
            }
        }
        if (iBestHero) {
            g_guildBestHeroIndex[i] = iBestHero->id;
            // DC 9413/9414 re-fetch the hero by the recorded id before
            // reading its portrait.
            hero* bestHero = gpGame->GetHero(g_guildBestHeroIndex[i]);
            int portrait = bestHero->portrait;
            Widgets.push_back(new bitmapBorder(
                i * COLUMN_WIDTH + 260, HERO_ROW_Y, 48, 32,
                i + HERO_P0,
                akHeroTraits[portrait].m_small_portrait_name,
                0x800));
            AddWidget(Widgets.back(), -1);
        }
        if (iThievesGuilds < 2)
            goto nextPlayer;
        if (iBestHero) {
            h = iBestHero;
            Widgets.push_back(new textWidget(
                i * COLUMN_WIDTH + 258, SKILL_ROW_Y, 53, 44,
                (*GameText)[GENERAL_TEXT_PRIMARY_SKILL_ABBREVIATIONS],
                DATA_COMPGEN(0x00660cb4, tinyFontName, "tiny.fnt"),
                font::PRIMARY, -1, 0, 0, 8));
            AddWidget(Widgets.back(), -1);

            sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                    h->GetPrimarySkill(ePriSkillAttack));
            Widgets.push_back(new textWidget(
                i * COLUMN_WIDTH + 258, SKILL_ROW_Y, 53, 20, gText,
                DATA_COMPGEN(0x00660cb4, tinyFontName, "tiny.fnt"),
                font::PRIMARY, i + BEST_HERO_ATTACK_P0, 2, 0, 8));
            AddWidget(Widgets.back(), -1);

            sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                    h->GetPrimarySkill(ePriSkillDefense));
            Widgets.push_back(new textWidget(
                i * COLUMN_WIDTH + 258, 407, 53, 20, gText,
                DATA_COMPGEN(0x00660cb4, tinyFontName, "tiny.fnt"),
                font::PRIMARY, i + BEST_HERO_DEFENSE_P0, 2, 0, 8));
            AddWidget(Widgets.back(), -1);

            sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                    h->GetPrimarySkill(ePriSkillPower));
            Widgets.push_back(new textWidget(
                i * COLUMN_WIDTH + 258, 418, 53, 20, gText,
                DATA_COMPGEN(0x00660cb4, tinyFontName, "tiny.fnt"),
                font::PRIMARY, i + BEST_HERO_POWER_P0, 2, 0, 8));
            AddWidget(Widgets.back(), -1);

            sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                    h->GetPrimarySkill(ePriSkillKnowledge));
            Widgets.push_back(new textWidget(
                i * COLUMN_WIDTH + 258, 429, 53, 20, gText,
                DATA_COMPGEN(0x00660cb4, tinyFontName, "tiny.fnt"),
                font::PRIMARY, i + BEST_HERO_KNOWLEDGE_P0, 2, 0, 8));
            AddWidget(Widgets.back(), -1);
        }
        if (iThievesGuilds < TTownScreenWindow::GUILD_COUNT_3)
            goto nextPlayer;
        strcpy(gText,
               cPersonality[gpGame->player[playerIndex].personality]);
        Widgets.push_back(new textWidget(
            i * COLUMN_WIDTH + 251, PERSONALITY_ROW_Y, 66, 20, gText,
            DATA_COMPGEN(0x0065f2f8, combatChatSmallFont,
                         "smalfont.fnt"),
            font::PRIMARY, -1, 1, 0, 8));
        AddWidget(Widgets.back(), -1);
        if (iThievesGuilds < TTownScreenWindow::GUILD_COUNT_4)
            goto nextPlayer;
        iBestMonster = -1;
        iBestMonsterValue = 0;
        for (j = 0; j < gpGame->player[playerIndex].numTowns; j++) {
            t = gpGame->GetTown(gpGame->player[playerIndex].towns[j]);
            for (index2 = 0; index2 < armyGroup::ARMY_GROUP_SLOT_COUNT; index2++) {
                if (t->get_army().armies[index2] != eCreatureNone
                    && t->get_army().numTroops[index2] > 0
                    && akCreatureTypeTraits[t->get_army().armies[index2]]
                               .AI_value
                           > iBestMonsterValue) {
                    iBestMonster = t->get_army().armies[index2];
                    iBestMonsterValue = akCreatureTypeTraits[
                        t->get_army().armies[index2]].AI_value;
                    g_guildBestCreatureStacks[i] = t->get_army();
                    g_guildBestStackIndices[i] = index2;
                }
            }
        }
        for (j = 0; j < gpGame->player[playerIndex].numHeroes; j++) {
            h = gpGame->GetHero(gpGame->player[playerIndex].heroes[j]);
            for (index2 = 0; index2 < armyGroup::ARMY_GROUP_SLOT_COUNT; index2++) {
                if (h->heroArmy.armies[index2] != eCreatureNone
                    && h->heroArmy.numTroops[index2] > 0
                    && akCreatureTypeTraits[h->heroArmy.armies[index2]]
                               .AI_value
                           > iBestMonsterValue) {
                    iBestMonster = h->heroArmy.armies[index2];
                    iBestMonsterValue = akCreatureTypeTraits[
                        h->heroArmy.armies[index2]].AI_value;
                    g_guildBestCreatureStacks[i] = h->heroArmy;
                    g_guildBestStackIndices[i] = index2;
                }
            }
        }
        if (iBestMonster != -1) {
            Widgets.push_back(new iconWidget(
                i * COLUMN_WIDTH + 255, CREATURE_ROW_Y, 58, 64,
                i + CREATURE_P0,
                DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                             "twcrport.def"),
                iBestMonster + 2, 2, false, 0, 0x11));
            AddWidget(Widgets.back(), -1);
        }
    nextPlayer:
        playerIndex++;
    }

    m_resourceDisplay = new TResourceDisplay(this, true);
    m_resourceDisplay->Update(false, false);
}

// 0x4baba0 (claimed in src/Game/game.cpp), which has no header declaration of
// its own; this is the file-local fallback the header discipline allows.
int GetNumObelisks(int whichPlayer);

VA(0x005dee70, 0x2F0)
DC_ADDRESS(0x1810b0, 0x29e)
MAC_ADDRESS(0x1e2d84, 0x3e0)
DC_LOC(9597, 93)
void GetCategoryStats(int whichCat, long value[], signed char index[])
{
    int i;
    int j;
    int k;
    hero* thisHero;
    long total;
    long strength;
    town* thisTown;

    for (i = 0; i < gpGame->numPlayers; i++) {
        total = 0;
        index[i] = static_cast<signed char>(i);
        if (gpGame->playerDead[i]) {
            value[i] = -1;
        } else {
            switch (whichCat) {
            case TG_STAT_TOWNS:
                for (j = 0; j < gpGame->townPool.size(); j++) {
                    if (gpGame->townPool[j].playerOwner == i)
                        total++;
                }
                value[i] = total;
                break;
            case TG_STAT_HEROES:
                value[i] = gpGame->player[i].numHeroes;
                break;
            case TG_STAT_GOLD:
                value[i] = gpGame->player[i].resources[GOLD];
                break;
            case TG_STAT_WOOD_ORE:
                value[i] = gpGame->player[i].resources[WOOD]
                         + gpGame->player[i].resources[ORE];
                break;
            case TG_STAT_RARE_RESOURCES:
                value[i] = gpGame->player[i].resources[GEMS]
                         + gpGame->player[i].resources[CRYSTAL]
                         + gpGame->player[i].resources[SULFUR]
                         + gpGame->player[i].resources[MERCURY];
                break;
            case TG_STAT_OBELISKS:
                value[i] = GetNumObelisks(i);
                break;
            case TG_STAT_ARTIFACTS:
                value[i] = 0;
                for (j = 0; j < gpGame->player[i].numHeroes; j++) {
                    thisHero = gpGame->GetHero(gpGame->player[i].heroes[j]);
                    value[i] += thisHero->get_number_in_backpack(true)
                              + thisHero->get_equipped_artifacts(true);
                }
                break;
            case TG_STAT_ARMY_STRENGTH:
                strength = 0;
                for (k = 0; k < gpGame->player[i].numHeroes; k++) {
                    thisHero = gpGame->GetHero(gpGame->player[i].heroes[k]);
                    strength += AI_approximate_strength(thisHero);
                }
                for (k = 0; k < gpGame->player[i].numTowns; k++) {
                    thisTown = gpGame->GetTown(gpGame->player[i].towns[k]);
                    if (thisTown->HasGarrison())
                        strength += AI_approximate_strength(NULL, thisTown->get_army());
                }
                value[i] = strength;
                break;
            case TG_STAT_INCOME:
                value[i] = gpGame->ComputeDailyGold(i, true);
                break;
            }
        }
    }
}

// The compiland's last row: an in-place descending selection sort over a
// value/index pair, the tail of the thieves-guild statistics build.
VA(0x005df160, 0x9F)
DC_ADDRESS(0x181350, 0xb4)
MAC_ADDRESS(0x1e3164, 0xa4)
OD_ADDRESS(0x6fffa0, 0xd0)
DC_LOC(9698, 24)
void SortStats(long value[], signed char index[])
{
    int j;
    int i;
    for (i = 0; i < gpGame->numPlayers - 1; ++i) {
        for (j = i + 1; j < gpGame->numPlayers; ++j) {
            if (value[j] > value[i]) {
                long swapValue = value[i];
                value[i] = value[j];
                value[j] = swapValue;
                int swapIndex = index[i];
                index[i] = index[j];
                index[j] = swapIndex;
            }
        }
    }
}
