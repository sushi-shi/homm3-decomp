#include "va.h"

#include <stdio.h>
#include <string.h>
#include "platform.h"

#include "terrain.h"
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
#include "text.h"
#include "textresource.h"
#include "textwdgt.h"
#include "window.h"
#include "winmgr.h"

// The names are Dreamcast-attested; every retail address and extent below is
// independently fixed by SetupNewOverviewType's indexed accesses.
// Dreamcast publishes fourteen of them as external globals of overview.obj:
// giOverviewItems, overviewBank, iLastDynamicTop, textWidgetTitle,
// iOverviewItems, overWin, the five *Dynamic arrays, giOverviewType,
// giOverviewTop and iLastDynamicType. The rest stay file-static.
DATA(0x0069cbbc) int giOverviewItems[2];
// Retail UpdateBackpack indexes one byte per local-player hero slot. The
// eight-byte extent is fixed by playerData::HERO_SLOT_COUNT and by the next
// overview datum in this packed run.
// Name fits retail's .bss order; no native spelling.
DATA(0x0069cbc4) static unsigned char g_overviewBackpackStarts[playerData::HERO_SLOT_COUNT];
// Dreamcast names the overview screen's resource strip. Complete proves the
// intervening pointer cell by both recruit-dialog refresh paths below.
DATA(0x0069cbcc) TResourceDisplay* overviewBank;
DATA(0x0069cbd0) int iLastDynamicTop;
// Name fits retail's .bss order; no native spelling.
DATA(0x0069cbd4) static slider* g_kingdomScrollSlider;
// One artifact-page byte per local-player hero slot. The original source name
// is not present in either symbol stream, so this spelling remains provisional.
// Name fits retail's .bss order; no native spelling.
DATA(0x0069cc10) static unsigned char g_kingdomOverviewHeroArtifactPages[playerData::HERO_SLOT_COUNT];
// The hero-id half of the overview roster: UpdateBackpack indexes it with
// giOverviewTop[giOverviewType] + iSlot, and the retail GetHero expansion
// proves dword elements. The following four-dword gap is the town roster.
// Name fits retail's .bss order; no native spelling.
DATA(0x0069cbec) static int g_overviewHeroesIds[8];
DATA(0x0069cc1c) textWidget* textWidgetTitle[3];
// The retail window is TOverviewWindow, whose derived layout is not needed by
// this base-interface consumer and is deliberately not fabricated here.
DATA(0x0069cc34) int iOverviewItems;
// Defined with zeros, in this order: retail lays them out behind
// overview's walk-ordered .bss in definition order (docs/vc6/data-layout.md),
// and Dreamcast's overview.cpp keeps them in its .data in the same order.
// FLAGGED FOR CLEANUP (accepted for 100%, 2026-12-10): overWin is file-static,
// which makes game::Overview exact (99.98 -> 100%; its mine walk then reads
// the owner as [edi+esi], retail's operand order). Dreamcast's overview.obj
// publishes overWin as an external global, and no Windows evidence settles
// its linkage; nothing outside overview.cpp names it. Tried flat: an
// `extern TOverviewWindow* overWin;` in overview.h, one shared counter for
// every loop (as the SoD /Od body has), and every oracle knob (handles,
// phase, inline, rotate, color, priority). Open: whether static linkage
// moves overview's .data order (check in the next link pass).
// 2026-12-10 (`vc6 states --knob linkage`, HOMM3_VC6_KIND_TRACE): the state
// is C2's operand substitution of the `new` results stored to overWin and
// overviewBank (temporaries h149, h14b) by the global itself, which C2
// refuses for an external (kind 7) and allows for a file static (kind 8);
// either one substituted gives retail. The HD Android port's dynamic
// symbols also name both as external globals.
DATA(0x0069cc3c) static TOverviewWindow* overWin = NULL;
DATA(0x0069cc40) textWidget** textWidgetDynamic = NULL;
DATA(0x0069cc44) iconWidget** iconWidgetDynamic = NULL;
DATA(0x0069cc48) bitmapBorder** bitmapBorderDynamic = NULL;
DATA(0x0069cc4c) button** buttonDynamic = NULL;
DATA(0x0069cc50) textButton** textButtonDynamic = NULL;
DATA(0x0069cc54) int giOverviewType = 0;
DATA(0x0069cc58) int giOverviewTop[2] = {0};
DATA(0x0069cbe8) int iLastDynamicType;

// Complete keeps the first visible entry in the constructor-built
// flaggable-item vector here. Dreamcast has the same top/count/array
// rollover shape in globals; retail moves the records into TOverviewWindow.
// Name fits retail's .bss order; no native spelling.
DATA(0x0069cbe4) static int g_overviewItemTopIndex;

// The compiler emits this eight-dword source table immediately before the
// TOverviewWindow vtable. Both overview help bands use its first seven rows;
// the first band alone reaches the eighth.
// ProcessIconSelect reaches retail 0x640300 through the biased operands
// 0x63f35c / 0x63f33c; Mac TOC 1+0x29a8 targets code 0+0x2a6364.
DATA(0x00640300) static const int g_overviewHelpIds[8] = {
    19, 20, 21, 22, 23, 24, 18, 25
};

static long get_last_backpack_index(long hero_number);
static void UpdateBackpack(int iSlot);

// Source shape from the DC line table and retail:
// - Retail pushes LEFT_JUSTIFIED for the town name; the backpack's left
//   button is hsbtns3.def and the right hsbtns5.def.
// - DC's iCurBitmap (sp+0x44) is the BORDER counter: line 290 zeroes it
//   with the row, line 409 bumps it after the garrison portrait and the
//   visiting portrait indexes with it (retail [ebp-0x38]). The icon
//   counter (DC r12, unnamed) is curIcon; the hero portrait uses it.
// - DC lines 339-345 / 358-363: both lookup chains take a leading default
//   and test town -> city -> capitol halls, fort -> citadel -> castle.
// - iOffsetToMon = 0 precedes the creature-bonus label (DC 577 delay slot,
//   retail stores it between `push 0x50` and `new`).
// - iHero (DC 751) is giOverviewTop[0] + row at the hero-branch start;
//   retail reloads giOverviewTop with a constant index there.
// - The artifact loops place icons at item * 48 + base (DC 1026 / 1073);
//   VC6 strength-reduces that and moves the backpack bound onto it. The
//   backpack curIcon++ follows the clear-status test (DC 1035).
// - The cleanup loops index the arrays directly; a `slot` local swaps
//   commutative operand order in most later index computations.
// - The closing page switch rereads giOverviewTop[0] + row rather than
//   heroNumber: DC 1139 and Mac 0x135b50 both reload the top, as retail
//   does (the summoning arm loses its -1 CSE).
// - The hero tail's buttons and text buttons index row * 3 + a per-row
//   counter, like curIcon/iCurText. Mac zeroes two more row-start slots
//   (0x180, 0x17c) and loads them only for the first hsbtns3 button and
//   first OvButn3 text button; later indices are the propagated 1 and 2
//   (Mac 0x135738, 0x135a2c, 0x135afc), as for curIcon after its first
//   ++. DC likewise materializes the counter as 1 at the second widget
//   (r13 at line 1048, r12 at 1104) and bumps it at 1120. VC6 then keeps
//   row * 3 unscaled as retail does.
// - The town locals follow the /Od body's frame (currTown, garrisonHero,
//   iOffsetToMon, occupyingHero, the dwelling lookup, creature).
// The details that make the body exact:
// - The hero name widget id is rowWidgetId + 186 and the hero army row
//   advances a running iOffsetToMon index (iOffsetToMon * 36 + 28 / + 39),
//   like the dwelling loops' * 37. The backpack loop's item = 0 precedes
//   the get_last_backpack_index call (Mac 0x135528 li, call at 0x135530);
//   the secondary-skill id uses the function-scope lookup (flagged below)
//   and the artifact slot its own local. Measured before the /Od shape:
//   the slot as an inline expression 98.73, a loop-local lookup in the
//   skill loop 99.996, a for-init `item = 0` for the backpack loop 99.86
//   (`for (; ...; item++)` after the same statement is also 100).
// - 2026-12-11: the body follows the /Od SoD 3.1 one (od 0x5d3b00) in all
//   that leaves no instruction in retail: row and item declared first, the
//   five counters after the tables and zeroed in one chained assignment,
//   one index (item) for the three cleanup loops, the widget tables indexed
//   as (table + row * 70)[n] except the eight sites the /Od body indexes
//   flat, separate locals for the garrison and the visiting hero and for
//   the dwelling lookup and the artifact slot, the running iOffsetToMon
//   zeroed and bumped in both army loops and under the two column titles,
//   the dead base growth local, the closing curIcon++ / iCurText++ of the
//   summoning arm, the backpack-page frame as a conditional, the skill
//   column computed in place. With those the dwelling loop's building mask
//   takes retail's allocation without the earlier curButton cleanup
//   counters (99.01 -> 99.99), under either bitNumber declaration.
//   Complete's own changes stay: the three title tables stored in the frame
//   and get_secondary_skill.
// - FLAGGED FOR CLEANUP (accepted for 100%): `row = 0` at the declaration
//   and one function-scope iLookup for both branches (2026-12-11). The /Od
//   body has neither (row is first assigned by the cleanup loop; each
//   branch declares its own lookup). Without the initialiser the heroNumber
//   lea and the page switch's byte index take [row + top] (99.9894);
//   without the shared lookup the skill byte's address takes [lookup +
//   hero] (99.9965). Cleanup target: what orders those three addresses in
//   Complete's body.
// DC records `iOffsetToSS` at sp+0x54 in the hero-row scope. Its
// pixel offset is item * 36 + 433 (DC 0x1061f2); the /Od SoD 3.1 body
// computes it in the widget's argument, so the local is declared and unused.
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
DC_LOC(220, 947)
void game::SetupDynamicStuff(int bUpdate, int bForceUpdate)
{
    int row = 0;
    int item;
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
    int curIcon;
    int iCurText;
    int curButton;
    int curTextButton;
    int iCurBitmap;
    int iLookup;

    if (!bForceUpdate && giOverviewType == iLastDynamicType
            && giOverviewTop[iLastDynamicType] == iLastDynamicTop)
        return;

    for (row = 0; row < 4; row++) {
        for (item = 0; item < 70; item++) {
            if ((textWidgetDynamic + row * 70)[item]) {
                overWin->RemoveWidget((textWidgetDynamic + row * 70)[item]);
                delete (textWidgetDynamic + row * 70)[item];
                (textWidgetDynamic + row * 70)[item] = NULL;
            }
            if ((iconWidgetDynamic + row * 70)[item]) {
                overWin->RemoveWidget((iconWidgetDynamic + row * 70)[item]);
                delete (iconWidgetDynamic + row * 70)[item];
                (iconWidgetDynamic + row * 70)[item] = NULL;
            }
            if ((bitmapBorderDynamic + row * 70)[item]) {
                overWin->RemoveWidget((bitmapBorderDynamic + row * 70)[item]);
                delete (bitmapBorderDynamic + row * 70)[item];
                (bitmapBorderDynamic + row * 70)[item] = NULL;
            }
        }

        // Retail bug: the backpack arrows below are stored at
        // row * 3 + n, but this loop (and game::Overview's teardown) walks
        // row * 2 + n, so row 3's arrows (slots 9 and 10) are never removed
        // from the window or deleted.
        for (item = 0; item < 2; item++) {
            if ((buttonDynamic + row * 2)[item]) {
                overWin->RemoveWidget((buttonDynamic + row * 2)[item]);
                delete (buttonDynamic + row * 2)[item];
                (buttonDynamic + row * 2)[item] = NULL;
            }
        }

        for (item = 0; item < 3; item++) {
            if ((textButtonDynamic + row * 3)[item]) {
                overWin->RemoveWidget((textButtonDynamic + row * 3)[item]);
                delete (textButtonDynamic + row * 3)[item];
                (textButtonDynamic + row * 3)[item] = NULL;
            }
        }
    }

    for (row = 0; row < 4; row++) {
        curIcon = iCurText = curButton = curTextButton = iCurBitmap = 0;
        int rowWidgetId = row * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID;

        if (giOverviewTop[giOverviewType] + row
                >= giOverviewItems[giOverviewType])
            break;

        if (giOverviewType == 1) {
            // Retail reaches GetLocalPlayer through the global (0x51bf82
            // loads gpGame into ecx) while the GetTown expansion beside it
            // still uses `this` from [ebp-0x44]; the two are not the same
            // receiver in the source.
            town* currTown = GetTown(gpGame->GetLocalPlayer()->towns[
                giOverviewTop[giOverviewType] + row]);
            hero* garrisonHero;
            int iOffsetToMon;
            hero* occupyingHero;
            int iDwelling;
            TCreatureType creature;

            (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                22, row * 116 + 24, 701, 113, rowWidgetId + 2,
                "OVSlot.def", 6, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!(iconWidgetDynamic + row * 70)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * 70)[curIcon], -1);
            curIcon++;

            strcpy(gText, currTown->cName.c_str());
            (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                96, row * 116 + 32, 132, 19, gText, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 3,
                font::LEFT_JUSTIFIED, 0, 8);
            overWin->AddWidget((textWidgetDynamic + row * 70)[iCurText], -1);
            iCurText++;

            (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                27, row * 116 + 30, 58, 64,
                rowWidgetId + OVERVIEW_TOWN_EXIT_ID,
                "itpt.def", currTown->GetPortraitFrame(false),
                0, false, 0, iconWidget::ICON_STYLE_PLAIN);
            if (!(iconWidgetDynamic + row * 70)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * 70)[curIcon], -1);
            curIcon++;

            iLookup = 0;
            if (currTown->HasBuilding(HALL_TOWN_ID, false))
                iLookup = 1;
            else if (currTown->HasBuilding(HALL_CITY_ID, false))
                iLookup = 2;
            else if (currTown->HasBuilding(HALL_CAPITOL_ID, false))
                iLookup = 3;

            (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                91, row * 116 + 55, 38, 38, rowWidgetId + 51,
                "itmtl.def", iLookup, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!(iconWidgetDynamic + row * 70)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * 70)[curIcon], -1);
            curIcon++;

            iLookup = 3;
            if (currTown->HasBuilding(CASTLE_FORT_ID, false))
                iLookup = 0;
            else if (currTown->HasBuilding(CASTLE_CITADEL_ID, false))
                iLookup = 1;
            else if (currTown->HasBuilding(CASTLE_CASTLE_ID, false))
                iLookup = 2;

            (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                133, row * 116 + 55, 38, 38, rowWidgetId + 52,
                "itmcl.def", iLookup, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!(iconWidgetDynamic + row * 70)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * 70)[curIcon], -1);
            curIcon++;

            sprintf(gText, "%d", currTown->get_gold_income(true));
            (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                180, row * 116 + 77, 62, 20, gText, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 68,
                font::CENTER_JUSTIFIED, 0, 8);
            overWin->AddWidget((textWidgetDynamic + row * 70)[iCurText], -1);
            iCurText++;

            garrisonHero = NULL;
            if (currTown->garrisonHero != -1)
                garrisonHero = GetHero(currTown->garrisonHero);
            if (garrisonHero) {
                (bitmapBorderDynamic + row * 70)[iCurBitmap] = new bitmapBorder(
                    265, row * 116 + 30, 58, 64,
                    rowWidgetId + OVERVIEW_TOWN_GARRISON_HERO_ID,
                    akHeroTraits[garrisonHero->portrait].m_large_portrait_name,
                    0x800);
                if (!(bitmapBorderDynamic + row * 70)[iCurBitmap])
                    MemError();
                overWin->AddWidget((bitmapBorderDynamic + row * 70)[iCurBitmap], -1);
                iCurBitmap++;
            }

            iOffsetToMon = 0;
            for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                if (currTown->get_army()
                            .armies[item] != eCreatureNone
                        && currTown->get_army()
                               .numTroops[item] > 0) {
                    (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                        monsterX[item] + 336,
                        monsterY[item] + row * 116 + 27,
                        32, 32,
                        rowWidgetId + item + OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID,
                        "cprsmall.def",
                        currTown->get_army()
                                .armies[item] + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!(iconWidgetDynamic + row * 70)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * 70)[curIcon], -1);
                    curIcon++;

                    sprintf(gText, "%d",
                            currTown->get_army()
                                .numTroops[item]);
                    (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                        monsterX[item] + 347,
                        monsterY[item] + row * 116 + 48,
                        20, 11, gText, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + item + OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID,
                        font::RIGHT_JUSTIFIED, 0, 8);
                    overWin->AddWidget(
                        (textWidgetDynamic + row * 70)[iCurText], -1);
                    iCurText++;
                    iOffsetToMon++;
                }
            }

            occupyingHero = NULL;
            if (currTown->occupyingHero != -1)
                occupyingHero = GetHero(currTown->occupyingHero);
            if (occupyingHero) {
                (bitmapBorderDynamic + row * 70)[iCurBitmap] = new bitmapBorder(
                    497, row * 116 + 30, 58, 64,
                    rowWidgetId + OVERVIEW_TOWN_VISITING_HERO_ID,
                    akHeroTraits[occupyingHero->portrait].m_large_portrait_name,
                    0x800);
                if (!(bitmapBorderDynamic + row * 70)[iCurBitmap])
                    MemError();
                overWin->AddWidget((bitmapBorderDynamic + row * 70)[iCurBitmap], -1);
                iCurBitmap++;

                iOffsetToMon = 0;
                for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                    if (occupyingHero->heroArmy.armies[item] != eCreatureNone
                            && occupyingHero->heroArmy.numTroops[item] > 0) {
                        (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                            monsterX[item] + 568,
                            monsterY[item] + row * 116 + 27,
                            32, 32,
                            rowWidgetId + item + OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID,
                            "cprsmall.def",
                            occupyingHero->heroArmy.armies[item] + 2,
                            0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                        if (!(iconWidgetDynamic + row * 70)[curIcon])
                            MemError();
                        overWin->AddWidget(
                            (iconWidgetDynamic + row * 70)[curIcon], -1);
                        curIcon++;

                        sprintf(gText, "%d",
                                occupyingHero->heroArmy.numTroops[item]);
                        (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                            monsterX[item] + 571,
                            monsterY[item] + row * 116 + 48,
                            28, 11, gText, "tiny.fnt", font::PRIMARY,
                            rowWidgetId + item + OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID,
                            font::RIGHT_JUSTIFIED, 0, 8);
                        overWin->AddWidget(
                            (textWidgetDynamic + row * 70)[iCurText], -1);
                        iCurText++;
                        iOffsetToMon++;
                    }
                }
            }

            iOffsetToMon = 0;
            (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                iOffsetToMon * 37 + 26, row * 116 + 102, 54, 32,
                (*GameText)[GENERAL_TEXT_CREATURE_BONUSES],
                "smalfont.fnt", font::HEADING,
                rowWidgetId + 97, font::LEFT_JUSTIFIED, 0, 8);
            overWin->AddWidget((textWidgetDynamic + row * 70)[iCurText], -1);
            iCurText++;

            (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                iOffsetToMon * 37 + 373, row * 116 + 102, 56, 32,
                (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE],
                "smalfont.fnt", font::HEADING,
                rowWidgetId + 47, font::LEFT_JUSTIFIED, 0, 8);
            overWin->AddWidget((textWidgetDynamic + row * 70)[iCurText], -1);
            iCurText++;

            for (item = 0; item < TOWN_DWELLING_COUNT; item++) {
                if (!currTown->HasBuilding(DWELLING_0_ID + item, true))
                    continue;

                iDwelling = item;
                if (currTown->HasBuilding(
                        DWELLING_0_UPG_ID + item, true))
                    iDwelling = item + TOWN_DWELLING_COUNT;

                creature = gDwellingType[currTown->townType][iDwelling];
                (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                    iOffsetToMon * 37 + 78, row * 116 + 102,
                    32, 32,
                    rowWidgetId + iDwelling + OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID,
                    "cprsmall.def", creature + 2, 0, false, 0,
                    iconWidget::ICON_STYLE_PLAIN);
                if (!(iconWidgetDynamic + row * 70)[curIcon])
                    MemError();
                overWin->AddWidget(
                    (iconWidgetDynamic + row * 70)[curIcon], -1);
                curIcon++;

                int growth = akCreatureTypeTraits[creature].growthRate;
                sprintf(gText, "+%d",
                        currTown->get_growth_rate(iDwelling));
                textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                    iOffsetToMon * 37 + 81, row * 116 + 123,
                    28, 11, gText, "tiny.fnt", font::PRIMARY,
                    rowWidgetId + iDwelling + OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID,
                    font::RIGHT_JUSTIFIED, 0, 8);
                overWin->AddWidget(
                    textWidgetDynamic[row * 70 + iCurText], -1);
                iCurText++;

                (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                    iOffsetToMon * 37 + 431, row * 116 + 102,
                    32, 32,
                    rowWidgetId + iDwelling + OVERVIEW_TOWN_RECRUIT_FIRST_ID,
                    "cprsmall.def", creature + 2, 0, false, 0,
                    iconWidget::ICON_STYLE_PLAIN);
                if (!(iconWidgetDynamic + row * 70)[curIcon])
                    MemError();
                overWin->AddWidget(
                    (iconWidgetDynamic + row * 70)[curIcon], -1);
                curIcon++;

                sprintf(gText, "%d", currTown->population[iDwelling]);
                (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                    iOffsetToMon * 37 + 434, row * 116 + 123,
                    28, 11, gText, "tiny.fnt", font::PRIMARY,
                    rowWidgetId + iDwelling + OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID,
                    font::RIGHT_JUSTIFIED, 0, 8);
                overWin->AddWidget(
                    (textWidgetDynamic + row * 70)[iCurText], -1);
                iCurText++;
                iOffsetToMon++;
            }

            if (currTown->townType == eTownDungeon
                    && currTown->HasBuilding(EXTRA_1_ID, true)) {
                if (currTown->summoningType == eCreatureNone)
                    currTown->SetSummoningGenerator();
                if (currTown->summoningType != eCreatureNone) {
                    (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                        iOffsetToMon * 37 + 78, row * 116 + 102,
                        32, 32,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_GROWTH_ICON_ID,
                        "cprsmall.def", currTown->summoningType + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!(iconWidgetDynamic + row * 70)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * 70)[curIcon], -1);
                    curIcon++;

                    textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                        iOffsetToMon * 37 + 81, row * 116 + 123,
                        28, 11, "+0", "tiny.fnt", font::PRIMARY,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_GROWTH_TEXT_ID,
                        font::RIGHT_JUSTIFIED, 0, 8);
                    overWin->AddWidget(
                        textWidgetDynamic[row * 70 + iCurText], -1);
                    iCurText++;

                    (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                        iOffsetToMon * 37 + 431, row * 116 + 102,
                        32, 32,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_PORTAL_ICON_ID,
                        "cprsmall.def", currTown->summoningType + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!(iconWidgetDynamic + row * 70)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * 70)[curIcon], -1);
                    curIcon++;

                    sprintf(gText, "%d", currTown->summoningPopulation);
                    (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                        iOffsetToMon * 37 + 434, row * 116 + 123,
                        28, 11, gText, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_PORTAL_TEXT_ID,
                        font::RIGHT_JUSTIFIED, 0, 8);
                    overWin->AddWidget(
                        (textWidgetDynamic + row * 70)[iCurText], -1);
                    iCurText++;
                }
            }
        } else {
            int iOffsetToMon;
            int iOffsetToSS;
            int iHero = giOverviewTop[0] + row;
            hero* currHero = GetHero(g_overviewHeroesIds[iHero]);

            (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                22, row * 116 + 24, 701, 113, rowWidgetId + 2,
                "OVSlot.def",
                g_kingdomOverviewHeroArtifactPages[iHero]
                        == OVERVIEW_HERO_BACKPACK_PAGE ? 5 : 4,
                0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!(iconWidgetDynamic + row * 70)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * 70)[curIcon], -1);
            curIcon++;

            strcpy(gText, currHero->name);
            (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                97, row * 116 + 31, 185, 20, gText, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 186,
                font::LEFT_JUSTIFIED, 0, 8);
            overWin->AddWidget((textWidgetDynamic + row * 70)[iCurText], -1);
            iCurText++;

            (bitmapBorderDynamic + row * 70)[curIcon] = new bitmapBorder(
                27, row * 116 + 30, 58, 64,
                rowWidgetId + OVERVIEW_HERO_VIEW_ICON_ID,
                akHeroTraits[currHero->portrait].m_large_portrait_name,
                0x800);
            if (!(bitmapBorderDynamic + row * 70)[curIcon])
                MemError();
            overWin->AddWidget((bitmapBorderDynamic + row * 70)[curIcon], -1);
            curIcon++;

            for (item = 0; item < kNumPrimarySkills; item++) {
                sprintf(gText, "%d", currHero->GetPrimarySkill(item));
                (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                    item * 36 + 102, row * 116 + 82,
                    30, 20, gText, "smalfont.fnt", font::PRIMARY,
                    rowWidgetId + item + 154,
                    font::CENTER_JUSTIFIED, 0, 8);
                overWin->AddWidget(
                    (textWidgetDynamic + row * 70)[iCurText], -1);
                iCurText++;

                (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                    item * 36 + 100, row * 116 + 50,
                    32, 32,
                    rowWidgetId + item + OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID,
                    "pskil32.def", item, 0, false, 0,
                    iconWidget::ICON_STYLE_PLAIN);
                if (!(iconWidgetDynamic + row * 70)[curIcon])
                    MemError();
                overWin->AddWidget(
                    (iconWidgetDynamic + row * 70)[curIcon], -1);
                curIcon++;
            }

            const int luck = limit(-3, currHero->GetLuck(NULL, false, true), 3);
            (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                246, row * 116 + 52, 30, 20,
                rowWidgetId + OVERVIEW_HERO_LUCK_ID,
                "ILCK30.def", luck + 3, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!(iconWidgetDynamic + row * 70)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * 70)[curIcon], -1);
            curIcon++;

            int morale = limit(-3, currHero->GetMorale(NULL, false, true), 3);
            (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                246, row * 116 + 77, 30, 20,
                rowWidgetId + OVERVIEW_HERO_MORALE_ID,
                "IMRL30.def", morale + 3, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!(iconWidgetDynamic + row * 70)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * 70)[curIcon], -1);
            curIcon++;

            iOffsetToMon = 0;
            for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                if (currHero->heroArmy.armies[item] != eCreatureNone
                        && currHero->heroArmy.numTroops[item] > 0) {
                    (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                        iOffsetToMon * 36 + 28, row * 116 + 101,
                        32, 32,
                        rowWidgetId + item + OVERVIEW_HERO_ARMY_FIRST_ID,
                        "cprsmall.def", currHero->heroArmy.armies[item] + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!(iconWidgetDynamic + row * 70)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * 70)[curIcon], -1);
                    curIcon++;

                    sprintf(gText, "%d", currHero->heroArmy.numTroops[item]);
                    (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                        iOffsetToMon * 36 + 39, row * 116 + 122,
                        20, 11, gText, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + item + OVERVIEW_HERO_ARMY_COUNT_FIRST_ID,
                        font::RIGHT_JUSTIFIED, 0, 8);
                    overWin->AddWidget(
                        (textWidgetDynamic + row * 70)[iCurText], -1);
                    iCurText++;
                    iOffsetToMon++;
                }
            }

            (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                398, row * 116 + 30, 32, 32,
                rowWidgetId + OVERVIEW_HERO_SPECIALTY_ID,
                "un32.def", currHero->id, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!(iconWidgetDynamic + row * 70)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * 70)[curIcon], -1);
            curIcon++;

            (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                352, row * 116 + 29, 32, 32,
                rowWidgetId + OVERVIEW_HERO_EXPERIENCE_ID,
                "pskil32.def", 4, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!(iconWidgetDynamic + row * 70)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * 70)[curIcon], -1);
            curIcon++;

            if (currHero->experience < 10000)
                sprintf(gText, "%d", currHero->experience);
            else
                sprintf(gText, "%dk", currHero->experience / 1000);
            (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                346, row * 116 + 49, 48, 20, gText, "tiny.fnt",
                font::PRIMARY, rowWidgetId + 190,
                font::CENTER_JUSTIFIED, 0, 8);
            overWin->AddWidget((textWidgetDynamic + row * 70)[iCurText], -1);
            iCurText++;

            (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                302, row * 116 + 29, 32, 32,
                rowWidgetId + OVERVIEW_HERO_MANA_ID,
                "pskil32.def", 5, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!(iconWidgetDynamic + row * 70)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * 70)[curIcon], -1);
            curIcon++;

            sprintf(gText, "%d/%d", currHero->mana,
                    currHero->GetMaxMana());
            (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                294, row * 116 + 49, 48, 20, gText, "tiny.fnt",
                font::PRIMARY, rowWidgetId + 192,
                font::CENTER_JUSTIFIED, 0, 8);
            overWin->AddWidget((textWidgetDynamic + row * 70)[iCurText], -1);
            iCurText++;

            for (item = 0; item < kNumSecSkillsPerHero; item++) {
                iLookup = currHero->GetNthSS(item);
                if (iLookup != -1) {
                    iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        item * 36 + 433, row * 116 + 29,
                        32, 32,
                        rowWidgetId + item + OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID,
                        "secsk32.def",
                        iLookup * 3
                            + currHero->get_secondary_skill(TSecondarySkill(iLookup)) + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!(iconWidgetDynamic + row * 70)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * 70)[curIcon], -1);
                    curIcon++;
                }
            }

            (textWidgetDynamic + row * 70)[iCurText] = new textWidget(
                294, row * 116 + 71, 93, 20, (*GameText)[GENERAL_TEXT_ARTIFACTS],
                "smalfont.fnt", font::PRIMARY, rowWidgetId + 139,
                font::CENTER_JUSTIFIED, 0, 8);
            overWin->AddWidget((textWidgetDynamic + row * 70)[iCurText], -1);
            iCurText++;

            type_artifact artifact;
            if (g_kingdomOverviewHeroArtifactPages[iHero]
                    == OVERVIEW_HERO_BACKPACK_PAGE) {
                item = 0;
                int backpackCount =
                    currHero->get_last_backpack_index() + 1;
                // Mac 0x135634 tests the eight-slot limit before the
                // backpack extent. Keep the native order.
                while (item < 8 && item < backpackCount) {
                    artifact = currHero->get_backpack(
                        (g_overviewBackpackStarts[iHero] + item)
                            % backpackCount);
                    iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        item * 48 + 316, row * 116 + 90,
                        44, 44,
                        rowWidgetId + item + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                        "artifact.def", artifact.type,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!iconWidgetDynamic[row * 70 + curIcon])
                        MemError();
                    overWin->AddWidget(
                        iconWidgetDynamic[row * 70 + curIcon], -1);

                    if (artifact.type == eArtifactNone)
                        overWin->WidgetClearStatus(
                            rowWidgetId + item + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                            widget::WIDGET_DRAWN);
                    curIcon++;
                    item++;
                }

                (buttonDynamic + row * 3)[curButton] = new button(
                    291, row * 116 + 90, 22, 46,
                    rowWidgetId + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID,
                    "hsbtns3.def", 0, 1, false, 0, 2);
                if (!(buttonDynamic + row * 3)[curButton])
                    MemError();
                overWin->AddWidget((buttonDynamic + row * 3)[curButton], -1);
                curButton++;

                (buttonDynamic + row * 3)[curButton] = new button(
                    697, row * 116 + 90, 22, 46,
                    rowWidgetId + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID,
                    "hsbtns5.def", 0, 1, false, 0, 2);
                if (!(buttonDynamic + row * 3)[curButton])
                    MemError();
                overWin->AddWidget((buttonDynamic + row * 3)[curButton], -1);
                curButton++;
            } else {
                for (item = 0; item < kNumArtifactSlots / 2; item++) {
                    int iSlot = (g_kingdomOverviewHeroArtifactPages[iHero]
                                * (kNumArtifactSlots / 2) + item)
                            % kNumArtifactSlots;
                    artifact = currHero->get_artifact(TArtifactSlot(iSlot));
                    (iconWidgetDynamic + row * 70)[curIcon] = new iconWidget(
                        item * 48 + 292, row * 116 + 90,
                        44, 44,
                        rowWidgetId + item + OVERVIEW_HERO_ARTIFACT_FIRST_ID,
                        "artifact.def", artifact.type,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!(iconWidgetDynamic + row * 70)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * 70)[curIcon], -1);
                    curIcon++;

                    if (artifact.type == eArtifactNone) {
                        message msg;
                        msg.id = MESSAGE_WIDGET;
                        msg.codeX = widget::WIDGET_CLEAR_STATUS;
                        msg.codeY = rowWidgetId + item
                            + OVERVIEW_HERO_ARTIFACT_FIRST_ID;
                        msg.extra = widget::WIDGET_DRAWN;
                        overWin->BroadcastMessage(msg);
                    }
                }
            }

            (textButtonDynamic + row * 3)[curTextButton] = new textButton(
                386, row * 116 + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_EQUIPPED_PAGE_ID,
                "OvButn3.def", (*GameText)[GENERAL_TEXT_EQUIPPED],
                "smalfont.fnt", 0, 1, false, 0, 2, font::HEADING);
            if (!(textButtonDynamic + row * 3)[curTextButton])
                MemError();
            overWin->AddWidget((textButtonDynamic + row * 3)[curTextButton], -1);
            curTextButton++;

            (textButtonDynamic + row * 3)[curTextButton] = new textButton(
                498, row * 116 + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID,
                "OvButn3.def", (*GameText)[GENERAL_TEXT_MISCELLANEOUS],
                "smalfont.fnt", 0, 1, false, 0, 2, font::HEADING);
            if (!(textButtonDynamic + row * 3)[curTextButton])
                MemError();
            overWin->AddWidget((textButtonDynamic + row * 3)[curTextButton], -1);
            curTextButton++;

            (textButtonDynamic + row * 3)[curTextButton] = new textButton(
                610, row * 116 + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_BACKPACK_PAGE_ID,
                "OvButn3.def", (*GameText)[GENERAL_TEXT_BACKPACK],
                "smalfont.fnt", 0, 1, false, 0, 2, font::HEADING);
            if (!(textButtonDynamic + row * 3)[curTextButton])
                MemError();
            overWin->AddWidget((textButtonDynamic + row * 3)[curTextButton], -1);
            curTextButton++;

            switch (g_kingdomOverviewHeroArtifactPages[giOverviewTop[0] + row]) {
            case OVERVIEW_HERO_EQUIPPED_PAGE:
                overWin->BroadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                    rowWidgetId + OVERVIEW_HERO_EQUIPPED_PAGE_ID,
                    widget::WIDGET_HIGHLIGHTED);
                break;
            case OVERVIEW_HERO_MISCELLANEOUS_PAGE:
                overWin->BroadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                    rowWidgetId + OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID,
                    widget::WIDGET_HIGHLIGHTED);
                break;
            case OVERVIEW_HERO_BACKPACK_PAGE:
                overWin->BroadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                    rowWidgetId + OVERVIEW_HERO_BACKPACK_PAGE_ID,
                    widget::WIDGET_HIGHLIGHTED);
                break;
            }
        }
    }

    if (bUpdate) {
        overWin->DrawWindow(false, 110, 999);
        gpWindowManager->UpdateScreen();
    }

}

// The DC name/locals and HoMM2 lineage give
// the source vocabulary; Complete changes the player fields, slider update,
// two-message protocol, per-mode title counts, and geometry.
VA(0x0051e330, 0x33A)
DC_ADDRESS(0x1069fc, 0x31a)
MAC_ADDRESS(0x135d54, 0x3d4)
DC_LOC(1170, 81)
void game::SetupNewOverviewType(int iWhichType, bool bUpdate)
{
    giOverviewType = iWhichType;
    iOverviewItems = giOverviewType == 0
        ? gpGame->GetLocalPlayer()->numHeroes
        : gpGame->GetLocalPlayer()->numTowns;

    if (giOverviewTop[giOverviewType] > iOverviewItems - 4)
        giOverviewTop[giOverviewType] = iOverviewItems - 4;
    if (giOverviewTop[giOverviewType] < 0)
        giOverviewTop[giOverviewType] = 0;

    if (giOverviewItems[giOverviewType] > 4) {
        g_kingdomScrollSlider->SetResolution(giOverviewItems[giOverviewType] - 3);
        g_kingdomScrollSlider->SetState(giOverviewTop[giOverviewType]);
    } else {
        g_kingdomScrollSlider->SetResolution(1);
    }

    // Dreamcast constructs this message after the slider branch; Complete
    // overwrites all eight fields before the first use.
    message msg;
    msg.codeY = 195 + (giOverviewType != 1);
    msg.qualifier = 0;
    msg.mouseX = 0;
    msg.mouseY = 0;
    msg.window = NULL;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.extra = widget::WIDGET_DIMMED;
    overWin->BroadcastMessage(msg);

    msg.codeY = 195 + (giOverviewType != 0);
    msg.codeX = widget::WIDGET_SET_STATUS;
    overWin->BroadcastMessage(msg);

    // DC names two-dimensional X/width tables.
    unsigned short titleXOffs[2][3] = {
        {28, 435, 459}, {28, 266, 499}
    };
    unsigned short titleWidths[2][3] = {
        {250, 287, 241}, {230, 213, 213}
    };

    for (int title = 0; title < 3; title++) {
        if (textWidgetTitle[title]) {
            overWin->RemoveWidget(textWidgetTitle[title]);
            delete textWidgetTitle[title];
            textWidgetTitle[title] = NULL;
        }
    }

    if (giOverviewType == 0) {
        for (int title = 0; title < 2; title++) {
            strcpy(gText, cOverviewText[title]);
            textWidgetTitle[title] = new textWidget(
                titleXOffs[giOverviewType][title], 3,
                titleWidths[giOverviewType][title], 20, gText,
                "medfont.fnt",
                font::PRIMARY, title + 110,
                font::CENTER_JUSTIFIED, 0, 8);
            overWin->AddWidget(textWidgetTitle[title], -1);
        }
    } else {
        for (int title = 0; title < 3; title++) {
            strcpy(gText, cOverviewText[title + 3]);
            textWidgetTitle[title] = new textWidget(
                titleXOffs[giOverviewType][title], 3,
                titleWidths[giOverviewType][title], 20, gText,
                DATA_COMPGEN(0x0065f2ec, overviewMedfontFnt, "medfont.fnt"),
                font::PRIMARY, title + 110,
                font::CENTER_JUSTIFIED, 0, 8);
            overWin->AddWidget(textWidgetTitle[title], -1);
        }
    }

    SetupDynamicStuff(0, 0);
    if (bUpdate)
        overWin->DrawWindow(bUpdate, 100, 999);
}

// Complete uses the incoming window receiver and its owned flaggable-item
// array; the Dreamcast free function operates on the global overview window.
// Original: UpdateFlaggableIcon.
VA(0x0051e670, 0x14D)
DC_ADDRESS(0x106d18, 0x7e)
MAC_ADDRESS(0x136128, 0x188)
OD_ADDRESS(0x5d8250, 0x16a)
DC_LOC(1254, 23)
void TOverviewWindow::UpdateFlaggableIcon(int i)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = i + OVERVIEW_FLAGGABLE_FIRST_ID;

    if (g_overviewItemTopIndex + i >= m_flaggableItems.size()) {
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        BroadcastMessage(msg);
        m_flaggableCountWidgets[i]->hide();
    } else {
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        BroadcastMessage(msg);

        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.extra = m_flaggableItems[g_overviewItemTopIndex + i].m_itemType;
        BroadcastMessage(msg);

        m_flaggableCountWidgets[i]->SetText(
            format_string(
                DATA_COMPGEN(0x006755b4, overviewFlaggableCountFormat, "%i"),
                m_flaggableItems[g_overviewItemTopIndex + i].m_count).c_str());
        m_flaggableCountWidgets[i]->show();
    }
}

// Complete refreshes seven items through this window; Dreamcast refreshes two
// through the global overview-window pointer.
// Complete uses the incoming window receiver and its owned flaggable-item
// array; the Dreamcast free function operates on the global overview window.
// Original: UpdateFlaggableIcons.
VA(0x0051e7c0, 0x2A)
DC_ADDRESS(0x106d98, 0x32)
MAC_ADDRESS(0x1362b0, 0x74)  // called by WindowHandler and DoFlaggableButtons
OD_ADDRESS(0x5d8420, 0x50)
DC_LOC(1279, 6)
void TOverviewWindow::UpdateFlaggableIcons()
{
    for (int i = 0; i < 7; ++i)
        UpdateFlaggableIcon(i);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

// Complete uses the incoming window receiver and its owned flaggable-item
// array; the Dreamcast free function operates on the global overview window.
// Original: DoFlaggableButtons.
VA(0x0051e7f0, 0xE0)
DC_ADDRESS(0x106dcc, 0xc2)
MAC_ADDRESS(0x136324, 0xc0)
OD_ADDRESS(0x5d8490, 0xd0)
DC_LOC(1287, 25)
void TOverviewWindow::DoFlaggableButtons(int which)
{
    switch (which) {
    case OVERVIEW_FLAGGABLE_HOME:
        g_overviewItemTopIndex = 0;
        break;
    case OVERVIEW_FLAGGABLE_PREVIOUS:
        if (g_overviewItemTopIndex > 0)
            --g_overviewItemTopIndex;
        break;
    case OVERVIEW_FLAGGABLE_NEXT:
        if (g_overviewItemTopIndex < m_flaggableItems.size() - 7)
            ++g_overviewItemTopIndex;
        break;
    case OVERVIEW_FLAGGABLE_END:
        if (g_overviewItemTopIndex < m_flaggableItems.size() - 7)
            g_overviewItemTopIndex = m_flaggableItems.size() - 7;
        break;
    }

    UpdateFlaggableIcons();
    gpWindowManager->UpdateScreen(731, 45, 66, 398);
}

// The five allocations are ten times the size the clear and teardown loops
// walk, so the source allocates for forty rows and only ever uses four.
// The four-row 70/2/3 geometry is the same one SetupDynamicStuff walks
// above.

// codeY 20..26 are the seven mine-count texts (one per resource, filled
// from the mine pool scan) and codeY 27 is the daily-income text; neither
// symbol stream names them.
// Residual (99.98): the mine walk's owner load addresses [esi + edi] where
// retail has [edi + esi] (same registers, begin in edi). Byte-flat: an int
// index; worse: the call on the comparison's left (99.95). Mac and Dreamcast
// read every field through a fresh subscript, as here.
// 2026-12-05 flat: the mine index declared at function scope, or with a
// zero initializer before or after `res`.
// 2026-12-06 (99.98%): one SIB operand order ([esi+edi] for retail's
// [edi+esi]) in the hero row's owner test. Static linkage for overWin or
// overviewBank makes it exact, but Dreamcast's Overview names both as
// externals, so that is symbol-table state and they stay external.
VA(0x0051e8d0, 0x57B)
DC_ADDRESS(0x106e90, 0x7d6)
MAC_ADDRESS(0x1363e4, 0x8cc)
DC_LOC(1314, 212)
void game::Overview()
{
    giOverviewReturnAction = -1;
    giOverviewReturnActionExtra = -1;

    message msg;
    msg.id = MESSAGE_WIDGET;

    gpAdvManager->TrimLoopingSounds(4);
    gpAdvManager->DemobilizeCurrHero(false, true);
    gpWindowManager->FadeScreen(1, 4, true);

    int titleSlot;
    MEMSET(textWidgetTitle, 0, sizeof(textWidgetTitle), titleSlot);

    textWidgetDynamic = new textWidget*[40 * 70];
    iconWidgetDynamic = new iconWidget*[40 * 70];
    bitmapBorderDynamic = new bitmapBorder*[40 * 70];
    buttonDynamic = new button*[40 * 2];
    textButtonDynamic = new textButton*[40 * 3];

    int row;
    int item;
    for (row = 0; row < 4; row++) {
        for (item = 0; item < 70; item++) {
            int slot = row * 70 + item;
            textWidgetDynamic[slot] = NULL;
            iconWidgetDynamic[slot] = NULL;
            bitmapBorderDynamic[slot] = NULL;
        }
        for (item = 0; item < 2; item++)
            buttonDynamic[row * 2 + item] = NULL;
        for (item = 0; item < 3; item++)
            textButtonDynamic[row * 3 + item] = NULL;
    }

    iLastDynamicType = -1;
    iLastDynamicTop = -1;

    giOverviewItems[0] = 0;
    for (int heroSlot = 0;
         heroSlot < gpGame->GetLocalPlayer()->numHeroes; heroSlot++) {
        g_overviewHeroesIds[giOverviewItems[0]] =
            gpGame->GetLocalPlayer()->heroes[heroSlot];
        giOverviewItems[0]++;
    }
    giOverviewItems[1] = gpGame->GetLocalPlayer()->numTowns;

    if (giOverviewItems[0] > 0) {
        memset(g_overviewBackpackStarts, 0, giOverviewItems[0]);
        memset(g_kingdomOverviewHeroArtifactPages, 0, giOverviewItems[0]);
    }

    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);

    overWin = new TOverviewWindow();
    if (!overWin)
        MemError();

    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    overWin->BroadcastMessage(msg);

    msg.codeY = 197;
    overWin->BroadcastMessage(msg);

    SetWinText(overWin, 9);

    overviewBank = new TResourceDisplay(overWin, true);
    overviewBank->Update(true, false);

    signed char res[NUM_RESOURCES];
    memset(res, 0, sizeof(res));

    for (unsigned mineIndex = 0; mineIndex < minePool.size(); mineIndex++) {
        if (minePool[mineIndex].playerOwner == gpGame->GetLocalPlayerGamePos()
                && !minePool[mineIndex].is_abandoned
                && minePool[mineIndex].type >= 0
                && minePool[mineIndex].type <= GOLD)
            res[minePool[mineIndex].type]++;
    }

    for (int resource = 0; resource < NUM_RESOURCES; resource++) {
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.extra = reinterpret_cast<int>(gText);
        sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                res[resource]);
        msg.codeY = resource + 20;
        overWin->BroadcastMessage(msg);
    }

    g_overviewItemTopIndex = 0;
    static_cast<TOverviewWindow*>(overWin)->UpdateFlaggableIcons();

    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 27;
    msg.extra = reinterpret_cast<int>(gText);
    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
            ComputeDailyGold(gpGame->GetLocalPlayerGamePos(), true));
    overWin->BroadcastMessage(msg);

    SetupNewOverviewType(giOverviewType, false);
    overWin->DoModal(true);
    gpWindowManager->FadeScreen(1, 4, true);

    for (row = 0; row < 4; row++) {
        for (item = 0; item < 70; item++) {
            int slot = row * 70 + item;
            delete textWidgetDynamic[slot];
            delete iconWidgetDynamic[slot];
            delete bitmapBorderDynamic[slot];
        }
        for (item = 0; item < 2; item++)
            delete buttonDynamic[row * 2 + item];
        for (item = 0; item < 3; item++)
            delete textButtonDynamic[row * 3 + item];
    }

    for (int title = 0; title < 3; title++) {
        if (textWidgetTitle[title]) {
            delete textWidgetTitle[title];
            textWidgetTitle[title] = NULL;
        }
    }

    delete overWin;
    overWin = NULL;
    if (overviewBank) {
        delete overviewBank;
        overviewBank = NULL;
    }

    delete[] textWidgetDynamic;
    textWidgetDynamic = NULL;
    delete[] iconWidgetDynamic;
    iconWidgetDynamic = NULL;
    delete[] bitmapBorderDynamic;
    bitmapBorderDynamic = NULL;
    delete[] buttonDynamic;
    buttonDynamic = NULL;
    delete[] textButtonDynamic;
    textButtonDynamic = NULL;
}

// The older two-page equipped-artifact refresh remains an ordinary helper.
// Complete's page buttons rebuild the overview (SetupNewOverviewType) because
// its third page contains the backpack; those callers do not use this path.
DC_ADDRESS(0x1077e8, 0x100)
DC_LOC(1562, 30)
static void UpdateArtifacts(int iSlot)
{
    int slotOff = iSlot * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID;
    int heroNumber = giOverviewTop[giOverviewType] + iSlot;
    hero* currHero = gpGame->GetHero(g_overviewHeroesIds[heroNumber]);
    message msg;
    type_artifact artifact;
    msg.id = MESSAGE_WIDGET;
    for (int i = 0; i < kNumArtifactSlots / 2; ++i) {
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = slotOff + OVERVIEW_HERO_ARTIFACT_FIRST_ID + i;
        artifact = currHero->get_artifact(TArtifactSlot(
            (g_kingdomOverviewHeroArtifactPages[heroNumber] * (kNumArtifactSlots / 2)
                + i) % kNumArtifactSlots));
        msg.extra = artifact.type;
        overWin->BroadcastMessage(msg);
        msg.codeX = artifact.type == eArtifactNone
            ? widget::WIDGET_CLEAR_STATUS : widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        overWin->BroadcastMessage(msg);
    }
    overWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    overWin->DrawWindow(false, slotOff + OVERVIEW_HERO_ARTIFACT_FIRST_ID,
                          slotOff + OVERVIEW_HERO_ARTIFACT_FIRST_ID + 8);
    gpWindowManager->UpdateScreen(293, iSlot * 116 + 91, 428, 46);
}

// Mac and older DC place these retained helpers before backpack scrolling.
VA(0x00522470, 0x15E)
DC_ADDRESS(0x107668, 0x180)
MAC_ADDRESS(0x136cb0, 0x1cc)
DC_LOC(1528, 32)
static void UpdateBackpack(int iSlot)
{
    int i = 0;
    int iSlotOff = iSlot * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID;
    int heroNumber = giOverviewTop[giOverviewType] + iSlot;
    hero* currHero = gpGame->GetHero(g_overviewHeroesIds[heroNumber]);
    int backpackCount = currHero->get_last_backpack_index() + 1;
    type_artifact artifact;
    // DC 0x1076c4 calls the default message constructor.
    message msg;

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;

    while (i < 8 && i < backpackCount) {
        msg.codeY = iSlotOff + i + OVERVIEW_HERO_BACKPACK_FIRST_ID;
        artifact = currHero->get_backpack(
            (g_overviewBackpackStarts[heroNumber] + i) % backpackCount);
        msg.extra = artifact.type;
        overWin->BroadcastMessage(msg);

        if (artifact.type == eArtifactNone)
            overWin->WidgetClearStatus(
                iSlotOff + i + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                widget::WIDGET_DRAWN);
        else
            overWin->WidgetSetStatus(
                iSlotOff + i + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                widget::WIDGET_DRAWN);
        i++;
    }

    overWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                          heroWindow::MAX_WIDGET_ID);
    overWin->DrawWindow(false, iSlotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                          iSlotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID + 7);
    gpWindowManager->UpdateScreen(293, iSlot * 116 + 91, 428, 46);
}

// Complete retains this body even though its same-TU callers inline it;
// Dreamcast labels the older body static.
VA(0x005225d0, 0x55)
DC_ADDRESS(0x1078e8, 0x8c)
MAC_ADDRESS(0x136e7c, 0x90)
OD_ADDRESS(0x5da240, 0x57)
DC_LOC(1597, 8)
static long get_last_backpack_index(long hero_number)
{
    if (hero_number >= gpGame->GetLocalPlayer()->numHeroes)
        return 0;
    int heroId = gpGame->GetLocalPlayer()->heroes[hero_number];
    hero* currHero = gpGame->GetHero(heroId);
    return currHero->get_last_backpack_index();
}

// Dreamcast proves these as two ordinary static source helpers, each with the
// selected hero index, one backpack-bound query and one conditional refresh.
// TOverviewWindow::WindowHandler expands them exactly once the /Od SoD 3.1
// shapes are all in: get_last_backpack_index holds the hero id in a local
// (0x5da240) and the handler's two page-select arms start with
// `if (rightMouse) break;` (0x5dd3f0). Either alone scores lower (97.69,
// 95.77 against 98.29 without both); together the handler is exact.
// Complete emits no standalone copies: VC6 expands every call below, while
// independently choosing whether to expand get_last_backpack_index within
// each expansion.
DC_ADDRESS(0x107974, 0x42)
MAC_ADDRESS(0x136f0c, 0x84)
DC_LOC(1612, 12)
static void increment_backpack_start(long slot)
{
    long heroNumber = giOverviewTop[giOverviewType] + slot;
    long backpackCount = get_last_backpack_index(heroNumber) + 1;
    if (backpackCount > 8) {
        g_overviewBackpackStarts[heroNumber] =
            (g_overviewBackpackStarts[heroNumber] + 1) % backpackCount;
        UpdateBackpack(slot);
    }
}

DC_ADDRESS(0x1079b8, 0x42)
MAC_ADDRESS(0x136f90, 0x84)
DC_LOC(1629, 12)
static void decrement_backpack_start(long slot)
{
    long heroNumber = giOverviewTop[giOverviewType] + slot;
    long lastBackpackIndex = get_last_backpack_index(heroNumber);
    if (lastBackpackIndex > 8) {
        g_overviewBackpackStarts[heroNumber] =
            (g_overviewBackpackStarts[heroNumber] + lastBackpackIndex - 1)
            % lastBackpackIndex;
        UpdateBackpack(slot);
    }
}

// Dreamcast proves this helper boundary, its
// const-reference artifact parameter and the block-scoped spellbook window.
// Complete emits no standalone body: VC6 expands both calls below, preserving
// the helper while producing the two retail constructor/dialog/destructor
// sequences. Open-coding either site is the negative source-shape control.
DC_ADDRESS(0x1079fc, 0x94)
MAC_ADDRESS(0x137014, 0xe8)
DC_LOC(1647, 13)
static void show_artifact(hero* currHero,
                                 const type_artifact& artifact,
                                 bool right_mouse)
{
    if (artifact.type == eArtifactSpellbook) {
        TSpellbookWindow spell_book_window(
            *currHero, NULL, TSpellbookWindow::eContextNeither,
            currHero->get_special_terrain());
        spell_book_window.DoModal(false);
    } else if (artifact.type != eArtifactNone) {
        NormalDialog(
            artifact.get_description().c_str(),
            right_mouse ? NORMAL_DIALOG_POPUP
                        : NORMAL_DIALOG_DEFAULT,
            -1, 28, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

// Dreamcast proves the signature, sole named
// local, helper boundaries, case order and nested scopes. Complete proves the
// widened four-row id bands, the two hero-army presentations, backpack and
// equipped-artifact rules, the added experience/mana/specialty cases, the
// split visiting/garrison town cases, and the summoning-portal recruit pair.
VA(0x0051ee50, 0xBD0)
DC_ADDRESS(0x107a90, 0xa10)
MAC_ADDRESS(0x1370fc, 0xd90)  // exhaustive body/caller identity
DC_LOC(1663, 344)
int game::ProcessIconSelect(int codeY, bool bRightMouse)
{
    int iSlot;
    int selectedIndex;

    if (codeY >= OVERVIEW_ROW_FIRST_ID && codeY <= 999) {
        iSlot = (codeY - OVERVIEW_ROW_FIRST_ID) / OVERVIEW_ROW_STRIDE;
        // Quirk: `>` admits the row one past the last item (DoRollover has
        // the same guard); harmless, as SetupDynamicStuff builds no widget
        // in that row.
        if (giOverviewTop[giOverviewType] + iSlot > giOverviewItems[giOverviewType])
            return 0;
        codeY = (codeY - OVERVIEW_ROW_FIRST_ID) % OVERVIEW_ROW_STRIDE;
        selectedIndex = giOverviewTop[giOverviewType] + iSlot;

        if (giOverviewType == 0) {
            // Complete preserves the combined hero index separately from
            // Dreamcast's quotient iSlot.  Negative control: mutating iSlot
            // in this arm reaches 96.76% but emits four retail-absent
            // NormalDialog calls and a 119th CFG block.
            hero* currHero = GetHero(g_overviewHeroesIds[selectedIndex]);

            switch (codeY) {
            case OVERVIEW_HERO_EQUIPPED_PAGE_ID:
                if (bRightMouse)
                    NormalDialog(cOverviewText[8],
                                 NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                                 -1, 0, -1, 0, -1, 0);
                break;
            case OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID:
                if (bRightMouse)
                    NormalDialog(cOverviewText[9],
                                 NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                                 -1, 0, -1, 0, -1, 0);
                break;
            case OVERVIEW_HERO_BACKPACK_PAGE_ID:
                if (bRightMouse)
                    NormalDialog(cOverviewText[10],
                                 NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                                 -1, 0, -1, 0, -1, 0);
                break;

            case OVERVIEW_HERO_VIEW_ICON_ID:
            case OVERVIEW_HERO_VIEW_NAME_ID:
                HeroView(g_overviewHeroesIds[selectedIndex], 1, 1, false);
                SetupDynamicStuff(0, 1);
                overWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                      heroWindow::MAX_WIDGET_ID);
                gpWindowManager->UpdateScreen();
                break;

            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 1:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 2:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 3:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 4:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 5:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 6:
                codeY -= 7;
            case OVERVIEW_HERO_ARMY_FIRST_ID:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 1:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 2:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 3:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 4:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 5:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 6: {
                int armySlot = codeY - OVERVIEW_HERO_ARMY_FIRST_ID;
                gpGame->ViewArmy(currHero->heroArmy, armySlot, currHero, NULL,
                                 119, 20,
                                 currHero->heroArmy.GetNumArmies() > 1,
                                 bRightMouse);
                if (!bRightMouse)
                    SetupDynamicStuff(1, 1);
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
                int skill = currHero->GetNthSS(
                    codeY - OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID);
                int frame = skill * 3
                    + currHero->get_secondary_skill(TSecondarySkill(skill)) + 2;
                NormalDialog(
                    akSSkillTraits[skill].m_levelDescriptions[
                        currHero->get_secondary_skill(TSecondarySkill(skill)) - 1],
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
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
                        * g_kingdomOverviewHeroArtifactPages[selectedIndex];
                int artifactSlot = pagedSlot % kNumArtifactSlots;
                show_artifact(currHero,
                             currHero->get_artifact(TArtifactSlot(artifactSlot)),
                             bRightMouse);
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
                int backpackCount =
                    get_last_backpack_index(selectedIndex) + 1;
                if (!backpackCount)
                    break;
                show_artifact(
                    currHero,
                    currHero->get_backpack(
                        (g_overviewBackpackStarts[selectedIndex]
                         + codeY - OVERVIEW_HERO_BACKPACK_FIRST_ID)
                        % backpackCount),
                    bRightMouse);
                break;
            }

            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 1:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 2:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 3:
                NormalDialog(
                    gStatDesc[codeY - OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID],
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                    -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;

            case OVERVIEW_HERO_MORALE_ID:
                gpGame->ShowMoraleInfo(
                    currHero,
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                break;
            case OVERVIEW_HERO_LUCK_ID:
                gpGame->ShowLuckInfo(
                    currHero,
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                break;

            case OVERVIEW_HERO_EXPERIENCE_ID: {
                int level = currHero->Level;
                // DC overview.cpp:1801 calls the text resource indexer here.
                sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_EXPERIENCE_DETAILS_FORMAT], level,
                        hero::GetExperience(level + 1),
                        currHero->experience);
                NormalDialog(
                    gText,
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                    -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }

            case OVERVIEW_HERO_MANA_ID:
                sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_SPELL_POINTS_DETAILS_FORMAT], currHero->name,
                        currHero->mana, currHero->GetMaxMana());
                NormalDialog(
                    gText,
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                    -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;

            case OVERVIEW_HERO_SPECIALTY_ID:
                strcpy(gText,
                       akHeroSpecificAbilities[currHero->id].m_longText);
                NormalDialog(
                    gText,
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                    -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }
        }

        if (giOverviewType == 1) {
            town* currTown = GetTown(gpGame->GetLocalPlayer()->towns[
                giOverviewTop[giOverviewType] + iSlot]);

            switch (codeY) {
            case OVERVIEW_TOWN_EXIT_ID:
                giOverviewReturnAction = 2;
                giOverviewReturnActionExtra =
                    gpGame->GetLocalPlayer()->towns[
                        giOverviewTop[giOverviewType] + iSlot];
                return 1;

            case OVERVIEW_TOWN_VISITING_HERO_ID:
            case OVERVIEW_TOWN_VISITING_HERO_UNUSED_ID: {
                if (currTown->occupyingHero == -1)
                    break;
                giOverviewReturnActionExtra = currTown->occupyingHero;
                // Complete passes the occupied-town pointer bits through
                // HeroView's full-width no-dismiss slot. Keeping PtrToLong
                // inside the argument is load-bearing: VC6 pushes the two
                // trailing arguments before expanding GetOccupiedTown.
                HeroView(
                    giOverviewReturnActionExtra,
                    PtrToLong(gpGame->GetHero(giOverviewReturnActionExtra)
                                  ->GetOccupiedTown()),
                    1, false);
                SetupDynamicStuff(0, 1);
                overWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                      heroWindow::MAX_WIDGET_ID);
                gpWindowManager->UpdateScreen();
                break;
            }

            case OVERVIEW_TOWN_GARRISON_HERO_ID: {
                if (currTown->garrisonHero == -1)
                    break;
                giOverviewReturnActionExtra = currTown->garrisonHero;
                HeroView(
                    giOverviewReturnActionExtra,
                    PtrToLong(gpGame->GetHero(giOverviewReturnActionExtra)
                                  ->GetOccupiedTown()),
                    1, false);
                SetupDynamicStuff(0, 1);
                overWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                      heroWindow::MAX_WIDGET_ID);
                gpWindowManager->UpdateScreen();
                break;
            }

            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 1:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 2:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 3:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 4:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 5:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 6:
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
                hero* garrison = gpGame->GetHero(currTown->garrisonHero);
                gpGame->ViewArmy(
                    currTown->get_army(),
                    armySlot, NULL, currTown, 119, 20,
                    !garrison || garrison->heroArmy.GetNumArmies() > 1,
                    bRightMouse);
                if (!bRightMouse)
                    SetupDynamicStuff(1, 1);
                break;
            }

            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 1:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 2:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 3:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 4:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 5:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 6:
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
                gpGame->ViewArmy(
                    gpGame->GetHero(currTown->occupyingHero)->heroArmy,
                    armySlot, NULL, currTown, 119, 20, true, bRightMouse);
                if (!bRightMouse)
                    SetupDynamicStuff(1, 1);
                break;
            }

            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 1:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 2:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 3:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 4:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 5:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 6:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 7:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 8:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 9:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 10:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 11:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 12:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 13:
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
                if (bRightMouse) {
                    QuickViewRecruit(currTown, dwelling);
                } else {
                    recruitUnit* recruit =
                        new recruitUnit(currTown, dwelling, 0);
                    if (!recruit)
                        MemError();
                    gpExec->DoDialog(recruit);
                    delete recruit;
                    overviewBank->Update(true, false);
                    SetupDynamicStuff(1, 1);
                }
                break;
            }

            case OVERVIEW_TOWN_SUMMONING_PORTAL_ICON_ID:
            case OVERVIEW_TOWN_SUMMONING_PORTAL_TEXT_ID:
                if (bRightMouse) {
                    QuickViewRecruit(currTown->summoningType,
                                     &currTown->summoningPopulation);
                } else {
                    recruitUnit* recruit = new recruitUnit(
                        &currTown->get_army(),
                        true, currTown->summoningType,
                        &currTown->summoningPopulation,
                        eCreatureNone, NULL, eCreatureNone, NULL,
                        eCreatureNone, NULL);
                    if (!recruit)
                        MemError();
                    gpExec->DoDialog(recruit);
                    delete recruit;
                    overviewBank->Update(true, false);
                    SetupDynamicStuff(1, 1);
                }
                break;
            }
        }
    } else {
        switch (codeY) {
        case OVERVIEW_SELECT_HEROES_ID:
            if (bRightMouse)
                NormalDialog(cOverviewText[6],
                             NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;
        case OVERVIEW_SELECT_TOWNS_ID:
            if (bRightMouse)
                NormalDialog(cOverviewText[7],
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
            strcpy(gText,
                   gAdventureWindowHelp[
                       g_overviewHelpIds[codeY - OVERVIEW_HELP_FIRST_ID]].RightClick);
            if (bRightMouse)
                NormalDialog(gText, NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            else
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            break;

        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 1:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 2:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 3:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 4:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 5:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 6:
            strcpy(gText,
                   gAdventureWindowHelp[
                       g_overviewHelpIds[
                           codeY - OVERVIEW_HELP_SECOND_BAND_FIRST_ID]].RightClick);
            if (bRightMouse)
                NormalDialog(gText, NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            else
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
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
OD_ADDRESS(0x5da3f0, 0x2e)
DC_LOC(2010, 4)
void OverviewSliderCallback(int state, heroWindow* parent_window)
{
    giOverviewTop[giOverviewType] = state;
    gpGame->SetupDynamicStuff(1, 0);
}

// Dreamcast supplies the original 43-statement constructor shape: reserve the
// widget vector, construct each fixed widget in source order, add the complete
// vector to the window, and set the ready byte. Complete corroborates that
// entire prefix and adds the four ownership/counting passes at the tail. The
// retail operator-new state sequence, constructor arguments, string relocs,
// vtable store, exact following destructor and address-taken slider callback
// jointly fix this identity and extent.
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
DC_LOC(2017, 67)
TOverviewWindow::TOverviewWindow()
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    Widgets.reserve(100);

    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, 0, "OvCast.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(
        22, 4, 702, 20, 197, "OvTitle.pcx", 0x800));
    Widgets.push_back(new iconWidget(
        23, 25, 701, 113, 201, "OVSlot.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    // Complete widens the single Dreamcast overview slot into four stacked
    // rows; the repeated 116-pixel y stride and 200-id stride are explicit in
    // the retail constructor's next three operator-new/ctor/insert groups.
    Widgets.push_back(new iconWidget(
        23, 141, 701, 113, 401, "OVSlot.def", 1, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        23, 257, 701, 113, 601, "OVSlot.def", 2, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        23, 373, 701, 113, 801, "OVSlot.def", 3, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new bitmapBorder(
        731, 45, 66, 398, 39, "FlagBack.pcx", 0x800));

    int i;
    textWidget* countWidget;
    for (i = 0; i < 7; ++i) {
        Widgets.push_back(new iconWidget(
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
        Widgets.push_back(countWidget);
    }

    // Seven resource icons, one per resource: retail 0x51fd4f is the
    // seventh, the gold column at x=500 (frame 6), before the eight count
    // labels below.
    Widgets.push_back(new iconWidget(
        20, 494, 68, 54, OVERVIEW_MINE_FIRST_ID, "OvMines.def", 0,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        100, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 1, "OvMines.def", 1,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        180, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 2, "OvMines.def", 2,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        260, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 3, "OvMines.def", 3,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        340, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 4, "OvMines.def", 4,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        420, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 5, "OvMines.def", 5,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        500, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 6, "OvMines.def", 6,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(
        20, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 20,
        font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        100, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 21,
        font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        180, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 22,
        font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        260, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 23,
        font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        340, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 24,
        font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        420, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 25,
        font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        500, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 26,
        font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        590, 539, 126, 20, NULL, "smalfont.fnt", font::PRIMARY, 27,
        font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(
        new border(590, 505, 126, 57, OVERVIEW_DAILY_INCOME_ID, 1));
    Widgets.push_back(new bitmapBorder(
        9, 555, 730, 19, 36, "TStatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(
        9, 556, 730, 18, NULL, "smalfont.fnt", font::PRIMARY, 37,
        font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new button(
        733, 4, 61, 18, OVERVIEW_FLAGGABLE_HOME_ID, "OvButn4.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(
        733, 466, 61, 18, OVERVIEW_FLAGGABLE_END_ID, "OvButn4.def",
        2, 3, false, 0, 2));
    Widgets.push_back(new button(
        733, 24, 61, 18, OVERVIEW_FLAGGABLE_PREVIOUS_ID, "OvButn4.def",
        4, 5, false, 0, 2));
    Widgets.push_back(new button(
        733, 446, 61, 18, OVERVIEW_FLAGGABLE_NEXT_ID, "OvButn4.def",
        6, 7, false, 0, 2));

    g_kingdomScrollSlider = new slider(
        4, 4, 16, 482, 10, 2, OverviewSliderCallback,
        slider::BROWN, 4, false);
    Widgets.push_back(g_kingdomScrollSlider);

    Widgets.push_back(new button(
        748, 493, 48, 32, OVERVIEW_SELECT_HEROES_ID, "OvButn1.def",
        0, 1, false, 35, 2));
    Widgets.push_back(new button(
        748, 528, 48, 32, OVERVIEW_SELECT_TOWNS_ID, "OvButn6.def",
        0, 1, false, KEYCODE_T, 2));
    Widgets.push_back(new button(
        748, 563, 48, 32, DIALOG_RETURN_CLOSE, "OvButn1.def",
        3, 4, true, KEYCODE_ENTER, 2));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    int localPlayer = gpGame->GetLocalPlayerGamePos();

    for (i = 0; i < gpGame->minePool.size(); ++i) {
        if (gpGame->minePool[i].playerOwner == localPlayer) {
            if (gpGame->minePool[i].is_abandoned) {
                addFlaggableItem('U');
            } else if (gpGame->minePool[i].type == mine::MINE_TYPE_LIGHTHOUSE) {
                addFlaggableItem('R');
            }
        }
    }

    for (i = 0; i < gpGame->generatorPool.size(); ++i) {
        if (gpGame->generatorPool[i].get_owner() == localPlayer) {
            // Retail bug: `=` for `==` stores CREATURE_GENERATOR_1 into the
            // record and always takes the first arm, so the two-case switch
            // never runs on Windows.
            //
            // Evidence: retail stores 0x11 (`mov byte ptr [eax],0x11`,
            // 0x5208e0). The switch has to stay in the source: written as the
            // store and an unconditional add the constructor drops from 100% to
            // 96.14% (the dead arm feeds VC6's /Ob2 inline decisions above).
            // Mac 0x139bac compares the class byte with 0x11.
#ifdef HOMM3_TARGET_MAC
            if (gpGame->generatorPool[i].genClass == CREATURE_GENERATOR_1)
#else
            if (gpGame->generatorPool[i].genClass = CREATURE_GENERATOR_1)
#endif
            {
                addFlaggableItem(gpGame->generatorPool[i].genType);
            } else {
                switch (gpGame->generatorPool[i].genType) {
                case CREATURE_GENERATOR_4_ELEMENTAL_CONFLUX:
                    addFlaggableItem('P');
                    break;
                case CREATURE_GENERATOR_4_GOLEM_FACTORY:
                    addFlaggableItem('Q');
                    break;
                }
            }
        }
    }

    for (i = 0; i < gpGame->garrisonPool.size(); ++i) {
        if (gpGame->garrisonPool[i].playerOwner == localPlayer) {
            // The SoD 3.1 /Od constructor tests the world map's cell
            // directly, with no local (0x5da430); written so, Complete's
            // constructor drops to 98.99%.
            NewmapCell* cell = gpGame->worldMap.cell(
                gpGame->garrisonPool[i].mapX, gpGame->garrisonPool[i].mapY,
                gpGame->garrisonPool[i].mapZ);
            if (cell->objectIndex == 0) {
                addFlaggableItem('S');
            } else {
                addFlaggableItem('T');
            }
        }
    }

    playerData& player = gpGame->player[localPlayer];
    for (i = 0; i < player.shipyards.size(); ++i) {
        addFlaggableItem('W');
    }
}

VA_COMPGEN(0x00520d60, 0x21, SCALAR_DELETING_DTOR, TOverviewWindow)

// The vector's widgets are deleted without clearing it, unlike
// delete_widgets().
VA(0x00520d90, 0x9C)
DC_ADDRESS(0x108f74, 0x68)
MAC_ADDRESS(0x139e00, 0xe4)
OD_ADDRESS(0x5dbf90, 0xc6)
DC_LOC(2086, 8)
TOverviewWindow::~TOverviewWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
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
DC_ADDRESS(0x108fdc, 0x50)
DC_LOC(2096, 5)
void TOverviewWindow::ClearButtons(int slot)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                     slot + OVERVIEW_HERO_EQUIPPED_PAGE_ID,
                     widget::WIDGET_HIGHLIGHTED);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                     slot + OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID,
                     widget::WIDGET_HIGHLIGHTED);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                     slot + OVERVIEW_HERO_BACKPACK_PAGE_ID,
                     widget::WIDGET_HIGHLIGHTED);
}

// Dreamcast proves this private helper, the message local, its constructor,
// the four assignments and the final BroadcastMessage/DrawWindow pair.
// Complete retains precisely that sequence at the tail of DoRollover, but
// VC6 /Ob2 folds the helper body into its only caller.
DC_ADDRESS(0x10902c, 0x40)
MAC_ADDRESS(0x139f84, 0x94)
DC_LOC(2103, 10)
void TOverviewWindow::UpdateRollover(char* cText)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 37;
    msg.extra = reinterpret_cast<int>(cText);
    overWin->BroadcastMessage(msg);

    overWin->DrawWindow(true, 36, 37);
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
VA(0x00520e30, 0xB2C)
DC_ADDRESS(0x10906c, 0x90e)
MAC_ADDRESS(0x13a018, 0xc18)  // vtable/caller/order-map + exhaustive body
DC_LOC(2115, 429)
void TOverviewWindow::DoRollover(int codeY)
{
    if (codeY >= OVERVIEW_ROW_FIRST_ID && codeY <= 999) {
        // Keep the quotient and page top separate, as retained in Mac.
        // Initializing the page top first recovers the Windows slot lifetime.
        int iSlot;
        int top;
        iSlot = (codeY - OVERVIEW_ROW_FIRST_ID) / OVERVIEW_ROW_STRIDE;
        if (giOverviewTop[giOverviewType] + iSlot
                > giOverviewItems[giOverviewType])
            return;
        top = giOverviewTop[giOverviewType] + iSlot;
        codeY = (codeY - OVERVIEW_ROW_FIRST_ID) % OVERVIEW_ROW_STRIDE;

        if (giOverviewType == 0) {
            hero* currHero = gpGame->GetHero(
                g_overviewHeroesIds[top]);

            switch (codeY) {
            case OVERVIEW_HERO_EQUIPPED_PAGE_ID:
                strcpy(gText, cOverviewText[13]);
                break;
            case OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID:
                strcpy(gText, cOverviewText[14]);
                break;
            case OVERVIEW_HERO_BACKPACK_PAGE_ID:
                strcpy(gText, cOverviewText[15]);
                break;

            case OVERVIEW_HERO_VIEW_ICON_ID:
            case OVERVIEW_HERO_VIEW_NAME_ID:
                sprintf(gText,
                        (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                        currHero->name, currHero->getClassName());
                break;

            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 1:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 2:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 3:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 4:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 5:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 6:
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(currHero->heroArmy.armies[
                            codeY - OVERVIEW_HERO_ARMY_COUNT_FIRST_ID],
                                    2));
                break;

            case OVERVIEW_HERO_ARMY_FIRST_ID:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 1:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 2:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 3:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 4:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 5:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 6:
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(currHero->heroArmy.armies[
                                        codeY - OVERVIEW_HERO_ARMY_FIRST_ID],
                                    2));
                break;

            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 1:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 2:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 3:
                sprintf(gText, cHeroScreen[1],
                        gStatNames[
                            codeY - OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID]);
                break;

            case OVERVIEW_HERO_MORALE_ID:
                if (currHero->GetMorale(NULL, false, true) > 0)
                    sprintf(gText, cHeroScreen[3]);
                else if (currHero->GetMorale(NULL, false, true) == 0)
                    sprintf(gText, cHeroScreen[4]);
                else
                    sprintf(gText, cHeroScreen[5]);
                break;

            case OVERVIEW_HERO_LUCK_ID:
                if (currHero->GetLuck(NULL, false, true) > 0)
                    sprintf(gText, cHeroScreen[6]);
                else if (currHero->GetLuck(NULL, false, true) == 0)
                    sprintf(gText, cHeroScreen[7]);
                else
                    sprintf(gText, cHeroScreen[8]);
                break;

            case OVERVIEW_HERO_SPECIALTY_ID:
                sprintf(gText, cHeroScreen[27]);
                break;
            case OVERVIEW_HERO_EXPERIENCE_ID:
                sprintf(gText, cHeroScreen[9]);
                break;
            case OVERVIEW_HERO_MANA_ID:
                sprintf(gText, cHeroScreen[22]);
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
                if (nth < currHero->numSSs) {
                    int skill = currHero->GetNthSS(nth);
                    sprintf(gText, cHeroScreen[21],
                            gSecondarySkillLevels[
                                currHero->get_secondary_skill(TSecondarySkill(skill)) - 1],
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
                currHero->get_artifact(TArtifactSlot(
                    (codeY - OVERVIEW_HERO_ARTIFACT_FIRST_ID
                     + kNumArtifactSlots / 2 * g_kingdomOverviewHeroArtifactPages[
                         top]) % kNumArtifactSlots))
                    .get_rollover_text(gText);
                break;

            case OVERVIEW_HERO_BACKPACK_FIRST_ID:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 1:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 2:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 3:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 4:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 5:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 6:
            case OVERVIEW_HERO_BACKPACK_FIRST_ID + 7: {
                int backpackCount =
                    get_last_backpack_index(
                        top) + 1;
                if (!backpackCount) {
                    strcpy(gText, "");
                    break;
                }
                currHero->get_backpack(
                    (g_overviewBackpackStarts[
                         top] + codeY
                     - OVERVIEW_HERO_BACKPACK_FIRST_ID)
                    % backpackCount).get_rollover_text(gText);
                break;
            }

            default:
                strcpy(gText, "");
                break;
            }
        } else {
            town* currTown = gpGame->GetTown(
                gpGame->GetLocalPlayer()->towns[
                    giOverviewTop[giOverviewType] + iSlot]);
            strcpy(gText, "");

            switch (codeY) {
            case OVERVIEW_TOWN_VISITING_HERO_ID:
            case OVERVIEW_TOWN_VISITING_HERO_UNUSED_ID:
                if (currTown->occupyingHero < 0)
                    break;
                {
                    hero* currHero =
                        gpGame->GetHero(currTown->occupyingHero);
                    sprintf(gText,
                            (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                            currHero->name,
                            currHero->getClassName());
                }
                break;

            case OVERVIEW_TOWN_GARRISON_HERO_ID:
                if (currTown->garrisonHero < 0)
                    break;
                {
                    hero* currHero =
                        gpGame->GetHero(currTown->garrisonHero);
                    sprintf(gText,
                            (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                            currHero->name,
                            currHero->getClassName());
                }
                break;

            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 1:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 2:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 3:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 4:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 5:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 6:
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(currTown->get_army().armies[
                            codeY
                            - OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID],
                                    2));
                break;

            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 1:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 2:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 3:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 4:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 5:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 6:
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(currTown->get_army().armies[
                            codeY - OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID],
                                    2));
                break;

            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 1:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 2:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 3:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 4:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 5:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 6:
                if (currTown->occupyingHero < 0)
                    break;
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(
                            gpGame->GetHero(currTown->occupyingHero)
                                ->heroArmy.armies[
                                    codeY
                                    - OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID],
                            2));
                break;

            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 1:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 2:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 3:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 4:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 5:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 6:
                if (currTown->occupyingHero < 0)
                    break;
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(
                            gpGame->GetHero(currTown->occupyingHero)
                                ->heroArmy.armies[
                                    codeY
                                    - OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID],
                            2));
                break;

            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 1:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 2:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 3:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 4:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 5:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 6:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 7:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 8:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 9:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 10:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 11:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 12:
            case OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID + 13:
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(gDwellingType[currTown->townType][codeY - OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID], 1));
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
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(gDwellingType[currTown->townType][codeY - OVERVIEW_TOWN_RECRUIT_FIRST_ID], 1));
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
                sprintf(gText, (*GameText)[GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT],
                        GetArmyName(gDwellingType[currTown->townType][codeY - OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID], 1));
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
                sprintf(gText, (*GameText)[GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT],
                        GetArmyName(gDwellingType[currTown->townType][codeY - OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID], 1));
                break;

            case OVERVIEW_TOWN_SUMMONING_GROWTH_ICON_ID:
            case OVERVIEW_TOWN_SUMMONING_GROWTH_TEXT_ID:
                sprintf(gText, (*GameText)[GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT],
                        GetArmyName(currTown->summoningType, 1));
                break;

            case OVERVIEW_TOWN_SUMMONING_PORTAL_ICON_ID:
            case OVERVIEW_TOWN_SUMMONING_PORTAL_TEXT_ID:
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(currTown->summoningType, 1));
                break;

            default:
                strcpy(gText, "");
                break;
            }
        }
    } else {
        switch (codeY) {
        case OVERVIEW_SELECT_HEROES_ID:
            strcpy(gText, cOverviewText[11]);
            break;
        case OVERVIEW_SELECT_TOWNS_ID:
            strcpy(gText, cOverviewText[12]);
            break;

        case OVERVIEW_MINE_FIRST_ID:
        case OVERVIEW_MINE_FIRST_ID + 1:
        case OVERVIEW_MINE_FIRST_ID + 2:
        case OVERVIEW_MINE_FIRST_ID + 3:
        case OVERVIEW_MINE_FIRST_ID + 4:
        case OVERVIEW_MINE_FIRST_ID + 5:
        case OVERVIEW_MINE_FIRST_ID + 6:
            strcpy(gText,
                   gMineDescriptions[codeY - OVERVIEW_MINE_FIRST_ID]);
            break;

        case OVERVIEW_FLAGGABLE_FIRST_ID:
        case OVERVIEW_FLAGGABLE_FIRST_ID + 1:
        case OVERVIEW_FLAGGABLE_FIRST_ID + 2:
        case OVERVIEW_FLAGGABLE_FIRST_ID + 3:
        case OVERVIEW_FLAGGABLE_FIRST_ID + 4:
        case OVERVIEW_FLAGGABLE_FIRST_ID + 5:
        case OVERVIEW_FLAGGABLE_FIRST_ID + 6: {
            unsigned item = g_overviewItemTopIndex + codeY
                            - OVERVIEW_FLAGGABLE_FIRST_ID;
            if (item < m_flaggableItems.size()) {
                int itemType = m_flaggableItems[item].m_itemType;
                if (itemType < 80) {
                    strcpy(gText,
                           akCreatureTypeTraits[
                               gCreatureGenerator1Types[itemType]]
                               .m_plural_name);
                } else {
                    // Mac 0x13ab20 and Windows 0x521614 put lighthouse
                    // before the two creature-generator label arms.
                    switch (itemType) {
                    case 'R':
                        strcpy(gText, gSpecialBuildingNames[0][0]);
                        break;
                    case 'P':
                        strcpy(gText, DATA_COMPGEN(
                            0x00681850, overviewElementalsText,
                            "Elementals"));
                        break;
                    case 'Q':
                        strcpy(gText, DATA_COMPGEN(
                            0x00681848, overviewGolemsText, "Golems"));
                        break;
                    case 'S':
                    case 'T':
                        strcpy(gText, gQuickViewText[33]);
                        break;
                    case 'U':
                        strcpy(gText, gMineDescriptions[7]);
                        break;
                    case 'W':
                        strcpy(gText, gSpecialBuildingNames[0][3]);
                        break;
                    default:
                        gText[0] = 0;
                        break;
                    }
                }
            } else {
                strcpy(gText, "");
            }
            break;
        }

        case OVERVIEW_DAILY_INCOME_ID:
            strcpy(gText, (*GameText)[GENERAL_TEXT_DAILY_INCOME]);
            break;

        case OVERVIEW_HELP_FIRST_ID:
        case OVERVIEW_HELP_FIRST_ID + 1:
        case OVERVIEW_HELP_FIRST_ID + 2:
        case OVERVIEW_HELP_FIRST_ID + 3:
        case OVERVIEW_HELP_FIRST_ID + 4:
        case OVERVIEW_HELP_FIRST_ID + 5:
        case OVERVIEW_HELP_FIRST_ID + 6:
        case OVERVIEW_HELP_FIRST_ID + 7:
            strcpy(gText,
                   gAdventureWindowHelp[
                       g_overviewHelpIds[codeY - OVERVIEW_HELP_FIRST_ID]].Rollover);
            break;

        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 1:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 2:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 3:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 4:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 5:
        case OVERVIEW_HELP_SECOND_BAND_FIRST_ID + 6:
            strcpy(gText,
                   gAdventureWindowHelp[
                       g_overviewHelpIds[
                           codeY - OVERVIEW_HELP_SECOND_BAND_FIRST_ID]].Rollover);
            break;

        default:
            strcpy(gText, "");
            break;
        }
    }

    UpdateRollover(gText);
}

// Mac keeps this helper at 0x13ac30 between DoRollover and WindowHandler;
// WindowHandler calls it for the first two artifact pages in each of four rows.
// Windows expands those calls into the eight case arms. The Mac callers pass
// each row's first widget id, but the retained body does not use that argument.
// CodeWarrior emits the 116-byte helper and all eight calls; its current body
// still differs in global-load order, so this is a source lead, not a Mac match.
// The HD Android port keeps the same body as TOverviewWindow::
// artifact_mode_click(int, int, int): on the kingdom overview it sets the
// row's page from the button id and tail-calls game::SetupNewOverviewType.
MAC_ADDRESS(0x13ac30, 0x74)
void TOverviewWindow::artifact_mode_click(int row, int, int pageId)
{
    if (giOverviewType == 0) {
        if (pageId == OVERVIEW_HERO_EQUIPPED_PAGE_ID)
            g_kingdomOverviewHeroArtifactPages[giOverviewTop[0] + row] =
                OVERVIEW_HERO_EQUIPPED_PAGE;
        else
            g_kingdomOverviewHeroArtifactPages[giOverviewTop[0] + row] =
                OVERVIEW_HERO_MISCELLANEOUS_PAGE;
        gpGame->SetupNewOverviewType(0, true);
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
// Fresh ordered calls identify a retained DoFlaggableButtons call at +0xe6
// where retail expands the arm (three calls versus two), and a later nested
// getHero expansion where retail retains its call (+0x5d4). Jump-table labels
// paired with WindowHandler itself are aliases, not helper frontiers. Keep
// the canonical helpers and source calls; raw totals cannot locate inlining.
// Retail's flaggable jump-table order is HOME/PREVIOUS/NEXT/END/control, its
// keyboard order is PRIOR/NEXT/HOME/END, and all page arms read overviewTop[0].
// The mouse cache-hit return precedes the store, rollover, and second return.
// 2026-12-06: the block order agrees with retail; the residual is scratch
// registers (the decrement rows' start byte and the page arms' overviewTop
// load). Byte-flat: a reference to the start byte in either helper, the
// decrement written `- 1 + bound`, and either linkage for
// g_overviewBackpackStarts, g_kingdomOverviewHeroArtifactPages, giOverviewType,
// giOverviewTop and overWin. A named start local is lower.
// 2026-12-06 (lane OA): an inline start-byte getter in decrement_backpack_start
// is 95.77 (in both helpers 95.18), and get_last_backpack_index as one return
// expression stops its retained body (94.54). compile-m: one assembly.
VA(0x00521960, 0xB03)
DC_ADDRESS(0x10997c, 0x87c)
MAC_ADDRESS(0x13aca4, 0x690)  // vtable slot 9 + exhaustive call/CFG identity
OD_ADDRESS(0x5dd3f0, 0x8e1)
DC_LOC(2546, 362)
int TOverviewWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    int res = 0;
    bool rightMouse = false;

    if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            rightMouse = true;
            // The source intentionally shares the ordinary-select tail.
        case widget::WIDGET_SELECT:
            if (msg.qualifier & MESSAGE_MODIFIER_RIGHT)
                rightMouse = true;
            res = gpGame->ProcessIconSelect(msg.codeY, rightMouse);
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case OVERVIEW_SELECT_HEROES_ID:
                if (rightMouse)
                    break;
                if (giOverviewType != 0)
                    gpGame->SetupNewOverviewType(0, true);
                gpWindowManager->UpdateScreen();
                break;
            case OVERVIEW_SELECT_TOWNS_ID:
                if (rightMouse)
                    break;
                if (giOverviewType != 1)
                    gpGame->SetupNewOverviewType(1, true);
                gpWindowManager->UpdateScreen();
                break;

            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_HERO_EQUIPPED_PAGE_ID:
                artifact_mode_click(0, OVERVIEW_ROW_FIRST_ID,
                    OVERVIEW_HERO_EQUIPPED_PAGE_ID);
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_EQUIPPED_PAGE_ID:
                artifact_mode_click(1, OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE,
                    OVERVIEW_HERO_EQUIPPED_PAGE_ID);
                break;
            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_EQUIPPED_PAGE_ID:
                artifact_mode_click(2, OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE,
                    OVERVIEW_HERO_EQUIPPED_PAGE_ID);
                break;
            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_EQUIPPED_PAGE_ID:
                artifact_mode_click(3, OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE,
                    OVERVIEW_HERO_EQUIPPED_PAGE_ID);
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID:
                artifact_mode_click(0, OVERVIEW_ROW_FIRST_ID,
                    OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID);
                break;

            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID:
                artifact_mode_click(1, OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE,
                    OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID);
                break;

            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID:
                artifact_mode_click(2, OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE,
                    OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID);
                break;

            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID:
                artifact_mode_click(3, OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE,
                    OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID);
                break;

            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_HERO_BACKPACK_PAGE_ID:
                if (giOverviewType == 0
                        && g_kingdomOverviewHeroArtifactPages[
                               giOverviewTop[0]]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_kingdomOverviewHeroArtifactPages[giOverviewTop[0]] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    gpGame->SetupNewOverviewType(0, true);
                }
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_PAGE_ID:
                if (giOverviewType == 0
                        && g_kingdomOverviewHeroArtifactPages[
                               giOverviewTop[0] + 1]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_kingdomOverviewHeroArtifactPages[
                        giOverviewTop[0] + 1] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    gpGame->SetupNewOverviewType(0, true);
                }
                break;
            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_PAGE_ID:
                if (giOverviewType == 0
                        && g_kingdomOverviewHeroArtifactPages[
                               giOverviewTop[0] + 2]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_kingdomOverviewHeroArtifactPages[
                        giOverviewTop[0] + 2] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    gpGame->SetupNewOverviewType(0, true);
                }
                break;
            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_PAGE_ID:
                if (giOverviewType == 0
                        && g_kingdomOverviewHeroArtifactPages[
                               giOverviewTop[0] + 3]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_kingdomOverviewHeroArtifactPages[
                        giOverviewTop[0] + 3] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    gpGame->SetupNewOverviewType(0, true);
                }
                break;

            case OVERVIEW_ROW_FIRST_ID
                    + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID:
                if (giOverviewType == 0)
                    increment_backpack_start(0);
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID:
                if (giOverviewType == 0)
                    increment_backpack_start(1);
                break;
            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID:
                if (giOverviewType == 0)
                    increment_backpack_start(2);
                break;
            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID:
                if (giOverviewType == 0)
                    increment_backpack_start(3);
                break;

            case OVERVIEW_ROW_FIRST_ID
                    + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID:
                if (giOverviewType == 0)
                    decrement_backpack_start(0);
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID:
                if (giOverviewType == 0)
                    decrement_backpack_start(1);
                break;
            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID:
                if (giOverviewType == 0)
                    decrement_backpack_start(2);
                break;
            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID:
                if (giOverviewType == 0)
                    decrement_backpack_start(3);
                break;

            case OVERVIEW_FLAGGABLE_HOME_ID:
                DoFlaggableButtons(OVERVIEW_FLAGGABLE_HOME);
                break;
            case OVERVIEW_FLAGGABLE_PREVIOUS_ID:
                DoFlaggableButtons(OVERVIEW_FLAGGABLE_PREVIOUS);
                break;
            case OVERVIEW_FLAGGABLE_NEXT_ID:
                DoFlaggableButtons(OVERVIEW_FLAGGABLE_NEXT);
                break;
            case OVERVIEW_FLAGGABLE_END_ID:
                DoFlaggableButtons(OVERVIEW_FLAGGABLE_END);
                break;
            case OVERVIEW_CONTROL_14_ID:
                gpWindowManager->dialogReturn = msg.codeY;
                res = 1;
                break;
            }
            break;
        }
    }

    if (msg.id == MESSAGE_MOUSE_MOVE) {
        gpWindowManager->ConvertToHover(msg);
        if (gpWindowManager->lastHover == msg.codeY)
            return MESSAGE_DISPATCH_CONSUME;
        gpWindowManager->lastHover = msg.codeY;
        DoRollover(msg.codeY);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.id == MESSAGE_KEY_DOWN) {
        // Retail 0x522444 dispatches the game's scan codes 0x47/49/4f/51,
        // not Win32 virtual keys. Mac 0x13b200 uses its native key codes
        // for the same page-up, page-down, home and end operations.
        // Retail bug: page-down and end clamp only to count - 4, with no
        // lower bound (SetupNewOverviewType has one), so with fewer than four
        // heroes or towns the top row goes negative and SetupDynamicStuff
        // reads ids before the start of the list.
        switch (msg.codeX) {
        case KEYCODE_KP_9:
            giOverviewTop[giOverviewType] -= 4;
            if (giOverviewTop[giOverviewType] < 0)
                giOverviewTop[giOverviewType] = 0;
            gpGame->SetupDynamicStuff(1, 0);
            break;
        case KEYCODE_KP_3:
            giOverviewTop[giOverviewType] += 4;
            if (giOverviewTop[giOverviewType]
                    > giOverviewItems[giOverviewType] - 4)
                giOverviewTop[giOverviewType] =
                    giOverviewItems[giOverviewType] - 4;
            gpGame->SetupDynamicStuff(1, 0);
            break;
        case KEYCODE_KP_7:
            giOverviewTop[giOverviewType] = 0;
            gpGame->SetupDynamicStuff(1, 0);
            break;
        case KEYCODE_KP_1:
            giOverviewTop[giOverviewType] =
                giOverviewItems[giOverviewType] - 4;
            gpGame->SetupDynamicStuff(1, 0);
            break;
        }
    }

    if (res == 1) {
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}
