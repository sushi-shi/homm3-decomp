#include "era_hooks.h"
#include "era_emissary.h"
#include "era_dwellings.h"
#include "era.h"
#include "era_actor.h"
#include "era_town_menu.h"
#include "era_language.h"
#include "era_maps.h"
#include "era_before_battle.h"
#include "era_calendar.h"
#include "era_input.h"
#include "era_repairs.h"
#include "era_buttons.h"
#include "era_troops.h"
#include "era_town_marks.h"
#include "prefs.h"
#include "text.h"
#include "includes.h"

#include <stdio.h>
#include <string.h>

#include "townmgr.h"
#include "townmgr_globals.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "ai_combat.h"
#include "armyshortcuts.h"
#include "bitmap816.h"
#include "border.h"
#include "button.h"
#include "castle.h"
#include "creaturetype.h"
#include "exec.h"
#include "game.h"
#include "global.h"
#include "hdoptions.h"
#include "hdtext.h"
#include "hero.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "misc.h"
#include "owntext.h"
#include "netgame.h"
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
#include "messages.h"
#include "screengeometry.h"
#include "canvas.h"

// Rows of cTownCommand, the texts of the town's status line (text.h).
enum ETownCommandText {
    TOWN_TEXT_MERGE_FORMAT = 2,
    TOWN_TEXT_VIEW_FORMAT = 4,
    TOWN_TEXT_MOVE_FORMAT = 6,
    TOWN_TEXT_MAGE_GUILD = 14
};

// How much of their status line the two guilds show again in the
// high-resolution interface's picture.
const i32 FRAMED_GUILD_STATUS_WIDTH = 740;
#include "era_frame.h"

// The tavern drops the last letter of "with 1 artifacts." It must be the
// English plural's or French's, and not half of a Chinese character.
static bool endsInPlural(const char* text)
{
    i32 length = strlen(text);
    return length >= 2 && strcmp(text + length - 2, "s.") == 0;
}

// The town and its dialogs take turns using the same animation timer.
const i32 TOWN_ANIMATION_INTERVAL = 150;
const i32 TOWN_DIALOG_ANIMATION_INTERVAL = 100;

// townManager::Main maps each resource widget to its help-text index.
// The hall and overview windows have separate copies of the same table.
const i32 g_resourceHelpIndices[NUM_RESOURCES + 1] = {
    TResourceDisplay::HELP_WOOD, TResourceDisplay::HELP_MERCURY,
    TResourceDisplay::HELP_ORE, TResourceDisplay::HELP_SULFUR,
    TResourceDisplay::HELP_CRYSTAL, TResourceDisplay::HELP_GEMS,
    TResourceDisplay::HELP_GOLD, TResourceDisplay::HELP_DAY
};

// The blacksmith in each town sells one type of war machine.
static const TCreatureType g_blacksmithMachines[kNumTownTypes] = {
    eCreatureBallista, eCreatureFirstAidTent, eCreatureAmmoCart,
    eCreatureAmmoCart, eCreatureFirstAidTent, eCreatureBallista,
    eCreatureAmmoCart, eCreatureFirstAidTent, eCreatureBallista
};
// Buildings are drawn from back to front. Unused slots contain -1.
const i8 g_townBuildingDrawOrder[kNumTownTypes][MAX_BUILDING_TYPE] = {
    { // Castle
        HOLY_GRAIL_ID, EXTRA_2_ID,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID, MAGE_GUILD4_ID,
        MARKETPLACE_ID, MARKETPLACE_SILO_ID, DWELLING_6_ID, DWELLING_6_UPG_ID,
        DWELLING_0_ID, DWELLING_0_UPG_ID, DWELLING_1_ID, DWELLING_1_UPG_ID,
        DWELLING_2_ID, DWELLING_2_UPG_ID, HORDE_ID, HORDE_UPG_ID,
        DWELLING_3_ID, DWELLING_3_UPG_ID, const_horse_stable,
        DWELLING_5_ID, DWELLING_5_UPG_ID, DOCK_ID, DOCK_WITH_BOAT_ID,
        DWELLING_4_ID, DWELLING_4_UPG_ID, const_lighthouse,
        HALL_VILLAGE_ID, HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID, TAVERN_ID,
        BLACKSMITH_ID, const_brotherhood_of_the_sword, -1, -1, -1, -1, -1, -1
    },
    { // Rampart
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID, HOLY_GRAIL_ID, BLACKSMITH_ID,
        DWELLING_2_ID, DWELLING_2_UPG_ID, DWELLING_5_ID, DWELLING_5_UPG_ID,
        DWELLING_3_ID, DWELLING_3_UPG_ID, DWELLING_1_ID, DWELLING_1_UPG_ID,
        HORDE_ID, HORDE_UPG_ID, const_treasury,
        DWELLING_4_ID, DWELLING_4_UPG_ID, HORDE_2_ID, HORDE_2_UPG_ID,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID,
        HALL_VILLAGE_ID, HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        const_house_3, TAVERN_ID, DWELLING_0_ID, DWELLING_0_UPG_ID,
        const_house_1, const_house_2, const_house_4,
        MARKETPLACE_ID, MARKETPLACE_SILO_ID, const_mystic_garden, const_rainbow,
        -1, -1
    },
    { // Tower
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID, HOLY_GRAIL_ID,
        DWELLING_0_ID, DWELLING_0_UPG_ID, DWELLING_1_ID, DWELLING_1_UPG_ID,
        HORDE_ID, HORDE_UPG_ID, const_watchtower,
        DWELLING_6_ID, DWELLING_6_UPG_ID, DWELLING_2_ID, DWELLING_2_UPG_ID,
        DWELLING_4_ID, DWELLING_4_UPG_ID,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID, const_library,
        DWELLING_3_ID, DWELLING_3_UPG_ID, const_wall_of_glyphic_knowledge,
        DWELLING_5_ID, DWELLING_5_UPG_ID,
        HALL_VILLAGE_ID, HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        BLACKSMITH_ID, TAVERN_ID, MARKETPLACE_ID, MARKETPLACE_SILO_ID,
        const_artifact_merchants, -1, -1, -1, -1, -1, -1, -1
    },
    { // Inferno
        HOLY_GRAIL_ID,
        HALL_VILLAGE_ID, HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        DWELLING_2_ID, HORDE_2_ID, DWELLING_2_UPG_ID, HORDE_2_UPG_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID, const_order_of_pain,
        const_brimstone_stormclouds,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID, const_castle_gate,
        DWELLING_3_ID, DWELLING_3_UPG_ID, DWELLING_4_ID, DWELLING_4_UPG_ID,
        DWELLING_1_ID, DWELLING_1_UPG_ID, DWELLING_5_ID, DWELLING_5_UPG_ID,
        TAVERN_ID, MARKETPLACE_ID, MARKETPLACE_SILO_ID, DWELLING_0_ID, HORDE_ID,
        DWELLING_0_UPG_ID, HORDE_UPG_ID, BLACKSMITH_ID, -1, -1, -1, -1, -1, -1
    },
    { // Necropolis
        DWELLING_5_ID, DWELLING_5_UPG_ID, const_necromancy_amplifier,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID, const_shroud_generator,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID,
        HALL_VILLAGE_ID, HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        HOLY_GRAIL_ID, MARKETPLACE_SILO_ID, MARKETPLACE_ID, TAVERN_ID,
        DWELLING_3_ID, DWELLING_3_UPG_ID, DWELLING_4_ID, DWELLING_4_UPG_ID,
        DWELLING_1_ID, DWELLING_1_UPG_ID, DWELLING_0_ID, HORDE_ID,
        DWELLING_0_UPG_ID, HORDE_UPG_ID, const_skeleton_transformer,
        DOCK_ID, DOCK_WITH_BOAT_ID, EXTRA_5_ID, EXTRA_4_ID, BLACKSMITH_ID,
        EXTRA_3_ID, EXTRA_2_ID, DWELLING_2_ID, DWELLING_2_UPG_ID, -1, -1
    },
    { // Dungeon
        DWELLING_5_ID, DWELLING_5_UPG_ID, DWELLING_3_ID, DWELLING_3_UPG_ID,
        DWELLING_4_UPG_ID, CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        DWELLING_4_ID, TAVERN_ID, BLACKSMITH_ID,
        MARKETPLACE_ID, MARKETPLACE_SILO_ID, ARTIFACT_MERCHANTS_ID,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID, const_mana_vortex,
        HALL_VILLAGE_ID, HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID, DWELLING_2_ID, DWELLING_2_UPG_ID,
        DWELLING_0_ID, HORDE_ID, DWELLING_0_UPG_ID, HORDE_UPG_ID,
        DWELLING_1_ID, DWELLING_1_UPG_ID, const_portal_of_summoning,
        const_academy_of_battle_scholars, HOLY_GRAIL_ID,
        -1, -1, -1, -1, -1, -1, -1
    },
    { // Stronghold
        DWELLING_4_ID, DWELLING_4_UPG_ID, DWELLING_6_ID, DWELLING_6_UPG_ID,
        DWELLING_5_ID, DWELLING_5_UPG_ID, EXTRA_3_ID, const_hall_of_valhalla,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        const_escape_tunnel,
        HALL_VILLAGE_ID, HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        DWELLING_3_ID, DWELLING_3_UPG_ID, DWELLING_0_ID, DWELLING_0_UPG_ID,
        HORDE_ID, HORDE_UPG_ID, DWELLING_2_ID, DWELLING_2_UPG_ID,
        DWELLING_1_ID, DWELLING_1_UPG_ID, MARKETPLACE_ID, MARKETPLACE_SILO_ID,
        const_freelancers_guild, TAVERN_ID, BLACKSMITH_ID, const_ballista_works,
        HOLY_GRAIL_ID, -1, -1, -1, -1, -1, -1, -1, -1
    },
    { // Fortress
        EXTRA_2_ID, const_glyphs_of_fear,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        const_blood_obelisk, BLACKSMITH_ID, MARKETPLACE_SILO_ID, MARKETPLACE_ID,
        DWELLING_0_ID, HORDE_ID, DWELLING_0_UPG_ID, HORDE_UPG_ID,
        DWELLING_4_ID, DWELLING_4_UPG_ID,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        DWELLING_2_ID, DWELLING_2_UPG_ID, DWELLING_5_ID, DWELLING_5_UPG_ID,
        const_defense_cage, DWELLING_1_ID, DWELLING_1_UPG_ID,
        HALL_VILLAGE_ID, HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        DWELLING_3_ID, DWELLING_3_UPG_ID, TAVERN_ID, HOLY_GRAIL_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID, DOCK_ID, DOCK_WITH_BOAT_ID,
        -1, -1, -1, -1, -1, -1, -1
    },
    { // Conflux
        EXTRA_1_ID, CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID,
        DWELLING_6_ID, DWELLING_6_UPG_ID, DWELLING_1_ID, DWELLING_1_UPG_ID,
        EXTRA_2_ID, EXTRA_3_ID, EXTRA_4_ID, DWELLING_4_ID, DWELLING_4_UPG_ID,
        HOLY_GRAIL_ID, DOCK_ID, DOCK_WITH_BOAT_ID,
        DWELLING_3_ID, DWELLING_3_UPG_ID, BLACKSMITH_ID, TAVERN_ID,
        MARKETPLACE_SILO_ID, MAGIC_UNIVERSITY_ID,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID,
        MAGE_GUILD4_ID, MAGE_GUILD5_ID, DWELLING_2_ID, DWELLING_2_UPG_ID,
        MARKETPLACE_ID, ARTIFACT_MERCHANTS_ID,
        HALL_VILLAGE_ID, HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        EXTRA_5_ID, DWELLING_5_ID, DWELLING_5_UPG_ID,
        DWELLING_0_ID, DWELLING_0_UPG_ID, HORDE_ID, HORDE_UPG_ID, -1, -1
    }
};
// The thieves' guild displays one crest per player color.
const char* g_playerCrestNames[kNumPlayers] = { "PRRed.pcx", "PRBlue.pcx", "PRTan.pcx", "PRGreen.pcx", "PROrange.pcx", "PRPurple.pcx", "PRTeal.pcx", "PRRose.pcx" };
// The fort window uses row zero for neutral creatures.
// Town backgrounds start at row one.
static const char* g_fortCreatureBackgroundNames[kNumTownTypes + 1] = {
    "TPCasNeu.pcx", "TPCasCas.pcx", "TPCasRam.pcx", "TPCasTow.pcx",
    "TPCasInf.pcx", "TPCasNec.pcx", "TPCasDun.pcx", "TPCasStr.pcx",
    "TPCasFor.pcx", "TPCasEle.pcx"
};
// Each town has its own mage guild background.
static const char* g_mageGuildBackgroundNames[kNumTownTypes] = {
    "TPMageCs.pcx", "TPMageRm.pcx", "TPMageTw.pcx", "TPMageIn.pcx",
    "TPMageNc.pcx", "TPMageDn.pcx", "TPMageSt.pcx", "TPMageFr.pcx",
    "TPMageEl.pcx"
};
// The preview depends on the town. Every shipyard builds the same hull
// on the adventure map. Towns without a shipyard have no preview.
static const char* g_shipyardBoatSpriteNames[kNumTownTypes] = {
    "AB02_.def",       "", "",
    "", "AB01_.def",       "",
    "", "AB03_.def",       "AB01_.def"
};
// The two horde buildings can affect different dwellings in each town.
// Each pair gives the original and upgraded slots. For example, Rampart
// has one building for dwarves and another for dendroids.
u8 hordeDwelling[kNumTownTypes][2] = {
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
u8 hordeDwelling2[kNumTownTypes][2] = {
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
// Each building has a mask name and three position values. The town
// screen reads the second and third values as x and y.
const char* g_townObjectMaskNames[kNumTownTypes][MAX_BUILDING_TYPE] = {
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
i16 g_townObjectPositions[kNumTownTypes][MAX_BUILDING_TYPE][3] = {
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
const char* const g_townBackgroundPrefix[kNumTownTypes] = { "TBCs", "TBRm", "TBTw", "TBIn", "TBNc", "TBDn", "TBSt", "TBFr", "TBEl" };
const char* const g_townBuildingSprites[kNumTownTypes][MAX_BUILDING_TYPE] = {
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
// GetNativeTerrain adds one to the town type so a neutral town uses row zero.
const TTerrainType townManager::TownNativeTerrains[10] = {
    eTerrainNone, eTerrainGrass, eTerrainGrass, eTerrainSnow, eTerrainLava,
    eTerrainDirt, eTerrainSubterranean, eTerrainRough, eTerrainSwamp,
    eTerrainGrass
};
const char* const g_townMusic[kNumTownTypes] = { "CstleTown", "Rampart", "TowerTown", "InfernoTown", "necroTown", "dungeon", "StrongHold", "FortressTown", "ElemTown" };

// Unused.
// The town manager uses its own multiWin member.
heroWindow* multiWin;

// The fort and tavern pages suppress the hero list while they are open.
i32 castleOpen;
bool townCheat = false;

// The fort and Portal of Summoning share the recruitment window.
static recruitUnit* g_buyCreatureWindow;

// Set while the town screen is open and a town changed hands outside the
// local player's turn; the screen closes at its next message.
static bool g_closeTownScreen = false;

// The caller sets the hiring mode. The chooser leaves the selected hero
// for DoMapTavern or DoTownTavern to hire after the dialog closes.
static i32 g_tavernOnMap;
static hero* g_tavernRecruit;

// The tavern opens the thieves' guild.
static TThievesGuildWindow* g_guildDialog;

// DoBlacksmith and DoShipyard each own a modal window.
static TBlacksmithWindow* g_blacksmithBuyWindow;
static TShipWindow* g_shipyardWin;

// The guild skips eliminated players. Each visible column stores the
// hero ID for GetHero and HeroView, a copy of the army containing the
// highest-rated creature and that creature's slot in the copy.
static THeroID g_guildBestHeroIndex[kNumPlayers];
static armyGroup g_guildBestCreatureStacks[kNumPlayers];
static i32 g_guildBestStackIndices[kNumPlayers];

// FindTown gives the selected town's position in the local player's
// list. The locator and arrow keys change that position.
static i32 g_activeTownSlot;

// CycleOutline and SetCommandAndText select the outline for townObject::Draw.
static i32 g_outlinedTownObjectId;

// The next call to GetBuildingInfo overwrites its previous result.
static char g_buildingInfoText[400];

// The AI checks which war machine the local blacksmith sells on
// entering a town. The town screen uses its artifact description.
const type_artifact blacksmithArtifactType[kNumTownTypes] = {
    eArtifactBallista, eArtifactFirstAidTent, eArtifactAmmoCart,
    eArtifactAmmoCart, eArtifactFirstAidTent, eArtifactBallista,
    eArtifactAmmoCart, eArtifactFirstAidTent, eArtifactBallista
};

void StartMouseThread();
void StopMouseThread();
static char* GetBuildingInfo(const town* this_town, i32 buildingId,
                             bool bIncludeTitle, bool extended);
static bool DoTavern();

// The town handler extends the adventure map's network handler so gifts
// can refresh the resource bar of whichever town dialog is open.
class CTownNetMsgHandler : public CAdvMgrNetMsgHandler {
public:
    TResourceDisplay* m_resourceDisplay;

    CTownNetMsgHandler(TResourceDisplay* pResourceDisplay)
    {
        SetResourceDisplay(pResourceDisplay);
    }

    void SetResourceDisplay(TResourceDisplay* pResourceDisplay)
    {
        m_resourceDisplay = pResourceDisplay;
    }

protected:
    // Apply the gift first, then refresh the visible resource bar.
    virtual void HandleGiftMsg(CNetMsg* pNetMsg)
    {
        CAdvMgrNetMsgHandler::HandleGiftMsg(pNetMsg);
        m_resourceDisplay->Update(true, true);
    }
};

townObject::townObject(TTownType iTownType, i32 iObjPos, const char* basename)
{
    char objName[15];
    char outlineName[15];

    currFrame = 0;
    objIcon = NULL;
    objBorder = NULL;
    visible = 1;

    x = g_townObjectPositions[iTownType][iObjPos][1];
    y = g_townObjectPositions[iTownType][iObjPos][2];
    i32 id = iObjPos;
    objId = id;

    sprintf(objName, "%s.def", basename);
    objIcon = ResourceManager::GetSprite(objName);
    numFrames = objIcon->GetNumFrames();
    w = objIcon->GetWidth();
    h = objIcon->GetHeight();

    if (id != -1) {
        objBorder = new border(x, y, w, h, id, widget::BORDER);
        if (!objBorder)
            MemError();
    }

    if (g_townObjectMaskNames[iTownType][iObjPos][0] != 0) {
        sprintf(outlineName, "%s.pcx",
                g_townObjectMaskNames[iTownType][iObjPos]);
        objOutline = ResourceManager::GetBitmap816(outlineName);
        outlineName[1] = 'Z';
        objHotspot = ResourceManager::GetBitmap816(outlineName);
    } else {
        objOutline = NULL;
        objHotspot = NULL;
    }
}

// Each building owns its border and shares its icon, outline and hotspot
// through the resource manager.
townObject::~townObject()
{
    if (objBorder)
        delete objBorder;
    ResourceManager::Dispose(objIcon);
    if (objOutline)
        ResourceManager::Dispose(objOutline);
    if (objHotspot)
        objHotspot->Dispose();
}

// Buildings stand at their places on the 800 x 600 canvas.
void townObject::DrawOutline()
{
    if (objOutline && gConfig.TownOutlines) {
        TScreenView canvas;
        objOutline->Draw(0, 0, w, h, &canvas, x, y, true);
    }
}

void townObject::DrawHotspot()
{
    if (objHotspot)
        objHotspot->zBufferDraw(
            0, 0, w, h,
            gpTownManager->townWindow->zBuffer,
            x, y, objId + 1);
}

// A level five mage guild switches the Dungeon's Mana Vortex to its
// second set of ten frames. The Castle dock uses the Citadel flag to
// choose between two frames.
void townObject::Draw(i32 incFrame, bool drawHotspots)
{
    if (!visible)
        return;
    TScreenView canvas;
    if (gpTownManager->currTown->townType == eTownDungeon && objId == const_mana_vortex) {
        if (gpTownManager->currTown->HasBuilding(MAGE_GUILD5_ID, false)) {
            objIcon->Draw(0, GUILD_LIT_FIRST_FRAME, 0, 0,
                          objIcon->GetWidth(), objIcon->GetHeight(),
                          &canvas, x, y, false, true);
            if (currFrame != GUILD_LIT_FIRST_FRAME)
                objIcon->Draw(0, currFrame, 0, 0, objIcon->GetWidth(),
                              objIcon->GetHeight(),
                              &canvas, x, y, false, true);
            if (incFrame == 1) {
                currFrame++;
                if (currFrame == GUILD_LIT_FRAME_END)
                    currFrame = GUILD_LIT_FIRST_FRAME;
            }
        } else {
            // A rule can tear the guild down while the town is on the screen.
            if (currFrame >= GUILD_LIT_FIRST_FRAME)
                currFrame -= GUILD_LIT_FIRST_FRAME;
            objIcon->Draw(0, 0, 0, 0, objIcon->GetWidth(),
                          objIcon->GetHeight(),
                          &canvas, x, y, false, true);
            if (currFrame != 0)
                objIcon->Draw(0, currFrame, 0, 0, objIcon->GetWidth(),
                              objIcon->GetHeight(),
                              &canvas, x, y, false, true);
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
                          &canvas, x, y, false, true);
            if (currFrame != 0)
                objIcon->Draw(0, currFrame, 0, 0, objIcon->GetWidth(),
                              objIcon->GetHeight(),
                              &canvas, x, y, false, true);
            if (incFrame == 1) {
                currFrame++;
                if (currFrame == numFrames)
                    currFrame = 0;
            }
        } else {
            if (numFrames == 0)
                objIcon->Draw(0, 0, 0, 0,
                              objIcon->GetWidth(), objIcon->GetHeight(),
                              &canvas, x, y, false, true);
            else
                objIcon->Draw(0, currFrame, 0, 0,
                              objIcon->GetWidth(), objIcon->GetHeight(),
                              &canvas, x, y, false, true);
        }
    }
    if (g_outlinedTownObjectId == objId)
        DrawOutline();
    if (drawHotspots)
        DrawHotspot();
}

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
    pNetMsgHandler = NULL;
    pNetMsgHandlerSave = NULL;
    panorama = NULL;
    memset(MonPix, 0, sizeof(MonPix));
    memset(objects, 0, sizeof(objects));
    numObjects = 0;
    loadedTownType = eTownNeutral;
    townWindow = NULL;
    garrisonStrip = NULL;
    heroStrip = NULL;
    currStrip = NULL;
    currIndex = -1;
    srcStrip = NULL;
    srcIndex = -1;
    destStrip = NULL;
    destIndex = -1;
    lastHover = NO_WIDGET_ID;
    lastQualifier = -1;
    command = -1;
    canBuyMask = 0;
    canBuildMask = 0;
}

// The town cheat builds every eligible building the town lacks.
// Otherwise only the town's free buildings are added.
void townManager::SetupExtraStuff()
{
    if (townCheat) {
        for (i32 i = 0; i < MAX_BUILDING_TYPE; i++) {
            // Retail bug: the cheat ignores the town's own limits. It builds
            // a Shipyard without water and buildings the map forbids. A
            // horde building comes before its dwelling, which then counts as
            // built, and the town has none of those creatures for hire.
            if (!currTown->HasBuilding(i, true)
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

// On a screen with room for frames the town is framed and casts its
// shadow over the adventure map, darkened once; on a smaller screen the
// backdrop fills the space round it.
static u32 TownScreenWindowType()
{
    if (!gScreen.highResolutionLayout)
        return heroWindow::BACKDROP;
    if (gScreen.HasRoomForFrames())
        return heroWindow::BACKDROP | heroWindow::DIM_SCREEN
            | heroWindow::FRAMED | heroWindow::DROP_SHADOW;
    return heroWindow::BACKDROP | heroWindow::SCREEN_BACKDROP;
}

// The town's chat line (HD edition) lies over the status line and shows
// only while the player types. Closed, it leaves the status line on the
// screen and waits for Tab. It reads and insets its text as the adventure
// map's chat line does.
class CTownChatEdit : public CGameChatEdit {
public:
    CTownChatEdit(const bitmapBackedTextWidget& statusLine, i32 id)
        : CGameChatEdit(statusLine.x, statusLine.y, statusLine.width - 8,
                        statusLine.height, CHAT_LINE_LIMIT, "", "smalfont.fnt",
                        font::WHITE, font::LEFT_JUSTIFIED,
                        statusLine.GetBackgroundName(), 0, id,
                        widget::TEXT_ENTRY_WIDGET, 0, 7, 5),
          m_statusLine(statusLine)
    {
    }

    virtual i32 Main(message& msg)
    {
        if (!focus && msg.id != MESSAGE_WIDGET && msg.id != MESSAGE_KEY_DOWN)
            return 0;
        return CGameChatEdit::Main(msg);
    }

    virtual void Draw() const
    {
        if (focus)
            CGameChatEdit::Draw();
        else
            m_statusLine.Draw();
    }

    virtual void SendChat(const char* text, i32 toWho)
    {
        ::SendChat(text, toWho);
        SendChatCleanup();
    }

private:
    const bitmapBackedTextWidget& m_statusLine;
};

TTownScreenWindow::TTownScreenWindow()
    : heroWindow(gScreen.originX, gScreen.originY, LAYOUT_WIDTH, LAYOUT_HEIGHT,
                 TownScreenWindowType()),
      m_chatText(NULL), m_chatEdit(NULL)
{
    topTown = gpGame->GetLocalPlayer()->FindTown(gpTownManager->currTown->id) - 1;
    if (topTown > gpGame->GetLocalPlayer()->numTowns - 3)
        topTown = gpGame->GetLocalPlayer()->numTowns - 3;
    if (topTown < 0)
        topTown = 0;

    zBuffer = new u16[width * height];
    memset(zBuffer, 0, width * height * sizeof(zBuffer[0]));

    m_framedArt = HasFramedScreenArt("HD_TownS.pcx", "HD_kRes4.pcx");

    Widgets.reserve(96);

    Widgets.push_back(new border(0, 0, LAYOUT_WIDTH, PANORAMA_HEIGHT + 1,
                                 PANORAMA_ID, widget::BORDER));
    Widgets.push_back(new bitmapBorder(
        0, PANORAMA_HEIGHT, LAYOUT_WIDTH, LAYOUT_HEIGHT - PANORAMA_HEIGHT, TOWN_BOTTOM_ID,
        m_framedArt ? "HD_TownS.pcx" : "townscrn.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(
        241, 387, PLAYER_CREST_WIDTH, PLAYER_CREST_HEIGHT, CREST_ID, "crest58.def"));
    Widgets.push_back(new bitmapBorder(
        241, 387, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT,
        GARRISON_PORTRAIT_ID, NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new iconWidget(
        241, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, GARRISON_PORTRAIT_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new bitmapBorder(
        241, 483, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT,
        PORTRAIT_ID, NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new iconWidget(
        241, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, VISITING_PORTRAIT_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));

    Widgets.push_back(new iconWidget(744, 430, 48, 32, TOWN_0_ID, "ITPA.def"));
    Widgets.push_back(new iconWidget(744, 462, 48, 32, TOWN_1_ID, "ITPA.def"));
    Widgets.push_back(new iconWidget(744, 494, 48, 32, TOWN_2_ID, "ITPA.def"));
    Widgets.push_back(new iconWidget(744, 494, 48, 32, SELECTOR_ID, "ITPA.def",
                                     1));

    Widgets.push_back(new iconWidget(
        15, 387, TOWN_PORTRAIT_WIDTH, TOWN_PORTRAIT_HEIGHT, TOWN_PORTRAIT_ID, "itpt.def"));
    Widgets.push_back(new iconWidget(80, 413, 38, 38, HALL_ICON_ID, "itmtl.def"));
    Widgets.push_back(new iconWidget(122, 413, 38, 38, CASTLE_ICON_ID, "itmcl.def"));
    Widgets.push_back(new textWidget(
        163, 434, 64, 18, NULL, "smalfont.fnt",
        font::PRIMARY, INCOME_TEXT_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    static const POINT bonus_location[GROWTH_BONUS_SLOTS] = {
        { 22, 459 }, { 77, 459 }, { 132, 459 }, { 187, 459 },
        { 22, 507 }, { 77, 507 }, { 132, 507 }, { 187, 507 }
    };
    const bool showsAvailable =
        gHDOptions.active && gHDOptions.townShowsAvailableCreatures;
    for (i32 i = 0; i < GROWTH_BONUS_SLOTS; i++) {
        growth_bonus_icon[i] = new iconWidget(
            bonus_location[i].x, bonus_location[i].y,
            SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE, BONUS_0_ID + i,
            "cprsmall.def");
        Widgets.push_back(growth_bonus_icon[i]);
        // The HD edition shows the creatures for hire in a smaller font, two
        // pixels lower.
        growth_bonus_text[i] = new textWidget(
            bonus_location[i].x,
            bonus_location[i].y + SMALL_STACK_ICON_SIZE + (showsAvailable ? 2 : 0),
            SMALL_STACK_ICON_SIZE, 20,
            "", showsAvailable ? "tiny.fnt" : "smalfont.fnt", font::WHITE,
            BONUS_0_TEXT_ID + i, font::CENTER_JUSTIFIED);
        Widgets.push_back(growth_bonus_text[i]);
    }

    Widgets.push_back(new iconWidget(
        305, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_0_ID, "twcrport.def"));
    Widgets.push_back(new iconWidget(
        367, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_1_ID, "twcrport.def"));
    Widgets.push_back(new iconWidget(
        429, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_2_ID, "twcrport.def"));
    Widgets.push_back(new iconWidget(
        491, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_3_ID, "twcrport.def"));
    Widgets.push_back(new iconWidget(
        553, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_4_ID, "twcrport.def"));
    Widgets.push_back(new iconWidget(
        615, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_5_ID, "twcrport.def"));
    Widgets.push_back(new iconWidget(
        677, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_6_ID, "twcrport.def"));

    Widgets.push_back(new textWidget(
        305, 436, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_0_TEXT_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        367, 436, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_1_TEXT_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        429, 436, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_2_TEXT_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        491, 436, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_3_TEXT_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        553, 436, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_4_TEXT_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        615, 436, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_5_TEXT_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        677, 436, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, TOWN_GARRISON_6_TEXT_ID, font::RIGHT_JUSTIFIED));

    Widgets.push_back(new iconWidget(
        305, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_0_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        367, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_1_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        429, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_2_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        491, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_3_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        553, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_4_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        615, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_5_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        677, 387, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, TOWN_GARRISON_6_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));

    Widgets.push_back(new iconWidget(
        305, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_0_ID, "twcrport.def"));
    Widgets.push_back(new iconWidget(
        367, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_1_ID, "twcrport.def"));
    Widgets.push_back(new iconWidget(
        429, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_2_ID, "twcrport.def"));
    Widgets.push_back(new iconWidget(
        491, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_3_ID, "twcrport.def"));
    Widgets.push_back(new iconWidget(
        553, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_4_ID, "twcrport.def"));
    Widgets.push_back(new iconWidget(
        615, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_5_ID, "twcrport.def"));
    Widgets.push_back(new iconWidget(
        677, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_6_ID, "twcrport.def"));

    Widgets.push_back(new textWidget(
        305, 532, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_0_TEXT_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        367, 532, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_1_TEXT_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        429, 532, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_2_TEXT_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        491, 532, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_3_TEXT_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        553, 532, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_4_TEXT_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        615, 532, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_5_TEXT_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        677, 532, STACK_ICON_WIDTH, 20, "0", "Verd10B.fnt",
        font::WHITE, HERO_ARMY_6_TEXT_ID, font::RIGHT_JUSTIFIED));

    Widgets.push_back(new iconWidget(
        305, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_0_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        367, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_1_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        429, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_2_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        491, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_3_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        553, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_4_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        615, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_5_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        677, 483, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, HERO_ARMY_6_SELECTOR_ID,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));

    Widgets.push_back(new button(744, 414, 48, 16, TOWN_UP_ARROW_ID, "iam014.def"));
    Widgets.push_back(new button(744, 526, 48, 16, TOWN_DOWN_ARROW_ID, "iam015.def"));
    Widgets.push_back(new button(744, 382, 48, 30, DIVIDE_ID, "tsbtns.def",
                                 button::eButtonNormal, button::eButtonSelected,
                                 false, KEYCODE_D));
    button* exitButton = new button(744, 544, 48, 30, DIALOG_RETURN_CLOSE,
                                    "tsbtns.def", 4, 5, true, KEYCODE_ENTER);
    exitButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(exitButton);

    if (m_framedArt)
        Widgets.push_back(new bitmapBackedTextWidget(
            FRAMED_SCREEN_STATUS_X, FRAMED_SCREEN_STATUS_Y, FRAMED_SCREEN_STATUS_WIDTH,
            STATUS_BAR_HEIGHT, NULL,
            "smalfont.fnt", "HD_TStat.pcx",
            font::PRIMARY, TOWN_TEXT_ID, font::CENTER_JUSTIFIED, widget::NULL_WIDGET));
    else
        Widgets.push_back(new bitmapBackedTextWidget(
            STATUS_X, STATUS_Y, STATUS_WIDTH, STATUS_HEIGHT, NULL,
            "smalfont.fnt", "TStatBar.pcx",
            font::PRIMARY, TOWN_TEXT_ID, font::CENTER_JUSTIFIED, widget::NULL_WIDGET));
    Widgets.push_back(new textWidget(
        85, 387, 147, 20, NULL, "medfont.fnt",
        font::PRIMARY, TOWN_NAME_ID, Era::plugins() ? font::VERT_CENTER_JUSTIFIED : font::LEFT_JUSTIFIED));

    Era::addButtons(Era::TownScreen, Widgets, width, height);
    if (Era::plugins() && Era::modNumber("wnd.dlg_town.hms_button.enabled", false)
        && Era::havePicture("of a town", "Townhrtr.pcx", false)
        && Era::havePicture("of a town", "townhrtd.def", true)) {
        // "wog native dialogs.era" (0x5C5C57): the two heroes of a town meet here.
        Widgets.push_back(new bitmapBorder(239, 455, 61, 22, NO_WIDGET_ID, "Townhrtr.pcx",
                                           widget::BITMAP_BORDER));
        Widgets.push_back(new button(240, 456, 59, 20, EXCHANGE_ID, "townhrtd.def",
                                     button::eButtonNormal, button::eButtonSelected,
                                     false, KEYCODE_E));
    }
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); it++) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
    // Last: the chat line takes the place and the picture of the status
    // line.
    if (gHDOptions.active && (kHDTownScreenExtensions & HD_TOWN_CHAT))
        AddChat();
}

void TTownScreenWindow::AddChat()
{
    m_chatText = new textWidget(40, 22, 720, 320, NULL, "medfont.fnt",
                                font::CHAT, CHAT_TEXT_ID,
                                font::BOTTOM_JUSTIFIED);
    // The panorama under the lines keeps its clicks.
    m_chatText->status &= ~widget::WIDGET_ACTIVE;
    Widgets.push_back(m_chatText);
    AddWidget(m_chatText, APPEND_PRIORITY);
    m_chatEdit = new CTownChatEdit(
        *static_cast<const bitmapBackedTextWidget*>(GetWidget(TOWN_TEXT_ID)),
        CHAT_EDIT_ID);
    Widgets.push_back(m_chatEdit);
    AddWidget(m_chatEdit, APPEND_PRIORITY);
    // While the map is suspended, the warnings about the turn's last
    // seconds are not written to the chat. The town now shows them.
    // CallManager wakes the map from either state.
    if (gpAdvManager->status == baseManager::STATUS_SUSPENDED)
        gpAdvManager->status = baseManager::STATUS_INACTIVE;
}

void TTownScreenWindow::UpdateChatText()
{
    if (m_chatText)
        chatMan.UpdateWidget(m_chatText, true, CHAT_LINES);
}

void TTownScreenWindow::DrawChatText()
{
    if (!m_chatText)
        return;
    UpdateChatText();
    m_chatText->Draw();
}

bool TTownScreenWindow::IsTyping() const
{
    return m_chatEdit && m_chatEdit->focus;
}

void TTownScreenWindow::DrawChatEdit() const
{
    if (IsTyping())
        m_chatEdit->Draw();
}

TTownScreenWindow::~TTownScreenWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
    if (zBuffer) {
        delete[] zBuffer;
        zBuffer = NULL;
    }
}

void TTownScreenWindow::UpdateTownLocator(i32 i)
{
    message msg;
    msg.id = MESSAGE_WIDGET;

    playerData* player = gpGame->GetLocalPlayer();
    msg.codeY = i + TOWN_0_ID;
    // An entry past the end of the list is empty. The original tested
    // the row alone, so a list that shrank while scrolled drew the
    // portrait of a missing town.
    if (topTown + i >= player->numTowns) {
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.extra = 0;
        BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_ACTIVE;
        BroadcastMessage(msg);
        return;
    }

    i32 townId = player->towns[topTown + i];
    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_ACTIVE;
    BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.extra = gpGame->GetTown(townId)->GetPortraitFrame(true);
    BroadcastMessage(msg);

    if (topTown + i == g_activeTownSlot) {
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.codeY = SELECTOR_ID;
        msg.extra = widget::WIDGET_DRAWN;
        BroadcastMessage(msg);

        msg.codeX = widget::WIDGET_SET_Y;
        msg.extra = (i << 5) + 0x1ae;
        BroadcastMessage(msg);
    }
}

void TTownScreenWindow::UpdateTownLocators()
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, SELECTOR_ID,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    for (i32 i = 0; i < 3; ++i)
        UpdateTownLocator(i);
    Era::markScreenTowns(*this);

    if (topTown == 0)
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, TOWN_UP_ARROW_ID,
                         widget::WIDGET_DIMMED_NODRAW);
    else
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, TOWN_UP_ARROW_ID,
                         widget::WIDGET_DIMMED_NODRAW);

    if (topTown >= gpGame->GetLocalPlayer()->numTowns - 3)
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, TOWN_DOWN_ARROW_ID,
                         widget::WIDGET_DIMMED_NODRAW);
    else
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, TOWN_DOWN_ARROW_ID,
                         widget::WIDGET_DIMMED_NODRAW);
    DrawWindow(false, TOWN_0_ID, SELECTOR_ID);
}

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

// The growth icon and its text share a popup indexed by slot.
void TTownScreenWindow::bonus_right_click(i32 id)
{
    if (bonus_creatures[id] == -1)
        return;
    // "game bug fixes extended.dll" (0x5D47B3) puts it into the middle of the screen.
    i32 popupX = Era::plugins() ? -1 : growth_bonus_icon[id]->x + growth_bonus_icon[id]->width;
    i32 popupY = growth_bonus_icon[id]->y;
    NormalDialog(growth_bonus_icon[id]->get_rclick_text(),
                 NORMAL_DIALOG_POPUP, popupX, popupY, RES_MONSTER, bonus_creatures[id]);
}

// The growth panel shows one slot per dwelling and another for the
// Portal of Summoning. The popup lists each positive modifier and
// attributes the remainder to the Grail when the town has one.
void TTownScreenWindow::set_bonus_display(town* currTown)
{
    i32 count = 0;
    i32 slot;
    i32 growth;
    i32 iOffsetToMon;
    TCreatureType creature;
    std::string help_text;
    std::string right_text;
    const char* name;
    i32 i;

    memset(bonus_creatures, eCreatureNone, sizeof(bonus_creatures));

    for (i = 0; i < kNumCreatureTypesPerTown; i++) {
        if (!currTown->HasBuilding(DWELLING_0_ID + i, true))
            continue;
        slot = i;
        if (currTown->HasBuilding(DWELLING_0_UPG_ID + i, true))
            slot = i + kNumCreatureTypesPerTown;

        creature = gDwellingType[currTown->townType][slot];
        growth = akCreatureTypeTraits[creature].growthRate;
        iOffsetToMon = currTown->get_growth_rate(slot) - growth;
        name = GetArmyName(creature, CREATURE_NAME_SINGULAR);

        help_text = format_string((*GameText)[GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT], name);
        right_text = format_string((*GameText)[GENERAL_TEXT_WEEKLY_GROWTH_IS_FORMAT], name,
                                   growth + iOffsetToMon);
        if (iOffsetToMon > 0) {
            right_text += format_string((*GameText)[GENERAL_TEXT_BASIC_GROWTH_FORMAT],
                                        growth);

            if (currTown->get_castle_growth_bonus(creature) > 0) {
                const char* buildingName;
                if (currTown->HasBuilding(CASTLE_CASTLE_ID, false))
                    buildingName = GetBuildingName(currTown->GetTownType(),
                                                   CASTLE_CASTLE_ID);
                else if (currTown->HasBuilding(CASTLE_CITADEL_ID, false))
                    buildingName = GetBuildingName(currTown->GetTownType(),
                                                   CASTLE_CITADEL_ID);
                else
                    buildingName = GetBuildingName(currTown->GetTownType(),
                                                   CASTLE_FORT_ID);
                right_text += format_string(
                    "\n%s %+d",
                    buildingName,
                    currTown->get_castle_growth_bonus(creature));
                iOffsetToMon -= currTown->get_castle_growth_bonus(creature);
            }

            if (currTown->playerOwner >= 0) {
                i32 legionBonus = currTown->get_statue_of_legion_bonus(slot);
                if (legionBonus > 0) {
                    right_text += format_string(
                        "\n%s +%d",
                        akArtifactTraits[eArtifactStatueOfLegion].m_name, legionBonus);
                    iOffsetToMon -= legionBonus;
                }
                legionBonus = currTown->get_legion_bonus(slot);
                if (legionBonus > 0) {
                    // Each piece of the Legion statue boosts a different tier.
                    // The dwelling index starts at zero.
                    i32 artifact = -1;
                    switch (i) {
                    case TOWN_DWELLING_TIER_2 - 1:
                        artifact = eArtifactLegsOfLegion;
                        break;
                    case TOWN_DWELLING_TIER_3 - 1:
                        artifact = eArtifactHipsOfLegion;
                        break;
                    case TOWN_DWELLING_TIER_4 - 1:
                        artifact = eArtifactTorsoOfLegion;
                        break;
                    case TOWN_DWELLING_TIER_5 - 1:
                        artifact = eArtifactArmsOfLegion;
                        break;
                    case TOWN_DWELLING_TIER_6 - 1:
                        artifact = eArtifactHeadOfLegion;
                        break;
                    }
                    right_text += format_string(
                        "\n%s +%d",
                        akArtifactTraits[artifact].m_name, legionBonus);
                    iOffsetToMon -= legionBonus;
                }
            }

            if (currTown->get_horde_bonus(slot) > 0) {
                i32 hordeBuilding = currTown->get_horde(slot);
                right_text += format_string(
                    "\n%s +%d",
                    GetBuildingName(currTown->GetTownType(), hordeBuilding),
                    currTown->get_horde_bonus(slot));
                iOffsetToMon -= currTown->get_horde_bonus(slot);
            }

            if (currTown->get_generator_bonus(slot) > 0) {
                right_text += format_string((*GameText)[GENERAL_TEXT_EXTERNAL_DWELLINGS_FORMAT],
                                            currTown->get_generator_bonus(slot));
                iOffsetToMon -= currTown->get_generator_bonus(slot);
            }

            // What the rules add.
            const i32 extra = currTown->get_growth_rate(slot) - currTown->baseGrowth(slot);
            iOffsetToMon -= extra;
            if (iOffsetToMon > 0 && currTown->HasBuilding(HOLY_GRAIL_ID, true))
                right_text += format_string(
                    "\n%s %+d",
                    GetBuildingName(currTown->GetTownType(), HOLY_GRAIL_ID),
                    iOffsetToMon);
            right_text = Era::growthHint(*currTown, slot, right_text);
        }

        growth_bonus_icon[count]->SetIconFrame(creature + CREATURE_PORTRAIT_FIRST_FRAME);
        growth_bonus_icon[count]->set_help_text(help_text.c_str(),
                                                right_text.c_str(), true);
        growth_bonus_icon[count]->set_visible(true);
        // The HD edition shows the creatures for hire instead of the growth.
        if (gHDOptions.active && gHDOptions.townShowsAvailableCreatures)
            sprintf(gText, "%d", currTown->population[slot]);
        else
            sprintf(gText, "+%d", currTown->get_growth_rate(slot));
        growth_bonus_text[count]->SetText(gText);
        growth_bonus_text[count]->set_help_text(help_text.c_str(),
                                                right_text.c_str(), true);
        growth_bonus_text[count]->set_visible(true);
        bonus_creatures[count] = creature;
        count++;
    }

    if (currTown->townType == eTownDungeon
        && currTown->HasBuilding(const_portal_of_summoning, false)) {
        if (currTown->summoningType == eCreatureNone)
            currTown->SetSummoningGenerator();
        if (currTown->summoningType != eCreatureNone) {
            name = GetArmyName(currTown->summoningType, CREATURE_NAME_SINGULAR);

            help_text = format_string((*GameText)[GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT], name);
            right_text = format_string((*GameText)[GENERAL_TEXT_WEEKLY_GROWTH_IS_FORMAT], name, 0);

            growth_bonus_icon[count]->SetIconFrame(
                currTown->summoningType + CREATURE_PORTRAIT_FIRST_FRAME);
            growth_bonus_icon[count]->set_help_text(help_text.c_str(),
                                                    right_text.c_str(), true);
            growth_bonus_icon[count]->set_visible(true);
            if (gHDOptions.active && gHDOptions.townShowsAvailableCreatures)
                sprintf(gText, "%d", currTown->summoningPopulation);
            else
                strcpy(gText, "+0");
            growth_bonus_text[count]->SetText(gText);
            growth_bonus_text[count]->set_help_text(help_text.c_str(),
                                                    right_text.c_str(), true);
            growth_bonus_text[count]->set_visible(true);
            bonus_creatures[count] = currTown->summoningType;
            count++;
        }
    }

    for (; count < GROWTH_BONUS_SLOTS; count++) {
        growth_bonus_icon[count]->set_visible(false);
        growth_bonus_icon[count]->set_help_text("",
                                                "", true);
        growth_bonus_text[count]->set_visible(false);
        growth_bonus_text[count]->set_help_text("",
                                                "", true);
    }
}

i32 townManager::Open(i32 newPriority)
{
    hero* thisHero;

    gpInputManager->Flush();
    StartMouseThread();
    gpGame->CheckHeroConsistency();
    PollSound();

    g_closeTownScreen = false;
    townWindow = new TTownScreenWindow;
    if (!townWindow)
        MemError();

    glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::Get() + TOWN_ANIMATION_INTERVAL;
    objToBuild = -1;
    dialogWindow = NULL;
    townBank = NULL;
    townPopupBank = NULL;
    multiWin = NULL;
    pNetMsgHandler = NULL;
    pNetMsgHandlerSave = NULL;
    memset(MonPix, 0, sizeof(MonPix));
    memset(objects, 0, sizeof(objects));
    currIndex = -1;
    srcIndex = -1;
    destIndex = -1;
    command = -1;
    loadedTownType = eTownNeutral;
    castleOpen = 0;
    lastHover = NO_WIDGET_ID;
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

    townBank = new TResourceDisplay(
        townWindow, townWindow->m_framedArt ? TResourceDisplay::BAR_FRAMED_TOWN
                                            : TResourceDisplay::BAR_WIDE);
    SetupTown(true);
    StopMouseThread();

    id = 0x800;
    priority = newPriority;
    status = STATUS_ACTIVE;
    strcpy(cMgrName, "townManager");
    gpInputManager->Flush();

    if (currTown->garrisonHero != eHeroNone) {
        thisHero = gpGame->GetHero(currTown->garrisonHero);
        currTown->ApplySpecialBuildingEffect(thisHero);
    }
    if (currTown->occupyingHero != eHeroNone) {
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

void townManager::ChangeTown(bool fade)
{
    StartMouseThread();
    SetupExtraStuff();
    SetupTown(fade);
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = TTownScreenWindow::TOWN_HOTSPOT_NONE;
    SetCommandAndText(msg);
    StopMouseThread();
}

// Refresh the hall, fort and income before updating the growth panel.
void townManager::UpdateTownInfo()
{
    message msg;
    msg.id = MESSAGE_WIDGET;

    i32 frame = HALL_FRAME_VILLAGE;
    if (currTown->HasBuilding(HALL_TOWN_ID, false))
        frame = HALL_FRAME_TOWN;
    else if (currTown->HasBuilding(HALL_CITY_ID, false))
        frame = HALL_FRAME_CITY;
    else if (currTown->HasBuilding(HALL_CAPITOL_ID, false))
        frame = HALL_FRAME_CAPITOL;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = TTownScreenWindow::HALL_ICON_ID;
    msg.extra = frame;
    townWindow->BroadcastMessage(msg);

    frame = FORT_FRAME_NONE;
    if (currTown->HasBuilding(CASTLE_FORT_ID, false))
        frame = FORT_FRAME_FORT;
    else if (currTown->HasBuilding(CASTLE_CITADEL_ID, false))
        frame = FORT_FRAME_CITADEL;
    else if (currTown->HasBuilding(CASTLE_CASTLE_ID, false))
        frame = FORT_FRAME_CASTLE;
    msg.codeY = TTownScreenWindow::CASTLE_ICON_ID;
    msg.extra = frame;
    townWindow->BroadcastMessage(msg);

    sprintf(gText, "%d",
            currTown->get_gold_income(true));
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = TTownScreenWindow::INCOME_TEXT_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    townWindow->BroadcastMessage(msg);

    townWindow->set_bonus_display(currTown);
}

// Towns of the same faction share the panorama. Reset each building's
// frame and visibility when reusing it. Changing faction requires a
// new set of buildings in the new town's drawing order.
void townManager::SetupTown(bool fade)
{
    i32 i;
    message msg;
    msg.id = MESSAGE_WIDGET;

    g_turnDuration.Pause();
    currTown->update_shipyard();

    sprintf(gText, "%s", gpGame->GetTownName(currTown->id));
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = TTownScreenWindow::TOWN_NAME_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    townWindow->BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TOWN_SCREEN]);
    msg.codeY = TTownScreenWindow::TOWN_TEXT_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    townWindow->BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = TTownScreenWindow::TOWN_PORTRAIT_ID;
    msg.extra = currTown->GetPortraitFrame(false);
    townWindow->BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_DIMMED_NODRAW;
    msg.codeY = TTownScreenWindow::DIVIDE_ID;
    townWindow->BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = TTownScreenWindow::TOWN_BOTTOM_ID;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    townWindow->BroadcastMessage(msg);

    if (!fade)
        townWindow->DrawWindow(false, TTownScreenWindow::TOWN_BOTTOM_ID, TTownScreenWindow::TOWN_PORTRAIT_ID);

    if (loadedTownType != currTown->GetTownType()) {
        if (loadedTownType != eTownNeutral)
            UnloadTown();

        townBank->Update(true, false);
        sprintf(gText, "%sBack.pcx", g_townBackgroundPrefix[currTown->townType]);
        // Drawn by itself at a screen position: the canvas's top.
        panorama = new bitmapBorder16(gScreen.originX, gScreen.originY,
                                      LAYOUT_WIDTH, TTownScreenWindow::PANORAMA_HEIGHT,
                                     TTownScreenWindow::PANORAMA_ID, gText, widget::BITMAP_BORDER);
        numObjects = 0;
        for (i = 0; i < MAX_BUILDING_TYPE; i++) {
            i32 objToLoad = g_townBuildingDrawOrder[currTown->townType][i];
            if (objToLoad != -1) {
                objects[numObjects] = new townObject(
                    currTown->GetTownType(), objToLoad,
                    g_townBuildingSprites[currTown->townType][objToLoad]);
                if (!objects[numObjects])
                    MemError();
                if (objects[numObjects]->objBorder) {
                    if (!currTown->HasBuilding(objToLoad, false)) {
                        objects[numObjects]->objBorder->status
                            &= ~widget::WIDGET_ACTIVE;
                        objects[numObjects]->visible = 0;
                    }
                    townWindow->AddWidget(
                        objects[numObjects]->objBorder, APPEND_PRIORITY);
                }
                numObjects++;
            }
        }
        if (fade && !gpWindowManager->isWaitingForFadeIn)
            gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, true);
        gpWindowManager->AddWindow(townWindow, 0, true);
    } else {
        numObjects = 0;
        for (i = 0; i < MAX_BUILDING_TYPE; i++) {
            i32 objToLoad = g_townBuildingDrawOrder[currTown->townType][i];
            if (objToLoad != -1) {
                if (objects[numObjects]->objBorder) {
                    if (!currTown->HasBuilding(objToLoad, false)) {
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
            gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, true);
        if (heroStrip)
            delete heroStrip;
        heroStrip = NULL;
        if (garrisonStrip)
            delete garrisonStrip;
        garrisonStrip = NULL;
    }

    townWindow->UpdateTownLocators();
    gpSoundManager->StartMP3(g_townMusic[currTown->townType]);
    NewStrips();

    // Switching to another town also ends a split in progress. The original
    // kept the split mode, so the next click in the new town split from a
    // stack that was no longer selected. The HD edition dims Split too;
    // the original leaves it lit after a stack was selected.
    loadedTownType = currTown->GetTownType();
    destStrip = NULL;
    srcStrip = NULL;
    currStrip = NULL;
    destIndex = -2;
    srcIndex = -2;
    currIndex = -2;
    divideStatus = NOT_DIVIDING;
    if (gHDOptions.active)
        townWindow->BroadcastMessage(
            MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
            TTownScreenWindow::DIVIDE_ID, widget::WIDGET_DIMMED);

    for (i = 0; i < kNumCreatureTypesPerTown; i++) {
        if (currTown->HasBuilding(DWELLING_0_UPG_ID + i, true))
            currentDwellingIDOff[i] = i + kNumCreatureTypesPerTown;
        else
            currentDwellingIDOff[i] = i;
        MonPix[i] = ResourceManager::GetSprite(
            akCreatureTypeTraits[gDwellingType[currTown->townType][currentDwellingIDOff[i]]]
                .m_sprite_name);
    }

    Era::Troops::clean(currTown->ownTroops());
    RedrawTownScreen();
    if (fade)
        gpWindowManager->FadeScreen(FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);
    g_turnDuration.Resume();
}

// A town without a garrison hero shows the owner's crest above its
// troops. An empty visiting slot has neither a portrait nor troops.
void townManager::NewStrips()
{
    Era::showTownButtons(*currTown, townWindow);
    if (currTown->garrisonHero != eHeroNone) {
        hero* garrisonHero = gpGame->GetHero(currTown->garrisonHero);
        garrisonStrip = new strip(
            gScreen.originX + TTownScreenWindow::STRIP_X,
            gScreen.originY + TTownScreenWindow::GARRISON_STRIP_Y,
            STRIP_TOP, TTownScreenWindow::HERO_ICONS,
            gpGame->GetHero(currTown->garrisonHero)->portrait,
            currTown->playerOwner,
            garrisonHero, &garrisonHero->heroArmy,
            TTownScreenWindow::CREST_ID, false, townWindow);
        if (!garrisonStrip)
            MemError();
    } else {
        garrisonStrip = new strip(
            gScreen.originX + TTownScreenWindow::STRIP_X,
            gScreen.originY + TTownScreenWindow::GARRISON_STRIP_Y,
            STRIP_TOP, TTownScreenWindow::CREST_ICONS,
            currTown->playerOwner, currTown->playerOwner, NULL,
            &currTown->get_army(),
            TTownScreenWindow::CREST_ID, false, townWindow);
        if (!garrisonStrip)
            MemError();
    }

    if (currTown->occupyingHero != eHeroNone) {
        hero* visitingHero = gpGame->GetHero(currTown->occupyingHero);
        heroStrip = new strip(
            gScreen.originX + TTownScreenWindow::STRIP_X,
            gScreen.originY + TTownScreenWindow::VISITING_STRIP_Y,
            STRIP_BOTTOM, TTownScreenWindow::HERO_ICONS,
            visitingHero->portrait, visitingHero->playerOwner,
            visitingHero, &visitingHero->heroArmy,
            TTownScreenWindow::PORTRAIT_ID, false, townWindow);
        if (!heroStrip)
            MemError();
        if (currTown->HasBuilding(MAGE_GUILD_ID, true))
            currTown->GiveSpells(NULL);
    } else {
        heroStrip = new strip(
            gScreen.originX + TTownScreenWindow::STRIP_X,
            gScreen.originY + TTownScreenWindow::VISITING_STRIP_Y,
            STRIP_BOTTOM, TTownScreenWindow::HERO_ICONS, NO_OWNER_PICTURE,
            gpGame->GetLocalPlayerGamePos(), NULL, NULL, -1, false, townWindow);
        if (!heroStrip)
            MemError();
    }

    destStrip = NULL;
    srcStrip = NULL;
    destIndex = -1;
    srcIndex = -1;
}

// Remove each border from the window before its building frees it.
void townManager::UnloadTown()
{
    i32 i;

    for (i = 0; i < kNumCreatureTypesPerTown; i++) {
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

// Restore the previous network handler before deleting the town's handler.
void townManager::Close()
{
    Era::closeUpgradeHint();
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
    if (!Era::homeFight() || !gConfig.QuickCombat)
        gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, true);
    if (gbRemoteOn && pNetMsgHandler) {
        pDPlay->SetNetMsgHandler(pNetMsgHandlerSave);
        delete pNetMsgHandler;
        pNetMsgHandler = NULL;
    }
    status = STATUS_INACTIVE;
}

// Clicking the source hero opens the hero window. Dropping the hero on
// the opposite strip moves or exchanges heroes. Failed ownership checks
// change the status text and leave the command alone.
void townManager::SetHeroCommand()
{
    if (!srcStrip || !destStrip)
        return;

    hero* visitingHero = gpGame->GetHero(currTown->occupyingHero);
    hero* garrisonHero = gpGame->GetHero(currTown->garrisonHero);

    if (srcStrip == destStrip) {
        if (!srcStrip->m_pos)
            sprintf(townText, cTownCommand[4], garrisonHero->get_name());
        else
            sprintf(townText, cTownCommand[4], visitingHero->get_name());
        command = TOWN_COMMAND_VIEW_HERO;
    } else if (!srcStrip->m_pos) {
        if (currTown->occupyingHero == eHeroNone) {
            sprintf(townText, cTownCommand[6], garrisonHero->get_name());
            command = TOWN_COMMAND_MOVE_HERO_FROM_GARRISON;
        } else if (garrisonHero->playerOwner == visitingHero->playerOwner) {
            sprintf(townText, cTownCommand[7], garrisonHero->get_name(),
                    visitingHero->get_name());
            command = TOWN_COMMAND_SWAP_HEROES;
        } else {
            strcpy(townText, cTownCommand[9]);
        }
    } else {
        if (visitingHero->playerOwner == currTown->playerOwner) {
            if (currTown->garrisonHero == eHeroNone) {
                sprintf(townText, cTownCommand[6], visitingHero->get_name());
                command = TOWN_COMMAND_MOVE_HERO_TO_GARRISON;
            } else {
                sprintf(townText, cTownCommand[7], visitingHero->get_name(),
                        garrisonHero->get_name());
                command = TOWN_COMMAND_SWAP_HEROES;
            }
        } else {
            strcpy(townText, cTownCommand[9]);
        }
    }
}

void townManager::SetArmyCommand(i32 splitEnabled, bool join_dialog)
{
    // The HD edition lets a hero's only stack go to the other army
    // except one creature, which stays with the hero, unless a rule lets
    // heroes go without troops.
    if (gHDOptions.active && !Era::mayGiveAll() && (kHDTownScreenExtensions & HD_TOWN_CONTROLS) && !splitEnabled
        && srcStrip && destStrip && srcStrip != destStrip
        && srcStrip->m_owner == gpGame->GetLocalPlayerGamePos()
        && gpGame->GetLocalPlayer() == gpCurPlayer && srcStrip->m_thisHero
        && srcStrip->m_group->GetNumArmies() == 1
        && srcStrip->m_group->numTroops[srcIndex] > 1) {
        TCreatureType moving = srcStrip->m_group->armies[srcIndex];
        TCreatureType target = destStrip->m_group->armies[destIndex];
        if (target == eCreatureNone) {
            sprintf(townText, cTownCommand[TOWN_TEXT_MOVE_FORMAT], GetArmyName(moving));
            command = TOWN_COMMAND_MOVE_ALL_BUT_ONE;
            return;
        }
        if (target == moving) {
            sprintf(townText, cTownCommand[TOWN_TEXT_MERGE_FORMAT], GetArmyName(moving));
            command = TOWN_COMMAND_MERGE_ALL_BUT_ONE;
            return;
        }
    }

    command = -1;
    bool restricted = false;
    if (!Era::mayGiveAll() && srcStrip->m_group->GetNumArmies() == 1) {
        if (currTown) {
            if (srcStrip == heroStrip || currTown->garrisonHero != eHeroNone) {
                if (destStrip != srcStrip)
                    restricted = true;
            }
        } else if (srcStrip == heroStrip && destStrip != srcStrip) {
            restricted = true;
        }
    }

    if (srcStrip == destStrip && srcIndex == destIndex) {
        sprintf(townText, cTownCommand[4],
                GetArmyName(srcStrip->m_group->armies[srcIndex]));
        command = TOWN_COMMAND_VIEW_ARMY;
        return;
    }

    if (srcStrip->m_owner != giCurPlayer) {
        select_army(destStrip, destIndex, join_dialog);
        return;
    }

    i32 stacksMatch = 0;
    if (destStrip->m_group->armies[destIndex]
            == srcStrip->m_group->armies[srcIndex]
        && srcStrip->m_owner == destStrip->m_owner)
        stacksMatch = 1;
    if (stacksMatch) {
        if (splitEnabled) {
            sprintf(townText, cTownCommand[0],
                    GetArmyName(srcStrip->m_group->armies[srcIndex],
                                CREATURE_NAME_SINGULAR));
            command = TOWN_COMMAND_SPLIT_ARMY;
            return;
        }
        if (restricted) {
            strcpy(townText, cTownCommand[1]);
            return;
        }
        sprintf(townText, cTownCommand[2],
                GetArmyName(srcStrip->m_group->armies[srcIndex],
                            CREATURE_NAME_SINGULAR));
        command = TOWN_COMMAND_MERGE_ARMY;
        return;
    }

    if (splitEnabled && destStrip->m_group->armies[destIndex] == eCreatureNone
        && srcStrip->m_owner == giCurPlayer) {
        sprintf(townText, cTownCommand[3],
                GetArmyName(srcStrip->m_group->armies[srcIndex],
                            CREATURE_NAME_SINGULAR));
        command = TOWN_COMMAND_SPLIT_ARMY;
        return;
    }

    if (destStrip->m_group->armies[destIndex] == eCreatureNone) {
        if (restricted) {
            strcpy(townText, cTownCommand[5]);
            return;
        }
        sprintf(townText, cTownCommand[6],
                GetArmyName(srcStrip->m_group->armies[srcIndex]));
        command = TOWN_COMMAND_SWAP_ARMY;
        return;
    }

    if (destStrip->m_owner != srcStrip->m_owner) {
        select_army(destStrip, destIndex, join_dialog);
        return;
    }
    sprintf(townText, cTownCommand[7],
            GetArmyName(srcStrip->m_group->armies[srcIndex]),
            GetArmyName(destStrip->m_group->armies[destIndex]));
    command = TOWN_COMMAND_SWAP_ARMY;
}

static bool canExchange(const town& site)
{
    return site.garrisonHero != eHeroNone && site.occupyingHero != eHeroNone
           && (!gbRemoteOn || giCurPlayer == gpGame->GetLocalPlayerGamePos());
}

// "wog native dialogs.era" (0x5AA0C0).
void Era::updateExchange()
{
    if (!Era::plugins() || !gpTownManager || !gpTownManager->currTown || !gpTownManager->townWindow
        || gpTownManager->townWindow != gpWindowManager->GetTopWindow())
        return;
    widget* exchange = gpTownManager->townWindow->GetWidget(TTownScreenWindow::EXCHANGE_ID);
    if (exchange)
        exchange->enable(canExchange(*gpTownManager->currTown));
}

// "wog native dialogs.era" (0x5D3640). The town keeps its window on the screen,
// without its button and the exit, whose keys the other window uses too.
static void exchangeHeroes(townManager& manager)
{
    const town& site = *manager.currTown;
    if (!canExchange(site))
        return;
    const i32 shown = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
    manager.townWindow->WidgetClearStatus(TTownScreenWindow::EXCHANGE_ID, shown);
    manager.townWindow->WidgetClearStatus(DIALOG_RETURN_CLOSE, shown);
    manager.status = baseManager::STATUS_INACTIVE;
    gpAdvManager->TownSwap(gpGame->GetHero(site.garrisonHero), gpGame->GetHero(site.occupyingHero));
    manager.townWindow->WidgetSetStatus(TTownScreenWindow::EXCHANGE_ID, shown);
    manager.townWindow->WidgetSetStatus(DIALOG_RETURN_CLOSE, shown);
    manager.status = baseManager::STATUS_ACTIVE;
    manager.ResetStrips();
    manager.RedrawTownScreen();
}

// The panorama stores the building number plus one at each hotspot.
// Only a valid building gets an outline.
void townManager::SetCommandAndText(message& msg)
{
    i32 code = msg.codeY;
    if (code >= 0 && code <= DWELLING_6_UPG_ID) {
        code = townWindow->BuildingAt(msg.mouseX, msg.mouseY);
        if (code >= 0 && code <= DWELLING_6_UPG_ID) {
            g_outlinedTownObjectId = code;
        } else {
            g_outlinedTownObjectId = -1;
        }
    } else {
        g_outlinedTownObjectId = -1;
    }

    command = -2;
    switch (code) {
    case TTownScreenWindow::TOWN_NAME_ID:
        townText[0] = 0;
        break;
    case DIALOG_RETURN_CLOSE:
        strcpy(townText, cTownCommand[8]);
        break;
    case TTownScreenWindow::EXCHANGE_ID:
        strncpy(townText, Era::modText("wnd.dlg_town.hms_button.hint"), sizeof(townText) - 1);
        townText[sizeof(townText) - 1] = 0;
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
            if (currTown->garrisonHero == eHeroNone) {
                strcpy(townText, cTownCommand[11]);
                command = -2;
            } else {
                sprintf(townText, cTownCommand[12],
                        gpGame->GetHero(currTown->garrisonHero)->get_name());
                command = TOWN_COMMAND_SELECT_SLOT;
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
        } else if (currTown->occupyingHero == eHeroNone) {
            strcpy(townText, cTownCommand[11]);
        } else {
            currStrip = heroStrip;
            currIndex = -1;
            sprintf(townText, cTownCommand[32],
                    gpGame->GetHero(currTown->occupyingHero)->get_name());
            command = TOWN_COMMAND_SELECT_SLOT;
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
                    GetArmyName(srcStrip->m_group->armies[srcIndex]));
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
                GetArmyName(gDwellingType[currTown->townType][hordeDwelling[currTown->townType][code - HORDE_ID]]));
        break;
    case HORDE_2_ID:
    case HORDE_2_UPG_ID:
        sprintf(townText, cTownCommand[21],
                GetArmyName(gDwellingType[currTown->townType][hordeDwelling2[currTown->townType][code - HORDE_2_ID]]));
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
                GetArmyName(gDwellingType[currTown->townType][code - DWELLING_0_ID]));
        break;
    case TTownScreenWindow::TOWN_0_ID:
    case TTownScreenWindow::TOWN_1_ID:
    case TTownScreenWindow::TOWN_2_ID: {
        // A town captured while the screen is open leaves an entry that
        // names no town.
        const i32 listedTown = gpGame->GetLocalPlayer()->towns[
            townWindow->topTown + code - TTownScreenWindow::TOWN_0_ID];
        if (listedTown == NO_TOWN_ID)
            strcpy(townText, "");
        else
            sprintf(townText, cTownCommand[TOWN_TEXT_VIEW_FORMAT],
                    gpGame->GetTownName(listedTown));
        break;
    }
    case TTownScreenWindow::BONUS_0_ID:
    case TTownScreenWindow::BONUS_1_ID:
    case TTownScreenWindow::BONUS_2_ID:
    case TTownScreenWindow::BONUS_3_ID:
    case TTownScreenWindow::BONUS_4_ID:
    case TTownScreenWindow::BONUS_5_ID:
    case TTownScreenWindow::BONUS_6_ID:
    case TTownScreenWindow::BONUS_7_ID:
        // The original has no text for the eighth.
        if (code == TTownScreenWindow::BONUS_7_ID && !gHDOptions.active) {
            strcpy(townText, "");
            break;
        }
        strcpy(townText,
               townWindow
                   ->growth_bonus_icon[code - TTownScreenWindow::BONUS_0_ID]
                   ->get_help_text());
        if (gHDOptions.active && (kHDTownScreenExtensions & HD_TOWN_CONTROLS))
            SetPanelText(code - TTownScreenWindow::BONUS_0_ID, true);
        break;
    case TTownScreenWindow::BONUS_0_TEXT_ID:
    case TTownScreenWindow::BONUS_1_TEXT_ID:
    case TTownScreenWindow::BONUS_2_TEXT_ID:
    case TTownScreenWindow::BONUS_3_TEXT_ID:
    case TTownScreenWindow::BONUS_4_TEXT_ID:
    case TTownScreenWindow::BONUS_5_TEXT_ID:
    case TTownScreenWindow::BONUS_6_TEXT_ID:
    case TTownScreenWindow::BONUS_7_TEXT_ID:
        // The original has no text for the eighth.
        if (code == TTownScreenWindow::BONUS_7_TEXT_ID && !gHDOptions.active) {
            strcpy(townText, "");
            break;
        }
        strcpy(townText,
               townWindow
                   ->growth_bonus_icon[code
                                       - TTownScreenWindow::BONUS_0_TEXT_ID]
                   ->get_help_text());
        if (gHDOptions.active && (kHDTownScreenExtensions & HD_TOWN_CONTROLS))
            SetPanelText(code - TTownScreenWindow::BONUS_0_TEXT_ID, false);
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
    case TTownScreenWindow::TOWN_PORTRAIT_ID:
        townText[0] = 0;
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
        if (gHDOptions.active && (kHDTownScreenExtensions & HD_TOWN_CONTROLS))
            strcpy(townText,
                   HDText("Town.BuyAllAvailable",
                          "Recruit all available creatures {([Ctrl] - without "
                          "confirmation, [Alt] - non-upgraded)}"));
        break;
    case TTownScreenWindow::INCOME_TEXT_ID:
        strcpy(townText, (*GameText)[GENERAL_TEXT_DAILY_INCOME]);
        break;
    default:
        strcpy(townText, Era::addedHint(code).c_str());
        break;
    }

    Era::itemHint(Era::TownScreen, code, NULL, townText, sizeof(townText));
    ShowText();
    if (currTown && code>=TTownScreenWindow::TOWN_GARRISON_0_SELECTOR_ID && code<=TTownScreenWindow::HERO_ARMY_6_SELECTOR_ID)
        Era::upgradeHover(*currTown,code);
}

// The same army slots serve the town screen and the join dialog.
// Each dialog has its own status text for each strip.
void townManager::select_army(strip* whichStrip, i32 i,
                              bool join_dialog)
{
    currStrip = whichStrip;
    currIndex = i;

    if (!currStrip->m_group || currStrip->m_group->armies[currIndex] < 0) {
        strcpy(townText, cTownCommand[11]);
        command = -2;
        return;
    }

    TCreatureType creature = currStrip->m_group->armies[currIndex];
    i32 count = currStrip->m_group->numTroops[currIndex];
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
    command = TOWN_COMMAND_SELECT_SLOT;
}

// When the local player has already selected a stack, this slot becomes
// its destination.
void townManager::ArmyCommand(strip* whichStrip, i32 i, i32 shift,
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

// The quick army management works on the local player's own strip in
// that player's turn. A Shift click that names a second slot for the
// selected stack, empty or of the same creature, stays the game's split.
static bool CanUseArmyShortcut(const townManager& manager,
                               const strip* clicked, i32 slot, i32 qualifier)
{
    if (!gHDOptions.active || !(kHDTownScreenExtensions & HD_TOWN_CONTROLS) || !clicked
        || !clicked->m_group || clicked->m_owner != giCurPlayer
        || gpGame->GetLocalPlayer() != gpCurPlayer)
        return false;
    const strip* selected = manager.srcStrip;
    const i32 selectedSlot = manager.srcIndex;
    if ((qualifier & MESSAGE_MODIFIER_SHIFT) && selected && selectedSlot >= 0
        && selected->m_group && slot >= 0
        && (selected != clicked || selectedSlot != slot)) {
        TCreatureType target = clicked->m_group->armies[slot];
        if (target == eCreatureNone
            || target == selected->m_group->armies[selectedSlot])
            return false;
    }
    return true;
}

// The strip of a town screen army widget and its slot, NO_ARMY_SLOT for the
// portrait; NULL for the visiting hero's picture under its selector.
strip* townManager::GetTownArmySlot(i32 id, i32& slot) const
{
    slot = NO_ARMY_SLOT;
    if (id >= TTownScreenWindow::TOWN_GARRISON_0_SELECTOR_ID
        && id <= TTownScreenWindow::TOWN_GARRISON_6_SELECTOR_ID) {
        slot = id - TTownScreenWindow::TOWN_GARRISON_0_SELECTOR_ID;
        return garrisonStrip;
    }
    if (id >= TTownScreenWindow::HERO_ARMY_0_SELECTOR_ID
        && id <= TTownScreenWindow::HERO_ARMY_6_SELECTOR_ID) {
        slot = id - TTownScreenWindow::HERO_ARMY_0_SELECTOR_ID;
        return heroStrip;
    }
    if (id == TTownScreenWindow::GARRISON_PORTRAIT_SELECTOR_ID)
        return garrisonStrip;
    if (id == TTownScreenWindow::VISITING_PORTRAIT_SELECTOR_ID)
        return heroStrip;
    return NULL;
}

bool townManager::DoArmyShortcut(strip* clicked, i32 slot, i32 qualifier)
{
    if (!gHDOptions.active || !(kHDTownScreenExtensions & HD_TOWN_CONTROLS) || !clicked)
        return false;
    if (slot < 0 && qualifier == MESSAGE_MODIFIER_CONTROL) {
        SwapStripArmies();
        ClearArmySelection();
        return true;
    }
    if (!CanUseArmyShortcut(*this, clicked, slot, qualifier))
        return false;
    strip* other = clicked == garrisonStrip ? heroStrip : garrisonStrip;
    if (!ArmyShortcutClick(qualifier, clicked->m_group, slot,
                           other ? other->m_group : NULL,
                           clicked->m_thisHero != NULL, currIndex))
        return false;
    ClearArmySelection();
    return true;
}

// The garrison must hold a creature, so that the visiting hero is not
// left without an army, and both sides must belong to the same player.
void townManager::SwapStripArmies()
{
    if (gpGame->GetLocalPlayer() != gpCurPlayer || !garrisonStrip
        || !heroStrip || !garrisonStrip->m_group || !heroStrip->m_group
        || garrisonStrip->m_group->get_creature_total() <= 0
        || garrisonStrip->m_owner != heroStrip->m_owner)
        return;
    garrisonStrip->m_group->SwapArmies(*heroStrip->m_group);
}

// The panel lists the built dwellings in level order, then the Portal
// of Summoning (set_bonus_display).
i32 townManager::GetPanelLevel(i32 slot) const
{
    i32 filled = 0;
    for (i32 level = 0; level < kNumCreatureTypesPerTown; level++) {
        if (!currTown->HasBuilding(DWELLING_0_ID + level, true))
            continue;
        if (filled++ == slot)
            return level;
    }
    if (filled == slot && currTown->townType == eTownDungeon
        && currTown->HasBuilding(const_portal_of_summoning, false)
        && currTown->summoningType != eCreatureNone)
        return kNumCreatureTypesPerTown;
    return NO_PANEL_LEVEL;
}

// The creatures join the garrison's largest stack of their kind, else
// its first empty slot; with no room nothing is bought.
i32 townManager::BuyAvailable(i32 level, bool basic)
{
    if (currTown->playerOwner != gpGame->GetLocalPlayerGamePos()
        || gpGame->GetLocalPlayer() != gpCurPlayer || !garrisonStrip
        || !garrisonStrip->m_group)
        return 0;
    TCreatureType creature;
    i16* pool;
    if (level == kNumCreatureTypesPerTown) {
        creature = currTown->summoningType;
        pool = &currTown->summoningPopulation;
    } else {
        if (!currTown->HasBuilding(DWELLING_0_ID + level, true))
            return 0;
        i32 index = currentDwellingIDOff[level];
        creature = gDwellingType[currTown->townType][basic ? level : index];
        pool = &currTown->population[index];
    }
    if (creature == eCreatureNone || *pool <= 0)
        return 0;
    i32 cost[NUM_RESOURCES];
    GetMonsterCost(creature, cost);
    i32 count = *pool;
    i32 resource;
    for (resource = 0; resource < NUM_RESOURCES; resource++) {
        if (cost[resource] > 0)
            count = min(count, gpCurPlayer->resources[resource] / cost[resource]);
    }
    if (count <= 0)
        return 0;
    if (!garrisonStrip->m_group->AddToLargestStack(creature, count))
        return 0;
    *pool = static_cast<i16>(*pool - count);
    for (resource = 0; resource < NUM_RESOURCES; resource++)
        gpCurPlayer->resources[resource] -= count * cost[resource];
    return count;
}

// "Recruit Imps. Growth: 15 per week." over the icon, without "Recruit"
// over the number; with the growth under the icons the pool is named
// instead.
std::string townManager::GetPanelText(i32 slot, bool onIcon) const
{
    i32 level = GetPanelLevel(slot);
    if (level == NO_PANEL_LEVEL)
        return std::string();
    TCreatureType creature;
    i32 pool;
    i32 growth;
    if (level == kNumCreatureTypesPerTown) {
        creature = currTown->summoningType;
        pool = currTown->summoningPopulation;
        growth = 0;
    } else {
        i32 index = currentDwellingIDOff[level];
        creature = gDwellingType[currTown->townType][index];
        pool = currTown->population[index];
        growth = currTown->get_growth_rate(index);
    }
    std::string name = onIcon
        ? format_string(HDText("Town.Recruit", "Recruit %s"), GetArmyName(creature))
        : std::string(GetArmyName(creature));
    if (gHDOptions.townShowsAvailableCreatures)
        return format_string(HDText("Town.Growth", "%s. {Growth: %d per week.}"),
                             name.c_str(), growth);
    return format_string(HDText("Town.Available", "%s. {Available: %d.}"),
                         name.c_str(), pool);
}

void townManager::SetPanelText(i32 slot, bool onIcon)
{
    std::string text = GetPanelText(slot, onIcon);
    strncpy(townText, text.c_str(), sizeof(townText) - 1);
    townText[sizeof(townText) - 1] = '\0';
}

void townManager::RefreshAfterRecruit()
{
    townWindow->set_bonus_display(currTown);
    townBank->Update(true, true);
    ClearArmySelection();
    RedrawTownScreen();
}

void townManager::RecruitFromPanel(i32 slot, i32 qualifier)
{
    if (!gHDOptions.active || !(kHDTownScreenExtensions & HD_TOWN_CONTROLS))
        return;
    const i32 level = GetPanelLevel(slot);
    if (level == NO_PANEL_LEVEL)
        return;
    if (qualifier & (MESSAGE_MODIFIER_CONTROL | MESSAGE_MODIFIER_ALT)) {
        BuyAvailable(level, (qualifier & MESSAGE_MODIFIER_ALT) != 0);
    } else if (level == kNumCreatureTypesPerTown) {
        DoPortalOfSummoning();
    } else if (!Era::buildingClicked(*currTown, DWELLING_0_ID + currentDwellingIDOff[level],
                                     false)) {
        g_buyCreatureWindow = new recruitUnit(currTown, currentDwellingIDOff[level], true);
        if (!g_buyCreatureWindow)
            MemError();
        {
            Era::ExtraRecruits offer(*currTown, *g_buyCreatureWindow);
            gpExec->DoDialog(g_buyCreatureWindow);
        }
        delete g_buyCreatureWindow;
    }
    RefreshAfterRecruit();
}

void townManager::RecruitAllFromPanel(i32 qualifier)
{
    if (qualifier & (MESSAGE_MODIFIER_CONTROL | MESSAGE_MODIFIER_ALT)) {
        const bool basic = (qualifier & MESSAGE_MODIFIER_ALT) != 0;
        for (i32 level = kNumCreatureTypesPerTown - 1; level >= 0; level--)
            BuyAvailable(level, basic);
    } else if (garrisonStrip) {
        RecruitAllFromTown(currTown, garrisonStrip->m_group);
    }
    RefreshAfterRecruit();
}

// The places of the creature panel that act as buttons, in the town
// window: the eight portraits with their numbers, the fort icon and the
// hall icon.
//
//     hall  fort
//     [80]  [122]                   y 413, 38 x 38
//     [0]  [1]  [2]  [3]            x 14 + 55 i, y 458, 48 x 34
//     [4]  [5]  [6]  [7]            y 506
enum EPanelPlace {
    NO_PANEL_PLACE = -1,
    PANEL_PLACE_FORT = GROWTH_BONUS_SLOTS,
    PANEL_PLACE_HALL,
    PANEL_PLACE_COUNT
};

// A place's rectangle in the drawing above.
static void GetPanelPlace(i32 place, i32& x, i32& y, i32& width, i32& height)
{
    if (place < GROWTH_BONUS_SLOTS) {
        x = 14 + 55 * (place % 4);
        y = 458 + 48 * (place / 4);
        width = 48;
        height = 34;
    } else {
        x = place == PANEL_PLACE_FORT ? 122 : 80;
        y = 413;
        width = 38;
        height = 38;
    }
}

// The place under a point of the screen, edges included, or NO_PANEL_PLACE.
i32 townManager::GetPanelPlaceAt(i32 screenX, i32 screenY) const
{
    const i32 windowX = screenX - townWindow->x;
    const i32 windowY = screenY - townWindow->y;
    for (i32 place = 0; place < PANEL_PLACE_COUNT; ++place) {
        i32 x;
        i32 y;
        i32 width;
        i32 height;
        GetPanelPlace(place, x, y, width, height);
        if (windowX >= x && windowY >= y && windowX <= x + width
            && windowY <= y + height)
            return place;
    }
    return NO_PANEL_PLACE;
}

// The HD edition's panel buttons come with its high-resolution layout.
bool townManager::HasPanelButtons() const
{
    return gHDOptions.active && (kHDTownScreenExtensions & HD_TOWN_CONTROLS)
        && gScreen.highResolutionLayout;
}

static i32 g_pressedPanelPlace = NO_PANEL_PLACE;
static TPressedArea g_pressedPanelArea;

// A left press on a place shows it pressed with the click sound; the
// release over the same place acts (Ctrl and Alt as described at
// RecruitFromPanel and RecruitAllFromPanel). A right press anywhere on a
// portrait's place shows the creature.
bool townManager::HandlePanelButton(message& msg)
{
    if (!HasPanelButtons())
        return false;
    const bool release = msg.id == MESSAGE_LEFT_BUTTON_UP
        || (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_DESELECT);
    if (release) {
        if (g_pressedPanelPlace < 0)
            return false;
        const i32 pressed = g_pressedPanelPlace;
        g_pressedPanelPlace = NO_PANEL_PLACE;
        g_pressedPanelArea.Release();
        if (GetPanelPlaceAt(msg.mouseX, msg.mouseY) != pressed)
            return true;
        if (pressed == PANEL_PLACE_HALL)
            DoHall();
        else if (pressed == PANEL_PLACE_FORT)
            RecruitAllFromPanel(msg.qualifier);
        else
            RecruitFromPanel(pressed, msg.qualifier);
        return true;
    }
    if (msg.id != MESSAGE_WIDGET)
        return false;
    const i32 place = GetPanelPlaceAt(msg.mouseX, msg.mouseY);
    if (place < 0)
        return false;
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT
        || (msg.codeX == widget::WIDGET_SELECT
            && (msg.qualifier & MESSAGE_MODIFIER_RIGHT))) {
        if (place < GROWTH_BONUS_SLOTS)
            msg.codeY = TTownScreenWindow::BONUS_0_ID + place;
        return false;
    }
    if (msg.codeX != widget::WIDGET_SELECT)
        return false;
    i32 x;
    i32 y;
    i32 width;
    i32 height;
    GetPanelPlace(place, x, y, width, height);
    g_pressedPanelArea.Press(townWindow->x + x, townWindow->y + y, width, height);
    button::PlayClickSound();
    g_pressedPanelPlace = place;
    return true;
}

void townManager::ClearArmySelection()
{
    command = TOWN_COMMAND_CLEARED;
    currStrip = NULL;
    currIndex = NO_STRIP_SELECTION;
    garrisonStrip->m_current = NO_STRIP_SELECTION;
    heroStrip->m_current = NO_STRIP_SELECTION;
    ResetStrips();
}

void Era::townHint(const char* text)
{
    strncpy(gpTownManager->townText, text, sizeof(gpTownManager->townText) - 1);
    gpTownManager->townText[sizeof(gpTownManager->townText) - 1] = 0;
    gpTownManager->ShowText();
}

void townManager::ShowText()
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = TTownScreenWindow::TOWN_TEXT_ID;
    msg.extra = reinterpret_cast<intptr_t>(townText);
    townWindow->BroadcastMessage(msg);
    townWindow->DrawWindow(false, TTownScreenWindow::TOWN_TEXT_ID,
                            TTownScreenWindow::TOWN_TEXT_ID);
    townWindow->DrawChatEdit();
    if (townWindow->m_framedArt)
        UpdateCanvas(FRAMED_SCREEN_STATUS_X, FRAMED_SCREEN_STATUS_Y, FRAMED_SCREEN_STATUS_WIDTH,
                     STATUS_BAR_HEIGHT);
    else
        UpdateCanvas(TTownScreenWindow::STATUS_X, TTownScreenWindow::STATUS_Y,
                     TTownScreenWindow::STATUS_WIDTH, TTownScreenWindow::STATUS_HEIGHT);
}

// On a screen with room for frames the high-resolution layout frames the
// guild's screen, with a shadow, up and to the left of the canvas.
TThievesGuildWindow::TThievesGuildWindow(i32 num_guilds)
    : CAdvPopup(gScreen.HasRoomForFrames() ? gScreen.popupX : gScreen.originX,
                gScreen.HasRoomForFrames() ? gScreen.popupY : gScreen.originY,
                LAYOUT_WIDTH, LAYOUT_HEIGHT,
                gScreen.HasRoomForFrames() ? SAVEBACK | FRAMED | DROP_SHADOW
                                           : SAVEBACK)
{
    m_framedArt = HasFramedScreenArt("HD_TPRan.pcx", NULL);

    Widgets.reserve(30);

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, LAYOUT_WIDTH, LAYOUT_HEIGHT, BACKGROUND_ID,
        m_framedArt ? "HD_TPRan.pcx" : "TPRank.pcx", widget::BITMAP_BORDER);
    backgroundBorder->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    Widgets.push_back(new iconWidget(317, 7, 66, 540, 700, "PRStrips.def"));
    Widgets.push_back(new iconWidget(383, 7, 66, 540, 701, "PRStrips.def",
                                     1));
    Widgets.push_back(new iconWidget(449, 7, 66, 540, 702, "PRStrips.def",
                                     2));
    Widgets.push_back(new iconWidget(515, 7, 66, 540, 703, "PRStrips.def",
                                     3));
    Widgets.push_back(new iconWidget(581, 7, 66, 540, 704, "PRStrips.def",
                                     4));
    Widgets.push_back(new iconWidget(647, 7, 66, 540, 705, "PRStrips.def",
                                     5));
    Widgets.push_back(new iconWidget(713, 7, 66, 540, 706, "PRStrips.def",
                                     6));

    Widgets.push_back(new bitmapBorder(253, 334, 62, 109, 900, "PRRed.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(319, 334, 62, 109, 901, "PRRed.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(385, 334, 62, 109, 902, "PRRed.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(451, 334, 62, 109, 903, "PRRed.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(517, 334, 62, 109, 904, "PRRed.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(583, 334, 62, 109, 905, "PRRed.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(649, 334, 62, 109, 906, "PRRed.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(715, 334, 62, 109, 907, "PRRed.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new textWidget(253, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 800, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(319, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 801, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(385, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 802, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(451, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 803, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(517, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 804, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(583, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 805, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(649, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 806, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(715, 12, 62, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 807, font::CENTER_JUSTIFIED));

    Widgets.push_back(new textWidget(26, 42, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 604, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(26, 74, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 605, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(26, 106, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 606, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(26, 138, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 607, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(26, 170, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 608, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(26, 202, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 609, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(26, 234, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 610, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(26, 266, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 611, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(26, 299, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 612, font::CENTER_JUSTIFIED));

    Widgets.push_back(new textWidget(26, 392, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 620, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(26, 450, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 621, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(26, 500, 224, 30, NULL, "medfont.fnt",
                                     font::HEADING, 622, font::CENTER_JUSTIFIED));

    const i32 statusX = m_framedArt ? i32(FRAMED_SCREEN_STATUS_X) : i32(STATUS_X);
    const i32 statusY = m_framedArt ? i32(FRAMED_SCREEN_STATUS_Y) : i32(STATUS_Y);
    Widgets.push_back(new bitmapBorder(
        statusX, statusY, STATUS_WIDTH, STATUS_BAR_HEIGHT, ROLLOVER_BACK_ID,
        m_framedArt ? "HD_TStat.pcx" : "TStatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(statusX, statusY, STATUS_WIDTH, STATUS_BAR_HEIGHT, NULL,
                                     "smalfont.fnt", font::PRIMARY, ROLLOVER_TEXT_ID,
                                     font::CENTER_JUSTIFIED));

    button* exitButton = new button(747, 556, 48, 40, DIALOG_RETURN_CLOSE,
                                    "TPMage1.def",
                                    button::eButtonNormal, button::eButtonSelected,
                                    true, KEYCODE_ENTER);
    exitButton->set_hotkey(KEYCODE_ESCAPE);
    // In the HD edition G, which opens the guild from anywhere, also
    // closes it.
    if (gHDOptions.active && gScreen.highResolutionLayout)
        exitButton->set_hotkey(KEYCODE_G);
    Widgets.push_back(exitButton);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    SetWinText(this, WIN_TEXT_THIEVES_GUILD);
    SetupThievesGuild(num_guilds);

    // A Den of Thieves shows the local player's own guilds too.
    if (gScreen.height > 607 && Era::plugins()) {
        const int player = gpGame->GetLocalPlayerGamePos();
        const std::string label = Era::guildProgress(player, gpGame->GetNumThievesGuilds(player));
        widget* line = GetWidget(ROLLOVER_TEXT_ID);
        if (!label.empty() && line) {
            textWidget* count = new textWidget(line->x, height - 45, line->width, 20, label.c_str(),
                "smalfont.fnt", font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
            Widgets.push_back(count);
            AddWidget(count, APPEND_PRIORITY);
        }
    }
}

TThievesGuildWindow::~TThievesGuildWindow()
{
    delete m_resourceDisplay;
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void TThievesGuildWindow::SetRolloverText(i32 codeY)
{
    switch (codeY) {
    case HERO_P0: case HERO_P1: case HERO_P2: case HERO_P3:
    case HERO_P4: case HERO_P5: case HERO_P6: case HERO_P7:
        strcpy(gText, gpGame->GetHero(g_guildBestHeroIndex[codeY - HERO_P0])->get_name());
        break;
    case CREATURE_P0: case CREATURE_P1: case CREATURE_P2: case CREATURE_P3:
    case CREATURE_P4: case CREATURE_P5: case CREATURE_P6: case CREATURE_P7:
        strcpy(gText, GetArmyName(
            g_guildBestCreatureStacks[codeY - CREATURE_P0].armies[
                g_guildBestStackIndices[codeY - CREATURE_P0]]));
        break;
    case BEST_HERO_ATTACK_P0: case BEST_HERO_ATTACK_P1: case BEST_HERO_ATTACK_P2: case BEST_HERO_ATTACK_P3:
    case BEST_HERO_ATTACK_P4: case BEST_HERO_ATTACK_P5: case BEST_HERO_ATTACK_P6: case BEST_HERO_ATTACK_P7:
        sprintf(gText, "%s", gStatNames[ePriSkillAttack]);
        break;
    case BEST_HERO_DEFENSE_P0: case BEST_HERO_DEFENSE_P1: case BEST_HERO_DEFENSE_P2: case BEST_HERO_DEFENSE_P3:
    case BEST_HERO_DEFENSE_P4: case BEST_HERO_DEFENSE_P5: case BEST_HERO_DEFENSE_P6: case BEST_HERO_DEFENSE_P7:
        sprintf(gText, "%s", gStatNames[ePriSkillDefense]);
        break;
    case BEST_HERO_POWER_P0: case BEST_HERO_POWER_P1: case BEST_HERO_POWER_P2: case BEST_HERO_POWER_P3:
    case BEST_HERO_POWER_P4: case BEST_HERO_POWER_P5: case BEST_HERO_POWER_P6: case BEST_HERO_POWER_P7:
        sprintf(gText, "%s", gStatNames[ePriSkillPower]);
        break;
    case BEST_HERO_KNOWLEDGE_P0: case BEST_HERO_KNOWLEDGE_P1: case BEST_HERO_KNOWLEDGE_P2: case BEST_HERO_KNOWLEDGE_P3:
    case BEST_HERO_KNOWLEDGE_P4: case BEST_HERO_KNOWLEDGE_P5: case BEST_HERO_KNOWLEDGE_P6: case BEST_HERO_KNOWLEDGE_P7:
        sprintf(gText, "%s", gStatNames[ePriSkillKnowledge]);
        break;
    case DIALOG_RETURN_CLOSE:
        strcpy(gText, (*GameText)[GENERAL_TEXT_EXIT]);
        break;
    default:
        strcpy(gText, "");
        break;
    }

    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, ROLLOVER_TEXT_ID,
                     reinterpret_cast<intptr_t>(gText));
    DrawWindow(false, ROLLOVER_BACK_ID, ROLLOVER_TEXT_ID);
    if (m_framedArt)
        gpWindowManager->UpdateScreen(x + FRAMED_SCREEN_STATUS_X, y + FRAMED_SCREEN_STATUS_Y,
                                      FRAMED_GUILD_STATUS_WIDTH, STATUS_BAR_HEIGHT);
    else
        gpWindowManager->UpdateScreen(x + STATUS_X - 1, y + STATUS_Y, STATUS_WIDTH + 2,
                                      STATUS_BAR_HEIGHT);
}

// On a larger screen the guilds' windows leave a pointer outside them
// alone, so the status line keeps its text.
static bool IsPointerOutside(const heroWindow& window, const message& msg)
{
    return gScreen.highResolutionLayout && msg.id == MESSAGE_MOUSE_MOVE
        && !window.Contains(msg.mouseX, msg.mouseY);
}

// Only the local player's portraits open detailed views. Right-clicking
// a primary skill in any column displays its description.
i32 TThievesGuildWindow::WindowHandler(message& msg)
{
    if (IsPointerOutside(*this, msg))
        return MESSAGE_DISPATCH_CONSUME;
    i32 result = CAdvPopup::WindowHandler(msg);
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
                                     NULL, NULL,
                                     VIEW_ARMY_X, VIEW_ARMY_Y, false, true);
                break;
            case BEST_HERO_ATTACK_P0: case BEST_HERO_ATTACK_P1: case BEST_HERO_ATTACK_P2: case BEST_HERO_ATTACK_P3:
            case BEST_HERO_ATTACK_P4: case BEST_HERO_ATTACK_P5: case BEST_HERO_ATTACK_P6: case BEST_HERO_ATTACK_P7:
                NormalDialog(gStatDesc[ePriSkillAttack], NORMAL_DIALOG_POPUP);
                break;
            case BEST_HERO_DEFENSE_P0: case BEST_HERO_DEFENSE_P1: case BEST_HERO_DEFENSE_P2: case BEST_HERO_DEFENSE_P3:
            case BEST_HERO_DEFENSE_P4: case BEST_HERO_DEFENSE_P5: case BEST_HERO_DEFENSE_P6: case BEST_HERO_DEFENSE_P7:
                NormalDialog(gStatDesc[ePriSkillDefense], NORMAL_DIALOG_POPUP);
                break;
            case BEST_HERO_POWER_P0: case BEST_HERO_POWER_P1: case BEST_HERO_POWER_P2: case BEST_HERO_POWER_P3:
            case BEST_HERO_POWER_P4: case BEST_HERO_POWER_P5: case BEST_HERO_POWER_P6: case BEST_HERO_POWER_P7:
                NormalDialog(gStatDesc[ePriSkillPower], NORMAL_DIALOG_POPUP);
                break;
            case BEST_HERO_KNOWLEDGE_P0: case BEST_HERO_KNOWLEDGE_P1: case BEST_HERO_KNOWLEDGE_P2: case BEST_HERO_KNOWLEDGE_P3:
            case BEST_HERO_KNOWLEDGE_P4: case BEST_HERO_KNOWLEDGE_P5: case BEST_HERO_KNOWLEDGE_P6: case BEST_HERO_KNOWLEDGE_P7:
                NormalDialog(gStatDesc[ePriSkillKnowledge], NORMAL_DIALOG_POPUP);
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

// Each hall slot sits at one column and row of the grid below. A slot
// has a 150 x 70 picture, a 17-pixel name bar 71 pixels below its top
// and a 16 x 16 check mark at (+135, +54). Columns are 97 pixels apart,
// so the pictures of one row use only the even or only the odd columns.
// Every town puts its seven dwellings in the bottom two rows. Castle:
//
//   x     34      131     228     325     422     519     616
//   y 37  hall            fort            tavern          smith
//     141         market          guild           dock
//     245                 extra 0         horde
//     349 dwell 0         dwell 1         dwell 2         dwell 3
//     453         dwell 4         dwell 5         dwell 6
THallWindow::THallWindow(TTownType which)
    : CAdvPopup(gScreen.originX, gScreen.originY, LAYOUT_WIDTH, LAYOUT_HEIGHT, NORMAL)
{
    struct HallSlot {
        u8 column;
        u8 row;
    };
    struct HallLayout {
        const char* background;
        // The high-resolution interface's picture of the same grid.
        const char* framedBackground;
        const char* icons;
        HallSlot buildings[CASTLE_HALL_SLOT_COUNT - kNumCreatureTypesPerTown];
    };

    static const i32 slotX[7] = { 34, 131, 228, 325, 422, 519, 616 };
    static const i32 slotY[5] = { 37, 141, 245, 349, 453 };

    // The seven dwellings precede the town-specific slots in castleSlotsBase.
    static const HallSlot dwellings[kNumCreatureTypesPerTown] = {
        {0, 3}, {2, 3}, {4, 3}, {6, 3}, {1, 4}, {3, 4}, {5, 4}
    };
    static const HallLayout layouts[kNumTownTypes] = {
        { // Castle
            "TPTHBkCs.pcx", "HD_THBCs.pcx", "hallcstl.def",
            { {3, 1}, {4, 0}, {5, 1}, {1, 1}, {2, 0}, {0, 0}, {6, 0}, {4, 2}, {2, 2} }
        },
        { // Rampart
            "TPTHBkRm.pcx", "HD_THBRm.pcx", "hallramp.def",
            { {3, 1}, {4, 0}, {1, 1}, {2, 0}, {0, 0}, {6, 0}, {5, 2}, {3, 2}, {1, 2}, {5, 1} }
        },
        { // Tower
            "TPTHBkTw.pcx", "HD_THBTw.pcx", "halltowr.def",
            { {2, 1}, {4, 0}, {4, 1}, {0, 1}, {2, 0}, {0, 0}, {6, 0}, {5, 2}, {3, 2}, {6, 1}, {1, 2} }
        },
        { // Inferno
            "TPTHBkTw.pcx", "HD_THBTw.pcx", "hallinfr.def",
            { {2, 1}, {4, 0}, {0, 1}, {2, 0}, {0, 0}, {6, 0}, {3, 2}, {6, 1}, {1, 2}, {4, 1}, {5, 2} }
        },
        { // Necropolis
            "TPTHBkTw.pcx", "HD_THBTw.pcx", "hallnecr.def",
            { {2, 1}, {4, 0}, {6, 1}, {0, 1}, {2, 0}, {0, 0}, {6, 0}, {5, 2}, {4, 1}, {3, 2}, {1, 2} }
        },
        { // Dungeon
            "TPTHBkTw.pcx", "HD_THBTw.pcx", "halldung.def",
            { {2, 1}, {4, 0}, {0, 1}, {2, 0}, {0, 0}, {6, 0}, {5, 2}, {1, 2}, {4, 1}, {6, 1}, {3, 2} }
        },
        { // Stronghold
            "TPTHBkTw.pcx", "HD_THBTw.pcx", "hallstrn.def",
            { {2, 1}, {4, 0}, {0, 1}, {2, 0}, {0, 0}, {6, 0}, {5, 2}, {1, 2}, {3, 2}, {4, 1}, {6, 1} }
        },
        { // Fortress
            "TPTHBkRm.pcx", "HD_THBRm.pcx", "hallfort.def",
            { {3, 1}, {4, 0}, {5, 1}, {1, 1}, {2, 0}, {0, 0}, {6, 0}, {5, 2}, {3, 2}, {1, 2} }
        },
        { // Conflux
            "TPTHBkRm.pcx", "HD_THBRm.pcx", "hallelem.def",
            { {3, 1}, {4, 0}, {5, 1}, {1, 1}, {2, 0}, {0, 0}, {6, 0}, {5, 2}, {3, 2}, {1, 2} }
        }
    };

    // One background, four widgets per building and four common controls.
    Widgets.reserve(1 + 4 * CASTLE_HALL_SLOT_COUNT + 4);
    m_framedArt = false;
    if (which >= eTownCastle && which < kNumTownTypes) {
        const HallLayout& layout = layouts[which];
        m_framedArt = HasFramedScreenArt(layout.framedBackground, "HD_kRes4.pcx");
        Widgets.push_back(new bitmapBorder(
            0, 0, LAYOUT_WIDTH, LAYOUT_HEIGHT, BACKGROUND_ID,
            m_framedArt ? layout.framedBackground : layout.background,
            widget::BITMAP_BORDER));
        for (i32 i = 0; i < g_hallBuildingCounts[which]; ++i) {
            const HallSlot slot = i < kNumCreatureTypesPerTown
                ? dwellings[i] : layout.buildings[i - kNumCreatureTypesPerTown];
            const i32 left = slotX[slot.column];
            const i32 top = slotY[slot.row];
            const i32 barLeft = left - 1;
            const i32 barTop = top + 71;
            // Only Castle starts its labels one pixel to the right of the bars.
            const i32 labelLeft = which == eTownCastle ? left : barLeft;

            Widgets.push_back(new iconWidget(barLeft, barTop, 150, 17,
                CASTLE_BUILD_FRAME_FIRST_ID + i, "TPTHBar.def"));
            Widgets.push_back(new textWidget(labelLeft, barTop, 150, 17, NULL,
                "smalfont.fnt", font::PRIMARY, CASTLE_BUILD_NAME_FIRST_ID + i,
                font::CENTER_JUSTIFIED));
            Widgets.push_back(new iconWidget(left, top, 150, 70,
                CASTLE_BUILD_ICON_FIRST_ID + i, layout.icons));
            Widgets.push_back(new iconWidget(left + 135, top + 54, 16, 16,
                CASTLE_BUILD_BUTTON_FIRST_ID + i, "TPTHChk.def"));
        }
    }

    const i32 statusY = m_framedArt ? i32(FRAMED_SCREEN_STATUS_Y) : i32(STATUS_Y);
    Widgets.push_back(new bitmapBorder(
        STATUS_X, statusY, STATUS_WIDTH, STATUS_BAR_HEIGHT, CASTLE_ROLLOVER_DRAW_FIRST_ID,
        m_framedArt ? "HD_TStat.pcx" : "TStatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(STATUS_X, statusY, STATUS_WIDTH, STATUS_BAR_HEIGHT,
                                     NULL, "smalfont.fnt",
                                     font::PRIMARY, CASTLE_ROLLOVER_TEXT_ID,
                                     font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(0, 0, LAYOUT_WIDTH, 30,
                                     (*GameText)[GENERAL_TEXT_HALL],
                                     "bigfont.fnt", font::PRIMARY, 503, font::CENTER_JUSTIFIED));

    button* exitButton = new button(748, 556, 48, 40, DIALOG_RETURN_CLOSE,
                                    "TPMage1.def",
                                    button::eButtonNormal, button::eButtonSelected,
                                    true, KEYCODE_ENTER);
    exitButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(exitButton);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

THallWindow::~THallWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// The guild reserves six IDs per level in each group. Dots are gaps
// in the numbering. The last slot on each row needs the Tower library.
//
//   level    frames                scrolls
//     1      10 11 12 13 14 15     40 41 42 43 44 45
//     2      16 17 18 19 20  .     46 47 48 49 50  .
//     3      22 23 24 25  .  .     52 53 54 55  .  .
//     4      28 29 30  .  .  .     58 59 60  .  .  .
//     5      34 35  .  .  .  .     64 65  .  .  .  .

TMageGuildWindow::TMageGuildWindow()
    : CAdvPopup(gScreen.originX, gScreen.originY, LAYOUT_WIDTH, LAYOUT_HEIGHT, NORMAL)
{
    // The high-resolution interface takes the title bar from the top of
    // the Castle's hall.
    m_framedArt = HasFramedScreenArt("HD_TPMag.pcx", NULL)
        && HasInterfaceArt("HD_THBCs.pcx");

    Widgets.reserve(79);

    Widgets.push_back(new bitmapBorder16(
        0, 0, LAYOUT_WIDTH, LAYOUT_HEIGHT, BACKGROUND_ID,
        m_framedArt ? "HD_TPMag.pcx" : "TPMage.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        332, 76, 141, 217, 1,
        g_mageGuildBackgroundNames[gpTownManager->currTown->townType], widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(222, 445, 83, 61, 10, "TPMageS.def"));
    Widgets.push_back(new iconWidget(312, 445, 83, 61, 11, "TPMageS.def"));
    Widgets.push_back(new iconWidget(402, 445, 83, 61, 12, "TPMageS.def"));
    Widgets.push_back(new iconWidget(520, 445, 83, 61, 13, "TPMageS.def"));
    Widgets.push_back(new iconWidget(610, 445, 83, 61, 14, "TPMageS.def"));
    Widgets.push_back(new iconWidget(700, 445, 83, 61, 15, "TPMageS.def"));
    Widgets.push_back(new iconWidget(48, 53, 83, 61, 16, "TPMageS.def"));
    Widgets.push_back(new iconWidget(48, 147, 83, 61, 17, "TPMageS.def"));
    Widgets.push_back(new iconWidget(48, 241, 83, 61, 18, "TPMageS.def"));
    Widgets.push_back(new iconWidget(48, 335, 83, 61, 19, "TPMageS.def"));
    Widgets.push_back(new iconWidget(48, 429, 83, 61, 20, "TPMageS.def"));

    Widgets.push_back(new iconWidget(570, 82, 83, 61, 22, "TPMageS.def"));
    Widgets.push_back(new iconWidget(672, 82, 83, 61, 23, "TPMageS.def"));
    Widgets.push_back(new iconWidget(570, 157, 83, 61, 24, "TPMageS.def"));
    Widgets.push_back(new iconWidget(672, 157, 83, 61, 25, "TPMageS.def"));

    Widgets.push_back(new iconWidget(183, 42, 83, 61, 28, "TPMageS.def"));
    Widgets.push_back(new iconWidget(183, 148, 83, 61, 29, "TPMageS.def"));
    Widgets.push_back(new iconWidget(183, 253, 83, 61, 30, "TPMageS.def"));

    Widgets.push_back(new iconWidget(491, 325, 83, 61, 34, "TPMageS.def"));
    Widgets.push_back(new iconWidget(591, 325, 83, 61, 35, "TPMageS.def"));

    Widgets.push_back(new iconWidget(222, 445, 83, 61, 40, "spellscr.def"));
    Widgets.push_back(new iconWidget(312, 445, 83, 61, 41, "spellscr.def"));
    Widgets.push_back(new iconWidget(402, 445, 83, 61, 42, "spellscr.def"));
    Widgets.push_back(new iconWidget(520, 445, 83, 61, 43, "spellscr.def"));
    Widgets.push_back(new iconWidget(610, 445, 83, 61, 44, "spellscr.def"));
    Widgets.push_back(new iconWidget(700, 445, 83, 61, 45, "spellscr.def"));
    Widgets.push_back(new iconWidget(48, 53, 83, 61, 46, "spellscr.def"));
    Widgets.push_back(new iconWidget(48, 147, 83, 61, 47, "spellscr.def"));
    Widgets.push_back(new iconWidget(48, 241, 83, 61, 48, "spellscr.def"));
    Widgets.push_back(new iconWidget(48, 335, 83, 61, 49, "spellscr.def"));
    Widgets.push_back(new iconWidget(48, 429, 83, 61, 50, "spellscr.def"));

    Widgets.push_back(new iconWidget(570, 82, 83, 61, 52, "spellscr.def"));
    Widgets.push_back(new iconWidget(672, 82, 83, 61, 53, "spellscr.def"));
    Widgets.push_back(new iconWidget(570, 157, 83, 61, 54, "spellscr.def"));
    Widgets.push_back(new iconWidget(672, 157, 83, 61, 55, "spellscr.def"));

    Widgets.push_back(new iconWidget(183, 42, 83, 61, 58, "spellscr.def"));
    Widgets.push_back(new iconWidget(183, 148, 83, 61, 59, "spellscr.def"));
    Widgets.push_back(new iconWidget(183, 253, 83, 61, 60, "spellscr.def"));

    Widgets.push_back(new iconWidget(491, 325, 83, 61, 64, "spellscr.def"));
    Widgets.push_back(new iconWidget(591, 325, 83, 61, 65, "spellscr.def"));

    if (m_framedArt) {
        // The town's wall behind the window, the frames and the scrolls
        // hang lower.
        const i32 titleHeight = 22;
        for (std::vector<widget*>::iterator placed = Widgets.begin() + 1;
             placed != Widgets.end(); ++placed)
            (*placed)->y = static_cast<i16>((*placed)->y + titleHeight);

        Widgets.push_back(new bitmapBorder(
            FRAMED_SCREEN_STATUS_X, FRAMED_SCREEN_STATUS_Y, STATUS_WIDTH - 2, STATUS_BAR_HEIGHT,
            ROLLOVER_BACK_ID, "HD_TStat.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new textWidget(
            FRAMED_SCREEN_STATUS_X, FRAMED_SCREEN_STATUS_Y, STATUS_WIDTH, STATUS_BAR_HEIGHT, NULL,
            "smalfont.fnt",
            font::PRIMARY, ROLLOVER_TEXT_ID, font::CENTER_JUSTIFIED));
        bitmapBorder* title = new bitmapBorder(
            0, 0, LAYOUT_WIDTH, titleHeight + 1, TITLE_BACK_ID, "HD_THBCs.pcx",
            widget::BITMAP_BORDER);
        title->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
        Widgets.push_back(title);
        Widgets.push_back(new textWidget(
            -1, 0, LAYOUT_WIDTH, 26, cTownCommand[TOWN_TEXT_MAGE_GUILD], "bigfont.fnt",
            font::PRIMARY, TITLE_TEXT_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    } else {
        Widgets.push_back(new bitmapBorder(STATUS_X + 1, STATUS_Y, STATUS_WIDTH - 2,
                                           STATUS_BAR_HEIGHT, ROLLOVER_BACK_ID,
                                           "TStatBar.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new textWidget(STATUS_X, STATUS_Y, STATUS_WIDTH, STATUS_BAR_HEIGHT,
                                         NULL, "smalfont.fnt", font::PRIMARY, ROLLOVER_TEXT_ID,
                                         font::CENTER_JUSTIFIED));
    }

    button* exitButton = new button(m_framedArt ? 748 : 747, 556, 48, 40,
                                    DIALOG_RETURN_CLOSE,
                                    "TPMage1.def",
                                    button::eButtonNormal, button::eButtonSelected,
                                    true, KEYCODE_ENTER);
    exitButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(exitButton);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TMageGuildWindow::~TMageGuildWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void TMageGuildWindow::SetRolloverText(i32 codeY)
{
    i32 level, spell, column;
    i32 slot = -1;
    if (codeY >= 10 && codeY < 36)
        slot = codeY - 10;
    if (codeY >= 40 && codeY < 66)
        slot = codeY - 40;

    if (slot != -1) {
        town* thisTown = gpTownManager->currTown;
        level = slot / MAGE_GUILD_COLUMNS;
        column = slot % MAGE_GUILD_COLUMNS;
        if (thisTown->townType == eTownConflux
            && (thisTown->HasBuilding(HOLY_GRAIL_ID, true))) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_ARTIFACT_MAKES_ALL_SPELLS_AVAILABLE_FORMAT],
                    GetBuildingName(eTownConflux, HOLY_GRAIL_ID));
        } else if (column >= thisTown->maxTownSpellAvailable[level]) {
            strcpy(gText, "");
        } else {
            spell = thisTown->townSpells[level][column];
            strcpy(gText, akSpellTraits[spell].m_name);
        }
    } else if (codeY == DIALOG_RETURN_CLOSE) {
        strcpy(gText, (*GameText)[GENERAL_TEXT_EXIT_MAGE_GUILD]);
    } else {
        strcpy(gText, "");
    }

    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 3,
                     reinterpret_cast<intptr_t>(gText));
    DrawWindow(false, 2, 3);
    if (m_framedArt)
        gpWindowManager->UpdateScreen(x + FRAMED_SCREEN_STATUS_X, y + FRAMED_SCREEN_STATUS_Y,
                                      FRAMED_GUILD_STATUS_WIDTH, STATUS_BAR_HEIGHT);
    else
        gpWindowManager->UpdateScreen(x + STATUS_X, y + STATUS_Y, STATUS_WIDTH, STATUS_BAR_HEIGHT);
}

// The Grail in Conflux makes all spells available. Every slot then
// displays the Grail message. Otherwise only occupied slots respond.
i32 TMageGuildWindow::WindowHandler(message& msg)
{
    if (IsPointerOutside(*this, msg))
        return MESSAGE_DISPATCH_CONSUME;
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
        case widget::WIDGET_RIGHT_SELECT: {
            i32 column, spell, level, slot;
            i32 qualifier = (msg.qualifier & MESSAGE_MODIFIER_RIGHT) || msg.codeX==widget::WIDGET_RIGHT_SELECT;
            slot = -1;
            if (msg.codeY >= 10 && msg.codeY < 36)
                slot = msg.codeY - 10;
            if (msg.codeY >= 40 && msg.codeY < 66)
                slot = msg.codeY - 40;
            if (slot != -1) {
                town* thisTown = gpTownManager->currTown;
                level = slot / MAGE_GUILD_COLUMNS;
                column = slot % MAGE_GUILD_COLUMNS;
                // Retail bug: this comes before the test for an empty slot.
                // With the Aurora Borealis, the empty places of the guild
                // wall react too: they show this text under the mouse and
                // open the message on a click.
                if (thisTown->townType == eTownConflux
                    && thisTown->HasBuilding(HOLY_GRAIL_ID, true)) {
                    NormalDialog(
                        format_string(
                            (*GameText)[GENERAL_TEXT_ARTIFACT_MAKES_ALL_SPELLS_AVAILABLE_FORMAT],
                            GetBuildingName(eTownConflux, HOLY_GRAIL_ID))
                            .c_str(),
                        qualifier ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT);
                    return MESSAGE_DISPATCH_CONSUME;
                }
                if (column >= gpTownManager->currTown->maxTownSpellAvailable[level])
                    return MESSAGE_DISPATCH_CONSUME;
                spell = gpTownManager->currTown->townSpells[level][column];
                NormalDialog(akSpellTraits[spell].m_description[0],
                             qualifier ? NORMAL_DIALOG_POPUP
                                       : NORMAL_DIALOG_DEFAULT,
                             DIALOG_CENTER, DIALOG_CENTER, RES_SPELL, spell);
                return MESSAGE_DISPATCH_CONSUME;
            }
        }
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY == gpWindowManager->lastHover)
            return MESSAGE_DISPATCH_CONSUME;
        gpWindowManager->lastHover = msg.codeY;
        SetRolloverText(msg.codeY);
        break;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

void townManager::create_popup_bank(heroWindow* parent,
                                    TResourceDisplay::ELayout layout)
{
    if (townPopupBank) {
        delete townPopupBank;
        townPopupBank = NULL;
    }
    townPopupBank = new TResourceDisplay(parent, layout);
    townPopupBank->Update(true, false);
}

// Offer a spellbook to the visiting hero first, or to the garrison
// hero if nobody is visiting. The Yog campaign uses Solmyr's slot
// for the hero who refuses magic, as in hero::CheckLevel.
void townManager::handle_mage_guild_click()
{
    hero* currentHero = NULL;
    if (currTown->occupyingHero != eHeroNone)
        currentHero = gpGame->GetHero(currTown->occupyingHero);
    else if (currTown->garrisonHero != eHeroNone)
        currentHero = gpGame->GetHero(currTown->garrisonHero);

    if (currentHero && !currentHero->HasArtifact(eArtifactSpellbook) && gpCurPlayer->IsLocalHuman()) {
        if (gbInCampaign
            && currentHero->id == eHeroSolmyr
            && gpGame->sCampaign.getCurrentCampaign()
                   == CAMPAIGN_YOG) {
            NormalDialog((*GameText)[GENERAL_TEXT_YOG_REJECTS_MAGIC], NORMAL_DIALOG_DEFAULT);
            return;
        // ERA shows the guild to a hero without a book as well.
        } else if (gpCurPlayer->resources[GOLD] < SPELLBOOK_GOLD_COST) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELLBOOK_CANNOT_AFFORD],
                         NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER, RES_ARTIFACT, eArtifactSpellbook);
            if (!Era::plugins())
                return;
        } else {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELLBOOK_PURCHASE_PROMPT],
                         NORMAL_DIALOG_YESNO, DIALOG_CENTER, DIALOG_CENTER, RES_ARTIFACT, eArtifactSpellbook);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE) {
                if (!Era::plugins())
                    return;
            } else {
                type_artifact artifact(eArtifactSpellbook);
                currentHero->GiveArtifact(artifact, true, true);
                gpCurPlayer->resources[GOLD] -= SPELLBOOK_GOLD_COST;
            }
        }
    }

    TMageGuildWindow* const guild = new TMageGuildWindow();
    dialogWindow = guild;
    if (!dialogWindow)
        MemError();
    SetupMage(dialogWindow);

    create_popup_bank(guild, guild->m_framedArt ? TResourceDisplay::BAR_HIDDEN
                                                : TResourceDisplay::BAR_NARROW);
    // The popup resource bar goes into the active network handler after
    // the helper returns.
    if (pNetMsgHandler)
        pNetMsgHandler->SetResourceDisplay(townPopupBank);

    dialogWindow->DrawWindow(true);
    gpWindowManager->UpdateScreen();
    dialogWindow->DoModal(false);

    if (pNetMsgHandler)
        pNetMsgHandler->SetResourceDisplay(townBank);
    delete townPopupBank;
    townPopupBank = NULL;
    delete dialogWindow;
}

// The game cuts three rows off the lower edge of the window's picture;
// the HD edition shows them.
static i32 GarrisonWindowHeight()
{
    return gHDOptions.active && kHDFixCosmetic ? 395 : 392;
}

type_garrison_base_window::type_garrison_base_window(hero* inHero,
                                                     i32 garrison_owner,
                                                     armyGroup& garrison_army)
    : CAdvPopup(gScreen.originX + 125, gScreen.originY + 102, 549,
                GarrisonWindowHeight(), SAVEBACK | DROP_SHADOW)
{
    thisHero = inHero;
    is_join_dialog = false;
    Widgets.reserve(51);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, BACKGROUND_ID,
                                       "garrison.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(
        28, 126, PLAYER_CREST_WIDTH, PLAYER_CREST_HEIGHT, STRIP_TOP_OWNER_CREST_ID,
        "crest58.def"));
    Widgets.push_back(new bitmapBorder(
        28, 222, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT, STRIP_BOTTOM_PORTRAIT_ID,
        NULL, widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(
        92, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_ICON_ID + 0,
                                     "twcrport.def"));
    Widgets.push_back(new iconWidget(
        154, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_ICON_ID + 1,
                                     "twcrport.def"));
    Widgets.push_back(new iconWidget(
        216, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_ICON_ID + 2,
                                     "twcrport.def"));
    Widgets.push_back(new iconWidget(
        278, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_ICON_ID + 3,
                                     "twcrport.def"));
    Widgets.push_back(new iconWidget(
        340, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_ICON_ID + 4,
                                     "twcrport.def"));
    Widgets.push_back(new iconWidget(
        402, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_ICON_ID + 5,
                                     "twcrport.def"));
    Widgets.push_back(new iconWidget(
        464, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_ICON_ID + 6,
                                     "twcrport.def"));

    Widgets.push_back(new textWidget(92, 175, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_TOP_NUMBER_ID + 0,
                                     font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(154, 175, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_TOP_NUMBER_ID + 1,
                                     font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(216, 175, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_TOP_NUMBER_ID + 2,
                                     font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(278, 175, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_TOP_NUMBER_ID + 3,
                                     font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(340, 175, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_TOP_NUMBER_ID + 4,
                                     font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(402, 175, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_TOP_NUMBER_ID + 5,
                                     font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(464, 175, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_TOP_NUMBER_ID + 6,
                                     font::RIGHT_JUSTIFIED));

    Widgets.push_back(new iconWidget(
        92, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_SELECTOR_ID + 0,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        154, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_SELECTOR_ID + 1,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        216, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_SELECTOR_ID + 2,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        278, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_SELECTOR_ID + 3,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        340, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_SELECTOR_ID + 4,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        402, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_SELECTOR_ID + 5,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        464, 126, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_TOP_SELECTOR_ID + 6,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));

    Widgets.push_back(new iconWidget(
        92, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_ICON_ID + 0,
                                     "twcrport.def"));
    Widgets.push_back(new iconWidget(
        154, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_ICON_ID + 1,
                                     "twcrport.def"));
    Widgets.push_back(new iconWidget(
        216, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_ICON_ID + 2,
                                     "twcrport.def"));
    Widgets.push_back(new iconWidget(
        278, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_ICON_ID + 3,
                                     "twcrport.def"));
    Widgets.push_back(new iconWidget(
        340, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_ICON_ID + 4,
                                     "twcrport.def"));
    Widgets.push_back(new iconWidget(
        402, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_ICON_ID + 5,
                                     "twcrport.def"));
    Widgets.push_back(new iconWidget(
        464, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_ICON_ID + 6,
                                     "twcrport.def"));

    Widgets.push_back(new textWidget(92, 271, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_BOTTOM_NUMBER_ID + 0,
                                     font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(154, 271, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_BOTTOM_NUMBER_ID + 1,
                                     font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(216, 271, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_BOTTOM_NUMBER_ID + 2,
                                     font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(278, 271, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_BOTTOM_NUMBER_ID + 3,
                                     font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(340, 271, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_BOTTOM_NUMBER_ID + 4,
                                     font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(402, 271, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_BOTTOM_NUMBER_ID + 5,
                                     font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(464, 271, STACK_ICON_WIDTH, 20, "",
                                     "Verd10B.fnt", font::WHITE, STRIP_BOTTOM_NUMBER_ID + 6,
                                     font::RIGHT_JUSTIFIED));

    Widgets.push_back(new iconWidget(
        92, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_SELECTOR_ID + 0,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        154, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_SELECTOR_ID + 1,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        216, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_SELECTOR_ID + 2,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        278, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_SELECTOR_ID + 3,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        340, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_SELECTOR_ID + 4,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        402, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_SELECTOR_ID + 5,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));
    Widgets.push_back(new iconWidget(
        464, 222, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, STRIP_BOTTOM_SELECTOR_ID + 6,
        "twcrport.def", CREATURE_PORTRAIT_SELECTION_FRAME));

    const char* const statusBar =
        gScreen.highResolutionLayout && HasInterfaceArt("HD_TStat.pcx")
            ? "HD_TStat.pcx" : "TStatBar.pcx";
    Widgets.push_back(new bitmapBorder(7, 369, 535, 19, ROLLOVER_BACK_ID,
                                       statusBar, widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(0, 369, 549, 19, "",
                                     "smalfont.fnt", font::WHITE, ROLLOVER_TEXT_ID,
                                     font::CENTER_JUSTIFIED));
    Widgets.push_back(new button(
        88, 314, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, DIVIDE_BUTTON_ID,
        "iDv6432.def", button::eButtonNormal, button::eButtonSelected,
        false, KEYCODE_D));

    // The OK button uses only 30 rows of the 32-pixel sprite for clicks.
    button* okButton = new button(
        399, 314, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_OK,
        "iOK6432.def", button::eButtonNormal, button::eButtonSelected,
        true, KEYCODE_ENTER);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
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

    gpTownManager->garrisonStrip = new strip(x + 28, y + 126, 0,
                                         TTownScreenWindow::CREST_ICONS,
                                         garrison_owner, garrison_owner, NULL,
                                         &garrison_army, STRIP_TOP_OWNER_CREST_ID,
                                         false, this);
    if (!gpTownManager->garrisonStrip)
        MemError();
    gpTownManager->heroStrip = new strip(x + 28, y + 222, 1,
                                         TTownScreenWindow::HERO_ICONS,
                                         inHero->portrait, inHero->playerOwner,
                                         inHero, &inHero->heroArmy,
                                         STRIP_BOTTOM_PORTRAIT_ID, false, this);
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

type_garrison_base_window::~type_garrison_base_window()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// The strip of a garrison window army widget and its slot, NO_ARMY_SLOT for
// the crest or the hero's portrait.
static strip* GetArmySlot(i32 id, i32& slot)
{
    slot = NO_ARMY_SLOT;
    if (id >= STRIP_TOP_SELECTOR_ID
        && id < STRIP_TOP_SELECTOR_ID + armyGroup::ARMY_GROUP_SLOT_COUNT) {
        slot = id - STRIP_TOP_SELECTOR_ID;
        return gpTownManager->garrisonStrip;
    }
    if (id >= STRIP_BOTTOM_SELECTOR_ID
        && id < STRIP_BOTTOM_SELECTOR_ID + armyGroup::ARMY_GROUP_SLOT_COUNT) {
        slot = id - STRIP_BOTTOM_SELECTOR_ID;
        return gpTownManager->heroStrip;
    }
    if (id == STRIP_TOP_OWNER_CREST_ID || id == STRIP_TOP_OWNER_SELECTOR_ID)
        return gpTownManager->garrisonStrip;
    if (id == STRIP_BOTTOM_PORTRAIT_ID || id == STRIP_BOTTOM_OWNER_SELECTOR_ID)
        return gpTownManager->heroStrip;
    return NULL;
}

// The garrison window shares the town manager's command and status text.
// Reset the command before each mouseover so blank slots do nothing.
void type_garrison_base_window::SetCommandAndText(message& msg)
{
    i32 code = msg.codeY;
    gpTownManager->command = -2;

    switch (code) {
    case DIALOG_RETURN_CLOSE:
        strcpy(gpTownManager->townText, cTownCommand[8]);
        break;

    case STRIP_TOP_SELECTOR_ID + 0:
    case STRIP_TOP_SELECTOR_ID + 1:
    case STRIP_TOP_SELECTOR_ID + 2:
    case STRIP_TOP_SELECTOR_ID + 3:
    case STRIP_TOP_SELECTOR_ID + 4:
    case STRIP_TOP_SELECTOR_ID + 5:
    case STRIP_TOP_SELECTOR_ID + 6:
        gpTownManager->ArmyCommand(gpTownManager->garrisonStrip,
            code - STRIP_TOP_SELECTOR_ID,
            msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS, is_join_dialog);
        break;

    case STRIP_BOTTOM_PORTRAIT_ID:
        gpTownManager->destStrip = gpTownManager->heroStrip;
        gpTownManager->destIndex = -1;
        gpTownManager->command = TOWN_COMMAND_VIEW_HERO;
        break;

    case STRIP_BOTTOM_SELECTOR_ID + 0:
    case STRIP_BOTTOM_SELECTOR_ID + 1:
    case STRIP_BOTTOM_SELECTOR_ID + 2:
    case STRIP_BOTTOM_SELECTOR_ID + 3:
    case STRIP_BOTTOM_SELECTOR_ID + 4:
    case STRIP_BOTTOM_SELECTOR_ID + 5:
    case STRIP_BOTTOM_SELECTOR_ID + 6:
        gpTownManager->ArmyCommand(gpTownManager->heroStrip,
            code - STRIP_BOTTOM_SELECTOR_ID,
            msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS, is_join_dialog);
        break;

    case DIVIDE_BUTTON_ID:
        if (gpTownManager->srcIndex == -2)
            strcpy(gpTownManager->townText, cTownCommand[3]);
        else
            sprintf(gpTownManager->townText, cTownCommand[0],
                    GetArmyName(gpTownManager->srcStrip->m_group
                                    ->armies[gpTownManager->srcIndex]));
        break;

    default:
        strcpy(gpTownManager->townText, "");
        break;
    }

    ShowText();
}

void type_garrison_base_window::ShowText()
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = ROLLOVER_TEXT_ID;
    msg.extra = reinterpret_cast<intptr_t>(gpTownManager->townText);
    BroadcastMessage(msg);
    DrawWindow(false, ROLLOVER_BACK_ID, ROLLOVER_TEXT_ID);
    gpWindowManager->UpdateScreen(x + 7, y + 369, 535, 19);
}

void type_garrison_base_window::ViewArmy()
{
    strip* thisStrip = gpTownManager->currStrip;
    if (thisStrip->m_group->armies[gpTownManager->currIndex] != eCreatureNone) {
        hero* stripHero = thisStrip->m_thisHero;
        gpGame->ViewArmy(*thisStrip->m_group, gpTownManager->currIndex,
                         stripHero, NULL, VIEW_ARMY_X, VIEW_ARMY_Y, false, true);
    }
}

// The window can open in the middle of the current hero's move: creatures
// join an army with no free slot, or the hero reaches a garrison or a
// mine's guards. The hero is still off the map then. A hero screen opened
// from here took it for a standing hero and put it down on its cell, so
// the rest of the move worked on a map record that no longer matched
// (crashes and stray objects). The current hero is set aside while the
// hero screen is open (townManager::DoCommand). The HD edition does so for
// every message the window handles, and with it every adventure update
// keyed to that hero.
i32 type_garrison_base_window::WindowHandler(message& msg)
{
    if (!gHDOptions.active)
        return HandleMessage(msg);

    playerData* player = gpCurPlayer;
    const THeroID currentHero = player->currHero;
    player->currHero = eHeroNone;
    const i32 result = HandleMessage(msg);
    player->currHero = currentHero;
    return result;
}

// A click uses the command selected on hover, then refreshes the text.
// Releasing Divide highlights matching creatures on both strips.
// Hover state belongs to the window carried by the message.
i32 type_garrison_base_window::HandleMessage(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    type_garrison_base_window* win =
        static_cast<type_garrison_base_window*>(msg.window);

    // Z or F10 swap the two armies (HD edition), as in the town screen.
    if (msg.id == MESSAGE_KEY_DOWN && gHDOptions.active
        && (kHDTownScreenExtensions & HD_TOWN_CONTROLS)
        && (msg.codeX == KEYCODE_Z || msg.codeX == KEYCODE_F10)) {
        gpTownManager->SwapStripArmies();
        gpTownManager->ClearArmySelection();
        button::PlayClickSound();
        return MESSAGE_DISPATCH_CONSUME;
    }

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            // Only the army shortcuts use the crest.
            case STRIP_TOP_OWNER_CREST_ID:
                if (gpTownManager->DoArmyShortcut(gpTownManager->garrisonStrip,
                                                  NO_ARMY_SLOT, msg.qualifier))
                    win->SetCommandAndText(msg);
                break;
            case STRIP_TOP_SELECTOR_ID + 0:
            case STRIP_TOP_SELECTOR_ID + 1:
            case STRIP_TOP_SELECTOR_ID + 2:
            case STRIP_TOP_SELECTOR_ID + 3:
            case STRIP_TOP_SELECTOR_ID + 4:
            case STRIP_TOP_SELECTOR_ID + 5:
            case STRIP_TOP_SELECTOR_ID + 6:
            case STRIP_TOP_OWNER_SELECTOR_ID:
            case STRIP_BOTTOM_PORTRAIT_ID:
            case STRIP_BOTTOM_OWNER_SELECTOR_ID:
            case STRIP_BOTTOM_SELECTOR_ID + 0:
            case STRIP_BOTTOM_SELECTOR_ID + 1:
            case STRIP_BOTTOM_SELECTOR_ID + 2:
            case STRIP_BOTTOM_SELECTOR_ID + 3:
            case STRIP_BOTTOM_SELECTOR_ID + 4:
            case STRIP_BOTTOM_SELECTOR_ID + 5:
            case STRIP_BOTTOM_SELECTOR_ID + 6: {
                i32 slot;
                strip* clicked = GetArmySlot(msg.codeY, slot);
                if (!gpTownManager->DoArmyShortcut(clicked, slot,
                                                   msg.qualifier))
                    gpTownManager->DoCommand(gpTownManager->command, true,
                                             win);
                win->SetCommandAndText(msg);
            }
            }
            break;

        case widget::WIDGET_RIGHT_SELECT:
            switch (msg.codeY) {
            case STRIP_TOP_SELECTOR_ID + 0:
            case STRIP_TOP_SELECTOR_ID + 1:
            case STRIP_TOP_SELECTOR_ID + 2:
            case STRIP_TOP_SELECTOR_ID + 3:
            case STRIP_TOP_SELECTOR_ID + 4:
            case STRIP_TOP_SELECTOR_ID + 5:
            case STRIP_TOP_SELECTOR_ID + 6:
                gpTownManager->currStrip = gpTownManager->garrisonStrip;
                gpTownManager->currIndex = msg.codeY - STRIP_TOP_SELECTOR_ID;
                win->ViewArmy();
                break;

            case STRIP_BOTTOM_SELECTOR_ID + 0:
            case STRIP_BOTTOM_SELECTOR_ID + 1:
            case STRIP_BOTTOM_SELECTOR_ID + 2:
            case STRIP_BOTTOM_SELECTOR_ID + 3:
            case STRIP_BOTTOM_SELECTOR_ID + 4:
            case STRIP_BOTTOM_SELECTOR_ID + 5:
            case STRIP_BOTTOM_SELECTOR_ID + 6:
                gpTownManager->currStrip = gpTownManager->heroStrip;
                gpTownManager->currIndex = msg.codeY - STRIP_BOTTOM_SELECTOR_ID;
                win->ViewArmy();
                break;

            case STRIP_BOTTOM_PORTRAIT_ID:
                gpTownManager->DoCommand(gpTownManager->command, true, win);
                win->SetCommandAndText(msg);
            }
            break;

        case widget::WIDGET_DESELECT:
            // A release on Split with no stack selected does nothing. The
            // original read the army of the missing strip.
            if (msg.codeY == DIVIDE_BUTTON_ID && gpTownManager->srcStrip) {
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
            return MESSAGE_DISPATCH_CONSUME;
        win->lastHover = msg.codeY;
        win->lastQualifier = msg.qualifier;
        win->SetCommandAndText(msg);
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// Mine guards use a fixed title. Joining troops name their first stack.
type_monster_join_window::type_monster_join_window(hero* inHero,
                                                   armyGroup& monsters,
                                                   bool leaveGuards)
    : type_garrison_base_window(inHero, inHero->playerOwner, monsters)
{
    widget* new_widget;
    std::string title;
    is_join_dialog = true;
    if (leaveGuards) {
        title = Era::guestHeading();
        if (title.empty())
            title = (*GameText)[GENERAL_TEXT_LEAVE_GUARDS];
    } else {
        i32 i;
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
                                       203, font::CENTER_JUSTIFIED);
    Widgets.push_back(new_widget);
    AddWidget(new_widget, APPEND_PRIORITY);
}

TGarrisonWindow::TGarrisonWindow(hero* inHero, i32 garrison_owner,
                                 armyGroup& garrison_army)
    : type_garrison_base_window(inHero, garrison_owner, garrison_army)
{
    widget* new_widget = new textWidget(0, 20, width, 30,
                                       (*GameText)[GENERAL_TEXT_TOWN_GARRISON],
                                       "bigfont.fnt", font::HEADING,
                                       203, font::CENTER_JUSTIFIED);
    Widgets.push_back(new_widget);
    AddWidget(new_widget, APPEND_PRIORITY);

    new_widget = new iconWidget(190, 50, 128, 64, 202, "AVCgar10.def");
    Widgets.push_back(new_widget);
    AddWidget(new_widget, APPEND_PRIORITY);
}

// Treat a locked garrison as unowned so the player cannot remove troops.
void DoEventGarrison(hero* inHero, garrison* thisGarrison)
{
    i32 owner = thisGarrison->playerOwner;
    if (!thisGarrison->m_removableTroops)
        owner = NO_PLAYER;
    TGarrisonWindow garrisonWindow(inHero, owner, thisGarrison->garrisonArmy);
    garrisonWindow.DoModal(false);
}

void do_monster_join_dialog(hero* inHero, TCreatureType type, i32 amount)
{
    if (type == eCreatureNone || amount <= 0)
        return;
    armyGroup monsters;
    monsters.Add(type, amount);
    do_monster_join_dialog(inHero, monsters, false);
}

void do_monster_join_dialog(hero* inHero, armyGroup& monsters, bool leaveGuards)
{
    // A reward can leave no troops to place. An empty mine still needs
    // the dialog so the hero can leave a garrison.
    if (!leaveGuards && !monsters.HasCreatures())
        return;
    // Original bug: a stack that visits the upper row of this window comes back
    // without its experience.
    const Era::Troops::Shelter guests(monsters, Era::originalRepairs());
    type_monster_join_window monster_window(inHero, monsters, leaveGuards);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    gpMouseManager->ShowPointer(true);
    monster_window.DoModal(false);
}

TBlacksmithWindow::TBlacksmithWindow(THeroID heroID, TTownType townType)
    : CAdvPopup(gScreen.originX + 235, gScreen.originY + 106, 329, 388,
                SAVEBACK | DROP_SHADOW)
{
    TCreatureType machine = g_blacksmithMachines[townType];
    i32 cost = akCreatureTypeTraits[machine].cost[GOLD];
    m_townType = townType;
    Widgets.reserve(12);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 0,
                                       "TPSmith.pcx", widget::BITMAP_BORDER));

    sprintf(gText, (*GameText)[GENERAL_TEXT_BUILD_NEW_FORMAT],
            akCreatureTypeTraits[g_blacksmithMachines[m_townType]].m_name);
    Widgets.push_back(new textWidget(0, 15, width, 30, gText, "bigfont.fnt",
                                     font::HEADING, 1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(0, 210, width, 30, NULL, "medfont.fnt",
                                     font::PRIMARY, 2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        129, 284, 69, 17, format_string("%d", cost).c_str(), "smalfont.fnt",
        font::PRIMARY, 3, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new iconWidget(
        147, 244, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE, 4, "resource.def", GOLD));

    Widgets.push_back(new bitmapBorder(64, 50, 200, 150, 5,
                                       "tpsmitbk.pcx", widget::BITMAP_BORDER));
    m_machineIcon = new iconWidget(
        64, 50, 200, 150, 6,
        akCreatureTypeTraits[g_blacksmithMachines[m_townType]].m_sprite_name,
        0, cs_wait, false, 0, widget::ICON_WIDGET_CREATURE);
    Widgets.push_back(m_machineIcon);

    Widgets.push_back(new bitmapBorder(8, 363, 312, 17, 7,
                                       "StatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 363, 312, 17, NULL, "smalfont.fnt",
                                     font::PRIMARY, 8, font::CENTER_JUSTIFIED));
    Widgets.push_back(new button(
        42, 312, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_OK,
        "iBUY30.def", button::eButtonNormal, button::eButtonSelected,
        true, KEYCODE_ENTER));
    Widgets.push_back(new button(
        224, 312, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_CANCEL,
        "iCancel.def", button::eButtonNormal, button::eButtonSelected,
        true, KEYCODE_ESCAPE));

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    if (!gpCurPlayer->IsLocalHuman())
        GetWidget(DIALOG_RETURN_OK)->enable(false);
    SetWinText(this, WIN_TEXT_BLACKSMITH);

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
    glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::Get() + TOWN_DIALOG_ANIMATION_INTERVAL;
}

TBlacksmithWindow::~TBlacksmithWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void TBlacksmithWindow::SetRightClickText(i32 codeY)
{
    type_artifact artifact = blacksmithArtifactType[m_townType];
    NormalDialog(artifact.get_description().c_str(), NORMAL_DIALOG_POPUP,
                 DIALOG_CENTER, hero::HERO_SCREEN_DIALOG_Y);
}

void TBlacksmithWindow::SetRolloverText(i32 codeY)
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
                     reinterpret_cast<intptr_t>(gText));
    DrawWindow(false, 7, 8);
    gpWindowManager->UpdateScreen(x + 8, y + 363, 312, 17);
}

// Mouse movement updates the rollover and skips the animation timer.
i32 TBlacksmithWindow::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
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
        return MESSAGE_DISPATCH_CONSUME;
    }

    u32 now = GameTime::Get();
    if (static_cast<i32>(now - glTimers[GLOBAL_ANIMATION_TIMER_SLOT]) >= 0) {
        i32 elapsed = now - glTimers[GLOBAL_ANIMATION_TIMER_SLOT];
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT] +=
            max(TOWN_DIALOG_ANIMATION_INTERVAL, elapsed);
        m_machineIcon->SetIconFrame(m_machineIcon->Frame + 1);
        DrawWindow(true);
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// The player needs a visiting hero to buy a war machine. Stronghold's
// Ballista Works uses the Castle entry in the blacksmith tables.
//
// Retail bug: the loop subtracts every cost from gold. The other six
// prices are zero for all war machines.
void DoBlacksmith(THeroID heroID, TTownType type)
{
    if (heroID == eHeroNone) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_VISITING_HERO_ONLY_FORMAT],
                gNeutralBuildingNames[BLACKSMITH_ID]);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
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
            blacksmithArtifactType[type]);
        i32 i;
        const i32* cost =
            akCreatureTypeTraits[g_blacksmithMachines[type]].cost;
        for (i = 0; i <= GOLD; i++)
            gpCurPlayer->resources[GOLD] -= cost[i];
        sprintf(gText, cTownCommand[31],
                akCreatureTypeTraits[g_blacksmithMachines[type]].m_name);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
    }
}

TShipWindow::TShipWindow(TTownType townType)
    : CAdvPopup(gScreen.originX + 235, gScreen.originY + 106, 329, 388,
                SAVEBACK | DROP_SHADOW)
{
    m_boatFrame = 0;
    Widgets.reserve(12);

    bitmapBorder* backgroundBorder = new bitmapBorder(0, 0, width, height, 0,
                                                "TPShip.pcx", widget::BITMAP_BORDER);
    backgroundBorder->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    Widgets.push_back(new textWidget(0, 15, width, 30, NULL, "bigfont.fnt",
                                     font::HEADING, 1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(0, 210, width, 30, NULL, "medfont.fnt",
                                     font::PRIMARY, 2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(84, 285, 66, 20, "1000", "smalfont.fnt",
                                     font::PRIMARY, 3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(179, 285, 66, 20, "10", "smalfont.fnt",
                                     font::PRIMARY, 4, font::CENTER_JUSTIFIED));
    Widgets.push_back(new iconWidget(
        101, 245, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        NO_WIDGET_ID, "resource.def", GOLD));
    Widgets.push_back(new iconWidget(
        196, 245, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        NO_WIDGET_ID, "resource.def", WOOD));

    Widgets.push_back(new bitmapBorder(100, 69, 128, 96, 5,
                                       "tpshipbk.pcx", widget::BITMAP_BORDER));
    m_boatIcon = new iconWidget(116, 85, HERO_BOAT_WIDTH, HERO_BOAT_HEIGHT,
                                6, g_shipyardBoatSpriteNames[townType],
                                0, hs_walk_e);
    Widgets.push_back(m_boatIcon);

    Widgets.push_back(new bitmapBorder(8, 363, 312, 17, 7,
                                       "StatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 363, 312, 17, NULL, "smalfont.fnt",
                                     font::PRIMARY, 8, font::CENTER_JUSTIFIED));
    Widgets.push_back(new button(
        42, 312, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_OK,
        "iBUY30.def", button::eButtonNormal, button::eButtonSelected,
        true, KEYCODE_ENTER));
    Widgets.push_back(new button(
        224, 312, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_CANCEL,
        "iCancel.def", button::eButtonNormal, button::eButtonSelected,
        true, KEYCODE_ESCAPE));

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    if (!gpCurPlayer->IsLocalHuman())
        GetWidget(DIALOG_RETURN_OK)->enable(false);
    SetWinText(this, WIN_TEXT_SHIPYARD);

    if (!(gpGame->player[gpGame->GetLocalPlayerGamePos()].resources[GOLD]
                >= BOAT_GOLD_COST
        && gpGame->player[gpGame->GetLocalPlayerGamePos()].resources[WOOD]
                >= BOAT_WOOD_COST)) {
        // Dim the buy button and stop it receiving clicks.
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

TShipWindow::~TShipWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void TShipWindow::SetRightClickText(i32)
{
}

void TShipWindow::SetRolloverText(i32 codeY)
{
    switch (codeY) {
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
                     reinterpret_cast<intptr_t>(gText));
    DrawWindow(false, 7, 8);
    gpWindowManager->UpdateScreen(x + 8, y + 363, 312, 17);
}

// The shipyard keeps its hover state in the window manager.
i32 TShipWindow::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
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
        return MESSAGE_DISPATCH_CONSUME;
    }

    u32 now = GameTime::Get();
    if (static_cast<i32>(now - glTimers[GLOBAL_ANIMATION_TIMER_SLOT]) >= 0) {
        i32 elapsed = now - glTimers[GLOBAL_ANIMATION_TIMER_SLOT];
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT] +=
            max(TOWN_DIALOG_ANIMATION_INTERVAL, elapsed);
        m_boatFrame++;
        if (m_boatFrame >= m_boatIcon->Sprite->GetNumFrames(hs_walk_e))
            m_boatFrame = 0;
        m_boatIcon->SetIconFrame(m_boatFrame);
        DrawWindow(true);
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// The adventure map and town screen use the same shipyard dialog.
// The town type selects the boat sprite.
void DoShipyard(TTownType type)
{
    g_shipyardWin = new TShipWindow(type);
    if (!g_shipyardWin)
        MemError();
    g_shipyardWin->DoModal(false);
    delete g_shipyardWin;
}

void townManager::DoHall()
{
    THallWindow* const hall = new THallWindow(currTown->GetTownType());
    dialogWindow = hall;
    if (!dialogWindow)
        MemError();
    SetupCastle(dialogWindow, 0);

    create_popup_bank(hall, hall->m_framedArt
                                ? TResourceDisplay::BAR_FRAMED_TOWN
                                : TResourceDisplay::BAR_NARROW);
    if (pNetMsgHandler)
        pNetMsgHandler->SetResourceDisplay(townPopupBank);

    dialogWindow->DrawWindow(true);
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

// Pick an external dwelling when the portal first needs one.
// Recruitment draws from the portal's own population.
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
        // Out of the owner's turn the window only shows the creatures, as
        // the dwellings' windows do (HD+). The original sold them.
        if (gHDOptions.hdPlus)
            g_buyCreatureWindow->view_only =
                currTown->playerOwner != giCurPlayer;
        gpExec->DoDialog(g_buyCreatureWindow);
        delete g_buyCreatureWindow;
    } else {
        NormalDialog(cTownCommand[30], NORMAL_DIALOG_DEFAULT);
    }
}

// The trade buildings that stay closed with HD+. While another player has
// the turn, those marked o; while a hero of another player visits the
// town, all of them:
//
//   Marketplace                              o
//   Artifact Merchants (or a town's own
//   building in the same place)              o
//   Freelancer's Guild, Magic University     o
//   Skeleton Transformer                     o
//   Blacksmith, Ballista Yard
bool townManager::RefusesBuilding(const message& msg) const
{
    if (!gHDOptions.hdPlus || msg.id != MESSAGE_WIDGET
        || msg.codeX != widget::WIDGET_SELECT || msg.codeY < 0
        || msg.codeY > DWELLING_6_UPG_ID)
        return false;
    const i32 building = townWindow->BuildingAt(msg.mouseX, msg.mouseY);
    const i32 type = currTown->townType;
    const bool ownTurnOnly = building == MARKETPLACE_ID
        || building == SPECIAL_BUILDING_ID
        || (building == EXTRA_0_ID
            && (type == eTownStronghold || type == eTownConflux))
        || (building == EXTRA_1_ID && type == eTownNecropolis);
    if (!ownTurnOnly && building != BLACKSMITH_ID
        && !(building == EXTRA_1_ID && type == eTownStronghold))
        return false;
    if (currTown->occupyingHero != eHeroNone
        && gpGame->GetHero(currTown->occupyingHero)->playerOwner
            != gpGame->GetLocalPlayerGamePos())
        return true;
    return ownTurnOnly && gpGame->GetLocalPlayer() != gpCurPlayer;
}

static char* GetBuildingInfo(const town* this_town, i32 buildingId, bool bIncludeTitle, bool extended)
{
    char cTemp[400];
    const TTownType type = this_town->GetTownType();

    if (buildingId < SPECIAL_BUILDING_ID) {
        if (buildingId == BLACKSMITH_ID)
            strcpy(cTemp, cBuildingInfoNeutral[type + NEUTRAL_BUILDING_NAME_COUNT]);
        else if (buildingId == MARKETPLACE_SILO_ID)
            strcpy(cTemp, gBuildingInfoSpecial[type][SILO_TEXT_ROW]);
        else
            strcpy(cTemp, cBuildingInfoNeutral[buildingId]);
    } else if (buildingId < DWELLING_0_ID) {
        strcpy(cTemp, gBuildingInfoSpecial[type][buildingId - SPECIAL_BUILDING_ID]);
        if (type == eTownRampart && extended) {
            if (buildingId == const_rainbow) {
                strcat(cTemp, "\n\n");
                strcat(cTemp, gBuildingInfoSpecial[type]
                    [const_mystic_garden - SPECIAL_BUILDING_ID]);
            }
            if (buildingId == const_rainbow || buildingId == const_mystic_garden) {
                strcat(cTemp, "\n\n");
                if (this_town->pond_amount == 0) {
                    strcat(cTemp, (*GameText)[GENERAL_TEXT_MYSTIC_POND_EMPTY]);
                } else {
                    strcat(cTemp, format_string(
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
        sprintf(g_buildingInfoText, "{%s}\n\n",
                GetBuildingName(type, buildingId));
        strcat(g_buildingInfoText, cTemp);
    } else {
        strcpy(g_buildingInfoText, cTemp);
    }
    return g_buildingInfoText;
}

const char* Era::buildingInfo(const town& city, int building)
{
    return GetBuildingInfo(&city, building, true, true);
}

void townManager::showBuildingInfo(i32 buildingId, bool rightClick)
{
    i32 dialogType;
    if (rightClick)
        dialogType = NORMAL_DIALOG_POPUP;
    else
        dialogType = NORMAL_DIALOG_DEFAULT;
    std::string info(GetBuildingInfo(currTown, buildingId, true, true));
    NormalDialog(info.c_str(), dialogType, DIALOG_CENTER, DIALOG_CENTER,
                 currTown->townType + RES_BUILDING_TT_0, buildingId);
}

t_magic_university::t_magic_university()
{
    skills[0] = eSecSkillSchoolOfFireMagic;
    skills[1] = eSecSkillSchoolOfAirMagic;
    skills[2] = eSecSkillSchoolOfWaterMagic;
    skills[3] = eSecSkillSchoolOfEarthMagic;
}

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
        showBuildingInfo(MAGIC_UNIVERSITY_ID, false);
    } else {
        t_magic_university townUniversity;
        type_university_window universityWin(townHero, &townUniversity, true);
        universityWin.DoModal(false);
    }
}

// Use the visiting hero's army unless the player selected the garrison.
// Close the window before clearing the selection and redrawing the town.
void townManager::DoSkeletonTransformer()
{
    armyGroup* transformGroup = NULL;
    if (currTown->occupyingHero >= 0)
        transformGroup = &gpGame->GetHero(currTown->occupyingHero)->heroArmy;
    else
        transformGroup = &currTown->get_army();

    if (srcStrip != NULL && srcStrip == garrisonStrip) {
        transformGroup = &currTown->get_army();
    }

    {
        type_skeleton_window skeleton_window(transformGroup);
        skeleton_window.DoModal(false);
    }

    ResetStrips();
    RedrawTownScreen();
}

// Accepting the Grail offer builds it immediately and skips the hall.
// If the town cannot build it, suppress repeated warnings and open
// the hall as usual.
void townManager::handle_hall_click()
{
    hero* townHero = NULL;
    if (currTown->occupyingHero != eHeroNone)
        townHero = gpGame->GetHero(currTown->occupyingHero);
    else if (currTown->garrisonHero != eHeroNone)
        townHero = gpGame->GetHero(currTown->garrisonHero);

    if (townHero && townHero->HasArtifact(eArtifactHolyGrail)
        && !currTown->HasBuilding(HOLY_GRAIL_ID, false)
        && gpCurPlayer->IsLocalHuman()) {
        if (currTown->is_legal_building(HOLY_GRAIL_ID)) {
            NormalDialog((*GameText)[GENERAL_TEXT_GRAIL_HOME_PROMPT], NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                townHero->remove_artifact(eArtifactHolyGrail);
                BuildObj(HOLY_GRAIL_ID);
                if (gpGame->sMapHeader.m_victoryCondition.CheckForGrailBuildingWin())
                    CheckEndGame(END_GAME_FORCE_NONE);
                return;
            }
        } else if (!gpGame->bGrailAsked) {
            NormalDialog((*GameText)[GENERAL_TEXT_GRAIL_TOWN_LACKS_FAITH],
                         NORMAL_DIALOG_DEFAULT);
            gpGame->bGrailAsked = true;
        }
    }
    DoHall();
}

// Both the turn timer and the network check can end the town visit.
i32 ExitTownManager(message& msg)
{
    gpWindowManager->dialogReturn = DIALOG_RETURN_CLOSE;
    msg.id = MESSAGE_EXECUTIVE;
    msg.codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
    msg.codeY = 0xa;
    return MESSAGE_DISPATCH_FORWARD;
}

void RequestTownScreenClose()
{
    g_closeTownScreen = gpTownManager && gpTownManager->townWindow;
}

// The panorama and the controls below it share the same message loop.
i32 townManager::Main(message& msg)
{
    // While the player types a chat line the keys are no commands. The
    // line reports each letter as a click on itself.
    const bool typed = (msg.id == MESSAGE_WIDGET && msg.codeY == TTownScreenWindow::CHAT_EDIT_ID)
        || ((msg.id == MESSAGE_KEY_DOWN || msg.id == MESSAGE_KEY_UP)
            && townWindow->IsTyping());
    if (msg.id==MESSAGE_WIDGET && msg.codeX==widget::WIDGET_DESELECT &&
        msg.codeY==TTownScreenWindow::EXCHANGE_ID && townWindow->GetWidget(TTownScreenWindow::EXCHANGE_ID))
        exchangeHeroes(*this);
    if (!typed && (msg.id==MESSAGE_KEY_DOWN || msg.id==MESSAGE_KEY_UP) && msg.codeX==KEYCODE_A && currTown)
        Era::upgradeKey(*currTown,townWindow,lastHover,msg.id==MESSAGE_KEY_DOWN);
    if (!typed && Era::screenInput(Era::TownScreen, msg))
        return MESSAGE_DISPATCH_CONSUME;
    char cTemp[400];
    i32 exitFlag = 0;
    i32 rightClick;
    i32 i;
    i32 code;
    i32 building;
    playerData* thisPlayer = gpGame->GetLocalPlayer();
    bool msgReceived;

    gpSoundManager->service_sounds();
    if (g_turnDuration.IsExpired())
        return ExitTownManager(msg);
    if (g_closeTownScreen) {
        g_closeTownScreen = false;
        return ExitTownManager(msg);
    }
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

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT)
        rightClick = 1;
    else
        rightClick = 0;
    // Nothing in the game asks for a building this way, so this block never
    // runs. It would shift a 32-bit integer before widening it to the
    // eligibility mask, and on x86 IDs 32 through 43 would test the bits for
    // IDs 0 through 11.
    if (giDebugBuildingToBuild != -1) {
        i32 build = giDebugBuildingToBuild;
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

    u32 now = GameTime::Get();
    if (static_cast<i32>(now - glTimers[GLOBAL_ANIMATION_TIMER_SLOT]) >= 0) {
        i32 interval = now - glTimers[GLOBAL_ANIMATION_TIMER_SLOT];
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT] +=
            max(TOWN_ANIMATION_INTERVAL, interval);
        DrawTown(1, 1, false);
    }

    if (typed)
        return MESSAGE_DISPATCH_CONSUME;
    if (HandlePanelButton(msg))
        return MESSAGE_DISPATCH_CONSUME;
    if (HandleHDKey(msg))
        return MESSAGE_DISPATCH_CONSUME;
    if (RefusesBuilding(msg)) {
        ClearArmySelection();
        return MESSAGE_DISPATCH_CONSUME;
    }

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
        case widget::WIDGET_RIGHT_SELECT:
            if (msg.codeY >= 0 && msg.codeY <= DWELLING_6_UPG_ID)
                code = townWindow->BuildingAt(msg.mouseX, msg.mouseY);
            else
                code = msg.codeY;
            g_outlinedTownObjectId = -1;
            if (Era::buildingClicked(*currTown, code, rightClick != 0)) {
                ResetStrips();
                townBank->Update(true, true);
                break;
            }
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
                if (rightClick) {
                    QuickViewRecruit(currTown, code - DWELLING_0_ID);
                    break;
                }
                g_buyCreatureWindow = new recruitUnit(
                    currTown, code - DWELLING_0_ID, 1);
                if (!g_buyCreatureWindow)
                    MemError();
                {
                    Era::ExtraRecruits offer(*currTown, *g_buyCreatureWindow);
                    gpExec->DoDialog(g_buyCreatureWindow);
                }
                delete g_buyCreatureWindow;
                RedrawTownScreen();
                break;
            case HORDE_ID:
            case HORDE_UPG_ID:
                if (rightClick) {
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
                if (rightClick) {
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
                if (rightClick)
                    goto buildingPopup;
                handle_hall_click();
                break;
            case MAGE_GUILD_ID:
            case MAGE_GUILD2_ID:
            case MAGE_GUILD3_ID:
            case MAGE_GUILD4_ID:
            case MAGE_GUILD5_ID:
                if (rightClick)
                    goto buildingPopup;
                handle_mage_guild_click();
                currTown->GiveSpells(NULL);
                RedrawTownScreen();
                break;
            case CASTLE_FORT_ID:
            case CASTLE_CITADEL_ID:
            case CASTLE_CASTLE_ID:
                if (rightClick)
                    goto buildingPopup;
                else {
                    TCastleWindow* castleWin = new TCastleWindow;
                    if (!castleWin)
                        MemError();
                    SetupWell(castleWin);
                    castleWin->CastleBank = new TResourceDisplay(
                        castleWin, castleWin->m_framedArt
                            ? TResourceDisplay::BAR_FRAMED_TOWN
                            : TResourceDisplay::BAR_NARROW);
                    castleWin->CastleBank->Update(true, false);
                    castleWin->DrawWindow(true);
                    glTimers[GLOBAL_ANIMATION_TIMER_SLOT] =
                        GameTime::Get() + TOWN_DIALOG_ANIMATION_INTERVAL;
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
                if (rightClick)
                    goto buildingPopup;
                else {
                    DoTownTavern();
                    RedrawTownScreen();
                }
                break;
            case DOCK_ID: {
                if (rightClick)
                    goto buildingPopup;

                gpWindowManager->BroadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                    DIALOG_RETURN_CLOSE,
                    widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
                // Retail bug: the berth is checked only when the town screen
                // opens. If a boat lies there and the shipyard was built just
                // now, a second boat can be bought on top of it.
                //
                // A town without water beside it has no berth, though a map
                // can give it a Shipyard. The original sold the boat and
                // put it outside the map.
                if (currTown->CanBuildDock()
                    && gpGame->GetBoatsBuilt() < Era::boatLimit()) {
                    DoShipyard(currTown->GetTownType());
                    townBank->Update(true, true);
                    if (gpWindowManager->dialogReturn == DIALOG_RETURN_OK) {
                        i32 boat = gpGame->CreateBoat(
                            currTown->boatX, currTown->boatY, currTown->mapZ,
                            gpGame->GetLocalPlayerGamePos(), false,
                            BOAT_TYPE_SHIPYARD);
                        if (boat != -1) {
                            BuildObj(DOCK_WITH_BOAT_ID);
                            gpGame->player[
                                gpGame->GetLocalPlayerGamePos()]
                                .resources[GOLD] -= BOAT_GOLD_COST;
                            gpGame->player[
                                gpGame->GetLocalPlayerGamePos()]
                                .resources[WOOD] -= BOAT_WOOD_COST;
                            townBank->Update(true, true);
                        }
                    }
                } else {
                    NormalDialog((*GameText)[GENERAL_TEXT_BOAT_BUILD_BLOCKED],
                                 NORMAL_DIALOG_DEFAULT, 208, 40);
                }
                gpWindowManager->BroadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                    DIALOG_RETURN_CLOSE,
                    widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
                break;
            }
            case DOCK_WITH_BOAT_ID:
                break;
            case MARKETPLACE_ID:
                if (rightClick)
                    goto buildingPopup;
                else if (gpCurPlayer->IsLocalHuman()
                           && currTown->playerOwner == giCurPlayer) {
                    DoMarketplace();
                    townBank->Update(true, true);
                    ResetStrips();
                }
                break;
            case MARKETPLACE_SILO_ID:
                if (rightClick)
                    goto buildingPopup;
                else {
                    sprintf(cTemp, "%s",
                            GetBuildingInfo(currTown, code, true, true));
                    NormalDialog(cTemp, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                                 currTown->townType + RES_BUILDING_TT_0, code);
                }
                break;
            case BLACKSMITH_ID:
                if (rightClick)
                    goto buildingPopup;
                else {
                    DoBlacksmith(currTown->occupyingHero,
                                 currTown->GetTownType());
                    townBank->Update(true, true);
                }
                break;
            case EXTRA_0_ID:
                if (rightClick) {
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
                if (rightClick)
                    goto buildingPopup;
                else {
                    switch (currTown->townType) {
                    case eTownCastle:
                        DoTownTavern();
                        RedrawTownScreen();
                        break;
                    case eTownInferno:
                        if (currTown->occupyingHero == eHeroNone)
                            NormalDialog(
                                (*GameText)[GENERAL_TEXT_TOWN_GATE_VISITING_HERO_ONLY],
                                NORMAL_DIALOG_DEFAULT);
                        else
                            DoTownGate();
                        break;
                    case eTownStronghold:
                        DoBlacksmith(currTown->occupyingHero, eTownCastle);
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
                        NormalDialog(cTemp, NORMAL_DIALOG_DEFAULT,
                                     DIALOG_CENTER, DIALOG_CENTER,
                                     currTown->townType + RES_BUILDING_TT_0, code);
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
                    if (rightClick)
                        goto buildingPopup;
                    else {
                        strcpy(cTemp,
                               GetBuildingInfo(currTown, code, true, true));
                        NormalDialog(cTemp, NORMAL_DIALOG_DEFAULT,
                                     DIALOG_CENTER, DIALOG_CENTER,
                                     currTown->townType + RES_BUILDING_TT_0, code);
                    }
                    break;
                }
                break;
            case SPECIAL_BUILDING_ID:
                if (rightClick)
                    goto buildingPopup;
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
                        NormalDialog(cTemp, NORMAL_DIALOG_DEFAULT,
                                     DIALOG_CENTER, DIALOG_CENTER,
                                     currTown->townType + RES_BUILDING_TT_0, code);
                        break;
                    }
                }
                break;
            case HOLY_GRAIL_ID:
                if (rightClick) {
buildingPopup:
                    strcpy(cTemp, GetBuildingInfo(currTown, code, true, true));
                    NormalDialog(cTemp, NORMAL_DIALOG_POPUP, DIALOG_CENTER, DIALOG_CENTER,
                                 currTown->townType + RES_BUILDING_TT_0, code);
                } else {
                    strcpy(cTemp, GetBuildingInfo(currTown, code, true, true));
                    NormalDialog(cTemp, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                                 currTown->townType + RES_BUILDING_TT_0, code);
                }
                break;
            case TTownScreenWindow::EXCHANGE_ID:
                if (rightClick)
                    NormalDialog(Era::modText("wnd.dlg_town.hms_button.rmc"), NORMAL_DIALOG_POPUP);
                break;
            case TTownScreenWindow::TOWN_0_ID:
            case TTownScreenWindow::TOWN_1_ID:
            case TTownScreenWindow::TOWN_2_ID:
                if (rightClick) {
                    // The list shows the local player's towns. The
                    // original looked the entry up in the current
                    // player's list, so in a network game it could show
                    // another player's town or build the view on an
                    // empty entry. The empty entry shows nothing; the
                    // local player's list is read with HD+, as the
                    // other texts that would tell of another player.
                    const playerData* listPlayer =
                        gHDOptions.hdPlus ? thisPlayer : gpCurPlayer;
                    i32 townId = listPlayer->towns[
                        townWindow->topTown
                        + msg.codeY - TTownScreenWindow::TOWN_0_ID];
                    if (townId == NO_TOWN_ID)
                        break;
                    TQuickTownWindow infowin(gpGame->GetTown(townId),
                                             TQuickTownWindow::ViewAll);
                    infowin.x = gScreen.originX + TTownScreenWindow::TOWN_VIEW_X;
                    infowin.y = gScreen.originY + TTownScreenWindow::QUICK_VIEW_Y;
                    infowin.QuickWindowWait();
                } else {
                    i32 index =
                        townWindow
                            ->topTown
                        + msg.codeY - TTownScreenWindow::TOWN_0_ID;
                    // A town captured while the screen is open leaves an
                    // entry without a town.
                    if (g_activeTownSlot != index
                        && index < thisPlayer->numTowns) {
                        g_activeTownSlot = index;
                        currTown = gpGame->GetTown(
                            thisPlayer->towns[g_activeTownSlot]);
                        ChangeTown(true);
                    }
                }
                break;
            // Retail bug: the eighth growth bonus, which can show the
            // Portal of Summoning, has no rollover or right-click popup.
            // In the HD edition it has both, like the others.
            case TTownScreenWindow::BONUS_0_ID:
            case TTownScreenWindow::BONUS_1_ID:
            case TTownScreenWindow::BONUS_2_ID:
            case TTownScreenWindow::BONUS_3_ID:
            case TTownScreenWindow::BONUS_4_ID:
            case TTownScreenWindow::BONUS_5_ID:
            case TTownScreenWindow::BONUS_6_ID:
            case TTownScreenWindow::BONUS_7_ID:
                if (rightClick
                    && (gHDOptions.active
                        || code != TTownScreenWindow::BONUS_7_ID))
                    townWindow->bonus_right_click(
                        code - TTownScreenWindow::BONUS_0_ID);
                break;
            case TTownScreenWindow::BONUS_0_TEXT_ID:
            case TTownScreenWindow::BONUS_1_TEXT_ID:
            case TTownScreenWindow::BONUS_2_TEXT_ID:
            case TTownScreenWindow::BONUS_3_TEXT_ID:
            case TTownScreenWindow::BONUS_4_TEXT_ID:
            case TTownScreenWindow::BONUS_5_TEXT_ID:
            case TTownScreenWindow::BONUS_6_TEXT_ID:
            case TTownScreenWindow::BONUS_7_TEXT_ID:
                if (rightClick
                    && (gHDOptions.active
                        || code != TTownScreenWindow::BONUS_7_TEXT_ID))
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
                if (rightClick)
                    NormalDialog(cTemp, NORMAL_DIALOG_POPUP);
                else
                    NormalDialog(cTemp, NORMAL_DIALOG_DEFAULT);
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
                if (rightClick)
                    NormalDialog(cTemp, NORMAL_DIALOG_POPUP);
                else
                    NormalDialog(cTemp, NORMAL_DIALOG_DEFAULT);
                break;
            case TTownScreenWindow::TOWN_UP_ARROW_ID:
            case TTownScreenWindow::TOWN_DOWN_ARROW_ID:
                strcpy(cTemp,
                       gAdventureWindowHelp[
                           code - TTownScreenWindow::TOWN_UP_ARROW_ID
                           + TAdventureMapWindow::HELP_TOWN_UP].RightClick);
                if (rightClick)
                    NormalDialog(cTemp, NORMAL_DIALOG_POPUP);
                else
                    NormalDialog(cTemp, NORMAL_DIALOG_DEFAULT);
                break;
            case TTownScreenWindow::HALL_ICON_ID:
                if (rightClick) {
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
                    NormalDialog(cTemp, NORMAL_DIALOG_POPUP, DIALOG_CENTER, DIALOG_CENTER,
                                 currTown->townType + RES_BUILDING_TT_0, building);
                }
                break;
            case TTownScreenWindow::CASTLE_ICON_ID:
                if (rightClick) {
                    if (currTown->HasBuilding(CASTLE_FORT_ID, false)) {
                        strcpy(cTemp, GetBuildingInfo(currTown,
                                                     CASTLE_FORT_ID, true, true));
                        NormalDialog(cTemp, NORMAL_DIALOG_POPUP, DIALOG_CENTER, DIALOG_CENTER,
                                     currTown->townType + RES_BUILDING_TT_0, CASTLE_FORT_ID);
                    } else if (currTown->HasBuilding(CASTLE_CITADEL_ID,
                                                       false)) {
                        strcpy(cTemp,
                               GetBuildingInfo(currTown,
                                               CASTLE_CITADEL_ID, true, true));
                        NormalDialog(
                            cTemp, NORMAL_DIALOG_POPUP, DIALOG_CENTER, DIALOG_CENTER,
                            currTown->townType + RES_BUILDING_TT_0, CASTLE_CITADEL_ID);
                    } else if (currTown->HasBuilding(CASTLE_CASTLE_ID,
                                                       false)) {
                        strcpy(cTemp,
                               GetBuildingInfo(currTown,
                                               CASTLE_CASTLE_ID, true, true));
                        NormalDialog(cTemp, NORMAL_DIALOG_POPUP, DIALOG_CENTER, DIALOG_CENTER,
                                     currTown->townType + RES_BUILDING_TT_0, CASTLE_CASTLE_ID);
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
                if (rightClick) {
                    if (msg.codeY
                            == TTownScreenWindow::
                                   VISITING_PORTRAIT_SELECTOR_ID
                        && currTown->occupyingHero != eHeroNone) {
                        TQuickHeroWindow infowin(
                            gpGame->GetHero(currTown->occupyingHero),
                            TQuickHeroWindow::ViewAll);
                        infowin.x = gScreen.originX + TTownScreenWindow::HERO_VIEW_X;
                        infowin.y = gScreen.originY + TTownScreenWindow::QUICK_VIEW_Y;
                        infowin.QuickWindowWait();
                    } else if (msg.codeY
                                   == TTownScreenWindow::
                                          GARRISON_PORTRAIT_SELECTOR_ID
                               && currTown->garrisonHero != eHeroNone) {
                        TQuickHeroWindow infowin(
                            gpGame->GetHero(currTown->garrisonHero),
                            TQuickHeroWindow::ViewAll);
                        infowin.x = gScreen.originX + TTownScreenWindow::HERO_VIEW_X;
                        infowin.y = gScreen.originY + TTownScreenWindow::QUICK_VIEW_Y;
                        infowin.QuickWindowWait();
                    } else {
                        i32 found = 0;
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
                                             currStrip->m_thisHero, currTown,
                                             VIEW_ARMY_X, VIEW_ARMY_Y,
                                             false, true);
                        }
                    }
                } else {
                    i32 slot;
                    strip* clicked = GetTownArmySlot(msg.codeY, slot);
                    if (!DoArmyShortcut(clicked, slot, msg.qualifier))
                        DoCommand(command, false, NULL);
                    SetCommandAndText(msg);
                }
                break;
            }
            break;
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_CLOSE:
                if (rightClick)
                    break;
                exitFlag++;
                break;
            case TTownScreenWindow::DIVIDE_ID: {
                // A release on Split with no stack selected does
                // nothing. The original read the army of the missing
                // strip.
                if (!srcStrip)
                    break;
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
        // On a larger screen the pointer can leave the town window; the
        // town ignores it there.
        if (!townWindow->Contains(msg.mouseX, msg.mouseY))
            return MESSAGE_DISPATCH_CONSUME;
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY >= 0 && msg.codeY <= DWELLING_6_UPG_ID)
            code = townWindow->BuildingAt(msg.mouseX, msg.mouseY);
        else
            code = msg.codeY;
        if (code == lastHover && msg.qualifier == lastQualifier)
            return MESSAGE_DISPATCH_CONSUME;
        lastHover = code;
        lastQualifier = msg.qualifier;
        SetCommandAndText(msg);
        return MESSAGE_DISPATCH_CONSUME;
    case MESSAGE_KEY_UP:
        switch (msg.codeX) {
        case KEYCODE_UP:
            if (g_activeTownSlot > 0
                && g_activeTownSlot <= thisPlayer->numTowns) {
                townWindow->DoTownKnob(true);
                g_activeTownSlot--;
                currTown = gpGame->GetTown(
                    thisPlayer->towns[g_activeTownSlot]);
                ChangeTown(true);
            }
            break;
        case KEYCODE_DOWN:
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
            // Retail bug: nothing checks who owns the two heroes. Press
            // Space while visiting an ally's town with a hero in its
            // garrison: your hero goes into the garrison and leaves your
            // list of heroes. When the hero comes out again, the hero
            // belongs to the ally.
            // WoG (0x5D4E9F): only in a town and with a hero of one's own.
            if (currTown->occupyingHero != eHeroNone
                && currTown->garrisonHero != eHeroNone
                && (!Era::plugins() || (currTown->playerOwner == giCurPlayer
                                       && gpGame->GetHero(currTown->occupyingHero)->playerOwner == giCurPlayer)))
                DoCommand(TOWN_COMMAND_SWAP_HEROES, false, NULL);
            break;
        }
        break;
    }
    if (exitFlag == 1) {
        msg.id = MESSAGE_EXECUTIVE;
        msg.codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// An allied hero can visit a town, and in a network game the local player
// can look at a town during another player's turn. In the HD edition the
// town's owner may not take over a hero of another player there: select
// its stacks, open its hero screen, put it in the garrison or swap it in.
// The original allows all four, and the changes reach the other player's
// hero.
//
//   command          refused when
//   select a slot    the strip's hero is not the local player's, or the
//                    town is another player's outside the local turn
//   view a hero      that hero is not the local player's
//   to garrison      the visiting hero and the town have different owners
//   swap heroes      either hero or the town is not the current player's
bool townManager::IsCommandAllowed(i32 inCommand, bool isGarrison) const
{
    const i32 localPos = gpGame->GetLocalPlayerGamePos();
    const hero* stripHero = NULL;
    if (currTown && currStrip && currStrip == garrisonStrip
        && currTown->garrisonHero != eHeroNone)
        stripHero = gpGame->GetHero(currTown->garrisonHero);
    if (currTown && currStrip && currStrip == heroStrip
        && currTown->occupyingHero != eHeroNone)
        stripHero = gpGame->GetHero(currTown->occupyingHero);

    switch (inCommand) {
    case TOWN_COMMAND_SELECT_SLOT:
        if (currTown && currStrip && stripHero
            && stripHero->playerOwner != localPos)
            return false;
        if (currTown && currStrip && currTown->playerOwner != localPos
            && gpGame->GetLocalPlayer() != gpCurPlayer)
            return false;
        break;

    case TOWN_COMMAND_VIEW_HERO: {
        const hero* viewed = NULL;
        if (isGarrison) {
            if (!destStrip)
                return false;
            viewed = destStrip->m_thisHero;
        } else {
            if (!srcStrip)
                return false;
            THeroID id = srcStrip->m_pos == STRIP_TOP ? currTown->garrisonHero
                                                      : currTown->occupyingHero;
            if (id != eHeroNone)
                viewed = gpGame->GetHero(id);
        }
        if (viewed && viewed->playerOwner != localPos)
            return false;
        break;
    }

    case TOWN_COMMAND_MOVE_HERO_TO_GARRISON:
        if (heroStrip && heroStrip->m_thisHero
            && heroStrip->m_thisHero->playerOwner != currTown->playerOwner)
            return false;
        break;

    case TOWN_COMMAND_SWAP_HEROES:
        if (heroStrip && garrisonStrip && heroStrip->m_thisHero
            && garrisonStrip->m_thisHero
            && (garrisonStrip->m_thisHero->playerOwner != giCurPlayer
                || heroStrip->m_thisHero->playerOwner != giCurPlayer
                || currTown->playerOwner != giCurPlayer))
            return false;
        break;
    }
    return true;
}

// Selection highlights the source slot. Completed actions reset both
// strips. Missing strips return early and leave the hover state alone.
void townManager::DoCommand(i32 inCommand, bool isGarrison,
                            type_garrison_base_window* garrisonWindow)
{
    i32 i;

    if (gHDOptions.active && !IsCommandAllowed(inCommand, isGarrison))
        return;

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
                             destStrip->m_thisHero, NULL,
                             VIEW_ARMY_X, VIEW_ARMY_Y,
                             !castleOpen
                                 && (destStrip != heroStrip
                                     || Era::mayGiveAll() || destStrip->m_group->GetNumArmies() > 1),
                             false);
        } else {
            gpGame->ViewArmy(*destStrip->m_group, destIndex,
                             destStrip->m_thisHero, currTown,
                             VIEW_ARMY_X, VIEW_ARMY_Y,
                             !castleOpen
                                 && (!destStrip->m_thisHero
                                     || Era::mayGiveAll() || destStrip->m_group->GetNumArmies() > 1),
                             false);
            townBank->Update(true, true);
        }
        ResetStrips();
        break;

    case TOWN_COMMAND_MERGE_ARMY:
        if (!srcStrip || !destStrip)
            return;
        // Redundant. The same strip test a second time.
        if (!srcStrip || !destStrip)
            return;
        if (!gpCurPlayer->IsLocalHuman())
            break;
        // M2MCombine, M2MStack and M2MSmooth of the WoG engine ask before an Emissary leaves.
        if (!Era::EmissaryMove(*srcStrip->m_group, srcIndex, *destStrip->m_group, destIndex).allowed()) {
            ResetStrips();
            break;
        }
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
        if (!srcStrip->m_group->Combine(srcIndex, *destStrip->m_group, destIndex))
            break;
        ResetStrips();
        break;

    case TOWN_COMMAND_SWAP_ARMY: {
        if (!gpCurPlayer->IsLocalHuman())
            break;
        Era::EmissaryMove move(*srcStrip->m_group, srcIndex, *destStrip->m_group, destIndex);
        if (move.allowed()) {
            srcStrip->m_group->Swap(srcIndex, destStrip->m_group, destIndex);
            move.done();
        }
        ResetStrips();
        break;
    }

    case TOWN_COMMAND_VIEW_HERO:
        // Closing the hero screen in the HD edition redraws only the
        // garrison window; the original also redraws the whole adventure
        // screen under it. The current hero is set aside meanwhile
        // (type_garrison_base_window::WindowHandler).
        if (isGarrison) {
            playerData* player = gpCurPlayer;
            const THeroID currentHero = player->currHero;
            player->currHero = eHeroNone;
            HeroView(destStrip->m_thisHero->id, 1, 0, false);
            player->currHero = currentHero;
            // "game bug fixes extended.dll" (0x5D52CA) picks the hero up again.
            if (Era::plugins())
                gpAdvManager->MobilizeCurrHero(BETWEEN_HERO_MOVES, false, false);
            if (!gHDOptions.active)
                gpAdvManager->RedrawAdvScreen(false);
            garrisonWindow->DrawWindow(false);
            gpWindowManager->UpdateScreen();
        } else {
            // With HD+ the town's heroes can be dismissed from here, and with
            // the Game Enhancement Mod (0x5D5323, 0x5D5333) the player's own.
            const THeroID seen = !srcStrip->m_pos ? currTown->garrisonHero
                                                  : currTown->occupyingHero;
            const bool canDismiss = Era::plugins()
                ? gpGame->GetHero(seen)->playerOwner == giCurPlayer
                : gHDOptions.hdPlus;
            if (HeroView(seen, !canDismiss, canDismiss, false)) {
                RebuildStrips();
                ResetStrips();
                RedrawTownScreen();
                break;
            }
        }
        ResetStrips();
        break;

    case TOWN_COMMAND_SPLIT_ARMY: {
        if (!gpCurPlayer->IsLocalHuman())
            break;
        divideStatus = 0;
        Era::EmissaryMove move(*srcStrip->m_group, srcIndex, *destStrip->m_group, destIndex);
        if (move.allowed()) {
            srcStrip->m_group->SplitArmy(
                srcIndex, destStrip->m_group, destIndex,
                srcStrip != garrisonStrip
                    || (currTown && currTown->garrisonHero != eHeroNone),
                destStrip != garrisonStrip
                    || (currTown && currTown->garrisonHero != eHeroNone));
            move.done();
        }
        ResetStrips();
        break;
    }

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

    case TOWN_COMMAND_MOVE_ALL_BUT_ONE:
    case TOWN_COMMAND_MERGE_ALL_BUT_ONE:
        if (!srcStrip || !destStrip)
            return;
        srcStrip->m_group->MoveAllButOne(srcIndex, *destStrip->m_group,
                                         destIndex);
        ClearArmySelection();
        break;
    }
    lastHover = NO_WIDGET_ID;
}

// Bind the two rows to the current armies after a hero changes places
// or leaves the town, including defeat by a dwelling's inhabitants.
void townManager::RebuildStrips()
{
    delete heroStrip;
    heroStrip = NULL;
    delete garrisonStrip;
    garrisonStrip = NULL;
    NewStrips();
}

void townManager::SwapHeroes()
{
    if (!gpCurPlayer->IsLocalHuman())
        return;

    currTown->SwapHeroes();
    RebuildStrips();
}

// Replace the army strips only after the town has accepted the hero.
void townManager::MoveHeroToGarrison()
{
    playerData* player = &gpGame->player[currTown->playerOwner];

    if (!gpCurPlayer->IsLocalHuman())
        return;

    if (!player->add_garrison_hero(currTown)) {
        NormalDialog((*GameText)[GENERAL_TEXT_GARRISON_NO_ROOM], NORMAL_DIALOG_DEFAULT);
        return;
    }

    RebuildStrips();
}

// Moving out of the garrison requires a free hero slot and at least
// one stack to accompany the hero.
void townManager::MoveHeroFromGarrison()
{
    playerData* player = &gpGame->player[currTown->playerOwner];

    if (!gpCurPlayer->IsLocalHuman())
        return;

    if (player->numHeroes >= Era::maxHeroes()) {
        std::string msg;
        msg = format_string((*GameText)[GENERAL_TEXT_TOWN_HERO_LIMIT_FORMAT], player->numHeroes);
        NormalDialog(msg.c_str(), NORMAL_DIALOG_DEFAULT);
        return;
    }

    if (!Era::mayGiveAll() && currTown->get_army().GetNumArmies() == 0) {
        NormalDialog((*GameText)[GENERAL_TEXT_TOWN_HERO_NEEDS_ARMY], NORMAL_DIALOG_DEFAULT);
        return;
    }

    currTown->remove_garrison_hero();
    RebuildStrips();
}

// Rebuild the panorama and its hotspots before drawing the controls
// and updating the whole screen.
void townManager::RedrawTownScreen()
{
    Era::showTownButtons(*currTown, townWindow);
    DrawTown(0, 1, true);

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = TTownScreenWindow::TOWN_TEXT_ID;
    msg.extra = reinterpret_cast<intptr_t>(townText);
    townWindow->BroadcastMessage(msg);

    TCreatureType creature = eCreatureNone;
    if (divideStatus)
    {
        creature = srcStrip->m_group->armies[srcIndex];
    }
    townBank->Update(true, false);
    garrisonStrip->DrawIcons(false, creature);
    heroStrip->DrawIcons(false, creature);
    UpdateTownInfo();
    townWindow->UpdateChatText();
    townWindow->DrawWindow(false);
    gpWindowManager->UpdateScreen();
}

// A slot index of -2 means no troop or hero is selected.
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

// Animation ticks repaint only the panorama. A full town redraw
// refreshes the hotspot buffer and updates the screen later.
void townManager::DrawTown(i32 update, i32 incFrame, bool drawHotspots)
{
    if (drawHotspots)
        memset(townWindow->zBuffer, 0,
                   LAYOUT_WIDTH * LAYOUT_HEIGHT
                       * sizeof(townWindow->zBuffer[0]));
    gpMouseManager->Disable();
    panorama->Draw2();
    PollSound();
    for (i32 i = 0; i < numObjects; i++) {
        objects[i]->Draw(incFrame, drawHotspots);
        PollSound();
    }
    // A redraw of the whole town draws the chat with the window.
    if (!drawHotspots)
        townWindow->DrawChatText();
    gpMouseManager->Enable();
    if (update)
        UpdateCanvas(0, 0, LAYOUT_WIDTH, TTownScreenWindow::PANORAMA_HEIGHT);
}

TBuyBuildWindow::TBuyBuildWindow(i32 x2, i32 y2, i32 Id)
    : CAdvPopup(gScreen.originX + x2, gScreen.originY + y2, 0x18b, 0x208,
                SAVEBACK | DROP_SHADOW)
{
    m_buildingId = Id;
    Widgets.reserve(18);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 1,
                                       "TPuBuild.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new iconWidget(
        124, 49, 150, 70, 2,
        townBuildingSpriteNames[gpTownManager->currTown->townType], m_buildingId));

    sprintf(gText, (*GameText)[GENERAL_TEXT_BUILD_FORMAT],
            GetBuildingName(gpTownManager->currTown->GetTownType(), m_buildingId));
    Widgets.push_back(new textWidget(0, 20, width, 30, gText,
                                     "bigfont.fnt", font::HEADING, 3, font::CENTER_JUSTIFIED));

    Widgets.push_back(new textWidget(
        32, 134, 332, 70,
        GetBuildingInfo(gpTownManager->currTown, m_buildingId, false, false),
        "medfont.fnt", font::PRIMARY, 4,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    m_prerequisiteText = new textWidget(
        32, 215, 332, 70, "", "smalfont.fnt", font::PRIMARY, 5,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    Widgets.push_back(m_prerequisiteText);

    Widgets.push_back(new bitmapBorder(7, 494, 381, 19, 6,
                                       "StatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(7, 494, 381, 19, NULL, "smalfont.fnt",
                                     font::PRIMARY, 7, font::CENTER_JUSTIFIED));

    Widgets.push_back(new bitmapBorder(
        44, 445, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT, 8,
        "Box64x30.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new button(
        45, 446, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_OK,
        "iBUY30.def", button::eButtonNormal, button::eButtonSelected,
        true, KEYCODE_ENTER));
    Widgets.push_back(new bitmapBorder(
        289, 445, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT, 9,
        "Box64x30.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new button(
        290, 446, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_CANCEL,
        "iCancel.def", button::eButtonNormal, button::eButtonSelected,
        true, KEYCODE_ESCAPE));

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    if ((gbRemoteOn && !gpCurPlayer->IsLocalHuman())
        || gpTownManager->currTown->playerOwner != giCurPlayer)
        GetWidget(DIALOG_RETURN_OK)->enable(false);

    set_prerequisite_text(gpTownManager->currTown, type_building_id(m_buildingId));
}

TBuyBuildWindow::~TBuyBuildWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// The Castle tutorial waives the blacksmith requirement for the Griffin
// Tower. Remove existing buildings and requirements implied by other
// missing buildings, then wrap the names to fit the text widget.
void TBuyBuildWindow::set_prerequisite_text(const town* current_town, type_building_id buildingId)
{
    i32 iPreReqCount = 0;
    i64 mask = gHierarchyMask[current_town->townType][buildingId];

    if (gpGame->is_tutorial && buildingId == DWELLING_2_ID && current_town->townType == eTownCastle)
        mask &= ~bitNumber[BLACKSMITH_ID];

    mask &= ~current_town->get_building_mask();

    i32 i;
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
                strcat(gText, "\n");
                lineStart = gText;
            } else {
                strcat(gText, ",");
                if (this_font->get_string_width(lineStart) > m_prerequisiteText->width) {
                    namePos[-1] = '\n';
                    lineStart = namePos;
                }
                strcat(gText, "  ");
            }
            ++iPreReqCount;
            namePos = lineStart + strlen(lineStart);
            strcat(gText, GetBuildingName(current_town->GetTownType(), i));
            if (this_font->get_string_width(lineStart) > m_prerequisiteText->width) {
                namePos[-1] = '\n';
                lineStart = namePos;
            }
        }
    }

    if (buildingId == HALL_CAPITOL_ID) {
        if (gpGame->player[current_town->playerOwner].HasCapitol()) {
            m_prerequisiteText->SetText(cHallInfo[0]);
            return;
        }
    }
    if (buildingId == DOCK_ID) {
        if (!gpTownManager->currTown->CanBuildDock()) {
            m_prerequisiteText->SetText(cHallInfo[1]);
            return;
        }
    }

    if (!gpTownManager->currTown->can_ever_build(buildingId)) {
        m_prerequisiteText->SetText(cHallInfo[2]);
        return;
    }

    if (iPreReqCount != 0)
        m_prerequisiteText->SetText(gText);
    else
        m_prerequisiteText->SetText((*GameText)[GENERAL_TEXT_BUILDING_PREREQUISITES_MET]);
}

// The price includes only resources the building needs. Each entry
// gets an icon above its amount. Prices with more than four resources
// use two rows. A quick view hides the buttons and never charges the
// player.
//
// The sprite width is read once and ResourceManager::Dispose releases
// the sprite after the loop.
i32 townManager::BuyBuild(i32 buildingId, i32 infoOnly, i32 bQuickView)
{
    i32 resourceX[NUM_RESOURCES][NUM_RESOURCES] = {
        { 164,   0,   0,   0,   0,   0,   0 },
        { 124, 204,   0,   0,   0,   0,   0 },
        {  84, 164, 244,   0,   0,   0,   0 },
        {  44, 124, 204, 284,   0,   0,   0 },
        {  84, 164, 244, 124, 204,   0,   0 },
        {  84, 164, 244,  84, 164, 244,   0 },
        { 44, 124, 204, 284,  84, 164, 244 }
    };
    i32 resourceY[NUM_RESOURCES][NUM_RESOURCES] = {
        { 340,   0,   0,   0,   0,   0,   0 },
        { 340, 340,   0,   0,   0,   0,   0 },
        { 340, 340, 340,   0,   0,   0,   0 },
        { 340, 340, 340, 340,   0,   0,   0 },
        { 303, 303, 303, 377, 377,   0,   0 },
        { 303, 303, 303, 377, 377, 377,   0 },
        { 303, 303, 303, 303, 377, 377, 377 }
    };
    EGameResource resources[NUM_RESOURCES];
    i32 amounts[NUM_RESOURCES];
    const i32 numResources = currTown->get_build_cost(
        (type_building_id)buildingId, resources, amounts);

    TBuyBuildWindow* window = new TBuyBuildWindow(202, 40, buildingId);
    if (window == NULL)
        MemError();

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 1;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    window->BroadcastMessage(msg);

    CSprite* resourceIcon = ResourceManager::GetSprite("Resource.def");
    const i32 iThisWidth = resourceIcon->GetWidth();
    i32 i;
    for (i = 0; i < numResources; i++) {
        sprintf(gText, "%d", amounts[i]);
        textWidget* amountText = new textWidget(
            resourceX[numResources - 1][i],
            resourceY[numResources - 1][i] + 40, 68, 20, gText,
            "smalfont.fnt", font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED);
        if (amountText == NULL)
            MemError();
        window->Widgets.push_back(amountText);
        window->AddWidget(amountText, APPEND_PRIORITY);

        iconWidget* icon = new iconWidget(
            resourceX[numResources - 1][i] + 18,
            resourceY[numResources - 1][i], iThisWidth, RESOURCE_ICON_SIZE, NO_WIDGET_ID,
            "Resource.def", resources[i]);
        if (icon == NULL)
            MemError();
        window->Widgets.push_back(icon);
        window->AddWidget(icon, APPEND_PRIORITY);
    }
    ResourceManager::Dispose(resourceIcon);

    objToBuild = -1;
    if (bQuickView) {
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        // Hide each button and its separate Box64x30 frame (8 and 9).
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

void TBuyBuildWindow::SetRolloverText(i32 codeY)
{
    switch (codeY) {
    case DIALOG_RETURN_OK:
        sprintf(gText, (*GameText)[GENERAL_TEXT_BUILD_FORMAT],
                GetBuildingName(gpTownManager->currTown->GetTownType(),
                                m_buildingId));
        break;
    case DIALOG_RETURN_CANCEL:
        sprintf(gText, (*GameText)[GENERAL_TEXT_DO_NOT_BUILD_FORMAT],
                GetBuildingName(gpTownManager->currTown->GetTownType(),
                                m_buildingId));
        break;
    default:
        strcpy(gText, "");
        break;
    }

    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 7,
                     reinterpret_cast<intptr_t>(gText));
    DrawWindow(true, 6, 7);
}

void TBuyBuildWindow::SetRightClickText(i32)
{
}

i32 TBuyBuildWindow::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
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
            return MESSAGE_DISPATCH_CONSUME;
        gpWindowManager->lastHover = msg.codeY;
        SetRolloverText(msg.codeY);
        break;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// A key or a mouse button pressed or released waits in the input queue.
static bool InputIsWaiting()
{
    Process1WindowsMessage();
    for (i32 i = gpInputManager->iHead; i != gpInputManager->iTail;
         i = (i + 1) % inputManager::MAX_NUM_MESSAGES) {
        switch (gpInputManager->iBuffer[i].id) {
        case MESSAGE_KEY_DOWN:
        case MESSAGE_LEFT_BUTTON_DOWN:
        case MESSAGE_LEFT_BUTTON_UP:
        case MESSAGE_RIGHT_BUTTON_DOWN:
        case MESSAGE_RIGHT_BUTTON_UP:
        case MESSAGE_MIDDLE_BUTTON_DOWN:
        case MESSAGE_MIDDLE_BUTTON_UP:
            return true;
        }
    }
    return false;
}

void townManager::CycleOutline(const i32 objectIndex, const i32 x, const i32 y,
                               const i32 w, const i32 h)
{
    g_outlinedTownObjectId = objects[objectIndex]->objId;
    TPalette16& pal = objects[objectIndex]->objOutline->GetPalette();
    const i32 kFirstCycleColor = 128;
    const i32 kEndCycleColor = 135;
    const i32 kOutlineColor = 96;
    const u16 saved = pal.Palette[kOutlineColor];
    const u32 saved32 = pal.Palette32[kOutlineColor];
    // The HD edition shows each colour for two passes of 50 ms instead of
    // one of 100 ms, and a key or mouse button pressed meanwhile ends the
    // cycle at once (the input stays queued for the town screen).
    const bool hd = gHDOptions.active;
    const i32 kCycleDelay = hd ? 50 : 100;
    const i32 passesPerColor = hd ? 2 : 1;

    bool interrupted = false;
    for (i32 i = kFirstCycleColor; i < kEndCycleColor && !interrupted; i++) {
        for (i32 pass = 0; pass < passesPerColor && !interrupted; pass++) {
            u32 nextFrame = GameTime::Get() + kCycleDelay;
            pal.Palette[kOutlineColor] = gGamePalette->Palette[i];
            pal.Palette32[kOutlineColor] = gGamePalette->Palette32[i];

            DrawTown(0, 1, true);

            UpdateCanvas(x, y, w, h);
            PollSound();
            interrupted = hd && InputIsWaiting();
            if (!interrupted)
                GameTime::DelayTil(nextFrame);
        }
    }

    pal.Palette[kOutlineColor] = saved;
    pal.Palette32[kOutlineColor] = saved32;

    DrawTown(0, 1, true);

    UpdateCanvas(x, y, w, h);
}

// The panorama has all buildings of the town and shows those that stand.
void townManager::ShowBuildings()
{
    for (i32 i = 0; i < numObjects; i++) {
        if (currTown->HasBuilding(objects[i]->objId, false)) {
            objects[i]->visible = true;
            objects[i]->objBorder->status |= widget::WIDGET_ACTIVE;
        } else {
            objects[i]->visible = false;
            objects[i]->objBorder->status &= ~widget::WIDGET_ACTIVE;
        }
    }
}

// Rampart and Necropolis hall upgrades change two parts of the
// panorama. Animate both within a single bounding rectangle. Other
// buildings use only the area covered by their own sprite.
void townManager::BuildObj(i32 buildingId)
{
    SAMPLE2 sample2;

    if (currTown->HasBuilding(buildingId, true))
        return;

    DrawTown(1, 1, false);

    i32 builtId = currTown->BuildBuilding(buildingId, true, true);
    // Only the confirmed Hall order has charged the player. A boat,
    // a Grail or an artifact can use this same panorama animation.
    if (objToBuild == buildingId)
        Era::constructed(*currTown, buildingId);

    i32 i;
    ShowBuildings();

    i32 objectIndex = -1;
    for (i = 0; i < numObjects; i++) {
        if (objects[i]->objId == builtId)
            objectIndex = i;
    }

    if ((currTown->townType == eTownRampart
         || currTown->townType == eTownNecropolis)
        && buildingId > HALL_VILLAGE_ID && buildingId <= HALL_CAPITOL_ID) {
        i32 extraIndex = -1;
        i32 extraId;
        switch (builtId) {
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

        townObject* hall = objects[objectIndex];
        townObject* extra = objects[extraIndex];
        i32 x2 = min(hall->x, extra->x);
        i32 y2 = min(hall->y, extra->y);
        i32 w2 = max(hall->x + hall->w, extra->x + extra->w) - x2;
        i32 h2 = max(hall->y + hall->h, extra->y + extra->h) - y2;
        gpWindowManager->SaveFizzleSourceX(gScreen.originX + x2,
                                           gScreen.originY + y2, w2, h2);

        DrawTown(0, 1, true);

        sample2 = LoadPlaySample("buildtwn.82M");
        gpWindowManager->FizzleForwardX(gScreen.originX + x2,
                                        gScreen.originY + y2, w2, h2,
                                        USE_DEFAULT_FADE_TIME);
        CycleOutline(objectIndex, x2, y2, w2, h2);
    } else {
        // Dungeon's Mage Guild 5 moves the Mana Vortex (EXTRA_0, draw slot
        // 19) ten frames on once the Vortex is standing.
        if (currTown->townType == eTownDungeon
            && builtId == MAGE_GUILD5_ID
            && (currTown->HasBuilding(const_mana_vortex, false)))
            objects[19]->currFrame += townObject::GUILD_LIT_FIRST_FRAME;

        gpWindowManager->SaveFizzleSourceX(gScreen.originX + objects[objectIndex]->x,
                                           gScreen.originY + objects[objectIndex]->y,
                                           objects[objectIndex]->w,
                                           objects[objectIndex]->h);

        DrawTown(0, 1, true);

        sample2 = LoadPlaySample("buildtwn.82M");
        gpWindowManager->FizzleForwardX(gScreen.originX + objects[objectIndex]->x,
                                        gScreen.originY + objects[objectIndex]->y,
                                        objects[objectIndex]->w,
                                        objects[objectIndex]->h, 0x42);
        CycleOutline(objectIndex, objects[objectIndex]->x,
                     objects[objectIndex]->y, objects[objectIndex]->w,
                     objects[objectIndex]->h);
    }

    WaitEndSample(sample2);
    PollSound();
    g_outlinedTownObjectId = -1;
    objToBuild = -1;
    gpWindowManager->BroadcastMessage(MESSAGE_WIDGET,
                                      widget::WIDGET_CLEAR_STATUS,
                                      DIALOG_RETURN_CLOSE,
                                      widget::WIDGET_UPDATE
                                          | widget::WIDGET_DIMMED);

    for (i = 0; i < kNumCreatureTypesPerTown; i++) {
        if (currTown->HasBuilding(DWELLING_0_ID + kNumCreatureTypesPerTown + i, true))
            currentDwellingIDOff[i] = i + kNumCreatureTypesPerTown;
        else
            currentDwellingIDOff[i] = i;
    }

    RedrawTownScreen();
}

// Each slot has a frame and a scroll. Hide both for absent slots
// and show just the frame for an empty slot. In Conflux the Grail
// replaces each available spell with the same scroll image.
void townManager::SetupMage(heroWindow* mageWin)
{
    const i16 slotStocked = 0;
    const i16 slotEmpty = 1;
    const i16 slotAbsent = 999;
    const i16 firstFrameId = 10;
    const i16 firstScrollId = 40;
    const i16 grailScrollFrame = 70;
    message msg;

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    mageWin->BroadcastMessage(msg);

    for (i32 level = 0; level < MAGE_GUILD_LEVELS; level++) {
        for (i32 slot = 0; slot < MAGE_GUILD_COLUMNS; slot++) {
            i32 state;
            i32 limit = gSpellLimits[level];
            if (currTown->townType == eTownTower
                && (currTown->HasBuilding(const_library, true)))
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
            msg.codeY = firstFrameId + level * MAGE_GUILD_COLUMNS + slot;
            msg.extra = widget::WIDGET_DRAWN;
            mageWin->BroadcastMessage(msg);

            if (state == slotEmpty) {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = firstFrameId + level * MAGE_GUILD_COLUMNS + slot;
                msg.extra = state;
                mageWin->BroadcastMessage(msg);
            }

            if (state) {
                msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.extra = widget::WIDGET_DRAWN;
                msg.codeY = firstScrollId + level * MAGE_GUILD_COLUMNS + slot;
                mageWin->BroadcastMessage(msg);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = firstScrollId + level * MAGE_GUILD_COLUMNS + slot;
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

// The price appears in a text widget. A separate border over the gold
// and the amount handles the mouse (HIRE_COST_PANEL_ID).
enum ETavernLabelId {
    TAVERN_BACKGROUND_ID = 0,
    TAVERN_TITLE_ID = 1,
    TAVERN_RUMOR_TEXT_ID = 2,
    TAVERN_RECRUITS_TITLE_ID = 3,
    TAVERN_HIRE_COST_TEXT_ID = 4,
    TAVERN_HERO_SUMMARY_BACK_ID = 10,
    TAVERN_ROLLOVER_BACK_ID = 13,
    TAVERN_ROLLOVER_TEXT_ID = 14
};

TTavernInvitation gTavernInvitation;

TTavernInvitation::TTavernInvitation()
    : m_chosen(RANDOM_HERO)
{
}

bool TTavernInvitation::Offered()
{
    return gHDOptions.active && gHDOptions.tavernInviteHero
        && !gbRemoteOn && iMPNetProtocol != MP_HOTSEAT;
}

void TTavernInvitation::Rebuild(i32 slot)
{
    m_candidates.clear();
    m_chosen = RANDOM_HERO;
    const i32 playerPos = gpGame->GetLocalPlayerGamePos();
    const THeroID other = gpGame->GetLocalPlayer()->recruits[1 - slot];
    if (other == eHeroNone)
        return;
    const THeroClass otherClass = gpGame->GetHero(other)->hero_class;

    // As when the game draws the replacement: another class than the
    // other offer, unless every free hero is of that class.
    bool otherClassesFree = false;
    i32 id;
    for (id = 0; id < kNumHeroes; id++) {
        if (gpGame->heroAllocInfo[id] == hero::HERO_AVAILABILITY_FREE
            && gpGame->m_heroPoolMap[id][playerPos]
            && gpGame->heroPool[id].hero_class != otherClass) {
            otherClassesFree = true;
            break;
        }
    }
    for (id = 0; id < kNumHeroes; id++) {
        if (gpGame->heroAllocInfo[id] == hero::HERO_AVAILABILITY_FREE
            && gpGame->m_heroPoolMap[id][playerPos]
            && (!otherClassesFree
                || gpGame->heroPool[id].hero_class != otherClass))
            m_candidates.push_back(THeroID(id));
    }
}

void TTavernInvitation::Previous()
{
    if (--m_chosen < RANDOM_HERO)
        m_chosen = static_cast<i32>(m_candidates.size()) - 1;
}

void TTavernInvitation::Next()
{
    if (++m_chosen >= static_cast<i32>(m_candidates.size()))
        m_chosen = RANDOM_HERO;
}

THeroID TTavernInvitation::Chosen() const
{
    return m_chosen < 0 ? eHeroNone : m_candidates[m_chosen];
}

// The choice is used as it stands: it is not cleared by the hire, so
// every later hire of the player refills the tavern with the same hero
// until the list is made again. Every hire passes through a tavern
// window, which makes the list again when it opens. The map consistency
// check refills an offer without one, so an invited hero who is no longer
// free (offered already, or in play) is not offered a second time.
THeroID TTavernInvitation::InvitedBy(i32 playerPos) const
{
    if (!Offered() || playerPos != gpGame->GetLocalPlayerGamePos())
        return eHeroNone;
    const THeroID invited = Chosen();
    if (invited != eHeroNone
        && gpGame->heroAllocInfo[invited] != hero::HERO_AVAILABILITY_FREE)
        return eHeroNone;
    return invited;
}

TTavernWindow::TTavernWindow(i32 x2, i32 y2)
    : CAdvPopup(gScreen.originX + x2, gScreen.originY + y2, 0x18b, 0x1f8,
                SAVEBACK | DROP_SHADOW)
{
    m_selectedRecruit = 0;
    m_invitePortrait = NULL;
    Widgets.reserve(22);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, TAVERN_BACKGROUND_ID,
                                       "TPTavern.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(29, 372, 234, 36, TAVERN_HERO_SUMMARY_BACK_ID,
                                       "TPTavDes.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(7, 478, 381, 19, TAVERN_ROLLOVER_BACK_ID,
                                       "TPTavRol.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(70, 297, 62, 68, RECRUIT_0_FRAME_ID,
                                       "TPTavSel.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(160, 297, 62, 68, RECRUIT_1_FRAME_ID,
                                       "TPTavSel.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new textWidget(0, 20, width, 30, NULL, "bigfont.fnt",
                                     font::HEADING, TAVERN_TITLE_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(35, 188, 326, 80, NULL, "smalfont.fnt",
                                     font::PRIMARY, TAVERN_RUMOR_TEXT_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(29, 271, 233, 30, NULL, "bigfont.fnt",
                                     font::HEADING, TAVERN_RECRUITS_TITLE_ID,
                                     font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(273, 320, 94, 20, NULL, "smalfont.fnt",
                                     font::PRIMARY, TAVERN_HIRE_COST_TEXT_ID,
                                     font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(29, 372, 234, 40, NULL, "smalfont.fnt",
                                     font::PRIMARY, HERO_SUMMARY_ID, font::CENTER_JUSTIFIED));
    m_rolloverText = new textWidget(7, 478, 381, 20, NULL, "smalfont.fnt",
                                  font::PRIMARY, TAVERN_ROLLOVER_TEXT_ID, font::CENTER_JUSTIFIED);
    Widgets.push_back(m_rolloverText);

    Widgets.push_back(new bitmapBorder(
        72, 299, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT, RECRUIT_0_ID,
        NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        162, 299, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT, RECRUIT_1_ID,
        NULL, widget::BITMAP_BORDER));
    Widgets.push_back(new border(272, 285, 96, 54, HIRE_COST_PANEL_ID,
                                  widget::BORDER));
    Widgets.push_back(new button(272, 355, 96, 54, HIRE_BUTTON_ID,
                                 "TPTav01.def", button::eButtonNormal, button::eButtonSelected,
                                 false, KEYCODE_ENTER));
    // The guild button has the same 30-pixel hit area as Close.
    // TPTav02.def draws two pixels taller.
    Widgets.push_back(new button(
        22, 428, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, THIEVES_GUILD_BUTTON_ID,
        "TPTav02.def", button::eButtonNormal, button::eButtonSelected,
        false, KEYCODE_T));
    Widgets.push_back(new button(
        310, 428, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_CLOSE,
        Era::plugins() ? "iCN6432.def" : "iCancel.def", button::eButtonNormal, button::eButtonSelected,
        true, KEYCODE_ESCAPE));

    // The invitation row: its label, the invited hero's portrait (the
    // random hero's at first) and the arrows that step through the
    // candidates for the first offer's place.
    if (TTavernInvitation::Offered()) {
        gTavernInvitation.Rebuild(TTavernInvitation::FIRST_OFFER);
        m_invitePortrait = new bitmapBorder(
            INVITE_X, INVITE_Y, SMALL_HERO_PORTRAIT_WIDTH, SMALL_HERO_PORTRAIT_HEIGHT,
            INVITE_PORTRAIT_ID, "HPSRAND4.PCX", widget::BITMAP_BORDER);
        Widgets.push_back(m_invitePortrait);
        const i32 arrowY =
            INVITE_Y + (SMALL_HERO_PORTRAIT_HEIGHT - INVITE_ARROW_HEIGHT) / 2;
        Widgets.push_back(new button(
            INVITE_X - INVITE_ARROW_GAP - INVITE_ARROW_WIDTH, arrowY,
            INVITE_ARROW_WIDTH, INVITE_ARROW_HEIGHT, INVITE_PREVIOUS_ID, "ADOPLFA.DEF"));
        Widgets.push_back(new button(
            INVITE_X + SMALL_HERO_PORTRAIT_WIDTH + INVITE_ARROW_GAP, arrowY,
            INVITE_ARROW_WIDTH, INVITE_ARROW_HEIGHT, INVITE_NEXT_ID, "ADOPRTA.DEF"));
        Widgets.push_back(new textWidget(
            121, INVITE_Y, 74, SMALL_HERO_PORTRAIT_HEIGHT,
            HDText("InviteHero", "Invite a Hero"), "smalfont.fnt",
            font::PRIMARY, INVITE_LABEL_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    }

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TTavernWindow::~TTavernWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void TTavernWindow::SetRolloverText(i32 codeY)
{
    // TvrnInfo.txt gives the Hire button a different hint for each
    // reason the selected hero cannot join.
    enum ETavernHelp {
        TAVERN_HELP_CANNOT_AFFORD,
        TAVERN_HELP_HERO_LIMIT,
        TAVERN_HELP_VISITOR_PRESENT,
        TAVERN_HELP_RECRUIT,
        TAVERN_HELP_SELECT,
        TAVERN_HELP_THIEVES_GUILD,
        TAVERN_HELP_HIRE_COST,
        TAVERN_HELP_EXIT
    };

    playerData* player = gpGame->GetLocalPlayer();

    switch (codeY) {
    case HIRE_BUTTON_ID:
        if (gpCurPlayer->IsLocalHuman()) {
            if (gpCurPlayer->resources[GOLD] < gHeroGoldCost) {
                strcpy(gText, cTavernInfo[TAVERN_HELP_CANNOT_AFFORD]);
            } else if (gpCurPlayer->numHeroes
                       >= Era::maxHeroes()) {
                sprintf(gText, cTavernInfo[TAVERN_HELP_HERO_LIMIT], Era::maxHeroes());
            } else if (!g_tavernOnMap
                       && gpTownManager->currTown->occupyingHero != eHeroNone) {
                strcpy(gText, cTavernInfo[TAVERN_HELP_VISITOR_PRESENT]);
            } else {
                THeroID selected = player->recruits[m_selectedRecruit];
                if (selected == eHeroNone)
                    gText[0] = 0;
                else
                    sprintf(gText, cTavernInfo[TAVERN_HELP_RECRUIT], gpGame->GetHero(selected)->get_name(),
                            gpGame->GetHero(selected)->get_class_name());
            }
        }
        break;

    case RECRUIT_0_ID:
    case RECRUIT_1_ID: {
        THeroID recruit = player->recruits[codeY - RECRUIT_0_ID];
        if (recruit == eHeroNone)
            gText[0] = 0;
        else
            sprintf(gText, cTavernInfo[TAVERN_HELP_SELECT], gpGame->GetHero(recruit)->get_name());
        break;
    }

    case THIEVES_GUILD_BUTTON_ID:
        strcpy(gText, cTavernInfo[TAVERN_HELP_THIEVES_GUILD]);
        break;

    case HIRE_COST_PANEL_ID:
        strcpy(gText, cTavernInfo[TAVERN_HELP_HIRE_COST]);
        break;

    case DIALOG_RETURN_CLOSE:
        strcpy(gText, cTavernInfo[TAVERN_HELP_EXIT]);
        break;

    case INVITE_PORTRAIT_ID:
    case INVITE_PREVIOUS_ID:
    case INVITE_NEXT_ID: {
        const THeroID invited = gTavernInvitation.Chosen();
        if (invited == eHeroNone)
            gText[0] = '\0';
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                    gpGame->GetHero(invited)->get_name(),
                    gpGame->GetHero(invited)->get_class_name());
        break;
    }

    default:
        strcpy(gText, "");
        break;
    }

    m_rolloverText->SetText(gText);
    DrawWindow(false, TAVERN_ROLLOVER_BACK_ID, TAVERN_ROLLOVER_TEXT_ID);
    // Retail bug: the original draws the hint and does not show it.
    ShowWidgets(TAVERN_ROLLOVER_BACK_ID, TAVERN_ROLLOVER_BACK_ID);
}

void TTavernWindow::ShowInvitation()
{
    const THeroID invited = gTavernInvitation.Chosen();
    m_invitePortrait->SetImage(invited == eHeroNone
                               ? "HPSRAND4.PCX"
                               : akHeroTraits[gpGame->GetHero(invited)->portrait]
                                     .m_small_portrait_name);
    SetRolloverText(INVITE_PORTRAIT_ID);
    DrawWindow(true);
}

// The invitation row's controls: the arrows (and the wheel, anywhere
// over the window) step through the candidates, a right click on the
// portrait shows the hero, and any click on one of the offers makes the
// list again for that offer's place.
i32 TTavernWindow::HandleInvitation(message& msg)
{
    if (msg.id == MESSAGE_MOUSE_WHEEL) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = msg.codeX < 0 ? INVITE_PREVIOUS_ID : INVITE_NEXT_ID;
        msg.codeX = widget::WIDGET_DESELECT;
    }
    if (msg.id != MESSAGE_WIDGET)
        return MESSAGE_DISPATCH_FORWARD;

    if (msg.codeX == widget::WIDGET_RIGHT_SELECT && msg.codeY == INVITE_PORTRAIT_ID) {
        const THeroID invited = gTavernInvitation.Chosen();
        if (invited != eHeroNone) {
            // The hero is shown with one creature of its lowest stack.
            armyGroup& army = gpGame->GetHero(invited)->heroArmy;
            const armyGroup kept = army;
            i32 lowest = NO_ARMY_SLOT;
            i32 slot;
            for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
                if (army.armies[slot] != eCreatureNone
                    && (lowest < 0
                        || akCreatureTypeTraits[army.armies[slot]].level
                            < akCreatureTypeTraits[army.armies[lowest]].level))
                    lowest = slot;
            }
            if (lowest >= 0) {
                for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
                    if (slot != lowest) {
                        army.armies[slot] = eCreatureNone;
                        army.numTroops[slot] = 0;
                    }
                }
                army.numTroops[lowest] = 1;
            }
            VideoPause();
            HeroView(invited, true, false, true);
            VideoResume();
            army = kept;
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    if ((msg.codeX == widget::WIDGET_SELECT || msg.codeX == widget::WIDGET_RIGHT_SELECT
         || msg.codeX == widget::WIDGET_DESELECT)
        && (msg.codeY == RECRUIT_0_ID || msg.codeY == RECRUIT_1_ID)) {
        gTavernInvitation.Rebuild(msg.codeY - RECRUIT_0_ID);
        m_invitePortrait->SetImage("HPSRAND4.PCX");
        m_rolloverText->SetText("");
        return MESSAGE_DISPATCH_FORWARD;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && (msg.codeY == INVITE_PREVIOUS_ID || msg.codeY == INVITE_NEXT_ID)) {
        if (msg.codeY == INVITE_PREVIOUS_ID)
            gTavernInvitation.Previous();
        else
            gTavernInvitation.Next();
        ShowInvitation();
        return MESSAGE_DISPATCH_CONSUME;
    }
    return MESSAGE_DISPATCH_FORWARD;
}

// Hiring and closing both end the dialog. The caller uses the button
// ID to decide whether to hire the selected hero. Right-clicking a
// portrait also selects it before opening the hero window.
i32 TTavernWindow::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    playerData* thisPlayer = gpGame->GetLocalPlayer();

    // Keys 1 and 2 choose the first and second hero (HD edition).
    if (msg.id == MESSAGE_KEY_DOWN && gHDOptions.active
        && (msg.codeX == KEYCODE_1 || msg.codeX == KEYCODE_2)) {
        const i32 portrait = msg.codeX == KEYCODE_1 ? RECRUIT_0_ID : RECRUIT_1_ID;
        msg = message();
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_SELECT;
        msg.codeY = portrait;
        msg.window = this;
    }

    if (m_invitePortrait && TTavernInvitation::Offered()
        && HandleInvitation(msg) == MESSAGE_DISPATCH_CONSUME)
        return MESSAGE_DISPATCH_CONSUME;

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
                const i32 slot = msg.codeY - RECRUIT_0_ID;
                const THeroID recruitId = thisPlayer->recruits[slot];
#if HOMM3_FIX_BUGS
                if (recruitId != eHeroNone)
#endif
                    m_selectedRecruit = slot;
                if (recruitId != eHeroNone) {
                    msg.codeX = widget::WIDGET_SET_STATUS;
                    msg.codeY = m_selectedRecruit + RECRUIT_0_FRAME_ID;
                    msg.extra = widget::WIDGET_DRAWN;
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                    msg.codeY = RECRUIT_1_FRAME_ID - m_selectedRecruit;
                    BroadcastMessage(msg);

                    g_tavernRecruit = gpGame->GetHero(recruitId);
                    const hero* current_hero = g_tavernRecruit;
                    i32 numArts = current_hero->get_number_in_backpack(false)
                                  + current_hero->get_equipped_artifacts(false);
                    language::FormatText(gText, (*GameText)[GENERAL_TEXT_TAVERN_HERO_SUMMARY_FORMAT],
                            g_tavernRecruit->get_name(), g_tavernRecruit->Level,
                            g_tavernRecruit->get_class_name(), numArts);
                    i32 end = strlen(gText);
                    if (numArts == 1 && endsInPlural(gText)) {
                        gText[end - 2] = '.';
                        gText[end - 1] = 0;
                    }

                    msg.codeX = widget::WIDGET_SET_TEXT;
                    msg.codeY = HERO_SUMMARY_ID;
                    msg.extra = reinterpret_cast<intptr_t>(gText);
                    BroadcastMessage(msg);

                    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
                        VideoPause();
                        HeroView(thisPlayer->recruits[m_selectedRecruit], true, false, !Era::tavernPreview());
                        VideoResume();
                    }
                }
                if (!VideoPlaying())
                    VideoOpen(VIDEO_ID_TAVERN, 272, 104, 0, 0, 1, true, true);
                DrawWindow(true);
            }
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY == m_lastHover && msg.qualifier == m_lastQualifier)
            return MESSAGE_DISPATCH_CONSUME;
        m_lastHover = msg.codeY;
        m_lastQualifier = msg.qualifier;
        SetRolloverText(msg.codeY);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

i32 TTavernWindow::Open(i32 newPriority, bool update)
{
    VideoOpen(VIDEO_ID_TAVERN, 272, 104, 0, 0, 1, true, true);
    i32 result = heroWindow::Open(newPriority, update);
    if (result)
        VideoClose();
    return result;
}

void TTavernWindow::Close(bool update)
{
    VideoClose();
    heroWindow::Close(update);
}

// Leave the chosen hero in g_tavernRecruit. The caller hires that hero
// at the appropriate location if the player confirms.
static bool DoTavern()
{
    i32 portrait;
    castleOpen = 1;
    TTavernWindow* tavern = new TTavernWindow(202, 48);
    if (!tavern)
        MemError();
    SetWinText(tavern, WIN_TEXT_TAVERN);

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = TAVERN_BACKGROUND_ID;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    tavern->BroadcastMessage(msg);

    msg.extra = reinterpret_cast<intptr_t>(gText);
    // Retail bug: in a network game the tavern shows no rumour while
    // another player moves. The price of a hero is missing too, because
    // only this branch switches the message to setting text.
    if (gpCurPlayer->IsLocalHuman()) {
        const std::string rumour = language::Rumour(gpGame->cCurRumour);
        sprintf(gText, (*GameText)[GENERAL_TEXT_TAVERN_RUMOR_FORMAT],
                rumour.empty() ? language::Shown(gpGame->cCurRumour, MAP_TEXT_RUMOUR)
                               : rumour.c_str());
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = TAVERN_RUMOR_TEXT_ID;
        tavern->BroadcastMessage(msg);
    }

    playerData* player = gpGame->GetLocalPlayer();
    sprintf(gText, "%d", gHeroGoldCost);
    msg.codeY = TAVERN_HIRE_COST_TEXT_ID;
    tavern->BroadcastMessage(msg);

    THeroID recruit = player->recruits[0];
    if (recruit == eHeroNone) {
        g_tavernRecruit = NULL;
        tavern->WidgetClearStatus(TTavernWindow::RECRUIT_0_FRAME_ID,
                                      widget::WIDGET_DRAWN);
    } else {
        g_tavernRecruit = gpGame->GetHero(recruit);
        tavern->WidgetClearStatus(TTavernWindow::RECRUIT_1_FRAME_ID,
                                      widget::WIDGET_DRAWN);
        msg.codeX = widget::WIDGET_SET_IMAGE;
        msg.codeY = TTavernWindow::RECRUIT_0_ID;
        portrait = gpGame->GetHero(recruit)->portrait;
        msg.extra =
            reinterpret_cast<intptr_t>(akHeroTraits[portrait].m_large_portrait_name);
        tavern->BroadcastMessage(msg);
    }

    // Retail bug: If only the second offer remains, the first slot never
    // switches the message from text to image. The hero is selected but
    // its portrait stays blank and the Hire hint still uses slot zero.
    recruit = player->recruits[1];
    if (recruit == eHeroNone) {
        tavern->WidgetClearStatus(TTavernWindow::RECRUIT_1_FRAME_ID,
                                      widget::WIDGET_DRAWN);
    } else {
#if HOMM3_FIX_BUGS
        msg.codeX = widget::WIDGET_SET_IMAGE;
        if (g_tavernRecruit == NULL)
            tavern->m_selectedRecruit = 1;
#endif
        msg.codeY = TTavernWindow::RECRUIT_1_ID;
        portrait = gpGame->GetHero(recruit)->portrait;
        msg.extra =
            reinterpret_cast<intptr_t>(akHeroTraits[portrait].m_large_portrait_name);
        tavern->BroadcastMessage(msg);
        if (g_tavernRecruit == NULL)
            g_tavernRecruit = gpGame->GetHero(recruit);
    }

    if (g_tavernRecruit) {
        i32 total = g_tavernRecruit->get_number_in_backpack(false)
                  + g_tavernRecruit->get_equipped_artifacts(false);
        language::FormatText(gText, (*GameText)[GENERAL_TEXT_TAVERN_HERO_SUMMARY_FORMAT], g_tavernRecruit->get_name(),
                g_tavernRecruit->Level, g_tavernRecruit->get_class_name(), total);
        i32 len = strlen(gText);
        if (total == 1 && endsInPlural(gText)) {
            gText[len - 2] = '.';
            gText[len - 1] = 0;
        }
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = TTavernWindow::HERO_SUMMARY_ID;
        msg.extra = reinterpret_cast<intptr_t>(gText);
        tavern->BroadcastMessage(msg);
    }

    if (player->resources[GOLD] < gHeroGoldCost || g_tavernRecruit == NULL
        || player->numHeroes >= Era::maxHeroes()
        || (g_tavernOnMap == 0
            && gpTownManager->currTown->occupyingHero != eHeroNone)) {
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.codeY = TTavernWindow::HIRE_BUTTON_ID;
        msg.extra = widget::WIDGET_DIMMED_NODRAW;
        tavern->BroadcastMessage(msg);
    }

    if (!gpCurPlayer->IsLocalHuman())
        tavern->GetWidget(TTavernWindow::HIRE_BUTTON_ID)->enable(false);
    tavern->DoModal(false);
    delete tavern;
    castleOpen = 0;
    return gpWindowManager->dialogReturn == TTavernWindow::HIRE_BUTTON_ID;
}

// A tavern on the adventure map uses the shared chooser in map mode.
// A confirmed hire puts the selected hero at the supplied map location.
void DoMapTavern(type_point point)
{
    g_tavernOnMap = 1;
    if (DoTavern())
        g_tavernRecruit->hire(giCurPlayer, point);
}

// Hiring makes the new hero the visitor. Fade in the new army strip
// before applying the town's special building effect.
void townManager::DoTownTavern()
{
    g_tavernOnMap = 0;
    if (DoTavern()) {
        currTown->hire(g_tavernRecruit, gpGame->GetLocalPlayerGamePos());
        RedrawTownScreen();
        gpWindowManager->SaveFizzleSourceX(
            gScreen.originX + TTownScreenWindow::STRIP_X,
            gScreen.originY + TTownScreenWindow::VISITING_STRIP_Y, STRIP_WIDTH, STRIP_HEIGHT);

        delete heroStrip;
        heroStrip = new strip(gScreen.originX + TTownScreenWindow::STRIP_X,
                              gScreen.originY + TTownScreenWindow::VISITING_STRIP_Y,
                              STRIP_BOTTOM,
                              TTownScreenWindow::HERO_ICONS,
                              gpGame->GetHero(currTown->occupyingHero)->portrait,
                              gpGame->GetLocalPlayerGamePos(), g_tavernRecruit,
                              &g_tavernRecruit->heroArmy,
                              TTownScreenWindow::PORTRAIT_ID, false, townWindow);
        if (!heroStrip)
            MemError();

        SAMPLE2 sample = LoadPlaySample("buildtwn.82M");
        divideStatus = 0;
        townWindow->DrawWindow(false);
        garrisonStrip->DrawIcons(false, eCreatureNone);
        heroStrip->DrawIcons(false, eCreatureNone);
        gpWindowManager->FizzleForwardX(
            gScreen.originX + TTownScreenWindow::STRIP_X,
            gScreen.originY + TTownScreenWindow::VISITING_STRIP_Y, STRIP_WIDTH, STRIP_HEIGHT,
            USE_DEFAULT_FADE_TIME);
        WaitEndSample(sample);
        currTown->ApplySpecialBuildingEffect(
            gpGame->GetHero(currTown->occupyingHero));
    }
}

// The town an Inferno gate can send the visitor to: another friendly
// Inferno with a gate and an empty visiting slot. The HD edition lists
// them as Town Portal does, with HD+ the allies' too.
static i32 ChooseGateTown(const town* currTown)
{
    if (gHDOptions.active && kHDTownPortalWindow) {
        TTownPortalWindow gates(NULL);
        return gates.Choose();
    }

    TTownGateWindow* gateWindow = new TTownGateWindow(false);
    if (gateWindow == NULL)
        MemError();

    playerData* thisPlayer = gpGame->GetLocalPlayer();
    SetWinText(gateWindow, WIN_TEXT_GATE);

    town* otherTown;
    for (i32 i = 0; i < thisPlayer->numTowns; i++) {
        i32 townId = thisPlayer->towns[i];
        otherTown = gpGame->GetTown(townId);
        if (otherTown != currTown && otherTown->townType == eTownInferno
            && (otherTown->HasBuilding(const_castle_gate, true))
            && otherTown->occupyingHero < 0)
            gateWindow->AddTown(townId);
    }

    gateWindow->DoModal();
    delete gateWindow;
    return gpWindowManager->dialogReturn;
}

void townManager::DoTownGate()
{
    const i32 destination = ChooseGateTown(currTown);
    if (destination != NO_TOWN_ID) {
        town* fromTown = currTown;
        currTown = gpGame->GetTown(destination);
        MoveHero(fromTown, currTown);

        // Retail bug: g_activeTownSlot keeps the old town. The list on the
        // right still marks the town the hero left, and a click on that town
        // does nothing.
        ChangeTown(true);

        currTown->ApplySpecialBuildingEffect(
            gpGame->GetHero(currTown->occupyingHero));
    } else {
        RedrawTownScreen();
    }
}

void townManager::MoveHero(town* fromTown, town* toTown)
{
    THeroID heroId = fromTown->occupyingHero;
    hero* movingHero = gpGame->GetHero(heroId);
    gpAdvManager->TeleportTo(movingHero, toTown->get_location(), NULL, false, false, false);
    toTown->GiveSpells(NULL);
}

// SetupWell fills these widgets by adding the dwelling's slot to each
// base ID. TCastleWindow also uses the other groups for mouse input.
enum EFortDisplayId {
    FORT_BUILDING_ICON_ID = 0x1,
    FORT_BUILDING_NAME_ID = 0x9,
    FORT_CREATURE_NAME_ID = 0x19,
    FORT_ATTACK_ID = 0x29,
    FORT_DEFENSE_ID = 0x31,
    FORT_HEALTH_ID = 0x71,
    FORT_SPEED_ID = 0x79,
    FORT_GROWTH_ID = 0x81
};

// The fort window normally centers the seventh dwelling on the last
// row. When the Portal of Summoning has a creature available, it takes
// the right half of that row and the seventh dwelling moves left.
TCastleWindow::TCastleWindow()
    : CAdvPopup(gScreen.originX, gScreen.originY, LAYOUT_WIDTH, LAYOUT_HEIGHT, NORMAL)
{
    Widgets.reserve(156);

    if (gpTownManager->currTown->townType == eTownDungeon
        && (gpTownManager->currTown->HasBuilding(const_portal_of_summoning, false))
        && gpTownManager->currTown->summoningType == eCreatureNone)
        gpTownManager->currTown->SetSummoningGenerator();

    if (gpTownManager->currTown->townType == eTownDungeon
        && (gpTownManager->currTown->HasBuilding(const_portal_of_summoning, false))
        && gpTownManager->currTown->summoningType != eCreatureNone) {
        m_framedArt = HasFramedScreenArt("HD_TPCa8.pcx", "HD_kRes4.pcx");
        Widgets.push_back(new bitmapBorder(
            0, 0, LAYOUT_WIDTH, LAYOUT_HEIGHT, BACKGROUND_ID,
            m_framedArt ? "HD_TPCa8.pcx" : "TPCastl8.pcx", widget::BITMAP_BORDER));
        use8 = true;
    } else {
        m_framedArt = HasFramedScreenArt("HD_TPCa7.pcx", "HD_kRes4.pcx");
        Widgets.push_back(new bitmapBorder(
            0, 0, LAYOUT_WIDTH, LAYOUT_HEIGHT, BACKGROUND_ID,
            m_framedArt ? "HD_TPCa7.pcx" : "TPCastl7.pcx", widget::BITMAP_BORDER));
        use8 = false;
    }

    if (gpTownManager->currTown->HasBuilding(CASTLE_FORT_ID, false))
        castleType = CASTLE_FORT_ID;
    else if (gpTownManager->currTown->HasBuilding(CASTLE_CITADEL_ID, false))
        castleType = CASTLE_CITADEL_ID;
    else
        castleType = CASTLE_CASTLE_ID;

    Widgets.push_back(new textWidget(0, 0, LAYOUT_WIDTH, 30,
                                     gNeutralBuildingNames[castleType],
        "bigfont.fnt", font::PRIMARY, 0, font::CENTER_JUSTIFIED));

    Widgets.push_back(new bitmapBorder(
        271, 25, 23, 121, NO_WIDGET_ID, "TPCaInfo.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        665, 25, 23, 121, NO_WIDGET_ID, "TPCaInfo.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        271, 158, 23, 121, NO_WIDGET_ID, "TPCaInfo.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        665, 158, 23, 121, NO_WIDGET_ID, "TPCaInfo.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        271, 291, 23, 121, NO_WIDGET_ID, "TPCaInfo.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        665, 291, 23, 121, NO_WIDGET_ID, "TPCaInfo.pcx", widget::BITMAP_BORDER));
    if (use8) {
        Widgets.push_back(new bitmapBorder(
            271, 424, 23, 121, NO_WIDGET_ID, "TPCaInfo.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new bitmapBorder(
            665, 424, 23, 121, NO_WIDGET_ID, "TPCaInfo.pcx", widget::BITMAP_BORDER));
    } else
        Widgets.push_back(new bitmapBorder(
            467, 424, 23, 121, NO_WIDGET_ID, "TPCaInfo.pcx", widget::BITMAP_BORDER));

    const TTownType townType = gpTownManager->currTown->GetTownType();
    strcpy(gText, g_fortCreatureBackgroundNames[townType + 1]);

    Widgets.push_back(new bitmapBorder(
        169, 26, 100, 120, NO_WIDGET_ID, gText, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        563, 26, 100, 120, NO_WIDGET_ID, gText, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        169, 159, 100, 120, NO_WIDGET_ID, gText, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        563, 159, 100, 120, NO_WIDGET_ID, gText, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        169, 292, 100, 120, NO_WIDGET_ID, gText, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        563, 292, 100, 120, NO_WIDGET_ID, gText, widget::BITMAP_BORDER));
    if (use8) {
        Widgets.push_back(new bitmapBorder(
            169, 425, 100, 120, NO_WIDGET_ID, gText, widget::BITMAP_BORDER));
        strcpy(gText, g_fortCreatureBackgroundNames[
                   gpGame->get_creature_alignment(
                       gpTownManager->currTown->summoningType) + 1]);
        Widgets.push_back(new bitmapBorder(
            563, 425, 100, 120, NO_WIDGET_ID, gText, widget::BITMAP_BORDER));
    } else
        Widgets.push_back(new bitmapBorder(
            365, 425, 100, 120, NO_WIDGET_ID, gText, widget::BITMAP_BORDER));

    Widgets.push_back(new textWidget(14, 115, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_BUILDING_NAME_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(408, 115, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_BUILDING_NAME_ID + 1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(14, 248, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_BUILDING_NAME_ID + 2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(408, 248, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_BUILDING_NAME_ID + 3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(14, 381, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_BUILDING_NAME_ID + 4, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(408, 381, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_BUILDING_NAME_ID + 5, font::CENTER_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(14, 514, 150, 20, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_BUILDING_NAME_ID + 6, font::CENTER_JUSTIFIED));
        Widgets.push_back(new textWidget(408, 514, 150, 20,
            GetBuildingName(eTownDungeon, const_portal_of_summoning), "smalfont.fnt",
            font::PRIMARY, FORT_BUILDING_NAME_ID + ROW_SUMMONING_OFFSET,
            font::CENTER_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(210, 514, 150, 20, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_BUILDING_NAME_ID + 6, font::CENTER_JUSTIFIED));

    Widgets.push_back(new textWidget(14, 133, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, ROW_AVAILABLE_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(408, 133, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, ROW_AVAILABLE_ID + 1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(14, 266, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, ROW_AVAILABLE_ID + 2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(408, 266, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, ROW_AVAILABLE_ID + 3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(14, 399, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, ROW_AVAILABLE_ID + 4, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(408, 399, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, ROW_AVAILABLE_ID + 5, font::CENTER_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(14, 532, 150, 20, NULL, "smalfont.fnt",
            font::PRIMARY, ROW_AVAILABLE_ID + 6, font::CENTER_JUSTIFIED));
        Widgets.push_back(new textWidget(408, 532, 150, 20, NULL, "smalfont.fnt",
            font::PRIMARY, ROW_AVAILABLE_ID + ROW_SUMMONING_OFFSET,
            font::CENTER_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(210, 532, 150, 20, NULL, "smalfont.fnt",
            font::PRIMARY, ROW_AVAILABLE_ID + 6, font::CENTER_JUSTIFIED));

    strcpy(gText, townBuildingSpriteNames[townType]);

    Widgets.push_back(new iconWidget(
        14, 43, 150, 70, FORT_BUILDING_ICON_ID, gText));
    Widgets.push_back(new iconWidget(
        408, 43, 150, 70, FORT_BUILDING_ICON_ID + 1, gText));
    Widgets.push_back(new iconWidget(
        14, 176, 150, 70, FORT_BUILDING_ICON_ID + 2, gText));
    Widgets.push_back(new iconWidget(
        408, 176, 150, 70, FORT_BUILDING_ICON_ID + 3, gText));
    Widgets.push_back(new iconWidget(
        14, 309, 150, 70, FORT_BUILDING_ICON_ID + 4, gText));
    Widgets.push_back(new iconWidget(
        408, 309, 150, 70, FORT_BUILDING_ICON_ID + 5, gText));
    if (use8) {
        Widgets.push_back(new iconWidget(
            14, 442, 150, 70, FORT_BUILDING_ICON_ID + 6, gText));
        Widgets.push_back(new iconWidget(
            408, 442, 150, 70, FORT_BUILDING_ICON_ID + ROW_SUMMONING_OFFSET,
            gText, const_portal_of_summoning));
    } else
        Widgets.push_back(new iconWidget(
            210, 442, 150, 70, FORT_BUILDING_ICON_ID + 6, gText));

    SpriteWidget[0] = new iconWidget(169, 26, 99, 119, NO_WIDGET_ID,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[0]]].m_sprite_name,
                                     0, cs_wait, false, 0, widget::ICON_WIDGET_CREATURE);
    SpriteWidget[1] = new iconWidget(563, 26, 99, 119, NO_WIDGET_ID,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[1]]].m_sprite_name,
                                     0, cs_wait, false, 0, widget::ICON_WIDGET_CREATURE);
    SpriteWidget[2] = new iconWidget(169, 159, 99, 119, NO_WIDGET_ID,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[2]]].m_sprite_name,
                                     0, cs_wait, false, 0, widget::ICON_WIDGET_CREATURE);
    SpriteWidget[3] = new iconWidget(563, 159, 99, 119, NO_WIDGET_ID,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[3]]].m_sprite_name,
                                     0, cs_wait, false, 0, widget::ICON_WIDGET_CREATURE);
    SpriteWidget[4] = new iconWidget(169, 292, 99, 119, NO_WIDGET_ID,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[4]]].m_sprite_name,
                                     0, cs_wait, false, 0, widget::ICON_WIDGET_CREATURE);
    SpriteWidget[5] = new iconWidget(563, 292, 99, 119, NO_WIDGET_ID,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[5]]].m_sprite_name,
                                     0, cs_wait, false, 0, widget::ICON_WIDGET_CREATURE);
    if (use8) {
        SpriteWidget[6] = new iconWidget(169, 425, 99, 119, NO_WIDGET_ID,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[6]]].m_sprite_name,
                                     0, cs_wait, false, 0, widget::ICON_WIDGET_CREATURE);
        SpriteWidget[ROW_SUMMONING_OFFSET] = new iconWidget(563, 425, 99, 119, NO_WIDGET_ID,
                                     akCreatureTypeTraits[
                     gpTownManager->currTown->summoningType].m_sprite_name,
                                     0, cs_wait, false, 0, widget::ICON_WIDGET_CREATURE);
        Widgets.push_back(SpriteWidget[ROW_SUMMONING_OFFSET]);
    } else
        SpriteWidget[6] = new iconWidget(365, 425, 99, 119, NO_WIDGET_ID,
                                     akCreatureTypeTraits[gDwellingType[townType][gpTownManager->currentDwellingIDOff[6]]].m_sprite_name,
                                     0, cs_wait, false, 0, widget::ICON_WIDGET_CREATURE);

    for (i32 i = 0; i < kNumCreatureTypesPerTown; ++i)
        Widgets.push_back(SpriteWidget[i]);

    Widgets.push_back(new textWidget(14, 24, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_CREATURE_NAME_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(408, 24, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_CREATURE_NAME_ID + 1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(14, 157, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_CREATURE_NAME_ID + 2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(408, 157, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_CREATURE_NAME_ID + 3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(14, 290, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_CREATURE_NAME_ID + 4, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(408, 290, 150, 20, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_CREATURE_NAME_ID + 5, font::CENTER_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(14, 423, 150, 20, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_CREATURE_NAME_ID + 6, font::CENTER_JUSTIFIED));
        Widgets.push_back(new textWidget(408, 423, 150, 20, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_CREATURE_NAME_ID + ROW_SUMMONING_OFFSET,
            font::CENTER_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(210, 423, 150, 20, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_CREATURE_NAME_ID + 6, font::CENTER_JUSTIFIED));

    Widgets.push_back(new border(
        10, 22, 386, 126, ROW_FRAME_ID, widget::BORDER));
    Widgets.push_back(new border(
        404, 22, 386, 126, ROW_FRAME_ID + 1, widget::BORDER));
    Widgets.push_back(new border(
        10, 155, 386, 126, ROW_FRAME_ID + 2, widget::BORDER));
    Widgets.push_back(new border(
        404, 155, 386, 126, ROW_FRAME_ID + 3, widget::BORDER));
    Widgets.push_back(new border(
        10, 288, 386, 126, ROW_FRAME_ID + 4, widget::BORDER));
    Widgets.push_back(new border(
        404, 288, 386, 126, ROW_FRAME_ID + 5, widget::BORDER));
    if (use8) {
        Widgets.push_back(new border(
            10, 421, 386, 126, ROW_FRAME_ID + 6, widget::BORDER));
        Widgets.push_back(new border(
            404, 421, 386, 126, ROW_FRAME_ID + ROW_SUMMONING_OFFSET, widget::BORDER));
    } else
        Widgets.push_back(new border(
            206, 421, 386, 126, ROW_FRAME_ID + 6, widget::BORDER));

    Widgets.push_back(new textWidget(300, 26, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_ATTACK_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 26, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_ATTACK_ID + 1, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 159, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_ATTACK_ID + 2, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 159, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_ATTACK_ID + 3, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 292, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_ATTACK_ID + 4, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 292, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_ATTACK_ID + 5, font::RIGHT_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(300, 425, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_ATTACK_ID + 6, font::RIGHT_JUSTIFIED));
        Widgets.push_back(new textWidget(694, 425, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_ATTACK_ID + ROW_SUMMONING_OFFSET,
            font::RIGHT_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(496, 425, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_ATTACK_ID + 6, font::RIGHT_JUSTIFIED));

    Widgets.push_back(new textWidget(300, 46, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_DEFENSE_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 46, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_DEFENSE_ID + 1, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 179, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_DEFENSE_ID + 2, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 179, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_DEFENSE_ID + 3, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 312, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_DEFENSE_ID + 4, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 312, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_DEFENSE_ID + 5, font::RIGHT_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(300, 445, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_DEFENSE_ID + 6, font::RIGHT_JUSTIFIED));
        Widgets.push_back(new textWidget(694, 445, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_DEFENSE_ID + ROW_SUMMONING_OFFSET,
            font::RIGHT_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(496, 445, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_DEFENSE_ID + 6, font::RIGHT_JUSTIFIED));

    Widgets.push_back(new textWidget(300, 67, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, ROW_DAMAGE_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 67, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, ROW_DAMAGE_ID + 1, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 200, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, ROW_DAMAGE_ID + 2, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 200, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, ROW_DAMAGE_ID + 3, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 333, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, ROW_DAMAGE_ID + 4, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 333, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, ROW_DAMAGE_ID + 5, font::RIGHT_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(300, 466, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, ROW_DAMAGE_ID + 6, font::RIGHT_JUSTIFIED));
        Widgets.push_back(new textWidget(694, 466, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, ROW_DAMAGE_ID + ROW_SUMMONING_OFFSET,
            font::RIGHT_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(496, 466, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, ROW_DAMAGE_ID + 6, font::RIGHT_JUSTIFIED));

    Widgets.push_back(new textWidget(300, 87, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_HEALTH_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 87, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_HEALTH_ID + 1, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 220, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_HEALTH_ID + 2, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 220, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_HEALTH_ID + 3, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 353, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_HEALTH_ID + 4, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 353, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_HEALTH_ID + 5, font::RIGHT_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(300, 486, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_HEALTH_ID + 6, font::RIGHT_JUSTIFIED));
        Widgets.push_back(new textWidget(694, 486, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_HEALTH_ID + ROW_SUMMONING_OFFSET,
            font::RIGHT_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(496, 486, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_HEALTH_ID + 6, font::RIGHT_JUSTIFIED));

    Widgets.push_back(new textWidget(300, 108, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_SPEED_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 108, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_SPEED_ID + 1, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 241, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_SPEED_ID + 2, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 241, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_SPEED_ID + 3, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 374, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_SPEED_ID + 4, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 374, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_SPEED_ID + 5, font::RIGHT_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(300, 507, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_SPEED_ID + 6, font::RIGHT_JUSTIFIED));
        Widgets.push_back(new textWidget(694, 507, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_SPEED_ID + ROW_SUMMONING_OFFSET,
            font::RIGHT_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(496, 507, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_SPEED_ID + 6, font::RIGHT_JUSTIFIED));

    Widgets.push_back(new textWidget(300, 128, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_GROWTH_ID, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 128, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_GROWTH_ID + 1, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 261, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_GROWTH_ID + 2, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 261, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_GROWTH_ID + 3, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 394, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_GROWTH_ID + 4, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 394, 91, 30, NULL, "smalfont.fnt",
        font::PRIMARY, FORT_GROWTH_ID + 5, font::RIGHT_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(300, 527, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_GROWTH_ID + 6, font::RIGHT_JUSTIFIED));
        Widgets.push_back(new textWidget(694, 527, 91, 30, "0", "smalfont.fnt",
            font::PRIMARY, FORT_GROWTH_ID + ROW_SUMMONING_OFFSET,
            font::RIGHT_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(496, 527, 91, 30, NULL, "smalfont.fnt",
            font::PRIMARY, FORT_GROWTH_ID + 6, font::RIGHT_JUSTIFIED));

    Widgets.push_back(new textWidget(300, 26, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_ATTACK_LABEL_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 26, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_ATTACK_LABEL_ID + 1, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 159, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_ATTACK_LABEL_ID + 2, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 159, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_ATTACK_LABEL_ID + 3, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 292, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_ATTACK_LABEL_ID + 4, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 292, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_ATTACK_LABEL_ID + 5, font::LEFT_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(300, 425, 91, 30,
            (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
            font::PRIMARY, ROW_ATTACK_LABEL_ID + 6, font::LEFT_JUSTIFIED));
        Widgets.push_back(new textWidget(694, 425, 91, 30,
            (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
            font::PRIMARY, ROW_ATTACK_LABEL_ID + ROW_SUMMONING_OFFSET,
            font::LEFT_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(496, 425, 91, 30,
            (*GameText)[GENERAL_TEXT_TOWN_ATTACK_LABEL], "smalfont.fnt",
            font::PRIMARY, ROW_ATTACK_LABEL_ID + 6, font::LEFT_JUSTIFIED));

    Widgets.push_back(new textWidget(300, 46, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_DEFENSE_LABEL_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 46, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_DEFENSE_LABEL_ID + 1, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 179, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_DEFENSE_LABEL_ID + 2, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 179, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_DEFENSE_LABEL_ID + 3, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 312, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_DEFENSE_LABEL_ID + 4, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 312, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_DEFENSE_LABEL_ID + 5, font::LEFT_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(300, 445, 91, 30,
            (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
            font::PRIMARY, ROW_DEFENSE_LABEL_ID + 6, font::LEFT_JUSTIFIED));
        Widgets.push_back(new textWidget(694, 445, 91, 30,
            (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
            font::PRIMARY, ROW_DEFENSE_LABEL_ID + ROW_SUMMONING_OFFSET,
            font::LEFT_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(496, 445, 91, 30,
            (*GameText)[GENERAL_TEXT_TOWN_DEFENSE_LABEL], "smalfont.fnt",
            font::PRIMARY, ROW_DEFENSE_LABEL_ID + 6, font::LEFT_JUSTIFIED));

    Widgets.push_back(new textWidget(300, 67, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
        font::PRIMARY, ROW_DAMAGE_LABEL_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 67, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
        font::PRIMARY, ROW_DAMAGE_LABEL_ID + 1, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 200, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
        font::PRIMARY, ROW_DAMAGE_LABEL_ID + 2, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 200, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
        font::PRIMARY, ROW_DAMAGE_LABEL_ID + 3, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 333, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
        font::PRIMARY, ROW_DAMAGE_LABEL_ID + 4, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 333, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
        font::PRIMARY, ROW_DAMAGE_LABEL_ID + 5, font::LEFT_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(300, 466, 91, 30,
            (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
            font::PRIMARY, ROW_DAMAGE_LABEL_ID + 6, font::LEFT_JUSTIFIED));
        Widgets.push_back(new textWidget(694, 466, 91, 30,
            (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
            font::PRIMARY, ROW_DAMAGE_LABEL_ID + ROW_SUMMONING_OFFSET,
            font::LEFT_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(496, 466, 91, 30,
            (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE], "smalfont.fnt",
            font::PRIMARY, ROW_DAMAGE_LABEL_ID + 6, font::LEFT_JUSTIFIED));

    Widgets.push_back(new textWidget(300, 87, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
        font::PRIMARY, ROW_HEALTH_LABEL_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 87, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
        font::PRIMARY, ROW_HEALTH_LABEL_ID + 1, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 220, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
        font::PRIMARY, ROW_HEALTH_LABEL_ID + 2, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 220, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
        font::PRIMARY, ROW_HEALTH_LABEL_ID + 3, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 353, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
        font::PRIMARY, ROW_HEALTH_LABEL_ID + 4, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 353, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
        font::PRIMARY, ROW_HEALTH_LABEL_ID + 5, font::LEFT_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(300, 486, 91, 30,
            (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
            font::PRIMARY, ROW_HEALTH_LABEL_ID + 6, font::LEFT_JUSTIFIED));
        Widgets.push_back(new textWidget(694, 486, 91, 30,
            (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
            font::PRIMARY, ROW_HEALTH_LABEL_ID + ROW_SUMMONING_OFFSET,
            font::LEFT_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(496, 486, 91, 30,
            (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH], "smalfont.fnt",
            font::PRIMARY, ROW_HEALTH_LABEL_ID + 6, font::LEFT_JUSTIFIED));

    Widgets.push_back(new textWidget(300, 108, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
        font::PRIMARY, ROW_SPEED_LABEL_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 108, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
        font::PRIMARY, ROW_SPEED_LABEL_ID + 1, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 241, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
        font::PRIMARY, ROW_SPEED_LABEL_ID + 2, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 241, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
        font::PRIMARY, ROW_SPEED_LABEL_ID + 3, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 374, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
        font::PRIMARY, ROW_SPEED_LABEL_ID + 4, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 374, 91, 30,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
        font::PRIMARY, ROW_SPEED_LABEL_ID + 5, font::LEFT_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(300, 507, 91, 30,
            (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
            font::PRIMARY, ROW_SPEED_LABEL_ID + 6, font::LEFT_JUSTIFIED));
        Widgets.push_back(new textWidget(694, 507, 91, 30,
            (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
            font::PRIMARY, ROW_SPEED_LABEL_ID + ROW_SUMMONING_OFFSET,
            font::LEFT_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(496, 507, 91, 30,
            (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED], "smalfont.fnt",
            font::PRIMARY, ROW_SPEED_LABEL_ID + 6, font::LEFT_JUSTIFIED));

    Widgets.push_back(new textWidget(300, 128, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_GROWTH_LABEL_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 128, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_GROWTH_LABEL_ID + 1, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 261, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_GROWTH_LABEL_ID + 2, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 261, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_GROWTH_LABEL_ID + 3, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(300, 394, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_GROWTH_LABEL_ID + 4, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(694, 394, 91, 30,
        (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
        font::PRIMARY, ROW_GROWTH_LABEL_ID + 5, font::LEFT_JUSTIFIED));
    if (use8) {
        Widgets.push_back(new textWidget(300, 527, 91, 30,
            (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
            font::PRIMARY, ROW_GROWTH_LABEL_ID + 6, font::LEFT_JUSTIFIED));
        Widgets.push_back(new textWidget(694, 527, 91, 30,
            (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
            font::PRIMARY, ROW_GROWTH_LABEL_ID + ROW_SUMMONING_OFFSET,
            font::LEFT_JUSTIFIED));
    } else
        Widgets.push_back(new textWidget(496, 527, 91, 30,
            (*GameText)[GENERAL_TEXT_TOWN_GROWTH_LABEL], "smalfont.fnt",
            font::PRIMARY, ROW_GROWTH_LABEL_ID + 6, font::LEFT_JUSTIFIED));

    const i32 statusY = m_framedArt ? i32(FRAMED_SCREEN_STATUS_Y) : i32(STATUS_Y);
    Widgets.push_back(new bitmapBorder(
        STATUS_X, statusY, STATUS_WIDTH, STATUS_BAR_HEIGHT, ROLLOVER_BACK_ID,
        m_framedArt ? "HD_TStat.pcx" : "TStatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(STATUS_X, statusY, STATUS_WIDTH, STATUS_BAR_HEIGHT,
        NULL, "smalfont.fnt",
        font::PRIMARY, ROLLOVER_TEXT_ID, font::CENTER_JUSTIFIED));

    button* exitButton = new button(748, 556, 48, 40, DIALOG_RETURN_CLOSE,
                                    "TPMage1.def",
                                    button::eButtonNormal, button::eButtonSelected,
                                    true, KEYCODE_ENTER);
    exitButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(exitButton);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TCastleWindow::~TCastleWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void TCastleWindow::ShowText()
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = ROLLOVER_TEXT_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);
    DrawWindow(false, ROLLOVER_BACK_ID, ROLLOVER_TEXT_ID);
    gpWindowManager->UpdateScreen(
        x + 10, y + (m_framedArt ? FRAMED_SCREEN_STATUS_Y : 556), 726, 19);
}

// The six statistic labels each span eight creature slots. A dwelling
// shows recruitment text only after it has been built.
void TCastleWindow::SetRolloverText(message& msg)
{
    if (msg.codeY > ROW_ATTACK_LABEL_ID - 1 && msg.codeY < ROW_DAMAGE_ID) {
        strcpy(gText,
               cCastleInfo[(msg.codeY - ROW_ATTACK_LABEL_ID) / ROW_SLOT_COUNT]);
    } else if (msg.codeY >= ROW_FRAME_ID
               && msg.codeY <= ROW_FRAME_ID + ROW_SUMMONING_OFFSET - 1) {
        i32 dwelling = gpTownManager->currentDwellingIDOff[
            msg.codeY - ROW_FRAME_ID];
        if (gpTownManager->currTown->HasBuilding(DWELLING_0_ID + dwelling, true)) {
            sprintf(gText, "%s %s", (*GameText)[GENERAL_TEXT_RECRUIT_TITLE],
                    GetArmyName(
                        gDwellingType[gpTownManager->currTown->townType]
                                      [gpTownManager->currentDwellingIDOff[
                                           msg.codeY - ROW_FRAME_ID]]));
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

// Recruiting from a dwelling updates the resource bar and the
// remaining population for that row.
void TCastleWindow::Recruit(i32 i)
{
    i32 dwelling = gpTownManager->currentDwellingIDOff[i];
    if (gpTownManager->currTown->HasBuilding(DWELLING_0_ID + dwelling, true)) {
        g_buyCreatureWindow = new recruitUnit(gpTownManager->currTown, dwelling, 1);
        if (!g_buyCreatureWindow)
            MemError();
        gpExec->DoDialog(g_buyCreatureWindow);
        delete g_buyCreatureWindow;
        CastleBank->Update(true, true);
        sprintf(gText, "%s %d", (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE_LABEL],
                gpTownManager->currTown->population[dwelling]);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                         i + ROW_AVAILABLE_ID, reinterpret_cast<intptr_t>(gText));
    }
}

i32 TCastleWindow::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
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

            case ROW_ATTACK_LABEL_ID:
            case ROW_ATTACK_LABEL_ID + 1:
            case ROW_ATTACK_LABEL_ID + 2:
            case ROW_ATTACK_LABEL_ID + 3:
            case ROW_ATTACK_LABEL_ID + 4:
            case ROW_ATTACK_LABEL_ID + 5:
            case ROW_ATTACK_LABEL_ID + 6:
                Recruit(msg.codeY - ROW_ATTACK_LABEL_ID);
                break;

            case ROW_DEFENSE_LABEL_ID:
            case ROW_DEFENSE_LABEL_ID + 1:
            case ROW_DEFENSE_LABEL_ID + 2:
            case ROW_DEFENSE_LABEL_ID + 3:
            case ROW_DEFENSE_LABEL_ID + 4:
            case ROW_DEFENSE_LABEL_ID + 5:
            case ROW_DEFENSE_LABEL_ID + 6:
                Recruit(msg.codeY - ROW_DEFENSE_LABEL_ID);
                break;

            case ROW_DAMAGE_LABEL_ID:
            case ROW_DAMAGE_LABEL_ID + 1:
            case ROW_DAMAGE_LABEL_ID + 2:
            case ROW_DAMAGE_LABEL_ID + 3:
            case ROW_DAMAGE_LABEL_ID + 4:
            case ROW_DAMAGE_LABEL_ID + 5:
            case ROW_DAMAGE_LABEL_ID + 6:
                Recruit(msg.codeY - ROW_DAMAGE_LABEL_ID);
                break;

            case ROW_HEALTH_LABEL_ID:
            case ROW_HEALTH_LABEL_ID + 1:
            case ROW_HEALTH_LABEL_ID + 2:
            case ROW_HEALTH_LABEL_ID + 3:
            case ROW_HEALTH_LABEL_ID + 4:
            case ROW_HEALTH_LABEL_ID + 5:
            case ROW_HEALTH_LABEL_ID + 6:
                Recruit(msg.codeY - ROW_HEALTH_LABEL_ID);
                break;

            case ROW_SPEED_LABEL_ID:
            case ROW_SPEED_LABEL_ID + 1:
            case ROW_SPEED_LABEL_ID + 2:
            case ROW_SPEED_LABEL_ID + 3:
            case ROW_SPEED_LABEL_ID + 4:
            case ROW_SPEED_LABEL_ID + 5:
            case ROW_SPEED_LABEL_ID + 6:
                Recruit(msg.codeY - ROW_SPEED_LABEL_ID);
                break;

            case ROW_GROWTH_LABEL_ID:
            case ROW_GROWTH_LABEL_ID + 1:
            case ROW_GROWTH_LABEL_ID + 2:
            case ROW_GROWTH_LABEL_ID + 3:
            case ROW_GROWTH_LABEL_ID + 4:
            case ROW_GROWTH_LABEL_ID + 5:
            case ROW_GROWTH_LABEL_ID + 6:
                Recruit(msg.codeY - ROW_GROWTH_LABEL_ID);
                break;

            case ROW_FRAME_ID + ROW_SUMMONING_OFFSET:
            case ROW_ATTACK_LABEL_ID + ROW_SUMMONING_OFFSET:
            case ROW_DEFENSE_LABEL_ID + ROW_SUMMONING_OFFSET:
            case ROW_DAMAGE_LABEL_ID + ROW_SUMMONING_OFFSET:
            case ROW_HEALTH_LABEL_ID + ROW_SUMMONING_OFFSET:
            case ROW_SPEED_LABEL_ID + ROW_SUMMONING_OFFSET:
            case ROW_GROWTH_LABEL_ID + ROW_SUMMONING_OFFSET:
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
                                 ROW_AVAILABLE_ID + ROW_SUMMONING_OFFSET,
                                 reinterpret_cast<intptr_t>(gText));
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
                    NormalDialog(gText, NORMAL_DIALOG_POPUP);
                else
                    NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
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
                    NormalDialog(gText, NORMAL_DIALOG_POPUP);
                else
                    NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
                break;
            }
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY == gpTownManager->lastHover
            && msg.qualifier == gpTownManager->lastQualifier)
            return MESSAGE_DISPATCH_CONSUME;
        gpTownManager->lastHover = msg.codeY;
        gpTownManager->lastQualifier = msg.qualifier;
        SetRolloverText(msg);
        return MESSAGE_DISPATCH_CONSUME;
    }

    i32 i;
    u32 now = GameTime::Get();
    if (static_cast<i32>(now - glTimers[GLOBAL_ANIMATION_TIMER_SLOT]) >= 0) {
        i32 elapsed = now - glTimers[GLOBAL_ANIMATION_TIMER_SLOT];
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT] +=
            max(TOWN_DIALOG_ANIMATION_INTERVAL, elapsed);
        for (i = 0; i < kNumCreatureTypesPerTown; i++)
            SpriteWidget[i]->NextRandomFrame();
        if (use8)
            SpriteWidget[ROW_SUMMONING_OFFSET]->NextRandomFrame();
        DrawWindow(true);
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// Choose the upgraded dwelling where available. The Portal of
// Summoning adds an eighth slot with a population and no growth.
void townManager::SetupWell(TCastleWindow* wellWin)
{
    const i16 BUILDING_ICON_ID = FORT_BUILDING_ICON_ID;
    const i16 BUILDING_NAME_ID = FORT_BUILDING_NAME_ID;
    const i16 CREATURE_NAME_ID = FORT_CREATURE_NAME_ID;
    const i16 AVAILABLE_ID = TCastleWindow::ROW_AVAILABLE_ID;
    const i16 ATTACK_ID = FORT_ATTACK_ID;
    const i16 DEFENSE_ID = FORT_DEFENSE_ID;
    const i16 DAMAGE_ID = TCastleWindow::ROW_DAMAGE_ID;
    const i16 HEALTH_ID = FORT_HEALTH_ID;
    const i16 SPEED_ID = FORT_SPEED_ID;
    const i16 GROWTH_ID = FORT_GROWTH_ID;
    message msg;

    castleOpen = 1;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    wellWin->BroadcastMessage(msg);

    i32 i;
    for (i = 0; i < kNumCreatureTypesPerTown; i++) {
        if (currTown->HasBuilding(DWELLING_0_ID + kNumCreatureTypesPerTown + i, true))
            currentDwellingIDOff[i] = i + kNumCreatureTypesPerTown;
        else
            currentDwellingIDOff[i] = i;
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = i + BUILDING_ICON_ID;
        msg.extra = DWELLING_0_ID + currentDwellingIDOff[i];
        wellWin->BroadcastMessage(msg);
    }

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    for (i = 0; i < kNumCreatureTypesPerTown; i++) {
        sprintf(gText, "%s",
                GetBuildingName(currTown->GetTownType(),
                                DWELLING_0_ID + currentDwellingIDOff[i]));
        msg.codeY = i + BUILDING_NAME_ID;
        msg.extra = reinterpret_cast<intptr_t>(gText);
        wellWin->BroadcastMessage(msg);
        if (currTown->HasBuilding(DWELLING_0_ID + currentDwellingIDOff[i], true)) {
            sprintf(gText, "%s %d", (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE_LABEL],
                    currTown->population[currentDwellingIDOff[i]]);
            msg.codeY = i + AVAILABLE_ID;
            msg.extra = reinterpret_cast<intptr_t>(gText);
            wellWin->BroadcastMessage(msg);
        }
        msg.codeY = i + CREATURE_NAME_ID;
        strcpy(gText,
               GetArmyName(gDwellingType[currTown->townType]
                                         [currentDwellingIDOff[i]]));
        msg.extra = reinterpret_cast<intptr_t>(gText);
        wellWin->BroadcastMessage(msg);
    }

    if (wellWin->use8) {
        sprintf(gText, "%s %d", (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE_LABEL],
                gpTownManager->currTown->summoningPopulation);
        msg.codeY = AVAILABLE_ID + TCastleWindow::ROW_SUMMONING_OFFSET;
        msg.extra = reinterpret_cast<intptr_t>(gText);
        wellWin->BroadcastMessage(msg);

        msg.codeY = CREATURE_NAME_ID + TCastleWindow::ROW_SUMMONING_OFFSET;
        strcpy(gText,
               GetArmyName(gpTownManager->currTown->summoningType));
        msg.extra = reinterpret_cast<intptr_t>(gText);
        wellWin->BroadcastMessage(msg);
    }

    char cTemp[40];
    for (i = 0; i < kNumCreatureTypesPerTown; i++) {
        TCreatureTypeTraits sMonInfo =
            akCreatureTypeTraits[gDwellingType[currTown->townType][currentDwellingIDOff[i]]];
        sprintf(gText, "%d", sMonInfo.attackSkill);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  i + ATTACK_ID, reinterpret_cast<intptr_t>(gText));
        sprintf(gText, "%d", sMonInfo.defenseSkill);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  i + DEFENSE_ID, reinterpret_cast<intptr_t>(gText));
        sprintf(gText, "%d", sMonInfo.damageLowBound);
        if (sMonInfo.damageLowBound != sMonInfo.damageHighBound) {
            sprintf(cTemp, "-%d", sMonInfo.damageHighBound);
            strcat(gText, cTemp);
        }
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  i + DAMAGE_ID, reinterpret_cast<intptr_t>(gText));
        sprintf(gText, "%d", sMonInfo.hitPoints);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  i + HEALTH_ID, reinterpret_cast<intptr_t>(gText));
        sprintf(gText, "%d", sMonInfo.speed);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  i + SPEED_ID, reinterpret_cast<intptr_t>(gText));
        if (currTown->HasBuilding(DWELLING_0_ID + currentDwellingIDOff[i], true)) {
            i32 growth = currTown->get_growth_rate(currentDwellingIDOff[i]);
            sprintf(gText, "%d", growth);
            wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                      i + GROWTH_ID, reinterpret_cast<intptr_t>(gText));
        }
    }

    if (wellWin->use8) {
        TCreatureTypeTraits sMonInfo =
            akCreatureTypeTraits[gpTownManager->currTown->summoningType];
        sprintf(gText, "%d", sMonInfo.attackSkill);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  ATTACK_ID + TCastleWindow::ROW_SUMMONING_OFFSET,
                                  reinterpret_cast<intptr_t>(gText));
        sprintf(gText, "%d", sMonInfo.defenseSkill);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  DEFENSE_ID + TCastleWindow::ROW_SUMMONING_OFFSET,
                                  reinterpret_cast<intptr_t>(gText));
        sprintf(gText, "%d", sMonInfo.damageLowBound);
        if (sMonInfo.damageLowBound != sMonInfo.damageHighBound) {
            sprintf(cTemp, "-%d", sMonInfo.damageHighBound);
            strcat(gText, cTemp);
        }
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  DAMAGE_ID + TCastleWindow::ROW_SUMMONING_OFFSET,
                                  reinterpret_cast<intptr_t>(gText));
        sprintf(gText, "%d", sMonInfo.hitPoints);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  HEALTH_ID + TCastleWindow::ROW_SUMMONING_OFFSET,
                                  reinterpret_cast<intptr_t>(gText));
        sprintf(gText, "%d", sMonInfo.speed);
        wellWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  SPEED_ID + TCastleWindow::ROW_SUMMONING_OFFSET,
                                  reinterpret_cast<intptr_t>(gText));
    }
}

// Tied players share a column in each ranking. Each surviving player
// also gets a column for the best hero, skills, personality and best
// creature. The number of guilds determines how much the player sees.
void TThievesGuildWindow::SetupThievesGuild(i32 iThievesGuilds)
{
    const i16 FIRST_COLUMN_X = 284;
    const i16 COLUMN_WIDTH = 66;
    const i16 FIRST_ROW_Y = 40;
    const i16 ROW_HEIGHT = 32;
    const i16 RANK_FLAG_WIDTH = FLAG_WIDTH;
    const i16 RANK_FLAG_HEIGHT = FLAG_HEIGHT;
    const i16 RANK_STRIP_ID = 700;
    const i16 RANK_FLAG_ID = 800;
    const i16 PLAYER_CREST_ID = 900;
    const i16 HERO_ROW_Y = 360;
    const i16 SKILL_ROW_Y = 396;
    const i16 PERSONALITY_ROW_Y = 452;
    const i16 CREATURE_ROW_Y = 478;
    i32 category;
    i32 i;
    i32 playerIndex;
    i32 j;
    i32 index2;
    i32 value[kNumPlayers];
    i8 index[kNumPlayers];
    i32 numStats;
    hero* iBestHero;
    i32 iBestHeroValue;
    i32 strength;
    i32 iBestMonster;
    i32 iBestMonsterValue;
    hero* thisHero;
    town* thisTown;
    // Each tie takes one column. Above four players, stagger the extra
    // flags four pixels lower and six pixels to the right of a flag above.
    //
    //   players     x =  0  6 12 18 24 30 36 42
    //      3             .  1  .  2  .  3  .  .
    //
    //      8             1  .  2  .  3  .  4  .
    //                    .  5  .  6  .  7  .  8
    i32 flagPosX[kNumPlayers][kNumPlayers] = {
        { 18, 0, 0, 0, 0, 0, 0, 0 },
        { 12, 24, 0, 0, 0, 0, 0, 0 },
        { 6, 18, 30, 0, 0, 0, 0, 0 },
        { 0, 12, 24, 36, 0, 0, 0, 0 },
        { 0, 12, 24, 36, 18, 0, 0, 0 },
        { 0, 12, 24, 36, 18, 30, 0, 0 },
        { 0, 12, 24, 36, 6, 18, 30, 0 },
        { 0, 12, 24, 36, 6, 18, 30, 42 }
    };
    i32 flagPosY[kNumPlayers][kNumPlayers] = {
        { 1, 0, 0, 0, 0, 0, 0, 0 },
        { 1, 1, 0, 0, 0, 0, 0, 0 },
        { 1, 1, 1, 0, 0, 0, 0, 0 },
        { 1, 1, 1, 1, 0, 0, 0, 0 },
        { 1, 1, 1, 1, 5, 0, 0, 0 },
        { 1, 1, 1, 1, 5, 5, 0, 0 },
        { 1, 1, 1, 1, 5, 5, 5, 0 },
        { 1, 1, 1, 1, 5, 5, 5, 5 }
    };

    i32 gamePos = gpGame->GetLocalPlayerGamePos();
    if (iThievesGuilds == -1)
        iThievesGuilds = gpGame->GetNumThievesGuilds(gamePos);

    if (iThievesGuilds >= GUILDS_FOR_INCOME)
        numStats = 9;
    else if (iThievesGuilds == GUILDS_FOR_BEST_CREATURE)
        numStats = 8;
    else if (iThievesGuilds == GUILDS_FOR_PERSONALITY)
        numStats = 6;
    else if (iThievesGuilds == GUILDS_FOR_HERO_SKILLS)
        numStats = 4;
    else
        numStats = 2;

    i32 numDeadPlayers = 0;
    for (i = 0; i < kNumPlayers; i++)
        if (gpGame->playerDead[i])
            numDeadPlayers++;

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

        i32 startIndex = 0;
        i32 lastIndex = 0;
        for (playerIndex = 0; playerIndex < kNumPlayers; playerIndex++) {
            if (startIndex
                == gpGame->numPlayers - numDeadPlayers)
                break;
            i32 groupSize = 1;
            while (lastIndex + 1 < gpGame->numPlayers
                   && value[lastIndex + 1] == value[lastIndex]
                   && !gpGame->playerDead[index[lastIndex + 1]]) {
                groupSize++;
                lastIndex++;
            }
            i32 columnX = playerIndex * COLUMN_WIDTH + 259;
            for (i = startIndex; i <= lastIndex; i++) {
                Widgets.push_back(new iconWidget(
                    columnX + flagPosX[groupSize - 1][i - startIndex],
                    category * ROW_HEIGHT + flagPosY[groupSize - 1][i - startIndex]
                        + FIRST_ROW_Y,
                    RANK_FLAG_WIDTH, RANK_FLAG_HEIGHT, NO_WIDGET_ID,
                    "itgflags.def",
                    index[i]));
                AddWidget(Widgets.back(), APPEND_PRIORITY);
            }
            lastIndex++;
            startIndex = lastIndex;
        }
    }

    playerIndex = 0;
    for (i = 0; i < kNumPlayers; i++) {
        while (playerIndex < kNumPlayers && gpGame->playerDead[playerIndex])
            playerIndex++;
        if (playerIndex == kNumPlayers)
            break;

        m_owners[i] = playerIndex;
        strcpy(gText, g_playerCrestNames[playerIndex]);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_IMAGE,
                         i + PLAYER_CREST_ID, reinterpret_cast<intptr_t>(gText));

        if (iThievesGuilds < GUILDS_FOR_BEST_HERO)
            goto nextPlayer;
        iBestHero = NULL;
        iBestHeroValue = 0;
        for (j = 0; j < gpGame->player[playerIndex].numHeroes; j++) {
            thisHero = gpGame->GetHero(gpGame->player[playerIndex].heroes[j]);
            strength = AI_approximate_strength(thisHero);
            if (strength > iBestHeroValue) {
                iBestHeroValue = strength;
                iBestHero = thisHero;
            }
        }
        if (iBestHero) {
            g_guildBestHeroIndex[i] = iBestHero->id;
            hero* portraitHero = gpGame->GetHero(g_guildBestHeroIndex[i]);
            i32 portrait = portraitHero->portrait;
            Widgets.push_back(new bitmapBorder(
                FIRST_COLUMN_X + i * COLUMN_WIDTH - SMALL_HERO_PORTRAIT_WIDTH / 2,
                HERO_ROW_Y, SMALL_HERO_PORTRAIT_WIDTH, SMALL_HERO_PORTRAIT_HEIGHT,
                i + HERO_P0,
                akHeroTraits[portrait].m_small_portrait_name,
                widget::BITMAP_BORDER));
            AddWidget(Widgets.back(), APPEND_PRIORITY);
        }
        if (iThievesGuilds < GUILDS_FOR_HERO_SKILLS)
            goto nextPlayer;
        if (iBestHero) {
            thisHero = iBestHero;
            Widgets.push_back(new textWidget(
                FIRST_COLUMN_X + i * COLUMN_WIDTH - 53 / 2, SKILL_ROW_Y, 53, 44,
                (*GameText)[GENERAL_TEXT_PRIMARY_SKILL_ABBREVIATIONS],
                "tiny.fnt",
                font::PRIMARY, NO_WIDGET_ID, font::LEFT_JUSTIFIED));
            AddWidget(Widgets.back(), APPEND_PRIORITY);

            sprintf(gText, "%d",
                    thisHero->GetPrimarySkill(ePriSkillAttack));
            Widgets.push_back(new textWidget(
                FIRST_COLUMN_X + i * COLUMN_WIDTH - 53 / 2, SKILL_ROW_Y, 53, 20, gText,
                "tiny.fnt",
                font::PRIMARY, i + BEST_HERO_ATTACK_P0, font::RIGHT_JUSTIFIED));
            AddWidget(Widgets.back(), APPEND_PRIORITY);

            sprintf(gText, "%d",
                    thisHero->GetPrimarySkill(ePriSkillDefense));
            Widgets.push_back(new textWidget(
                FIRST_COLUMN_X + i * COLUMN_WIDTH - 53 / 2, SKILL_ROW_Y + 11, 53, 20, gText,
                "tiny.fnt",
                font::PRIMARY, i + BEST_HERO_DEFENSE_P0, font::RIGHT_JUSTIFIED));
            AddWidget(Widgets.back(), APPEND_PRIORITY);

            sprintf(gText, "%d",
                    thisHero->GetPrimarySkill(ePriSkillPower));
            Widgets.push_back(new textWidget(
                FIRST_COLUMN_X + i * COLUMN_WIDTH - 53 / 2, SKILL_ROW_Y + 22, 53, 20, gText,
                "tiny.fnt",
                font::PRIMARY, i + BEST_HERO_POWER_P0, font::RIGHT_JUSTIFIED));
            AddWidget(Widgets.back(), APPEND_PRIORITY);

            sprintf(gText, "%d",
                    thisHero->GetPrimarySkill(ePriSkillKnowledge));
            Widgets.push_back(new textWidget(
                FIRST_COLUMN_X + i * COLUMN_WIDTH - 53 / 2, SKILL_ROW_Y + 33, 53, 20, gText,
                "tiny.fnt",
                font::PRIMARY, i + BEST_HERO_KNOWLEDGE_P0, font::RIGHT_JUSTIFIED));
            AddWidget(Widgets.back(), APPEND_PRIORITY);
        }
        if (iThievesGuilds < GUILDS_FOR_PERSONALITY)
            goto nextPlayer;
        strcpy(gText,
               cPersonality[gpGame->player[playerIndex].personality]);
        Widgets.push_back(new textWidget(
            FIRST_COLUMN_X + i * COLUMN_WIDTH - COLUMN_WIDTH / 2,
            PERSONALITY_ROW_Y, 66, 20, gText,
            "smalfont.fnt",
            font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
        AddWidget(Widgets.back(), APPEND_PRIORITY);
        if (iThievesGuilds < GUILDS_FOR_BEST_CREATURE)
            goto nextPlayer;
        iBestMonster = eCreatureNone;
        iBestMonsterValue = 0;
        for (j = 0; j < gpGame->player[playerIndex].numTowns; j++) {
            thisTown = gpGame->GetTown(gpGame->player[playerIndex].towns[j]);
            for (index2 = 0; index2 < armyGroup::ARMY_GROUP_SLOT_COUNT; index2++) {
                if (thisTown->get_army().armies[index2] != eCreatureNone
                    && thisTown->get_army().numTroops[index2] > 0
                    && akCreatureTypeTraits[thisTown->get_army().armies[index2]]
                               .AI_value
                           > iBestMonsterValue) {
                    iBestMonster = thisTown->get_army().armies[index2];
                    iBestMonsterValue = akCreatureTypeTraits[
                        thisTown->get_army().armies[index2]].AI_value;
                    g_guildBestCreatureStacks[i] = thisTown->get_army();
                    g_guildBestStackIndices[i] = index2;
                }
            }
        }
        for (j = 0; j < gpGame->player[playerIndex].numHeroes; j++) {
            thisHero = gpGame->GetHero(gpGame->player[playerIndex].heroes[j]);
            for (index2 = 0; index2 < armyGroup::ARMY_GROUP_SLOT_COUNT; index2++) {
                if (thisHero->heroArmy.armies[index2] != eCreatureNone
                    && thisHero->heroArmy.numTroops[index2] > 0
                    && akCreatureTypeTraits[thisHero->heroArmy.armies[index2]]
                               .AI_value
                           > iBestMonsterValue) {
                    iBestMonster = thisHero->heroArmy.armies[index2];
                    iBestMonsterValue = akCreatureTypeTraits[
                        thisHero->heroArmy.armies[index2]].AI_value;
                    g_guildBestCreatureStacks[i] = thisHero->heroArmy;
                    g_guildBestStackIndices[i] = index2;
                }
            }
        }
        if (iBestMonster != eCreatureNone) {
            Widgets.push_back(new iconWidget(
                FIRST_COLUMN_X + i * COLUMN_WIDTH - STACK_ICON_WIDTH / 2, CREATURE_ROW_Y,
                STACK_ICON_WIDTH, STACK_ICON_HEIGHT,
                i + CREATURE_P0,
                "twcrport.def",
                iBestMonster + CREATURE_PORTRAIT_FIRST_FRAME,
                2, false, 0, widget::ICON_WIDGET_XC_YBM2));
            AddWidget(Widgets.back(), APPEND_PRIORITY);
        }
    nextPlayer:
        playerIndex++;
    }

    m_resourceDisplay = new TResourceDisplay(
        this, m_framedArt ? TResourceDisplay::BAR_HIDDEN
                          : TResourceDisplay::BAR_NARROW);
    m_resourceDisplay->Update(false, false);
}

i32 GetNumObelisks(i32 whichPlayer);

void GetCategoryStats(i32 whichCat, i32 value[], i8 index[])
{
    i32 i;
    i32 j;
    i32 k;
    hero* thisHero;
    i32 total;
    i32 strength;
    town* thisTown;

    for (i = 0; i < gpGame->numPlayers; i++) {
        total = 0;
        index[i] = static_cast<i8>(i);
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

// Sort scores in descending order and carry each player's index along.
void SortStats(i32 value[], i8 index[])
{
    i32 j;
    i32 i;
    for (i = 0; i < gpGame->numPlayers - 1; ++i) {
        for (j = i + 1; j < gpGame->numPlayers; ++j) {
            if (value[j] > value[i]) {
                i32 swapValue = value[i];
                value[i] = value[j];
                value[j] = swapValue;
                i32 swapIndex = index[i];
                index[i] = index[j];
                index[j] = swapIndex;
            }
        }
    }
}

// The HD edition opens the Thieves' Guild from anywhere once the
// player owns a town with a Tavern, or a Castle town with the
// Brotherhood of the Sword.
bool OpenKingdomThievesGuild()
{
    playerData* player = gpGame->GetLocalPlayer();
    bool available = false;
    for (i32 i = 0; i < player->numTowns && !available; ++i) {
        town* owned = gpGame->GetTown(player->towns[i]);
        available = owned->HasBuilding(TAVERN_ID, true)
            || (owned->townType == eTownCastle
                && owned->HasBuilding(const_brotherhood_of_the_sword, true));
    }
    if (!available)
        return false;
    TThievesGuildWindow* guild =
        new TThievesGuildWindow(TThievesGuildWindow::OWN_GUILDS);
    VideoPause();
    guild->DoModal(false);
    VideoResume();
    delete guild;
    return true;
}

// The garrison takes the visiting hero, gives up its own, or the two
// trade places: heroes of the town's owner, who is the local player.
void townManager::MoveOrSwapHeroes()
{
    const i32 local = gpGame->GetLocalPlayerGamePos();
    const THeroID garrisonHero = currTown->garrisonHero;
    const THeroID visitingHero = currTown->occupyingHero;
    if (garrisonHero == eHeroNone) {
        if (visitingHero != eHeroNone
            && gpGame->GetHero(visitingHero)->playerOwner == currTown->playerOwner
            && currTown->playerOwner == local)
            MoveHeroToGarrison();
    } else if (visitingHero == eHeroNone) {
        if (gpGame->GetHero(garrisonHero)->playerOwner == currTown->playerOwner
            && currTown->playerOwner == local)
            MoveHeroFromGarrison();
    } else if (gpGame->GetHero(garrisonHero)->playerOwner == giCurPlayer
               && gpGame->GetHero(visitingHero)->playerOwner == giCurPlayer
               && currTown->playerOwner == giCurPlayer) {
        currTown->SwapHeroes();
        RebuildStrips();
    }
}

// T the tavern, G the Thieves' Guild, B the kingdom's marketplace, Z or
// F10 swap the garrison and visiting armies, H the town hall, S (and
// Space unless UI.Town.SpaceAsEnter gives Space to the buttons) moves or
// swaps the heroes; the wheel scrolls the town list.
bool townManager::HandleHDKey(message& msg)
{
    if (!gHDOptions.active || !(kHDTownScreenExtensions & HD_TOWN_CONTROLS))
        return false;
    const bool ownTurn = gpGame->GetLocalPlayer() == gpCurPlayer;
    if (msg.id == MESSAGE_MOUSE_WHEEL) {
        townWindow->DoTownKnob(msg.codeX > 0);
        RedrawTownScreen();
        return true;
    }
    if (msg.id == MESSAGE_KEY_DOWN) {
        switch (msg.codeX) {
        case KEYCODE_T:
            if (!currTown->HasBuilding(TAVERN_ID, true))
                return false;
            DoTownTavern();
            return true;
        case KEYCODE_G:
            if (!OpenKingdomThievesGuild())
                return false;
            ClearArmySelection();
            RedrawTownScreen();
            return true;
        case KEYCODE_B:
            if (!ownTurn || !DoKingdomMarketplace(currTown))
                return false;
            townBank->Update(true, true);
            ClearArmySelection();
            RedrawTownScreen();
            return true;
        case KEYCODE_Z:
        case KEYCODE_F10:
            SwapStripArmies();
            command = TOWN_COMMAND_NONE;
            ClearArmySelection();
            button::PlayClickSound();
            return true;
        }
        return false;
    }
    if (msg.id != MESSAGE_KEY_UP)
        return false;
    if (msg.codeX == KEYCODE_H) {
        button::PlayClickSound();
        DoHall();
        return true;
    }
    if (msg.codeX == KEYCODE_S
        || (msg.codeX == KEYCODE_SPACE && !gHDOptions.townSpaceAsEnter)) {
        if (ownTurn)
            MoveOrSwapHeroes();
        ClearArmySelection();
        return true;
    }
    return false;
}
