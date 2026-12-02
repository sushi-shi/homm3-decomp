#include "va.h"

#include <stdio.h>
#include <string.h>
#include "platform.h"

#include "overview.h"

#include "advmgr.h"
#include "army.h"
#include "border.h"
#include "button.h"
#include "creaturegenerator4.h"
#include "creaturetype.h"
#include "exec.h"
#include "game.h"
#include "herospec.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "quicktownwindow.h"
#include "recruit.h"
#include "resourcedisplay.h"
#include "resourcemanager.h"
#include "slider.h"
#include "spellbookwindow.h"
#include "sskilltraits.h"
#include "terrain.h"
#include "text.h"
#include "textresource.h"
#include "textwdgt.h"
#include "window.h"
#include "winmgr.h"

// The names are Dreamcast-attested; every retail address and extent below is
// independently fixed by SetupNewOverviewType's indexed accesses.
// Dreamcast publishes fourteen of them as external globals of overview.obj
// (`?giOverviewTop@@3PAHA`, `?overWin@@3PAVTOverviewWindow@@A`, ...):
// giOverviewItems, overviewBank, iLastDynamicTop, textWidgetTitle,
// iOverviewItems, overWin, the five *Dynamic arrays, giOverviewType,
// giOverviewTop and iLastDynamicType. The rest stay file-static.
DATA(0x0069cbbc) int g_overviewItemCounts[2];
// Retail UpdateBackpack indexes one byte per local-player hero slot. The
// eight-byte extent is fixed by playerData::HERO_SLOT_COUNT and by the next
// overview datum in this packed run.
DATA(0x0069cbc4) static unsigned char g_overviewBackpackStart[playerData::HERO_SLOT_COUNT];
// Dreamcast names the overview screen's resource strip. Complete proves the
// intervening pointer cell by both recruit-dialog refresh paths below.
DATA(0x0069cbcc) TResourceDisplay* g_overviewBank;
DATA(0x0069cbd0) int g_lastDynamicTop;
DATA(0x0069cbd4) static slider* g_overviewSlider;
// One artifact-page byte per local-player hero slot. The original source name
// is not present in either symbol stream, so this spelling remains provisional.
DATA(0x0069cc10) static unsigned char g_overviewHeroArtifactPage[playerData::HERO_SLOT_COUNT];
// The hero-id half of the overview roster: UpdateBackpack indexes it with
// giOverviewTop[giOverviewType] + iSlot, and the retail GetHero expansion
// proves dword elements. The following four-dword gap is the town roster.
DATA(0x0069cbec) static int g_overviewHeroIds[8];
DATA(0x0069cc1c) textWidget* g_textWidgetTitle[3];
// The retail window is TOverviewWindow, whose derived layout is not needed by
// this base-interface consumer and is deliberately not fabricated here.
DATA(0x0069cc34) int g_overviewItemCount;
DATA(0x0069cc3c) heroWindow* g_overWin;
DATA(0x0069cc40) textWidget** g_textWidgetDynamic;
DATA(0x0069cc44) iconWidget** g_iconWidgetDynamic;
DATA(0x0069cc48) bitmapBorder** g_bitmapBorderDynamic;
DATA(0x0069cc4c) button** g_buttonDynamic;
DATA(0x0069cc50) textButton** g_textButtonDynamic;
DATA(0x0069cc54) int g_overviewType;
DATA(0x0069cc58) int g_overviewTop[2];
DATA(0x0069cbe8) int g_lastDynamicType;

// Complete keeps the first visible entry in the constructor-built
// flaggable-item vector here. Dreamcast has the same top/count/array
// rollover shape in globals; retail moves the records into TOverviewWindow.
DATA(0x0069cbe4) static int g_overviewFlaggableTop;

// Dreamcast public symbols give these exact names; Complete's town-selection
// arm proves the two retail cells and the OVERVIEW_EXIT_TOWN value.
DATA(0x006985c0) int g_overviewReturnAction;
DATA(0x0069873c) int g_overviewReturnActionExtra;

// The compiler emits this eight-dword source table immediately before the
// TOverviewWindow vtable. Both overview help bands use its first seven rows;
// the first band alone reaches the eighth.
// ProcessIconSelect reaches retail 0x640300 through the biased operands
// 0x63f35c / 0x63f33c; Mac TOC 1+0x29a8 targets code 0+0x2a6364.
DATA(0x00640300) static const int g_overviewHelpIds[8] = {
    19, 20, 21, 22, 23, 24, 18, 25
};

static long getLastBackpackIndex(long heroNumber);
static void updateBackpack(int slot);

// Source shape from the DC line table and retail:
// - Retail pushes LEFT_JUSTIFIED for the town name; the backpack's left
//   button is hsbtns3.def and the right hsbtns5.def.
// - DC's iCurBitmap (sp+0x44) is the BORDER counter: line 290 zeroes it
//   with the row, line 409 bumps it after the garrison portrait and the
//   visiting portrait indexes with it (retail [ebp-0x38]). The icon
//   counter (DC r12, unnamed) is curIcon; the hero portrait uses it.
// - DC lines 339-345 / 358-363: both lookup chains take a leading default
//   and test town -> city -> capitol halls, fort -> citadel -> castle.
// - offsetToMon = 0 precedes the creature-bonus label (DC 577 delay slot,
//   retail stores it between `push 0x50` and `new`).
// - iHero (DC 751) is g_overviewTop[0] + row at the hero-branch start;
//   retail reloads g_overviewTop with a constant index there.
// - The artifact loops place icons at item * 48 + base (DC 1026 / 1073);
//   VC6 strength-reduces that and moves the backpack bound onto it. The
//   backpack curIcon++ follows the clear-status test (DC 1035).
// - The cleanup loops index the arrays directly; a `slot` local swaps
//   commutative operand order in most later index computations.
// - The closing page switch rereads g_overviewTop[0] + row rather than
//   heroNumber: DC 1139 and Mac 0x135b50 both reload the top, as retail
//   does (the summoning arm loses its -1 CSE).
// - The hero tail's buttons and text buttons index row * 3 + a per-row
//   counter, like curIcon/curText. Mac zeroes two more row-start slots
//   (0x180, 0x17c) and loads them only for the first hsbtns3 button and
//   first OvButn3 text button; later indices are the propagated 1 and 2
//   (Mac 0x135738, 0x135a2c, 0x135afc), as for curIcon after its first
//   ++. DC likewise materializes the counter as 1 at the second widget
//   (r13 at line 1048, r12 at 1104) and bumps it at 1120. VC6 then keeps
//   row * 3 unscaled as retail does.
// - The town locals follow DC's CodeView order (lookup, offsetToMon,
//   occupyingHero, currTown, creature); byte-flat.
// The details that make the body exact:
// - The hero name widget id is rowWidgetId + 186 and the hero army row
//   advances a running offsetToMon index (offsetToMon * 36 + 28 / + 39),
//   like the dwelling loops' * 37. The backpack loop's item = 0 precedes
//   the getLastBackpackIndex call (Mac 0x135528 li, call at 0x135530);
//   the artifact slot and the secondary-skill id share the function-scope
//   lookup. Measured against the final source: the slot as an inline
//   expression is 98.73, a loop-local lookup in the skill loop 99.996, and
//   a for-init `item = 0` for the backpack loop 99.86 (`for (; ...;
//   item++)` after the same statement is also 100).
// - What was left at 99.01 was C2 state, not a statement. `homm3 vc6
//   compile-m overview` gives this function two assemblies over every
//   phase x decl-offset state: the current phase-1 one (99.0124) and the
//   phase-0 one (99.9929 at all 64 offsets; the dwelling loop keeps
//   currTown in esi and spills the CSE'd building mask, the summoning arm
//   keeps -1 in edi, and the 8-byte larger frame follows). Retail is phase
//   1: its range opens with the ten terrain.h mask initializers (the
//   last at 0x51bcf0) and Dreamcast overview.obj opens with them too
//   ($E440.. at terrain.h:70/71), so the phase-0 allocation has to come
//   from source. It does when the two button cleanup loops count with
//   curButton (it is zeroed per row below, so nothing reads it) and when
//   row is born at its declaration (regalloc.md 6c: the index born first
//   takes the SIB index slot, which is retail's [top + row] order in the
//   heroNumber lea and the page switch's byte index). Either alone stays
//   at 99.99 (the two SIB orders) / 99.02.
//   curTextButton for the first button loop also scores 100; the
//   semantically paired curButton / curTextButton scores 99.01.
// - Reaching the phase-0 class with a named zero local (`item = zero`) or a
//   fresh counter in only the first or last cleanup loop also scores
//   99.9929 (100 with row = 0), but those invent variables and are not
//   adopted. Flat: local typedefs shifting the later handles by 1..4 at
//   thirteen statement positions, any declaration order of the eight
//   scalars, and declaration initialisers over their subsets (193 of 256
//   measured: eight classes, best 99.02; only row, curIcon and lookup
//   matter).
// - Earlier probes: the equipped loop's curIcon++ after the clear message
//   removes a scratch-register reuse (98.28) but contradicts DC 1076/1078
//   and Mac 0x135870; lookup as an upgraded if/else was 96.77 -> 96.38;
//   `lookup += TOWN_DWELLING_COUNT` was +0.01 but Mac 0x134420 adds 7 to
//   item; creature in the dwelling loop and an unsigned m_extra constant
//   were byte-flat.
// E:\gamedcs\overview.cpp:220
// DC records `iOffsetToSS` at sp+0x54 in the hero-row scope. Its
// pixel offset is recovered below as item * 36 + 433 (DC 0x1061f2).
// Restoring this native local was VC6 score-flat.
// Mac 0x13546c..0x135470 advances both item and its
// strength-reduced pixel offset even when no skill was found. Neither
// supports the formerly proposed dense counter incremented only in the
// skill-found arm (91.5957 / 91.5844 versus the then-baseline 91.7373).
// `iHero` is heroNumber; `msg` is the artifact-page message local.
// The four getArmy calls use the mutable overload (Mac 0x1b6fdc).
// Windows folds it with the const overload at 0x5c1460; the differing
// relocation names do not justify changing DC's town* local to const.
// DC lines 577, 591, 1007, 1101, 1104 and 1120 call the general-text
// indexer; the six calls are restored. Mac candidate and retail each
// retain 214 calls; these six align at call
// ordinals 66, 70, 172, 195, 200 and 205, all targeting the retail indexer.
VA(0x0051bd50, 0x25DC)
DC_ADDRESS(0x104458, 0x25a4)
MAC_ADDRESS(0x133448, 0x290c)  // exhaustive body/caller identity
void game::setupDynamicStuff(int update, int forceUpdate)
{
    int curBitmap;
    int curText;
    int curIcon;
    int curButton;
    int curTextButton;
    int row = 0;
    int item;
    int lookup;
    int monsterX[armyGroup::ARMY_GROUP_SLOT_COUNT] = { 0, 36, 72, 108, 18, 54, 90 };
    int monsterY[armyGroup::ARMY_GROUP_SLOT_COUNT] = { 0, 0, 0, 0, 37, 37, 37 };
    unsigned short titleXOffs[2][3] = {
        { 28, 435, 459 }, { 28, 385, 385 }
    };
    unsigned short titleWidths[2][3] = {
        { 100, 100, 100 }, { 230, 213, 213 }
    };
    unsigned short titleYOffs[2][3] = {
        { 37, 37, 37 }, { 37, 124, 222 }
    };

    if (!forceUpdate && g_overviewType == g_lastDynamicType
            && g_overviewTop[g_lastDynamicType] == g_lastDynamicTop)
        return;

    for (row = 0; row < 4; row++) {
        for (item = 0; item < 70; item++) {
            if (g_textWidgetDynamic[row * 70 + item]) {
                g_overWin->removeWidget(g_textWidgetDynamic[row * 70 + item]);
                delete g_textWidgetDynamic[row * 70 + item];
                g_textWidgetDynamic[row * 70 + item] = NULL;
            }
            if (g_iconWidgetDynamic[row * 70 + item]) {
                g_overWin->removeWidget(g_iconWidgetDynamic[row * 70 + item]);
                delete g_iconWidgetDynamic[row * 70 + item];
                g_iconWidgetDynamic[row * 70 + item] = NULL;
            }
            if (g_bitmapBorderDynamic[row * 70 + item]) {
                g_overWin->removeWidget(g_bitmapBorderDynamic[row * 70 + item]);
                delete g_bitmapBorderDynamic[row * 70 + item];
                g_bitmapBorderDynamic[row * 70 + item] = NULL;
            }
        }

        // Original bug: the backpack arrows below are stored at
        // row * 3 + n, but this loop (and game::overview's teardown) walks
        // row * 2 + n, so row 3's arrows (slots 9 and 10) are never removed
        // from the window or deleted.
        for (curButton = 0; curButton < 2; curButton++) {
            if (g_buttonDynamic[row * 2 + curButton]) {
                g_overWin->removeWidget(g_buttonDynamic[row * 2 + curButton]);
                delete g_buttonDynamic[row * 2 + curButton];
                g_buttonDynamic[row * 2 + curButton] = NULL;
            }
        }

        for (curButton = 0; curButton < 3; curButton++) {
            if (g_textButtonDynamic[row * 3 + curButton]) {
                g_overWin->removeWidget(g_textButtonDynamic[row * 3 + curButton]);
                delete g_textButtonDynamic[row * 3 + curButton];
                g_textButtonDynamic[row * 3 + curButton] = NULL;
            }
        }
    }

    for (row = 0; row < 4; row++) {
        curIcon = 0;
        curBitmap = 0;
        curText = 0;
        curButton = 0;
        curTextButton = 0;
        int rowWidgetId = row * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID;

        if (g_overviewTop[g_overviewType] + row
                >= g_overviewItemCounts[g_overviewType])
            break;

        if (g_overviewType == 1) {
            int offsetToMon;
            hero* occupyingHero;
            // Retail reaches GetLocalPlayer through the global (0x51bf82
            // loads gpGame into ecx) while the GetTown expansion beside it
            // still uses `this` from [ebp-0x44]; the two are not the same
            // receiver in the source.
            town* currTown = getTown(g_game->getLocalPlayer()->m_townIds[
                g_overviewTop[g_overviewType] + row]);
            TCreatureType creature;

            g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                22, row * 116 + 24, 701, 113, rowWidgetId + 2,
                "OVSlot.def", 6, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!g_iconWidgetDynamic[row * 70 + curIcon])
                memError();
            g_overWin->addWidget(g_iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            strcpy(g_text, currTown->m_name.c_str());
            g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                96, row * 116 + 32, 132, 19, g_text, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 3,
                font::LEFT_JUSTIFIED, 0, 8);
            g_overWin->addWidget(g_textWidgetDynamic[row * 70 + curText], -1);
            curText++;

            g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                27, row * 116 + 30, 58, 64,
                rowWidgetId + OVERVIEW_TOWN_EXIT_ID,
                "itpt.def", currTown->getPortraitFrame(false),
                0, false, 0, iconWidget::ICON_STYLE_PLAIN);
            if (!g_iconWidgetDynamic[row * 70 + curIcon])
                memError();
            g_overWin->addWidget(g_iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            lookup = 0;
            if (currTown->hasBuilding(HALL_TOWN_ID, false))
                lookup = 1;
            else if (currTown->hasBuilding(HALL_CITY_ID, false))
                lookup = 2;
            else if (currTown->hasBuilding(HALL_CAPITOL_ID, false))
                lookup = 3;

            g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                91, row * 116 + 55, 38, 38, rowWidgetId + 51,
                "itmtl.def", lookup, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!g_iconWidgetDynamic[row * 70 + curIcon])
                memError();
            g_overWin->addWidget(g_iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            lookup = 3;
            if (currTown->hasBuilding(CASTLE_FORT_ID, false))
                lookup = 0;
            else if (currTown->hasBuilding(CASTLE_CITADEL_ID, false))
                lookup = 1;
            else if (currTown->hasBuilding(CASTLE_CASTLE_ID, false))
                lookup = 2;

            g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                133, row * 116 + 55, 38, 38, rowWidgetId + 52,
                "itmcl.def", lookup, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!g_iconWidgetDynamic[row * 70 + curIcon])
                memError();
            g_overWin->addWidget(g_iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            sprintf(g_text, "%d", currTown->getGoldIncome(true));
            g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                180, row * 116 + 77, 62, 20, g_text, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 68,
                font::CENTER_JUSTIFIED, 0, 8);
            g_overWin->addWidget(g_textWidgetDynamic[row * 70 + curText], -1);
            curText++;

            occupyingHero = NULL;
            if (currTown->m_garrisonHeroId != -1)
                occupyingHero = getHero(currTown->m_garrisonHeroId);
            if (occupyingHero) {
                g_bitmapBorderDynamic[row * 70 + curBitmap] = new bitmapBorder(
                    265, row * 116 + 30, 58, 64,
                    rowWidgetId + OVERVIEW_TOWN_GARRISON_HERO_ID,
                    akHeroTraits[occupyingHero->m_portrait].m_large_portrait_name,
                    0x800);
                if (!g_bitmapBorderDynamic[row * 70 + curBitmap])
                    memError();
                g_overWin->addWidget(g_bitmapBorderDynamic[row * 70 + curBitmap], -1);
                curBitmap++;
            }

            for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                if (currTown->getArmy()
                            .m_armies[item] != CREATURE_NONE
                        && currTown->getArmy()
                               .m_numTroops[item] > 0) {
                    g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        monsterX[item] + 336,
                        monsterY[item] + row * 116 + 27,
                        32, 32,
                        rowWidgetId + item + OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID,
                        "cprsmall.def",
                        currTown->getArmy()
                                .m_armies[item] + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!g_iconWidgetDynamic[row * 70 + curIcon])
                        memError();
                    g_overWin->addWidget(
                        g_iconWidgetDynamic[row * 70 + curIcon], -1);
                    curIcon++;

                    sprintf(g_text, "%d",
                            currTown->getArmy()
                                .m_numTroops[item]);
                    g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                        monsterX[item] + 347,
                        monsterY[item] + row * 116 + 48,
                        20, 11, g_text, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + item + OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID,
                        font::RIGHT_JUSTIFIED, 0, 8);
                    g_overWin->addWidget(
                        g_textWidgetDynamic[row * 70 + curText], -1);
                    curText++;
                }
            }

            occupyingHero = NULL;
            if (currTown->m_visitingHeroId != -1)
                occupyingHero = getHero(currTown->m_visitingHeroId);
            if (occupyingHero) {
                g_bitmapBorderDynamic[row * 70 + curBitmap] = new bitmapBorder(
                    497, row * 116 + 30, 58, 64,
                    rowWidgetId + OVERVIEW_TOWN_VISITING_HERO_LEFT_ID,
                    akHeroTraits[occupyingHero->m_portrait].m_large_portrait_name,
                    0x800);
                if (!g_bitmapBorderDynamic[row * 70 + curBitmap])
                    memError();
                g_overWin->addWidget(g_bitmapBorderDynamic[row * 70 + curBitmap], -1);
                curBitmap++;

                for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                    if (occupyingHero->m_army.m_armies[item] != CREATURE_NONE
                            && occupyingHero->m_army.m_numTroops[item] > 0) {
                        g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                            monsterX[item] + 568,
                            monsterY[item] + row * 116 + 27,
                            32, 32,
                            rowWidgetId + item + OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID,
                            "cprsmall.def",
                            occupyingHero->m_army.m_armies[item] + 2,
                            0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                        if (!g_iconWidgetDynamic[row * 70 + curIcon])
                            memError();
                        g_overWin->addWidget(
                            g_iconWidgetDynamic[row * 70 + curIcon], -1);
                        curIcon++;

                        sprintf(g_text, "%d",
                                occupyingHero->m_army.m_numTroops[item]);
                        g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                            monsterX[item] + 571,
                            monsterY[item] + row * 116 + 48,
                            28, 11, g_text, "tiny.fnt", font::PRIMARY,
                            rowWidgetId + item + OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID,
                            font::RIGHT_JUSTIFIED, 0, 8);
                        g_overWin->addWidget(
                            g_textWidgetDynamic[row * 70 + curText], -1);
                        curText++;
                    }
                }
            }

            offsetToMon = 0;
            g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                26, row * 116 + 102, 54, 32, (*g_generalText)[GENERAL_TEXT_CREATURE_BONUSES],
                "smalfont.fnt", font::HEADING,
                rowWidgetId + 97, font::LEFT_JUSTIFIED, 0, 8);
            g_overWin->addWidget(g_textWidgetDynamic[row * 70 + curText], -1);
            curText++;

            g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                373, row * 116 + 102, 56, 32, (*g_generalText)[GENERAL_TEXT_CREATURES_AVAILABLE],
                "smalfont.fnt", font::HEADING,
                rowWidgetId + 47, font::LEFT_JUSTIFIED, 0, 8);
            g_overWin->addWidget(g_textWidgetDynamic[row * 70 + curText], -1);
            curText++;

            for (item = 0; item < TOWN_DWELLING_COUNT; item++) {
                if (!currTown->hasBuilding(DWELLING_0_ID + item, true))
                    continue;

                lookup = item;
                if (currTown->hasBuilding(
                        DWELLING_0_UPG_ID + item, true))
                    lookup = item + TOWN_DWELLING_COUNT;

                creature = g_dwellingType[currTown->m_type][lookup];
                g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                    offsetToMon * 37 + 78, row * 116 + 102,
                    32, 32,
                    rowWidgetId + lookup + OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID,
                    "cprsmall.def", creature + 2, 0, false, 0,
                    iconWidget::ICON_STYLE_PLAIN);
                if (!g_iconWidgetDynamic[row * 70 + curIcon])
                    memError();
                g_overWin->addWidget(
                    g_iconWidgetDynamic[row * 70 + curIcon], -1);
                curIcon++;

                sprintf(g_text, "+%d",
                        currTown->getGrowthRate(lookup));
                g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                    offsetToMon * 37 + 81, row * 116 + 123,
                    28, 11, g_text, "tiny.fnt", font::PRIMARY,
                    rowWidgetId + lookup + OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID,
                    font::RIGHT_JUSTIFIED, 0, 8);
                g_overWin->addWidget(
                    g_textWidgetDynamic[row * 70 + curText], -1);
                curText++;

                g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                    offsetToMon * 37 + 431, row * 116 + 102,
                    32, 32,
                    rowWidgetId + lookup + OVERVIEW_TOWN_RECRUIT_FIRST_ID,
                    "cprsmall.def", creature + 2, 0, false, 0,
                    iconWidget::ICON_STYLE_PLAIN);
                if (!g_iconWidgetDynamic[row * 70 + curIcon])
                    memError();
                g_overWin->addWidget(
                    g_iconWidgetDynamic[row * 70 + curIcon], -1);
                curIcon++;

                sprintf(g_text, "%d", currTown->m_population[lookup]);
                g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                    offsetToMon * 37 + 434, row * 116 + 123,
                    28, 11, g_text, "tiny.fnt", font::PRIMARY,
                    rowWidgetId + lookup + OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID,
                    font::RIGHT_JUSTIFIED, 0, 8);
                g_overWin->addWidget(
                    g_textWidgetDynamic[row * 70 + curText], -1);
                curText++;
                offsetToMon++;
            }

            if (currTown->m_type == TOWN_DUNGEON
                    && currTown->hasBuilding(EXTRA_1_ID, true)) {
                if (currTown->m_summoningType == CREATURE_NONE)
                    currTown->setSummoningGenerator();
                if (currTown->m_summoningType != CREATURE_NONE) {
                    g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        offsetToMon * 37 + 78, row * 116 + 102,
                        32, 32,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_GROWTH_ICON_ID,
                        "cprsmall.def", currTown->m_summoningType + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!g_iconWidgetDynamic[row * 70 + curIcon])
                        memError();
                    g_overWin->addWidget(
                        g_iconWidgetDynamic[row * 70 + curIcon], -1);
                    curIcon++;

                    g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                        offsetToMon * 37 + 81, row * 116 + 123,
                        28, 11, "+0", "tiny.fnt", font::PRIMARY,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_GROWTH_TEXT_ID,
                        font::RIGHT_JUSTIFIED, 0, 8);
                    g_overWin->addWidget(
                        g_textWidgetDynamic[row * 70 + curText], -1);
                    curText++;

                    g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        offsetToMon * 37 + 431, row * 116 + 102,
                        32, 32,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_PORTAL_ICON_ID,
                        "cprsmall.def", currTown->m_summoningType + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!g_iconWidgetDynamic[row * 70 + curIcon])
                        memError();
                    g_overWin->addWidget(
                        g_iconWidgetDynamic[row * 70 + curIcon], -1);

                    sprintf(g_text, "%d", currTown->m_summoningPopulation);
                    g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                        offsetToMon * 37 + 434, row * 116 + 123,
                        28, 11, g_text, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_PORTAL_TEXT_ID,
                        font::RIGHT_JUSTIFIED, 0, 8);
                    g_overWin->addWidget(
                        g_textWidgetDynamic[row * 70 + curText], -1);
                }
            }
        } else {
            int offsetToMon;
            int offsetToSS;
            int heroNumber = g_overviewTop[0] + row;
            hero* currHero = getHero(g_overviewHeroIds[heroNumber]);

            g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                22, row * 116 + 24, 701, 113, rowWidgetId + 2,
                "OVSlot.def",
                4 + (g_overviewHeroArtifactPage[heroNumber]
                        == OVERVIEW_HERO_BACKPACK_PAGE),
                0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!g_iconWidgetDynamic[row * 70 + curIcon])
                memError();
            g_overWin->addWidget(g_iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            strcpy(g_text, currHero->m_name);
            g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                97, row * 116 + 31, 185, 20, g_text, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 186,
                font::LEFT_JUSTIFIED, 0, 8);
            g_overWin->addWidget(g_textWidgetDynamic[row * 70 + curText], -1);
            curText++;

            g_bitmapBorderDynamic[row * 70 + curIcon] = new bitmapBorder(
                27, row * 116 + 30, 58, 64,
                rowWidgetId + OVERVIEW_HERO_VIEW_ICON_ID,
                akHeroTraits[currHero->m_portrait].m_large_portrait_name,
                0x800);
            if (!g_bitmapBorderDynamic[row * 70 + curIcon])
                memError();
            g_overWin->addWidget(g_bitmapBorderDynamic[row * 70 + curIcon], -1);
            curIcon++;

            for (item = 0; item < 4; item++) {
                sprintf(g_text, "%d", currHero->getPrimarySkill(item));
                g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                    item * 36 + 102, row * 116 + 82,
                    30, 20, g_text, "smalfont.fnt", font::PRIMARY,
                    rowWidgetId + item + 154,
                    font::CENTER_JUSTIFIED, 0, 8);
                g_overWin->addWidget(
                    g_textWidgetDynamic[row * 70 + curText], -1);
                curText++;

                g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                    item * 36 + 100, row * 116 + 50,
                    32, 32,
                    rowWidgetId + item + OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID,
                    "pskil32.def", item, 0, false, 0,
                    iconWidget::ICON_STYLE_PLAIN);
                if (!g_iconWidgetDynamic[row * 70 + curIcon])
                    memError();
                g_overWin->addWidget(
                    g_iconWidgetDynamic[row * 70 + curIcon], -1);
                curIcon++;
            }

            const int luck = limit(-3, currHero->getLuck(NULL, false, true), 3);
            g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                246, row * 116 + 52, 30, 20,
                rowWidgetId + OVERVIEW_HERO_LUCK_ID,
                "ILCK30.def", luck + 3, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!g_iconWidgetDynamic[row * 70 + curIcon])
                memError();
            g_overWin->addWidget(g_iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            int morale = limit(-3, currHero->getMorale(NULL, false, true), 3);
            g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                246, row * 116 + 77, 30, 20,
                rowWidgetId + OVERVIEW_HERO_MORALE_ID,
                "IMRL30.def", morale + 3, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!g_iconWidgetDynamic[row * 70 + curIcon])
                memError();
            g_overWin->addWidget(g_iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            offsetToMon = 0;
            for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                if (currHero->m_army.m_armies[item] != CREATURE_NONE
                        && currHero->m_army.m_numTroops[item] > 0) {
                    g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        offsetToMon * 36 + 28, row * 116 + 101,
                        32, 32,
                        rowWidgetId + item + OVERVIEW_HERO_ARMY_FIRST_ID,
                        "cprsmall.def", currHero->m_army.m_armies[item] + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!g_iconWidgetDynamic[row * 70 + curIcon])
                        memError();
                    g_overWin->addWidget(
                        g_iconWidgetDynamic[row * 70 + curIcon], -1);
                    curIcon++;

                    sprintf(g_text, "%d", currHero->m_army.m_numTroops[item]);
                    g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                        offsetToMon * 36 + 39, row * 116 + 122,
                        20, 11, g_text, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + item + OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID,
                        font::RIGHT_JUSTIFIED, 0, 8);
                    g_overWin->addWidget(
                        g_textWidgetDynamic[row * 70 + curText], -1);
                    curText++;
                    offsetToMon++;
                }
            }

            g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                398, row * 116 + 30, 32, 32,
                rowWidgetId + OVERVIEW_HERO_SPECIALTY_ID,
                "un32.def", currHero->m_id, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!g_iconWidgetDynamic[row * 70 + curIcon])
                memError();
            g_overWin->addWidget(g_iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                352, row * 116 + 29, 32, 32,
                rowWidgetId + OVERVIEW_HERO_LEVEL_ID,
                "pskil32.def", 4, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!g_iconWidgetDynamic[row * 70 + curIcon])
                memError();
            g_overWin->addWidget(g_iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            if (currHero->m_experience < 10000)
                sprintf(g_text, "%d", currHero->m_experience);
            else
                sprintf(g_text, "%dk", currHero->m_experience / 1000);
            g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                346, row * 116 + 49, 48, 20, g_text, "tiny.fnt",
                font::PRIMARY, rowWidgetId + 190,
                font::CENTER_JUSTIFIED, 0, 8);
            g_overWin->addWidget(g_textWidgetDynamic[row * 70 + curText], -1);
            curText++;

            g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                302, row * 116 + 29, 32, 32,
                rowWidgetId + OVERVIEW_HERO_MANA_ID,
                "pskil32.def", 5, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!g_iconWidgetDynamic[row * 70 + curIcon])
                memError();
            g_overWin->addWidget(g_iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            sprintf(g_text, "%d/%d", currHero->m_mana,
                    currHero->getMaxMana());
            g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                294, row * 116 + 49, 48, 20, g_text, "tiny.fnt",
                font::PRIMARY, rowWidgetId + 192,
                font::CENTER_JUSTIFIED, 0, 8);
            g_overWin->addWidget(g_textWidgetDynamic[row * 70 + curText], -1);
            curText++;

            for (item = 0; item < 8; item++) {
                lookup = currHero->getNthSS(item);
                if (lookup != -1) {
                    offsetToSS = item * 36 + 433;
                    g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        offsetToSS, row * 116 + 29,
                        32, 32,
                        rowWidgetId + item + OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID,
                        "secsk32.def",
                        lookup * 3
                            + currHero->getSecondarySkill(TSecondarySkill(lookup)) + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!g_iconWidgetDynamic[row * 70 + curIcon])
                        memError();
                    g_overWin->addWidget(
                        g_iconWidgetDynamic[row * 70 + curIcon], -1);
                    curIcon++;
                }
            }

            g_textWidgetDynamic[row * 70 + curText] = new textWidget(
                294, row * 116 + 71, 93, 20, (*g_generalText)[GENERAL_TEXT_ARTIFACTS],
                "smalfont.fnt", font::PRIMARY, rowWidgetId + 139,
                font::CENTER_JUSTIFIED, 0, 8);
            g_overWin->addWidget(g_textWidgetDynamic[row * 70 + curText], -1);
            curText++;

            type_artifact artifact;
            if (g_overviewHeroArtifactPage[heroNumber]
                    == OVERVIEW_HERO_BACKPACK_PAGE) {
                item = 0;
                int lastBackpackIndex =
                    currHero->getLastBackpackIndex() + 1;
                // Mac 0x135634 tests the eight-slot limit before the
                // backpack extent. Keep the native order.
                while (item < 8 && item < lastBackpackIndex) {
                    artifact = currHero->getBackpack(
                        (g_overviewBackpackStart[heroNumber] + item)
                            % lastBackpackIndex);
                    g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        item * 48 + 316, row * 116 + 90,
                        44, 44,
                        rowWidgetId + item + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                        "artifact.def", artifact.m_artifactId,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!g_iconWidgetDynamic[row * 70 + curIcon])
                        memError();
                    g_overWin->addWidget(
                        g_iconWidgetDynamic[row * 70 + curIcon], -1);

                    if (artifact.m_artifactId == ARTIFACT_NONE)
                        g_overWin->widgetClearStatus(
                            rowWidgetId + item + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                            widget::WIDGET_DRAWN);
                    curIcon++;
                    item++;
                }

                g_buttonDynamic[row * 3 + curButton] = new button(
                    291, row * 116 + 90, 22, 46,
                    rowWidgetId + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID,
                    "hsbtns3.def", 0, 1, false, 0, 2);
                if (!g_buttonDynamic[row * 3 + curButton])
                    memError();
                g_overWin->addWidget(g_buttonDynamic[row * 3 + curButton], -1);
                curButton++;

                g_buttonDynamic[row * 3 + curButton] = new button(
                    697, row * 116 + 90, 22, 46,
                    rowWidgetId + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID,
                    "hsbtns5.def", 0, 1, false, 0, 2);
                if (!g_buttonDynamic[row * 3 + curButton])
                    memError();
                g_overWin->addWidget(g_buttonDynamic[row * 3 + curButton], -1);
                curButton++;
            } else {
                for (item = 0; item < kNumArtifactSlots / 2; item++) {
                    lookup = (item + (kNumArtifactSlots / 2)
                            * g_overviewHeroArtifactPage[heroNumber])
                            % kNumArtifactSlots;
                    artifact = currHero->getArtifact(TArtifactSlot(lookup));
                    g_iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        item * 48 + 292, row * 116 + 90,
                        44, 44,
                        rowWidgetId + item + OVERVIEW_HERO_ARTIFACT_FIRST_ID,
                        "artifact.def", artifact.m_artifactId,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!g_iconWidgetDynamic[row * 70 + curIcon])
                        memError();
                    g_overWin->addWidget(
                        g_iconWidgetDynamic[row * 70 + curIcon], -1);
                    curIcon++;

                    if (artifact.m_artifactId == ARTIFACT_NONE) {
                        message msg;
                        msg.m_id = MESSAGE_WIDGET;
                        msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
                        msg.m_codeY = rowWidgetId + item
                            + OVERVIEW_HERO_ARTIFACT_FIRST_ID;
                        msg.m_extra = widget::WIDGET_DRAWN;
                        g_overWin->broadcastMessage(msg);
                    }
                }
            }

            g_textButtonDynamic[row * 3 + curTextButton] = new textButton(
                386, row * 116 + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_ARTIFACT_PAGE_1_ID,
                "OvButn3.def", (*g_generalText)[GENERAL_TEXT_EQUIPPED],
                "smalfont.fnt", 0, 1, false, 0, 2, font::HEADING);
            if (!g_textButtonDynamic[row * 3 + curTextButton])
                memError();
            g_overWin->addWidget(g_textButtonDynamic[row * 3 + curTextButton], -1);
            curTextButton++;

            g_textButtonDynamic[row * 3 + curTextButton] = new textButton(
                498, row * 116 + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_ARTIFACT_PAGE_2_ID,
                "OvButn3.def", (*g_generalText)[GENERAL_TEXT_MISCELLANEOUS],
                "smalfont.fnt", 0, 1, false, 0, 2, font::HEADING);
            if (!g_textButtonDynamic[row * 3 + curTextButton])
                memError();
            g_overWin->addWidget(g_textButtonDynamic[row * 3 + curTextButton], -1);
            curTextButton++;

            g_textButtonDynamic[row * 3 + curTextButton] = new textButton(
                610, row * 116 + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_ARTIFACT_PAGE_3_ID,
                "OvButn3.def", (*g_generalText)[GENERAL_TEXT_BACKPACK],
                "smalfont.fnt", 0, 1, false, 0, 2, font::HEADING);
            if (!g_textButtonDynamic[row * 3 + curTextButton])
                memError();
            g_overWin->addWidget(g_textButtonDynamic[row * 3 + curTextButton], -1);
            curTextButton++;

            switch (g_overviewHeroArtifactPage[g_overviewTop[0] + row]) {
            case OVERVIEW_HERO_EQUIPPED_PAGE_1:
                g_overWin->broadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                    rowWidgetId + OVERVIEW_HERO_ARTIFACT_PAGE_1_ID,
                    widget::WIDGET_HIGHLIGHTED);
                break;
            case OVERVIEW_HERO_EQUIPPED_PAGE_2:
                g_overWin->broadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                    rowWidgetId + OVERVIEW_HERO_ARTIFACT_PAGE_2_ID,
                    widget::WIDGET_HIGHLIGHTED);
                break;
            case OVERVIEW_HERO_BACKPACK_PAGE:
                g_overWin->broadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                    rowWidgetId + OVERVIEW_HERO_ARTIFACT_PAGE_3_ID,
                    widget::WIDGET_HIGHLIGHTED);
                break;
            }
        }
    }

    if (update) {
        g_overWin->drawWindow(false, 110, 999);
        g_windowManager->updateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                      WINDOW_SCREEN_HEIGHT);
    }

}

// E:\gamedcs\overview.cpp:1170. The DC name/locals and HoMM2 lineage give
// the source vocabulary; Complete changes the player fields, slider update,
// two-message protocol, per-mode title counts, and geometry.
VA(0x0051e330, 0x33A)
DC_ADDRESS(0x1069fc, 0x31a)
MAC_ADDRESS(0x135d54, 0x3d4)
// Original DC public SetupNewOverviewType@@QAAXH_N@Z proves bool update.
void game::setupNewOverviewType(int whichType, bool update)
{
    g_overviewType = whichType;
    g_overviewItemCount = g_overviewType == 0
        ? g_game->getLocalPlayer()->m_numHeroes
        : g_game->getLocalPlayer()->m_numTowns;

    if (g_overviewTop[g_overviewType] > g_overviewItemCount - 4)
        g_overviewTop[g_overviewType] = g_overviewItemCount - 4;
    if (g_overviewTop[g_overviewType] < 0)
        g_overviewTop[g_overviewType] = 0;

    if (g_overviewItemCounts[g_overviewType] > 4) {
        g_overviewSlider->setResolution(g_overviewItemCounts[g_overviewType] - 3);
        g_overviewSlider->setState(g_overviewTop[g_overviewType]);
    } else {
        g_overviewSlider->setResolution(1);
    }

    // Dreamcast constructs this message after the slider branch; Complete
    // overwrites all eight fields before the first use.
    message msg;
    msg.m_codeY = 195 + (g_overviewType != 1);
    msg.m_qualifier = 0;
    msg.m_mouseX = 0;
    msg.m_mouseY = 0;
    msg.m_window = NULL;
    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
    msg.m_extra = widget::WIDGET_DIMMED;
    g_overWin->broadcastMessage(msg);

    msg.m_codeY = 195 + (g_overviewType != 0);
    msg.m_codeX = widget::WIDGET_SET_STATUS;
    g_overWin->broadcastMessage(msg);

    // DC names two-dimensional X/width tables.
    unsigned short titleXOffs[2][3] = {
        {28, 435, 459}, {28, 266, 499}
    };
    unsigned short titleWidths[2][3] = {
        {250, 287, 241}, {230, 213, 213}
    };

    for (int title = 0; title < 3; title++) {
        if (g_textWidgetTitle[title]) {
            g_overWin->removeWidget(g_textWidgetTitle[title]);
            delete g_textWidgetTitle[title];
            g_textWidgetTitle[title] = NULL;
        }
    }

    if (g_overviewType == 0) {
        for (int title = 0; title < 2; title++) {
            strcpy(g_text, g_overviewText[title]);
            g_textWidgetTitle[title] = new textWidget(
                titleXOffs[g_overviewType][title], 3,
                titleWidths[g_overviewType][title], 20, g_text,
                "medfont.fnt",
                font::PRIMARY, title + 110,
                font::CENTER_JUSTIFIED, 0, 8);
            g_overWin->addWidget(g_textWidgetTitle[title], -1);
        }
    } else {
        for (int title = 0; title < 3; title++) {
            strcpy(g_text, g_overviewText[title + 3]);
            g_textWidgetTitle[title] = new textWidget(
                titleXOffs[g_overviewType][title], 3,
                titleWidths[g_overviewType][title], 20, g_text,
                DATA_COMPGEN(0x0065f2ec, overviewMedfontFnt, "medfont.fnt"),
                font::PRIMARY, title + 110,
                font::CENTER_JUSTIFIED, 0, 8);
            g_overWin->addWidget(g_textWidgetTitle[title], -1);
        }
    }

    setupDynamicStuff(0, 0);
    if (update)
        g_overWin->drawWindow(update, 100, 999);
}

// Original: UpdateFlaggableIcon; overview.cpp:1254
// Complete uses the incoming window receiver and its owned flaggable-item
// array; the Dreamcast free function operates on the global overview window.
VA(0x0051e670, 0x14D)
DC_ADDRESS(0x106d18, 0x7e)
MAC_ADDRESS(0x136128, 0x188)
void TOverviewWindow::updateFlaggableIcon(int i)
{
    message msg;
    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeY = i + OVERVIEW_FLAGGABLE_FIRST_ID;

    if (g_overviewFlaggableTop + i >= m_flaggableItems.size()) {
        msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
        msg.m_extra = widget::WIDGET_DRAWN;
        broadcastMessage(msg);
        m_flaggableCountWidgets[i]->hide();
    } else {
        msg.m_codeX = widget::WIDGET_SET_STATUS;
        msg.m_extra = widget::WIDGET_DRAWN;
        broadcastMessage(msg);

        msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.m_extra = m_flaggableItems[g_overviewFlaggableTop + i].m_itemType;
        broadcastMessage(msg);

        m_flaggableCountWidgets[i]->setText(
            formatString(
                DATA_COMPGEN(0x006755b4, overviewFlaggableCountFormat, "%i"),
                m_flaggableItems[g_overviewFlaggableTop + i].m_count).c_str());
        m_flaggableCountWidgets[i]->show();
    }
}

// Complete refreshes seven items through this window; Dreamcast refreshes two
// through the global overview-window pointer.
// Original: UpdateFlaggableIcons; overview.cpp:1279
// Complete uses the incoming window receiver and its owned flaggable-item
// array; the Dreamcast free function operates on the global overview window.
// E:\gamedcs\overview.cpp:1279
VA(0x0051e7c0, 0x2A)
DC_ADDRESS(0x106d98, 0x32)
MAC_ADDRESS(0x1362b0, 0x74)  // called by WindowHandler and DoFlaggableButtons
void TOverviewWindow::updateFlaggableIcons()
{
    for (int i = 0; i < 7; ++i)
        updateFlaggableIcon(i);
    drawWindow(false, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
}

// Original: DoFlaggableButtons; overview.cpp:1287
// Complete uses the incoming window receiver and its owned flaggable-item
// array; the Dreamcast free function operates on the global overview window.
VA(0x0051e7f0, 0xE0)
DC_ADDRESS(0x106dcc, 0xc2)
MAC_ADDRESS(0x136324, 0xc0)
void TOverviewWindow::doFlaggableButtons(int which)
{
    switch (which) {
    case OVERVIEW_FLAGGABLE_HOME:
        g_overviewFlaggableTop = 0;
        break;
    case OVERVIEW_FLAGGABLE_PREVIOUS:
        if (g_overviewFlaggableTop > 0)
            --g_overviewFlaggableTop;
        break;
    case OVERVIEW_FLAGGABLE_NEXT:
        if (g_overviewFlaggableTop < m_flaggableItems.size() - 7)
            ++g_overviewFlaggableTop;
        break;
    case OVERVIEW_FLAGGABLE_END:
        if (g_overviewFlaggableTop < m_flaggableItems.size() - 7)
            g_overviewFlaggableTop = m_flaggableItems.size() - 7;
        break;
    }

    updateFlaggableIcons();
    g_windowManager->updateScreen(731, 45, 66, 398);
}

// The five allocations are ten times the size the clear and teardown loops
// walk, so the source allocates for forty rows and only ever uses four.
// The four-row 70/2/3 geometry is the same one SetupDynamicStuff walks
// above.

// codeY 20..26 are the seven mine-count texts (one per resource, filled
// from the mine pool scan) and codeY 27 is the daily-income text; neither
// symbol stream names them.
VA(0x0051e8d0, 0x57B)
DC_ADDRESS(0x106e90, 0x7d6)
MAC_ADDRESS(0x1363e4, 0x8cc)
void game::overview()
{
    g_overviewReturnAction = -1;
    g_overviewReturnActionExtra = -1;

    message msg;
    msg.m_id = MESSAGE_WIDGET;

    g_advManager->trimLoopingSounds(4);
    g_advManager->demobilizeCurrHero(0, 1);
    g_windowManager->fadeScreen(1, 4, 1);

    int titleSlot;
    MEMSET(g_textWidgetTitle, 0, sizeof(g_textWidgetTitle), titleSlot);

    g_textWidgetDynamic = new textWidget*[40 * 70];
    g_iconWidgetDynamic = new iconWidget*[40 * 70];
    g_bitmapBorderDynamic = new bitmapBorder*[40 * 70];
    g_buttonDynamic = new button*[40 * 2];
    g_textButtonDynamic = new textButton*[40 * 3];

    int row;
    int item;
    for (row = 0; row < 4; row++) {
        for (item = 0; item < 70; item++) {
            int slot = row * 70 + item;
            g_textWidgetDynamic[slot] = 0;
            g_iconWidgetDynamic[slot] = 0;
            g_bitmapBorderDynamic[slot] = 0;
        }
        for (item = 0; item < 2; item++)
            g_buttonDynamic[row * 2 + item] = 0;
        for (item = 0; item < 3; item++)
            g_textButtonDynamic[row * 3 + item] = 0;
    }

    g_lastDynamicType = -1;
    g_lastDynamicTop = -1;

    g_overviewItemCounts[0] = 0;
    for (int heroSlot = 0;
         heroSlot < g_game->getLocalPlayer()->m_numHeroes; heroSlot++) {
        g_overviewHeroIds[g_overviewItemCounts[0]] =
            g_game->getLocalPlayer()->m_heroes[heroSlot];
        g_overviewItemCounts[0]++;
    }
    g_overviewItemCounts[1] = g_game->getLocalPlayer()->m_numTowns;

    if (g_overviewItemCounts[0] > 0) {
        memset(g_overviewBackpackStart, 0, g_overviewItemCounts[0]);
        memset(g_overviewHeroArtifactPage, 0, g_overviewItemCounts[0]);
    }

    g_mouseManager->setPointer(0, mouseManager::DEFAULT_SET);

    g_overWin = new TOverviewWindow();
    if (!g_overWin)
        memError();

    msg.m_codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.m_codeY = 0;
    msg.m_extra = g_game->getLocalPlayerGamePos();
    g_overWin->broadcastMessage(msg);

    msg.m_codeY = 197;
    g_overWin->broadcastMessage(msg);

    setWinText(g_overWin, 9);

    g_overviewBank = new TResourceDisplay(g_overWin, 1);
    g_overviewBank->update(1, 0);

    signed char res[NUM_RESOURCES];
    memset(res, 0, sizeof(res));

    for (unsigned mineIndex = 0; mineIndex < m_mines.size(); mineIndex++) {
        if (m_mines[mineIndex].m_playerOwner == g_game->getLocalPlayerGamePos()
                && !m_mines[mineIndex].m_isAbandoned
                && m_mines[mineIndex].m_type >= 0
                && m_mines[mineIndex].m_type <= 6)
            res[m_mines[mineIndex].m_type]++;
    }

    for (int resource = 0; resource < NUM_RESOURCES; resource++) {
        msg.m_codeX = widget::WIDGET_SET_TEXT;
        msg.m_extraText = g_text;
        sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                res[resource]);
        msg.m_codeY = resource + 20;
        g_overWin->broadcastMessage(msg);
    }

    g_overviewFlaggableTop = 0;
    static_cast<TOverviewWindow*>(g_overWin)->updateFlaggableIcons();

    msg.m_codeX = widget::WIDGET_SET_TEXT;
    msg.m_codeY = 27;
    msg.m_extraText = g_text;
    sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
            computeDailyGold(g_game->getLocalPlayerGamePos(), 1));
    g_overWin->broadcastMessage(msg);

    setupNewOverviewType(g_overviewType, 0);
    g_overWin->doModal(1);
    g_windowManager->fadeScreen(1, 4, 1);

    for (row = 0; row < 4; row++) {
        for (item = 0; item < 70; item++) {
            int slot = row * 70 + item;
            delete g_textWidgetDynamic[slot];
            delete g_iconWidgetDynamic[slot];
            delete g_bitmapBorderDynamic[slot];
        }
        for (item = 0; item < 2; item++)
            delete g_buttonDynamic[row * 2 + item];
        for (item = 0; item < 3; item++)
            delete g_textButtonDynamic[row * 3 + item];
    }

    for (int title = 0; title < 3; title++) {
        if (g_textWidgetTitle[title]) {
            delete g_textWidgetTitle[title];
            g_textWidgetTitle[title] = 0;
        }
    }

    delete g_overWin;
    g_overWin = 0;
    if (g_overviewBank) {
        delete g_overviewBank;
        g_overviewBank = 0;
    }

    delete[] g_textWidgetDynamic;
    g_textWidgetDynamic = 0;
    delete[] g_iconWidgetDynamic;
    g_iconWidgetDynamic = 0;
    delete[] g_bitmapBorderDynamic;
    g_bitmapBorderDynamic = 0;
    delete[] g_buttonDynamic;
    g_buttonDynamic = 0;
    delete[] g_textButtonDynamic;
    g_textButtonDynamic = 0;
}

// Original: UpdateArtifacts; overview.cpp:1562
// The older two-page equipped-artifact refresh remains an ordinary helper.
// Complete's page buttons rebuild the overview (SetupNewOverviewType) because
// its third page contains the backpack; those callers do not use this path.
DC_ADDRESS(0x1077e8, 0x100)
static void updateArtifacts(int slot)
{
    int slotOff = slot * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID;
    int heroNumber = g_overviewTop[g_overviewType] + slot;
    hero* currHero = g_game->getHero(g_overviewHeroIds[heroNumber]);
    message msg;
    type_artifact artifact;
    msg.m_id = MESSAGE_WIDGET;
    for (int i = 0; i < kNumArtifactSlots / 2; ++i) {
        msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.m_codeY = slotOff + OVERVIEW_HERO_ARTIFACT_FIRST_ID + i;
        artifact = currHero->getArtifact(TArtifactSlot(
            (g_overviewHeroArtifactPage[heroNumber] * (kNumArtifactSlots / 2)
                + i) % kNumArtifactSlots));
        msg.m_extra = artifact.m_artifactId;
        g_overWin->broadcastMessage(msg);
        msg.m_codeX = artifact.m_artifactId == ARTIFACT_NONE
            ? widget::WIDGET_CLEAR_STATUS : widget::WIDGET_SET_STATUS;
        msg.m_extra = widget::WIDGET_DRAWN;
        g_overWin->broadcastMessage(msg);
    }
    g_overWin->drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    g_overWin->drawWindow(false, slotOff + OVERVIEW_HERO_ARTIFACT_FIRST_ID,
                          slotOff + OVERVIEW_HERO_ARTIFACT_FIRST_ID + 8);
    g_windowManager->updateScreen(293, slot * 116 + 91, 428, 46);
}

// Mac and older DC place these retained helpers before backpack scrolling.
VA(0x00522470, 0x15E)
DC_ADDRESS(0x107668, 0x180)
MAC_ADDRESS(0x136cb0, 0x1cc)
static void updateBackpack(int slot)
{
    int i = 0;
    int slotOff = slot * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID;
    int heroNumber = g_overviewTop[g_overviewType] + slot;
    hero* currHero = g_game->getHero(g_overviewHeroIds[heroNumber]);
    int lastBackpackIndex = currHero->getLastBackpackIndex() + 1;
    type_artifact artifact;
    // DC 0x1076c4 calls the default message constructor.
    message msg;

    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;

    for (; i < 8 && i < lastBackpackIndex; ++i) {
        msg.m_codeY = i + slotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID;
        artifact = currHero->getBackpack(
            (g_overviewBackpackStart[heroNumber] + i) % lastBackpackIndex);
        msg.m_extra = artifact.m_artifactId;
        g_overWin->broadcastMessage(msg);

        if (artifact.m_artifactId == ARTIFACT_NONE)
            g_overWin->widgetClearStatus(
                i + slotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                widget::WIDGET_DRAWN);
        else
            g_overWin->widgetSetStatus(
                i + slotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                widget::WIDGET_DRAWN);
    }

    g_overWin->drawWindow(true, WINDOW_ALL_WIDGETS_LOW,
                          WINDOW_ALL_WIDGETS_HIGH);
    g_overWin->drawWindow(false, slotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                          slotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID + 7);
    g_windowManager->updateScreen(293, slot * 116 + 91, 428, 46);
}

// Complete retains this body even though its same-TU callers inline it;
// Dreamcast labels the older body static.
VA(0x005225d0, 0x55)
DC_ADDRESS(0x1078e8, 0x8c)
MAC_ADDRESS(0x136e7c, 0x90)
static long getLastBackpackIndex(long heroNumber)
{
    if (heroNumber >= g_game->getLocalPlayer()->m_numHeroes)
        return 0;
    hero* currHero = g_game->getHero(
        g_game->getLocalPlayer()->m_heroes[heroNumber]);
    return currHero->getLastBackpackIndex();
}

// Dreamcast proves these as two ordinary static source helpers, each with the
// selected hero index, one backpack-bound query and one conditional refresh.
// TOverviewWindow::windowHandler's residual is in these expansions: where
// the backpack-bound query is expanded, retail zero-extends the start byte
// into eax for the three decrement rows and ours into edx; where retail
// keeps the query as a call (row 3) both use edx. The page arms' scratch
// registers differ from row 2 on. Byte-flat in decrementBackpackStart: the
// four orders of the three addends, an int bound, an int hero index, and an
// explicit unsigned char cast on the stored remainder.
// Complete emits no standalone copies: VC6 expands every call below, while
// independently choosing whether to expand get_last_backpack_index within
// each expansion.
DC_ADDRESS(0x107974, 0x42)
MAC_ADDRESS(0x136f0c, 0x84)
static void incrementBackpackStart(long slot)
{
    long heroNumber = g_overviewTop[g_overviewType] + slot;
    long lastBackpackIndex = getLastBackpackIndex(heroNumber) + 1;
    if (lastBackpackIndex > 8) {
        g_overviewBackpackStart[heroNumber] =
            (g_overviewBackpackStart[heroNumber] + 1) % lastBackpackIndex;
        updateBackpack(slot);
    }
}

DC_ADDRESS(0x1079b8, 0x42)
MAC_ADDRESS(0x136f90, 0x84)
static void decrementBackpackStart(long slot)
{
    long heroNumber = g_overviewTop[g_overviewType] + slot;
    long lastBackpackIndex = getLastBackpackIndex(heroNumber);
    if (lastBackpackIndex > 8) {
        g_overviewBackpackStart[heroNumber] =
            (g_overviewBackpackStart[heroNumber] + lastBackpackIndex - 1)
            % lastBackpackIndex;
        updateBackpack(slot);
    }
}

// E:\gamedcs\overview.cpp:1647. Dreamcast proves this helper boundary, its
// const-reference artifact parameter and the block-scoped spellbook window.
// Complete emits no standalone body: VC6 expands both calls below, preserving
// the helper while producing the two retail constructor/dialog/destructor
// sequences. Open-coding either site is the negative source-shape control.
DC_ADDRESS(0x1079fc, 0x94)
MAC_ADDRESS(0x137014, 0xe8)
static void showArtifact(hero* currHero,
                                 const type_artifact& artifact,
                                 unsigned char rightMouse)
{
    if (artifact.m_artifactId == ARTIFACT_SPELLBOOK) {
        TSpellbookWindow spellBookWindow(
            *currHero, NULL, TSpellbookWindow::eContextNeither,
            currHero->getSpecialTerrain());
        spellBookWindow.doModal(false);
    } else if (artifact.m_artifactId != ARTIFACT_NONE) {
        normalDialog(
            artifact.getDescription().c_str(),
            rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                        : hero::PRIMARY_STAT_DIALOG_TYPE,
            -1, 28, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

// E:\gamedcs\overview.cpp:1663. Dreamcast proves the signature, sole named
// local, helper boundaries, case order and nested scopes. Complete proves the
// widened four-row id bands, the two hero-army presentations, backpack and
// equipped-artifact rules, the added experience/mana/specialty cases, the
// split visiting/garrison town cases, and the summoning-portal recruit pair.
VA(0x0051ee50, 0xBD0)
DC_ADDRESS(0x107a90, 0xa10)
MAC_ADDRESS(0x1370fc, 0xd90)  // exhaustive body/caller identity
// Original DC public ProcessIconSelect@@QAAHH_N@Z proves bool rightMouse.
int game::processIconSelect(int codeY, bool rightMouse)
{
    int iSlot;
    int selectedIndex;

    if (codeY >= OVERVIEW_ROW_FIRST_ID && codeY <= 999) {
        iSlot = (codeY - OVERVIEW_ROW_FIRST_ID) / OVERVIEW_ROW_STRIDE;
        // Quirk: `>` admits the row one past the last item (doRollover has
        // the same guard); harmless, as setupDynamicStuff builds no widget
        // in that row.
        if (g_overviewTop[g_overviewType] + iSlot > g_overviewItemCounts[g_overviewType])
            return 0;
        codeY = (codeY - OVERVIEW_ROW_FIRST_ID) % OVERVIEW_ROW_STRIDE;
        selectedIndex = g_overviewTop[g_overviewType] + iSlot;

        if (g_overviewType == 0) {
            // Complete preserves the combined hero index separately from
            // Dreamcast's quotient iSlot.  Negative control: mutating iSlot
            // in this arm reaches 96.76% but emits four retail-absent
            // NormalDialog calls and a 119th CFG block.
            hero* currHero = getHero(g_overviewHeroIds[selectedIndex]);

            switch (codeY) {
            case OVERVIEW_HERO_ARTIFACT_PAGE_1_ID:
                if (rightMouse)
                    normalDialog(g_overviewText[8],
                                 NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                                 -1, 0, -1, 0, -1, 0);
                break;
            case OVERVIEW_HERO_ARTIFACT_PAGE_2_ID:
                if (rightMouse)
                    normalDialog(g_overviewText[9],
                                 NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                                 -1, 0, -1, 0, -1, 0);
                break;
            case OVERVIEW_HERO_ARTIFACT_PAGE_3_ID:
                if (rightMouse)
                    normalDialog(g_overviewText[10],
                                 NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                                 -1, 0, -1, 0, -1, 0);
                break;

            case OVERVIEW_HERO_VIEW_ICON_ID:
            case OVERVIEW_HERO_VIEW_NAME_ID:
                heroView(g_overviewHeroIds[selectedIndex], 1, 1, 0);
                setupDynamicStuff(0, 1);
                g_overWin->drawWindow(true, WINDOW_ALL_WIDGETS_LOW,
                                      WINDOW_ALL_WIDGETS_HIGH);
                g_windowManager->updateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                              WINDOW_SCREEN_HEIGHT);
                break;

            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID:
            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID + 1:
            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID + 2:
            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID + 3:
            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID + 4:
            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID + 5:
            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID + 6:
                codeY -= 7;
            case OVERVIEW_HERO_ARMY_FIRST_ID:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 1:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 2:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 3:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 4:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 5:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 6: {
                int armySlot = codeY - OVERVIEW_HERO_ARMY_FIRST_ID;
                g_game->viewArmy(currHero->m_army, armySlot, currHero, NULL,
                                 119, 20,
                                 currHero->m_army.getNumArmies() > 1,
                                 rightMouse);
                if (!rightMouse)
                    setupDynamicStuff(1, 1);
                break;
            }

            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 1:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 2:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 3:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 4:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 5:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 6:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 7: {
                int skill = currHero->getNthSS(
                    codeY - OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID);
                int frame = skill * 3
                    + currHero->getSecondarySkill(TSecondarySkill(skill)) + 2;
                normalDialog(
                    akSSkillTraits[skill].m_levelNames[
                        currHero->getSecondarySkill(TSecondarySkill(skill)) - 1],
                    rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                : hero::PRIMARY_STAT_DIALOG_TYPE,
                    -1, -1, RES_SECONDARY_SKILL, frame,
                    -1, 0, -1, 0, -1, 0);
                break;
            }

            case OVERVIEW_HERO_ARTIFACT_FIRST_ID:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 1:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 2:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 3:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 4:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 5:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 6:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 7:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 8: {
                int pagedSlot = codeY - OVERVIEW_HERO_ARTIFACT_FIRST_ID
                    + kNumArtifactSlots / 2
                        * g_overviewHeroArtifactPage[selectedIndex];
                int artifactSlot = pagedSlot % kNumArtifactSlots;
                showArtifact(currHero,
                             currHero->getArtifact(TArtifactSlot(artifactSlot)),
                             rightMouse);
                break;
            }

            case OVERVIEW_HERO_BACKPACK_FIRST_ID:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 1:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 2:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 3:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 4:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 5:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 6:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 7: {
                int lastBackpackIndex =
                    getLastBackpackIndex(selectedIndex) + 1;
                if (!lastBackpackIndex)
                    break;
                showArtifact(
                    currHero,
                    currHero->getBackpack(
                        (g_overviewBackpackStart[selectedIndex]
                         + codeY - OVERVIEW_HERO_BACKPACK_FIRST_ID)
                        % lastBackpackIndex),
                    rightMouse);
                break;
            }

            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 1:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 2:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 3:
                normalDialog(
                    g_statDesc[codeY - OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID],
                    rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                : hero::PRIMARY_STAT_DIALOG_TYPE,
                    -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;

            case OVERVIEW_HERO_MORALE_ID:
                g_game->showMoraleInfo(
                    currHero,
                    rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                : hero::PRIMARY_STAT_DIALOG_TYPE);
                break;
            case OVERVIEW_HERO_LUCK_ID:
                g_game->showLuckInfo(
                    currHero,
                    rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                : hero::PRIMARY_STAT_DIALOG_TYPE);
                break;

            case OVERVIEW_HERO_LEVEL_ID: {
                int level = currHero->m_level;
                // DC overview.cpp:1801 calls the text resource indexer here.
                sprintf(g_text, (*g_generalText)[GENERAL_TEXT_HERO_EXPERIENCE_DETAILS_FORMAT], level,
                        hero::getExperience(level + 1),
                        currHero->m_experience);
                normalDialog(
                    g_text,
                    rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                : hero::PRIMARY_STAT_DIALOG_TYPE,
                    -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }

            case OVERVIEW_HERO_MANA_ID:
                sprintf(g_text, g_generalText->GetText(GENERAL_TEXT_HERO_SPELL_POINTS_DETAILS_FORMAT), currHero->m_name,
                        currHero->m_mana, currHero->getMaxMana());
                normalDialog(
                    g_text,
                    rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                : hero::PRIMARY_STAT_DIALOG_TYPE,
                    -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;

            case OVERVIEW_HERO_SPECIALTY_ID:
                strcpy(g_text,
                       g_heroSpecificAbilities[currHero->m_id].m_longText);
                normalDialog(
                    g_text,
                    rightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                : hero::PRIMARY_STAT_DIALOG_TYPE,
                    -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }
        }

        if (g_overviewType == 1) {
            town* currTown = getTown(g_game->getLocalPlayer()->m_townIds[
                g_overviewTop[g_overviewType] + iSlot]);

            switch (codeY) {
            case OVERVIEW_TOWN_EXIT_ID:
                g_overviewReturnAction = 2;
                g_overviewReturnActionExtra =
                    g_game->getLocalPlayer()->m_townIds[
                        g_overviewTop[g_overviewType] + iSlot];
                return 1;

            case OVERVIEW_TOWN_VISITING_HERO_LEFT_ID:
            case OVERVIEW_TOWN_VISITING_HERO_RIGHT_ID: {
                if (currTown->m_visitingHeroId == -1)
                    break;
                g_overviewReturnActionExtra = currTown->m_visitingHeroId;
                // Complete passes the occupied-town pointer bits through
                // HeroView's full-width no-dismiss slot. Keeping PtrToLong
                // inside the argument is load-bearing: VC6 pushes the two
                // trailing arguments before expanding GetOccupiedTown.
                heroView(
                    g_overviewReturnActionExtra,
                    PtrToLong(g_game->getHero(g_overviewReturnActionExtra)
                                  ->getOccupiedTown()),
                    1, 0);
                setupDynamicStuff(0, 1);
                g_overWin->drawWindow(true, WINDOW_ALL_WIDGETS_LOW,
                                      WINDOW_ALL_WIDGETS_HIGH);
                g_windowManager->updateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                              WINDOW_SCREEN_HEIGHT);
                break;
            }

            case OVERVIEW_TOWN_GARRISON_HERO_ID: {
                if (currTown->m_garrisonHeroId == -1)
                    break;
                g_overviewReturnActionExtra = currTown->m_garrisonHeroId;
                heroView(
                    g_overviewReturnActionExtra,
                    PtrToLong(g_game->getHero(g_overviewReturnActionExtra)
                                  ->getOccupiedTown()),
                    1, 0);
                setupDynamicStuff(0, 1);
                g_overWin->drawWindow(true, WINDOW_ALL_WIDGETS_LOW,
                                      WINDOW_ALL_WIDGETS_HIGH);
                g_windowManager->updateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                              WINDOW_SCREEN_HEIGHT);
                break;
            }

            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID:
            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID + 1:
            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID + 2:
            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID + 3:
            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID + 4:
            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID + 5:
            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID + 6:
                codeY -= 7;
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 1:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 2:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 3:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 4:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 5:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 6: {
                // Mac 0x137a28 and retail compute this before the hero query.
                int armySlot = codeY - OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID;
                hero* garrison = g_game->getHero(currTown->m_garrisonHeroId);
                g_game->viewArmy(
                    currTown->getArmy(),
                    armySlot, NULL, currTown, 119, 20,
                    !garrison || garrison->m_army.getNumArmies() > 1,
                    rightMouse);
                if (!rightMouse)
                    setupDynamicStuff(1, 1);
                break;
            }

            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID:
            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID + 1:
            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID + 2:
            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID + 3:
            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID + 4:
            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID + 5:
            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID + 6:
                codeY -= 7;
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 1:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 2:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 3:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 4:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 5:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 6: {
                // Mac 0x137acc likewise computes the slot before GetHero.
                int armySlot = codeY - OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID;
                g_game->viewArmy(
                    g_game->getHero(currTown->m_visitingHeroId)->m_army,
                    armySlot, NULL, currTown, 119, 20, true, rightMouse);
                if (!rightMouse)
                    setupDynamicStuff(1, 1);
                break;
            }

            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 1:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 2:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 3:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 4:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 5:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 6:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 7:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 8:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 9:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 10:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 11:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 12:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 13:
                codeY -= 14;
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 1:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 2:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 3:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 4:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 5:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 6:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 7:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 8:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 9:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 10:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 11:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 12:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 13: {
                int dwelling = codeY - OVERVIEW_TOWN_RECRUIT_FIRST_ID;
                if (rightMouse) {
                    quickViewRecruit(currTown, dwelling);
                } else {
                    recruitUnit* recruit =
                        new recruitUnit(currTown, dwelling, 0);
                    if (!recruit)
                        memError();
                    g_executive->doDialog(recruit);
                    delete recruit;
                    g_overviewBank->update(true, false);
                    setupDynamicStuff(1, 1);
                }
                break;
            }

            case OVERVIEW_TOWN_SUMMONING_PORTAL_ICON_ID:
            case OVERVIEW_TOWN_SUMMONING_PORTAL_TEXT_ID:
                if (rightMouse) {
                    quickViewRecruit(currTown->m_summoningType,
                                     &currTown->m_summoningPopulation);
                } else {
                    recruitUnit* recruit = new recruitUnit(
                        &currTown->getArmy(),
                        1, currTown->m_summoningType,
                        &currTown->m_summoningPopulation,
                        CREATURE_NONE, NULL, CREATURE_NONE, NULL,
                        CREATURE_NONE, NULL);
                    if (!recruit)
                        memError();
                    g_executive->doDialog(recruit);
                    delete recruit;
                    g_overviewBank->update(true, false);
                    setupDynamicStuff(1, 1);
                }
                break;
            }
        }
    } else {
        switch (codeY) {
        case OVERVIEW_SELECT_HEROES_ID:
            if (rightMouse)
                normalDialog(g_overviewText[6],
                             NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;
        case OVERVIEW_SELECT_TOWNS_ID:
            if (rightMouse)
                normalDialog(g_overviewText[7],
                             NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;

        case OVERVIEW_HELP_FIRST_ID:
        case OVERVIEW_HELP_FIRST_ID + 1:
        case OVERVIEW_HELP_FIRST_ID + 2:
        case OVERVIEW_HELP_FIRST_ID + 3:
        case OVERVIEW_HELP_FIRST_ID + 4:
        case OVERVIEW_HELP_FIRST_ID + 5:
        case OVERVIEW_HELP_FIRST_ID + 6:
        case OVERVIEW_HELP_FIRST_ID + 7:
            strcpy(g_text,
                   g_adventureWindowHelp[
                       g_overviewHelpIds[codeY - OVERVIEW_HELP_FIRST_ID]].m_rclick);
            if (rightMouse)
                normalDialog(g_text, NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            else
                normalDialog(g_text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;

        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 1:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 2:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 3:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 4:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 5:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 6:
            strcpy(g_text,
                   g_adventureWindowHelp[
                       g_overviewHelpIds[
                           codeY - OVERVIEW_HELP_SECOND_BAND_FIRST_ID]].m_rclick);
            if (rightMouse)
                normalDialog(g_text, NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            else
                normalDialog(g_text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;
        }
    }

    // Native early town-army slot ownership raises 94.70% to 94.81%;
    // retain the direct dismissal predicate. A bool carrier introduces a
    // byte stack home and a different join (93.17%), unlike retail EAX 0/1.
    // The hero-army slot, paged artifact slot, skill frame and recruit dwelling
    // locals each settle one arm's C2 global-register choice: without them
    // codeY takes EDI and displaces the hero id, the recruit argument crosses
    // operator new, the skill level loses ECX, and the hero dispatch reloads
    // codeY into EAX instead of ECX. Mutating iSlot instead adds a
    // retail-absent block and four NormalDialog calls.
    return 0;
}

// Isolated -toc_data off reproduces all 68 native bytes while preserving
// the static scalar declaration; default on emits its direct TD load.
// This is not an engine flag: off breaks font::fillLinesVector (100 ->17%).
// Scalar storage/profile provenance remains open; no linkage workaround.
VA(0x0051fa20, 0x1C)
DC_ADDRESS(0x1084a0, 0x50)
MAC_ADDRESS(0x137e8c, 0x44)
void overviewSliderCallback(int state, heroWindow* parentWindow)
{
    g_overviewTop[g_overviewType] = state;
    g_game->setupDynamicStuff(1, 0);
}

// Dreamcast supplies the original 43-statement constructor shape: reserve the
// widget vector, construct each fixed widget in source order, add the complete
// vector to the window, and set the ready byte. Complete corroborates that
// entire prefix and adds the four ownership/counting passes at the tail. The
// retail operator-new state sequence, constructor arguments, string relocs,
// vtable store, exact following destructor and address-taken slider callback
// jointly fix this identity and extent.
// E:\gamedcs\overview.cpp:2017
// The Complete-only flaggable passes index the game vectors directly rather
// than through record references. Retail proves it in the generator pass:
// its creature-generator test STORES 0x11 into the record's class byte
// (`mov byte ptr [eax],0x11` at 0x5208e0), i.e. the original condition is an
// assignment, always true, and the following genType read reloads
// gpGame->generators[i] after that store. The else arm is therefore dead in
// Windows; Mac 0x139bcc keeps it as a two-case genType switch. The repeated
// indexings and that switch are also the /Ob2 candidates that make retail
// call insert(P, x) for the two mine appends but expand it later
// (92.98 -> 99.54%). The count widget pointer is declared with the loop
// index, and the garrison pass adds items under a positive ownership test.
// Probes: indexing the shipyard player directly in the loop condition
// (99.12%) and comparing `localPlayer != owner` in the garrison pass
// (99.53%) are both worse; the player reference stays.
// Moving the Windows generator-class assignment before a field test scores
// 93.19% (extra vector indexing); unconditional assignment/add with Mac-only
// fallback scores 95.73%, versus 99.56%. Preserve the documented assignment.
VA(0x0051fa40, 0x1311)
DC_ADDRESS(0x1084f0, 0xa84)
MAC_ADDRESS(0x137ed0, 0x1e48)  // exhaustive ctor/callback/dtor identity
TOverviewWindow::TOverviewWindow()
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    // DC overview.cpp:2018 calls the cache sweep before widget setup.
    // Complete's canonical helper is empty and release-elided.
    ResourceManager::del_Spr_from_Cache();
    m_widgets.reserve(100);

    m_widgets.push_back(new bitmapBorder(
        0, 0, m_width, m_height, 0, "OvCast.pcx", 0x800));
    m_widgets.push_back(new bitmapBorder(
        22, 4, 702, 20, 197, "OvTitle.pcx", 0x800));
    m_widgets.push_back(new iconWidget(
        23, 25, 701, 113, 201, "OVSlot.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    // Complete widens the single Dreamcast overview slot into four stacked
    // rows; the repeated 116-pixel y stride and 200-id stride are explicit in
    // the retail constructor's next three operator-new/ctor/insert groups.
    m_widgets.push_back(new iconWidget(
        23, 141, 701, 113, 401, "OVSlot.def", 1, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        23, 257, 701, 113, 601, "OVSlot.def", 2, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        23, 373, 701, 113, 801, "OVSlot.def", 3, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new bitmapBorder(
        731, 45, 66, 398, 39, "FlagBack.pcx", 0x800));

    int i;
    textWidget* countWidget;
    for (i = 0; i < 7; ++i) {
        m_widgets.push_back(new iconWidget(
            739, i * 57 + 47, 50, 50, i + OVERVIEW_FLAGGABLE_FIRST_ID,
            "FlagPort.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        // Both appends reuse the allocation result: Mac 1385fc/138670,
        // retail [-0x24]. The second vector does not read the first back.
        countWidget = new textWidget(
            739, i * 57 + 81, 50, 16, "",
            "smalfont.fnt", font::PRIMARY, -1,
            font::RIGHT_JUSTIFIED, 0, 8);
        m_flaggableCountWidgets.push_back(countWidget);
        m_widgets.push_back(countWidget);
    }

    // Seven resource icons, one per resource: retail 0x51fd4f is the
    // seventh, the gold column at x=500 (frame 6), before the eight count
    // labels below.
    m_widgets.push_back(new iconWidget(
        20, 494, 68, 54, OVERVIEW_MINE_FIRST_ID, "OvMines.def", 0,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        100, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 1, "OvMines.def", 1,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        180, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 2, "OvMines.def", 2,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        260, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 3, "OvMines.def", 3,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        340, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 4, "OvMines.def", 4,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        420, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 5, "OvMines.def", 5,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        500, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 6, "OvMines.def", 6,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    m_widgets.push_back(new textWidget(
        20, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 20,
        font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        100, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 21,
        font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        180, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 22,
        font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        260, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 23,
        font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        340, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 24,
        font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        420, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 25,
        font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        500, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 26,
        font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        590, 539, 126, 20, NULL, "smalfont.fnt", font::PRIMARY, 27,
        font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(
        new border(590, 505, 126, 57, OVERVIEW_RESOURCE_TOTAL_ID, 1));
    m_widgets.push_back(new bitmapBorder(
        9, 555, 730, 19, 36, "TStatBar.pcx", 0x800));
    m_widgets.push_back(new textWidget(
        9, 556, 730, 18, NULL, "smalfont.fnt", font::PRIMARY, 37,
        font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new button(
        733, 4, 61, 18, OVERVIEW_FLAGGABLE_HOME_ID, "OvButn4.def",
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(
        733, 466, 61, 18, OVERVIEW_FLAGGABLE_END_ID, "OvButn4.def",
        2, 3, false, 0, 2));
    m_widgets.push_back(new button(
        733, 24, 61, 18, OVERVIEW_FLAGGABLE_PREVIOUS_ID, "OvButn4.def",
        4, 5, false, 0, 2));
    m_widgets.push_back(new button(
        733, 446, 61, 18, OVERVIEW_FLAGGABLE_NEXT_ID, "OvButn4.def",
        6, 7, false, 0, 2));

    g_overviewSlider = new slider(
        4, 4, 16, 482, 10, 2, overviewSliderCallback,
        slider::BROWN, 4, false);
    m_widgets.push_back(g_overviewSlider);

    m_widgets.push_back(new button(
        748, 493, 48, 32, OVERVIEW_SELECT_HEROES_ID, "OvButn1.def",
        0, 1, false, 35, 2));
    m_widgets.push_back(new button(
        748, 528, 48, 32, OVERVIEW_SELECT_TOWNS_ID, "OvButn6.def",
        0, 1, false, 20, 2));
    m_widgets.push_back(new button(
        748, 563, 48, 32, DIALOG_RETURN_CLOSE, "OvButn1.def",
        3, 4, true, 28, 2));

    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
    }

    int localPlayer = g_game->getLocalPlayerGamePos();

    for (i = 0; i < g_game->m_mines.size(); ++i) {
        if (g_game->m_mines[i].m_playerOwner != localPlayer)
            continue;

        if (g_game->m_mines[i].m_isAbandoned) {
            addFlaggableItem('U');
        } else if (g_game->m_mines[i].m_type == mine::MINE_TYPE_LIGHTHOUSE) {
            addFlaggableItem('R');
        }
    }

    for (i = 0; i < g_game->m_generators.size(); ++i) {
        if (g_game->m_generators[i].getOwner() != localPlayer)
            continue;

        // Windows keeps the original assignment (see above); Mac 0x139bac
        // compares the class byte with 0x11.
#ifdef HOMM3_TARGET_MAC
        if (g_game->m_generators[i].m_genClass == CREATURE_GENERATOR_1)
#else
        if (g_game->m_generators[i].m_genClass = CREATURE_GENERATOR_1)
#endif
        {
            addFlaggableItem(g_game->m_generators[i].m_genType);
        } else {
            switch (g_game->m_generators[i].m_genType) {
            case CREATURE_GENERATOR_4_ELEMENTAL_CONFLUX:
                addFlaggableItem('P');
                break;
            case CREATURE_GENERATOR_4_GOLEM_FACTORY:
                addFlaggableItem('Q');
                break;
            }
        }
    }

    for (i = 0; i < g_game->m_garrisons.size(); ++i) {
        if (g_game->m_garrisons[i].m_playerOwner == localPlayer) {
            NewmapCell* cell = g_game->m_worldMap.cell(
                g_game->m_garrisons[i].m_mapX, g_game->m_garrisons[i].m_mapY,
                g_game->m_garrisons[i].m_mapZ);
            if (cell->m_objectIndex == 0) {
                addFlaggableItem('S');
            } else {
                addFlaggableItem('T');
            }
        }
    }

    playerData& player = g_game->m_players[localPlayer];
    for (i = 0; i < player.m_shipyards.size(); ++i) {
        addFlaggableItem('W');
    }
}

VA_COMPGEN(0x00520d60, 0x21, SCALAR_DELETING_DTOR, TOverviewWindow)

// The vector's widgets are deleted without clearing it, unlike
// deleteWidgets().
VA(0x00520d90, 0x9C)
DC_ADDRESS(0x108f74, 0x68)
MAC_ADDRESS(0x139e00, 0xe4)
TOverviewWindow::~TOverviewWindow()
{
    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

// Mac retains this method at code 0:139ee4 and the constructor calls it
// eight times for mine, generator, garrison and shipyard records. Windows
// expands the lookup and insertion in the constructor.
// Mac reuses its initial count (r6) for the new index at 0x139f40. A named
// saved-count hypothesis removes the second size() call but lowers the
// constructor from 92.03 to 88.69%; native CSE also explains that reuse.
MAC_ADDRESS(0x139ee4, 0xa0)
void TOverviewWindow::addFlaggableItem(int itemType)
{
    int item = m_flaggableItems.size();
    while (item--) {
        if (m_flaggableItems[item].m_itemType == itemType)
            break;
    }
    if (item < 0) {
        item = m_flaggableItems.size();
        overview_item_record record = { itemType, 0 };
        m_flaggableItems.push_back(record);
    }
    ++m_flaggableItems[item].m_count;
}

// Dreamcast proves three independent source statements and the exact
// private helper boundary. Its literal pool fixes the three highlighted
// controls at slot+128, slot+129 and slot+138. Complete has no surviving
// standalone copy; WindowHandler is expected to expand this helper.
// E:\gamedcs\overview.cpp:2096
DC_ADDRESS(0x108fdc, 0x50)
void TOverviewWindow::clearButtons(int slot)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                     slot + OVERVIEW_HERO_ARTIFACT_PAGE_1_ID,
                     widget::WIDGET_HIGHLIGHTED);
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                     slot + OVERVIEW_HERO_ARTIFACT_PAGE_2_ID,
                     widget::WIDGET_HIGHLIGHTED);
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                     slot + OVERVIEW_HERO_ARTIFACT_PAGE_3_ID,
                     widget::WIDGET_HIGHLIGHTED);
}

// Dreamcast proves this private helper, the message local, its constructor,
// the four assignments and the final BroadcastMessage/DrawWindow pair.
// Complete retains precisely that sequence at the tail of DoRollover, but
// VC6 /Ob2 folds the helper body into its only caller.
// E:\gamedcs\overview.cpp:2103
DC_ADDRESS(0x10902c, 0x40)
MAC_ADDRESS(0x139f84, 0x94)
void TOverviewWindow::updateRollover(char* text)
{
    message msg;
    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_SET_TEXT;
    msg.m_codeY = 37;
    msg.m_extraText = text;
    g_overWin->broadcastMessage(msg);

    g_overWin->drawWindow(true, 36, 37);
}

// Dreamcast supplies the original helper boundary, signature, sole named
// iSlot local, nested switch order, accessor calls and scope tree. Complete
// independently fixes the four 200-id overview rows, the widened hero and
// town control bands, the constructor-built flaggable vector, and the two
// Complete help bands. Retail expands GetHero/GetTown/GetArmyName and the
// final UpdateRollover helper; those source boundaries remain explicit here.
// Mac keeps top in r24 beside slot in r23 through the row guard and hero
// lookup. Naming top before slot lifts Windows 97.85 -> 98.85 and Mac masked
// agreement 553 -> 635 instructions. The extra Windows block zeroes getHero's
// null result: ESI holds top here, while retail reuses overviewType == 0.
// Declaring top after slot reaches 98.51; equal aggregate block counts alone
// do not settle this register-lifetime difference. Keep every helper call.
// E:\gamedcs\overview.cpp:2115
VA(0x00520e30, 0xB2C)
DC_ADDRESS(0x10906c, 0x90e)
MAC_ADDRESS(0x13a018, 0xc18)  // vtable/caller/order-map + exhaustive body
void TOverviewWindow::doRollover(int codeY)
{
    if (codeY >= OVERVIEW_ROW_FIRST_ID && codeY <= 999) {
        // Keep the quotient and page top separate, as retained in Mac.
        // Initializing the page top first recovers the Windows slot lifetime.
        int iSlot;
        int top;
        iSlot = (codeY - OVERVIEW_ROW_FIRST_ID) / OVERVIEW_ROW_STRIDE;
        if (g_overviewTop[g_overviewType] + iSlot
                > g_overviewItemCounts[g_overviewType])
            return;
        top = g_overviewTop[g_overviewType] + iSlot;
        codeY = (codeY - OVERVIEW_ROW_FIRST_ID) % OVERVIEW_ROW_STRIDE;

        if (g_overviewType == 0) {
            hero* currHero = g_game->getHero(
                g_overviewHeroIds[top]);

            switch (codeY) {
            case OVERVIEW_HERO_ARTIFACT_PAGE_1_ID:
                strcpy(g_text, g_overviewText[13]);
                break;
            case OVERVIEW_HERO_ARTIFACT_PAGE_2_ID:
                strcpy(g_text, g_overviewText[14]);
                break;
            case OVERVIEW_HERO_ARTIFACT_PAGE_3_ID:
                strcpy(g_text, g_overviewText[15]);
                break;

            case OVERVIEW_HERO_VIEW_ICON_ID:
            case OVERVIEW_HERO_VIEW_NAME_ID:
                sprintf(g_text,
                        (*g_generalText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                        currHero->m_name, currHero->getClassName());
                break;

            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID:
            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID + 1:
            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID + 2:
            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID + 3:
            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID + 4:
            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID + 5:
            case OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID + 6:
                sprintf(g_text, g_heroScreen[1],
                        getArmyName(currHero->m_army.m_armies[
                            codeY - OVERVIEW_HERO_ARMY_SECOND_ROW_FIRST_ID],
                                    2));
                break;

            case OVERVIEW_HERO_ARMY_FIRST_ID:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 1:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 2:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 3:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 4:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 5:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 6:
                sprintf(g_text, g_heroScreen[1],
                        getArmyName(currHero->m_army.m_armies[
                                        codeY - OVERVIEW_HERO_ARMY_FIRST_ID],
                                    2));
                break;

            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 1:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 2:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 3:
                sprintf(g_text, g_heroScreen[1],
                        g_statNames[
                            codeY - OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID]);
                break;

            case OVERVIEW_HERO_MORALE_ID:
                if (currHero->getMorale(NULL, false, true) > 0)
                    sprintf(g_text, g_heroScreen[3]);
                else if (currHero->getMorale(NULL, false, true) == 0)
                    sprintf(g_text, g_heroScreen[4]);
                else
                    sprintf(g_text, g_heroScreen[5]);
                break;

            case OVERVIEW_HERO_LUCK_ID:
                if (currHero->getLuck(NULL, false, true) > 0)
                    sprintf(g_text, g_heroScreen[6]);
                else if (currHero->getLuck(NULL, false, true) == 0)
                    sprintf(g_text, g_heroScreen[7]);
                else
                    sprintf(g_text, g_heroScreen[8]);
                break;

            case OVERVIEW_HERO_SPECIALTY_ID:
                sprintf(g_text, g_heroScreen[27]);
                break;
            case OVERVIEW_HERO_LEVEL_ID:
                sprintf(g_text, g_heroScreen[9]);
                break;
            case OVERVIEW_HERO_MANA_ID:
                sprintf(g_text, g_heroScreen[22]);
                break;

            // Retail's compressed table and Mac 0x13a0f8/0x13a14c
            // admit only IDs 158..165 to the secondary-skill rollover.
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 1:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 2:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 3:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 4:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 5:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 6:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 7: {
                int nth = codeY - OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID;
                if (nth < currHero->m_skillCount) {
                    int skill = currHero->getNthSS(nth);
                    sprintf(g_text, g_heroScreen[21],
                            g_secondarySkillLevels[
                                currHero->getSecondarySkill(TSecondarySkill(skill)) - 1],
                            akSSkillTraits[skill].m_name);
                }
                break;
            }

            case OVERVIEW_HERO_ARTIFACT_FIRST_ID:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 1:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 2:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 3:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 4:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 5:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 6:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 7:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 8:
                currHero->getArtifact(TArtifactSlot(
                    (codeY - OVERVIEW_HERO_ARTIFACT_FIRST_ID
                     + kNumArtifactSlots / 2 * g_overviewHeroArtifactPage[
                         top]) % kNumArtifactSlots))
                    .getRolloverText(g_text);
                break;

            case OVERVIEW_HERO_BACKPACK_FIRST_ID:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 1:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 2:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 3:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 4:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 5:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 6:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 7: {
                int lastBackpackIndex =
                    getLastBackpackIndex(
                        top) + 1;
                if (!lastBackpackIndex) {
                    strcpy(g_text, "");
                    break;
                }
                currHero->getBackpack(
                    (g_overviewBackpackStart[
                         top] + codeY
                     - OVERVIEW_HERO_BACKPACK_FIRST_ID)
                    % lastBackpackIndex).getRolloverText(g_text);
                break;
            }

            default:
                strcpy(g_text, "");
                break;
            }
        } else {
            town* currTown = g_game->getTown(
                g_game->getLocalPlayer()->m_townIds[
                    g_overviewTop[g_overviewType] + iSlot]);
            strcpy(g_text, "");

            switch (codeY) {
            case OVERVIEW_TOWN_VISITING_HERO_LEFT_ID:
            case OVERVIEW_TOWN_VISITING_HERO_RIGHT_ID:
                if (currTown->m_visitingHeroId < 0)
                    break;
                {
                    hero* currHero =
                        g_game->getHero(currTown->m_visitingHeroId);
                    sprintf(g_text,
                            (*g_generalText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                            currHero->m_name,
                            currHero->getClassName());
                }
                break;

            case OVERVIEW_TOWN_GARRISON_HERO_ID:
                if (currTown->m_garrisonHeroId < 0)
                    break;
                {
                    hero* currHero =
                        g_game->getHero(currTown->m_garrisonHeroId);
                    sprintf(g_text,
                            (*g_generalText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                            currHero->m_name,
                            currHero->getClassName());
                }
                break;

            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID:
            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID + 1:
            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID + 2:
            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID + 3:
            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID + 4:
            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID + 5:
            case OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID + 6:
                sprintf(g_text, g_heroScreen[1],
                        getArmyName(currTown->getArmy().m_armies[
                            codeY
                            - OVERVIEW_TOWN_GARRISON_ARMY_SECOND_ROW_FIRST_ID],
                                    2));
                break;

            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 1:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 2:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 3:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 4:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 5:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 6:
                sprintf(g_text, g_heroScreen[1],
                        getArmyName(currTown->getArmy().m_armies[
                            codeY - OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID],
                                    2));
                break;

            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID:
            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID + 1:
            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID + 2:
            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID + 3:
            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID + 4:
            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID + 5:
            case OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID + 6:
                if (currTown->m_visitingHeroId < 0)
                    break;
                sprintf(g_text, g_heroScreen[1],
                        getArmyName(
                            g_game->getHero(currTown->m_visitingHeroId)
                                ->m_army.m_armies[
                                    codeY
                                    - OVERVIEW_TOWN_VISITING_ARMY_SECOND_ROW_FIRST_ID],
                            2));
                break;

            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 1:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 2:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 3:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 4:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 5:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 6:
                if (currTown->m_visitingHeroId < 0)
                    break;
                sprintf(g_text, g_heroScreen[1],
                        getArmyName(
                            g_game->getHero(currTown->m_visitingHeroId)
                                ->m_army.m_armies[
                                    codeY
                                    - OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID],
                            2));
                break;

            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 1:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 2:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 3:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 4:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 5:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 6:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 7:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 8:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 9:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 10:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 11:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 12:
            case OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID + 13:
                sprintf(g_text, g_heroScreen[1],
                        getArmyName(g_dwellingType[currTown->m_type][codeY - OVERVIEW_TOWN_RECRUIT_SECOND_ROW_FIRST_ID], 1));
                break;

            case OVERVIEW_TOWN_RECRUIT_FIRST_ID:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 1:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 2:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 3:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 4:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 5:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 6:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 7:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 8:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 9:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 10:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 11:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 12:
            case OVERVIEW_TOWN_RECRUIT_FIRST_ID + 13:
                sprintf(g_text, g_heroScreen[1],
                        getArmyName(g_dwellingType[currTown->m_type][codeY - OVERVIEW_TOWN_RECRUIT_FIRST_ID], 1));
                break;

            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID:
            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID + 1:
            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID + 2:
            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID + 3:
            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID + 4:
            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID + 5:
            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID + 6:
            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID + 7:
            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID + 8:
            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID + 9:
            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID + 10:
            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID + 11:
            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID + 12:
            case OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID + 13:
                sprintf(g_text, g_generalText->GetText(GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT),
                        getArmyName(g_dwellingType[currTown->m_type][codeY - OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID], 1));
                break;

            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID:
            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID + 1:
            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID + 2:
            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID + 3:
            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID + 4:
            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID + 5:
            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID + 6:
            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID + 7:
            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID + 8:
            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID + 9:
            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID + 10:
            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID + 11:
            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID + 12:
            case OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID + 13:
                sprintf(g_text, g_generalText->GetText(GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT),
                        getArmyName(g_dwellingType[currTown->m_type][codeY - OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID], 1));
                break;

            case OVERVIEW_TOWN_SUMMONING_GROWTH_ICON_ID:
            case OVERVIEW_TOWN_SUMMONING_GROWTH_TEXT_ID:
                sprintf(g_text, g_generalText->GetText(GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT),
                        getArmyName(currTown->m_summoningType, 1));
                break;

            case OVERVIEW_TOWN_SUMMONING_PORTAL_ICON_ID:
            case OVERVIEW_TOWN_SUMMONING_PORTAL_TEXT_ID:
                sprintf(g_text, g_heroScreen[1],
                        getArmyName(currTown->m_summoningType, 1));
                break;

            default:
                strcpy(g_text, "");
                break;
            }
        }
    } else {
        switch (codeY) {
        case OVERVIEW_SELECT_HEROES_ID:
            strcpy(g_text, g_overviewText[11]);
            break;
        case OVERVIEW_SELECT_TOWNS_ID:
            strcpy(g_text, g_overviewText[12]);
            break;

        case OVERVIEW_MINE_FIRST_ID:
        case OVERVIEW_MINE_FIRST_ID + 1:
        case OVERVIEW_MINE_FIRST_ID + 2:
        case OVERVIEW_MINE_FIRST_ID + 3:
        case OVERVIEW_MINE_FIRST_ID + 4:
        case OVERVIEW_MINE_FIRST_ID + 5:
        case OVERVIEW_MINE_FIRST_ID + 6:
            strcpy(g_text,
                   g_mineDescriptions[codeY - OVERVIEW_MINE_FIRST_ID]);
            break;

        case OVERVIEW_FLAGGABLE_FIRST_ID:
        case OVERVIEW_FLAGGABLE_FIRST_ID + 1:
        case OVERVIEW_FLAGGABLE_FIRST_ID + 2:
        case OVERVIEW_FLAGGABLE_FIRST_ID + 3:
        case OVERVIEW_FLAGGABLE_FIRST_ID + 4:
        case OVERVIEW_FLAGGABLE_FIRST_ID + 5:
        case OVERVIEW_FLAGGABLE_FIRST_ID + 6: {
            unsigned item = g_overviewFlaggableTop + codeY
                            - OVERVIEW_FLAGGABLE_FIRST_ID;
            if (item < m_flaggableItems.size()) {
                int itemType = m_flaggableItems[item].m_itemType;
                if (itemType < 80) {
                    strcpy(g_text,
                           akCreatureTypeTraits[
                               g_creatureGenerator1Types[itemType]]
                               .m_plural_name);
                } else {
                    // Mac 0x13ab20 and Windows 0x521614 put lighthouse
                    // before the two creature-generator label arms.
                    switch (itemType) {
                    case 'R':
                        strcpy(g_text, g_specialBuildingNames[0][0]);
                        break;
                    case 'P':
                        strcpy(g_text, DATA_COMPGEN(
                            0x00681850, overviewElementalsText,
                            "Elementals"));
                        break;
                    case 'Q':
                        strcpy(g_text, DATA_COMPGEN(
                            0x00681848, overviewGolemsText, "Golems"));
                        break;
                    case 'S':
                    case 'T':
                        strcpy(g_text, g_quickViewText[33]);
                        break;
                    case 'U':
                        strcpy(g_text, g_mineDescriptions[7]);
                        break;
                    case 'W':
                        strcpy(g_text, g_specialBuildingNames[0][3]);
                        break;
                    default:
                        g_text[0] = 0;
                        break;
                    }
                }
            } else {
                strcpy(g_text, "");
            }
            break;
        }

        case OVERVIEW_RESOURCE_TOTAL_ID:
            strcpy(g_text, g_generalText->GetText(GENERAL_TEXT_DAILY_INCOME));
            break;

        case OVERVIEW_HELP_FIRST_ID:
        case OVERVIEW_HELP_FIRST_ID + 1:
        case OVERVIEW_HELP_FIRST_ID + 2:
        case OVERVIEW_HELP_FIRST_ID + 3:
        case OVERVIEW_HELP_FIRST_ID + 4:
        case OVERVIEW_HELP_FIRST_ID + 5:
        case OVERVIEW_HELP_FIRST_ID + 6:
        case OVERVIEW_HELP_FIRST_ID + 7:
            strcpy(g_text,
                   g_adventureWindowHelp[
                       g_overviewHelpIds[codeY - OVERVIEW_HELP_FIRST_ID]].m_text);
            break;

        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 1:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 2:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 3:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 4:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 5:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 6:
            strcpy(g_text,
                   g_adventureWindowHelp[
                       g_overviewHelpIds[
                           codeY - OVERVIEW_HELP_SECOND_BAND_FIRST_ID]].m_text);
            break;

        default:
            strcpy(g_text, "");
            break;
        }
    }

    updateRollover(g_text);
}

// Mac keeps this helper at 0x13ac30 between doRollover and windowHandler;
// windowHandler calls it for the first two artifact pages in each of four rows.
// Windows expands those calls into the eight case arms. The Mac callers pass
// each row's first widget id, but the retained body does not use that argument.
// CodeWarrior emits the 116-byte helper and all eight calls; its current body
// still differs in global-load order, so this is a source lead, not a Mac match.
MAC_ADDRESS(0x13ac30, 0x74)
void TOverviewWindow::setHeroArtifactPage(int row, int, int pageId)
{
    if (g_overviewType == 0) {
        if (pageId == OVERVIEW_HERO_ARTIFACT_PAGE_1_ID)
            g_overviewHeroArtifactPage[g_overviewTop[0] + row] =
                OVERVIEW_HERO_EQUIPPED_PAGE_1;
        else
            g_overviewHeroArtifactPage[g_overviewTop[0] + row] =
                OVERVIEW_HERO_EQUIPPED_PAGE_2;
        g_game->setupNewOverviewType(0, true);
    }
}

// Dreamcast fixes the base-handler protocol, ProcessIconSelect boundary,
// rollover path, static-helper calls and high-level switch nesting. Complete
// independently fixes the four 200-id hero rows, three artifact-page buttons
// and two backpack arrows per row, plus the keyboard paging extension.

// DC lines 2597..2738 group the equipped-page actions across all four rows,
// followed by every increment arrow (2773..2798), every decrement arrow
// (2801..2826), and the flaggable actions (2829..2841). Complete's third page
// stays with the other page actions. This source order raises the retail match
// from 80.10% to 83.20%; interleaving arrows by row gives 81.04%, and placing
// the third page after the arrows gives 74.86%.
//
// Fresh ordered calls identify a retained doFlaggableButtons call at +0xe6
// where retail expands the arm (three calls versus two), and a later nested
// getHero expansion where retail retains its call (+0x5d4). Jump-table labels
// paired with windowHandler itself are aliases, not helper frontiers. Keep
// the canonical helpers and source calls; raw totals cannot locate inlining.
// Retail's flaggable jump-table order is HOME/PREVIOUS/NEXT/END/control, its
// keyboard order is PRIOR/NEXT/HOME/END, and all page arms read overviewTop[0].
// The mouse cache-hit return precedes the store, rollover, and second return.
// E:\gamedcs\overview.cpp:2546
VA(0x00521960, 0xB03)
DC_ADDRESS(0x10997c, 0x87c)
MAC_ADDRESS(0x13aca4, 0x690)  // vtable slot 9 + exhaustive call/CFG identity
int TOverviewWindow::windowHandler(message& msg)
{
    int result = CAdvPopup::windowHandler(msg);
    if (result)
        return result;

    int res = 0;
    bool rightMouse = false;

    if (msg.m_id == MESSAGE_WIDGET) {
        switch (msg.m_codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            rightMouse = true;
            // The source intentionally shares the ordinary-select tail.
        case widget::WIDGET_SELECT:
            if (msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)
                rightMouse = true;
            res = g_game->processIconSelect(msg.m_codeY, rightMouse);
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.m_codeY) {
            case OVERVIEW_SELECT_HEROES_ID:
                if (g_overviewType != 0)
                    g_game->setupNewOverviewType(0, true);
                g_windowManager->updateScreen(0, 0, 800, 600);
                break;
            case OVERVIEW_SELECT_TOWNS_ID:
                if (g_overviewType != 1)
                    g_game->setupNewOverviewType(1, true);
                g_windowManager->updateScreen(0, 0, 800, 600);
                break;

            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_HERO_ARTIFACT_PAGE_1_ID:
                setHeroArtifactPage(0, OVERVIEW_ROW_FIRST_ID,
                    OVERVIEW_HERO_ARTIFACT_PAGE_1_ID);
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_ARTIFACT_PAGE_1_ID:
                setHeroArtifactPage(1, OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE,
                    OVERVIEW_HERO_ARTIFACT_PAGE_1_ID);
                break;
            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_ARTIFACT_PAGE_1_ID:
                setHeroArtifactPage(2, OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE,
                    OVERVIEW_HERO_ARTIFACT_PAGE_1_ID);
                break;
            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_ARTIFACT_PAGE_1_ID:
                setHeroArtifactPage(3, OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE,
                    OVERVIEW_HERO_ARTIFACT_PAGE_1_ID);
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_HERO_ARTIFACT_PAGE_2_ID:
                setHeroArtifactPage(0, OVERVIEW_ROW_FIRST_ID,
                    OVERVIEW_HERO_ARTIFACT_PAGE_2_ID);
                break;

            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_ARTIFACT_PAGE_2_ID:
                setHeroArtifactPage(1, OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE,
                    OVERVIEW_HERO_ARTIFACT_PAGE_2_ID);
                break;

            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_ARTIFACT_PAGE_2_ID:
                setHeroArtifactPage(2, OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE,
                    OVERVIEW_HERO_ARTIFACT_PAGE_2_ID);
                break;

            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_ARTIFACT_PAGE_2_ID:
                setHeroArtifactPage(3, OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE,
                    OVERVIEW_HERO_ARTIFACT_PAGE_2_ID);
                break;

            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_HERO_ARTIFACT_PAGE_3_ID:
                if (g_overviewType == 0
                        && g_overviewHeroArtifactPage[
                               g_overviewTop[0]]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_overviewHeroArtifactPage[g_overviewTop[0]] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    g_game->setupNewOverviewType(0, true);
                }
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_ARTIFACT_PAGE_3_ID:
                if (g_overviewType == 0
                        && g_overviewHeroArtifactPage[
                               g_overviewTop[0] + 1]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_overviewHeroArtifactPage[
                        g_overviewTop[0] + 1] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    g_game->setupNewOverviewType(0, true);
                }
                break;
            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_ARTIFACT_PAGE_3_ID:
                if (g_overviewType == 0
                        && g_overviewHeroArtifactPage[
                               g_overviewTop[0] + 2]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_overviewHeroArtifactPage[
                        g_overviewTop[0] + 2] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    g_game->setupNewOverviewType(0, true);
                }
                break;
            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_ARTIFACT_PAGE_3_ID:
                if (g_overviewType == 0
                        && g_overviewHeroArtifactPage[
                               g_overviewTop[0] + 3]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_overviewHeroArtifactPage[
                        g_overviewTop[0] + 3] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    g_game->setupNewOverviewType(0, true);
                }
                break;

            case OVERVIEW_ROW_FIRST_ID
                    + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID:
                if (g_overviewType == 0)
                    incrementBackpackStart(0);
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID:
                if (g_overviewType == 0)
                    incrementBackpackStart(1);
                break;
            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID:
                if (g_overviewType == 0)
                    incrementBackpackStart(2);
                break;
            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID:
                if (g_overviewType == 0)
                    incrementBackpackStart(3);
                break;

            case OVERVIEW_ROW_FIRST_ID
                    + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID:
                if (g_overviewType == 0)
                    decrementBackpackStart(0);
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID:
                if (g_overviewType == 0)
                    decrementBackpackStart(1);
                break;
            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID:
                if (g_overviewType == 0)
                    decrementBackpackStart(2);
                break;
            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID:
                if (g_overviewType == 0)
                    decrementBackpackStart(3);
                break;

            case OVERVIEW_FLAGGABLE_HOME_ID:
                doFlaggableButtons(OVERVIEW_FLAGGABLE_HOME);
                break;
            case OVERVIEW_FLAGGABLE_PREVIOUS_ID:
                doFlaggableButtons(OVERVIEW_FLAGGABLE_PREVIOUS);
                break;
            case OVERVIEW_FLAGGABLE_NEXT_ID:
                doFlaggableButtons(OVERVIEW_FLAGGABLE_NEXT);
                break;
            case OVERVIEW_FLAGGABLE_END_ID:
                doFlaggableButtons(OVERVIEW_FLAGGABLE_END);
                break;
            case OVERVIEW_CONTROL_14_ID:
                res = 1;
                g_windowManager->m_dialogReturn = msg.m_codeY;
                break;
            }
            break;
        }
    }

    if (msg.m_id == MESSAGE_MOUSE_MOVE) {
        g_windowManager->convertToHover(msg);
        if (g_windowManager->m_lastHover == msg.m_codeY)
            return MESSAGE_DISPATCH_CONSUME;
        g_windowManager->m_lastHover = msg.m_codeY;
        doRollover(msg.m_codeY);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_id == MESSAGE_KEY_DOWN) {
        // Retail 0x522444 dispatches the game's scan codes 0x47/49/4f/51,
        // not Win32 virtual keys. Mac 0x13b200 uses its native key codes
        // for the same page-up, page-down, home and end operations.
        // Original bug: page-down and end clamp only to count - 4, with no
        // lower bound (setupNewOverviewType has one), so with fewer than four
        // heroes or towns the top row goes negative and setupDynamicStuff
        // reads ids before the start of the list.
        switch (msg.m_codeX) {
        case KEYCODE_KP_9:
            g_overviewTop[g_overviewType] -= 4;
            if (g_overviewTop[g_overviewType] < 0)
                g_overviewTop[g_overviewType] = 0;
            g_game->setupDynamicStuff(1, 0);
            break;
        case KEYCODE_KP_3:
            g_overviewTop[g_overviewType] += 4;
            if (g_overviewTop[g_overviewType]
                    > g_overviewItemCounts[g_overviewType] - 4)
                g_overviewTop[g_overviewType] =
                    g_overviewItemCounts[g_overviewType] - 4;
            g_game->setupDynamicStuff(1, 0);
            break;
        case KEYCODE_KP_7:
            g_overviewTop[g_overviewType] = 0;
            g_game->setupDynamicStuff(1, 0);
            break;
        case KEYCODE_KP_1:
            g_overviewTop[g_overviewType] =
                g_overviewItemCounts[g_overviewType] - 4;
            g_game->setupDynamicStuff(1, 0);
            break;
        }
    }

    if (res == 1) {
        msg.m_codeY = widget::WIDGET_END_DIALOG;
        msg.m_codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}
