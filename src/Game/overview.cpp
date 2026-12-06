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

int giOverviewItems[2];
// The eight-byte extent is fixed by playerData::HERO_SLOT_COUNT and by the
// next overview datum in this packed run.
static unsigned char g_overviewBackpackStart[playerData::HERO_SLOT_COUNT];
TResourceDisplay* overviewBank;
int iLastDynamicTop;
static slider* g_overviewSlider;
// One artifact-page byte per local-player hero slot.
static unsigned char g_overviewHeroArtifactPage[playerData::HERO_SLOT_COUNT];
static int g_overviewHeroIds[8];
textWidget* textWidgetTitle[3];
// The window is TOverviewWindow, whose derived layout is not needed by this
// base-interface consumer and is deliberately not fabricated here.
int iOverviewItems;
TOverviewWindow* overWin;
textWidget** textWidgetDynamic;
iconWidget** iconWidgetDynamic;
bitmapBorder** bitmapBorderDynamic;
button** buttonDynamic;
textButton** textButtonDynamic;
int giOverviewType;
int giOverviewTop[2];
int iLastDynamicType;

static int g_overviewFlaggableTop;

static const int g_overviewHelpIds[8] = {
    19, 20, 21, 22, 23, 24, 18, 25
};

static long get_last_backpack_index(long hero_number);
static void UpdateBackpack(int iSlot);

// - The icon counter is curIcon; the hero portrait uses it.
// - iOffsetToMon = 0 precedes the creature-bonus label.
// - iHero is giOverviewTop[0] + row at the hero-branch start.
// - The artifact loops place icons at item * 48 + base. The backpack
//   curIcon++ follows the clear-status test.
// - The cleanup loops index the arrays directly; a `slot` local swaps
//   commutative operand order in most later index computations.
// - The closing page switch rereads giOverviewTop[0] + row rather than
//   heroNumber.
// - The hero tail's buttons and text buttons index row * 3 + a per-row
//   counter, like curIcon/iCurText.
// - The hero name widget id is rowWidgetId + 186 and the hero army row
//   advances a running iOffsetToMon index (iOffsetToMon * 36 + 28 / + 39),
//   like the dwelling loops' * 37. The backpack loop's item = 0 precedes
//   the get_last_backpack_index call; the artifact slot and the
//   secondary-skill id share the function-scope lookup. Measured against
//   the final source.
// - It does when the two button cleanup loops count with curButton (it is
//   zeroed per row below, so nothing reads it) and when row is born at its
//   declaration.
// - Flat: local typedefs shifting the later handles by 1..4 at thirteen
//   statement positions, any declaration order of the eight scalars, and
//   declaration initialisers over their subsets.
void game::SetupDynamicStuff(int bUpdate, int bForceUpdate)
{
    int iCurBitmap;
    int iCurText;
    int curIcon;
    int curButton;
    int curTextButton;
    int row = 0;
    int item;
    int iLookup;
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

    if (!bForceUpdate && giOverviewType == iLastDynamicType
            && giOverviewTop[iLastDynamicType] == iLastDynamicTop)
        return;

    for (row = 0; row < 4; row++) {
        for (item = 0; item < 70; item++) {
            if (textWidgetDynamic[row * 70 + item]) {
                overWin->RemoveWidget(textWidgetDynamic[row * 70 + item]);
                delete textWidgetDynamic[row * 70 + item];
                textWidgetDynamic[row * 70 + item] = NULL;
            }
            if (iconWidgetDynamic[row * 70 + item]) {
                overWin->RemoveWidget(iconWidgetDynamic[row * 70 + item]);
                delete iconWidgetDynamic[row * 70 + item];
                iconWidgetDynamic[row * 70 + item] = NULL;
            }
            if (bitmapBorderDynamic[row * 70 + item]) {
                overWin->RemoveWidget(bitmapBorderDynamic[row * 70 + item]);
                delete bitmapBorderDynamic[row * 70 + item];
                bitmapBorderDynamic[row * 70 + item] = NULL;
            }
        }

        // Retail bug: the backpack arrows below are stored at
        // row * 3 + n, but this loop (and game::Overview's teardown) walks
        // row * 2 + n, so row 3's arrows (slots 9 and 10) are never removed
        // from the window or deleted.
        for (curButton = 0; curButton < 2; curButton++) {
            if (buttonDynamic[row * 2 + curButton]) {
                overWin->RemoveWidget(buttonDynamic[row * 2 + curButton]);
                delete buttonDynamic[row * 2 + curButton];
                buttonDynamic[row * 2 + curButton] = NULL;
            }
        }

        for (curButton = 0; curButton < 3; curButton++) {
            if (textButtonDynamic[row * 3 + curButton]) {
                overWin->RemoveWidget(textButtonDynamic[row * 3 + curButton]);
                delete textButtonDynamic[row * 3 + curButton];
                textButtonDynamic[row * 3 + curButton] = NULL;
            }
        }
    }

    for (row = 0; row < 4; row++) {
        curIcon = 0;
        iCurBitmap = 0;
        iCurText = 0;
        curButton = 0;
        curTextButton = 0;
        int rowWidgetId = row * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID;

        if (giOverviewTop[giOverviewType] + row
                >= giOverviewItems[giOverviewType])
            break;

        if (giOverviewType == 1) {
            int iOffsetToMon;
            hero* occupyingHero;
            town* currTown = GetTown(gpGame->GetLocalPlayer()->towns[
                giOverviewTop[giOverviewType] + row]);
            TCreatureType creature;

            iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                22, row * 116 + 24, 701, 113, rowWidgetId + 2,
                "OVSlot.def", 6, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!iconWidgetDynamic[row * 70 + curIcon])
                MemError();
            overWin->AddWidget(iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            strcpy(gText, currTown->cName.c_str());
            textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                96, row * 116 + 32, 132, 19, gText, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 3,
                font::LEFT_JUSTIFIED, 0, 8);
            overWin->AddWidget(textWidgetDynamic[row * 70 + iCurText], -1);
            iCurText++;

            iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                27, row * 116 + 30, 58, 64,
                rowWidgetId + OVERVIEW_TOWN_EXIT_ID,
                "itpt.def", currTown->GetPortraitFrame(false),
                0, false, 0, iconWidget::ICON_STYLE_PLAIN);
            if (!iconWidgetDynamic[row * 70 + curIcon])
                MemError();
            overWin->AddWidget(iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            iLookup = 0;
            if (currTown->HasBuilding(HALL_TOWN_ID, false))
                iLookup = 1;
            else if (currTown->HasBuilding(HALL_CITY_ID, false))
                iLookup = 2;
            else if (currTown->HasBuilding(HALL_CAPITOL_ID, false))
                iLookup = 3;

            iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                91, row * 116 + 55, 38, 38, rowWidgetId + 51,
                "itmtl.def", iLookup, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!iconWidgetDynamic[row * 70 + curIcon])
                MemError();
            overWin->AddWidget(iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            iLookup = 3;
            if (currTown->HasBuilding(CASTLE_FORT_ID, false))
                iLookup = 0;
            else if (currTown->HasBuilding(CASTLE_CITADEL_ID, false))
                iLookup = 1;
            else if (currTown->HasBuilding(CASTLE_CASTLE_ID, false))
                iLookup = 2;

            iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                133, row * 116 + 55, 38, 38, rowWidgetId + 52,
                "itmcl.def", iLookup, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!iconWidgetDynamic[row * 70 + curIcon])
                MemError();
            overWin->AddWidget(iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            sprintf(gText, "%d", currTown->get_gold_income(true));
            textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                180, row * 116 + 77, 62, 20, gText, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 68,
                font::CENTER_JUSTIFIED, 0, 8);
            overWin->AddWidget(textWidgetDynamic[row * 70 + iCurText], -1);
            iCurText++;

            occupyingHero = NULL;
            if (currTown->garrisonHero != -1)
                occupyingHero = GetHero(currTown->garrisonHero);
            if (occupyingHero) {
                bitmapBorderDynamic[row * 70 + iCurBitmap] = new bitmapBorder(
                    265, row * 116 + 30, 58, 64,
                    rowWidgetId + OVERVIEW_TOWN_GARRISON_HERO_ID,
                    akHeroTraits[occupyingHero->portrait].m_large_portrait_name,
                    0x800);
                if (!bitmapBorderDynamic[row * 70 + iCurBitmap])
                    MemError();
                overWin->AddWidget(bitmapBorderDynamic[row * 70 + iCurBitmap], -1);
                iCurBitmap++;
            }

            for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                if (currTown->get_army()
                            .armies[item] != eCreatureNone
                        && currTown->get_army()
                               .numTroops[item] > 0) {
                    iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        monsterX[item] + 336,
                        monsterY[item] + row * 116 + 27,
                        32, 32,
                        rowWidgetId + item + OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID,
                        "cprsmall.def",
                        currTown->get_army()
                                .armies[item] + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!iconWidgetDynamic[row * 70 + curIcon])
                        MemError();
                    overWin->AddWidget(
                        iconWidgetDynamic[row * 70 + curIcon], -1);
                    curIcon++;

                    sprintf(gText, "%d",
                            currTown->get_army()
                                .numTroops[item]);
                    textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                        monsterX[item] + 347,
                        monsterY[item] + row * 116 + 48,
                        20, 11, gText, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + item + OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID,
                        font::RIGHT_JUSTIFIED, 0, 8);
                    overWin->AddWidget(
                        textWidgetDynamic[row * 70 + iCurText], -1);
                    iCurText++;
                }
            }

            occupyingHero = NULL;
            if (currTown->occupyingHero != -1)
                occupyingHero = GetHero(currTown->occupyingHero);
            if (occupyingHero) {
                bitmapBorderDynamic[row * 70 + iCurBitmap] = new bitmapBorder(
                    497, row * 116 + 30, 58, 64,
                    rowWidgetId + OVERVIEW_TOWN_VISITING_HERO_LEFT_ID,
                    akHeroTraits[occupyingHero->portrait].m_large_portrait_name,
                    0x800);
                if (!bitmapBorderDynamic[row * 70 + iCurBitmap])
                    MemError();
                overWin->AddWidget(bitmapBorderDynamic[row * 70 + iCurBitmap], -1);
                iCurBitmap++;

                for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                    if (occupyingHero->heroArmy.armies[item] != eCreatureNone
                            && occupyingHero->heroArmy.numTroops[item] > 0) {
                        iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                            monsterX[item] + 568,
                            monsterY[item] + row * 116 + 27,
                            32, 32,
                            rowWidgetId + item + OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID,
                            "cprsmall.def",
                            occupyingHero->heroArmy.armies[item] + 2,
                            0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                        if (!iconWidgetDynamic[row * 70 + curIcon])
                            MemError();
                        overWin->AddWidget(
                            iconWidgetDynamic[row * 70 + curIcon], -1);
                        curIcon++;

                        sprintf(gText, "%d",
                                occupyingHero->heroArmy.numTroops[item]);
                        textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                            monsterX[item] + 571,
                            monsterY[item] + row * 116 + 48,
                            28, 11, gText, "tiny.fnt", font::PRIMARY,
                            rowWidgetId + item + OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID,
                            font::RIGHT_JUSTIFIED, 0, 8);
                        overWin->AddWidget(
                            textWidgetDynamic[row * 70 + iCurText], -1);
                        iCurText++;
                    }
                }
            }

            iOffsetToMon = 0;
            textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                26, row * 116 + 102, 54, 32, (*GameText)[GENERAL_TEXT_CREATURE_BONUSES],
                "smalfont.fnt", font::HEADING,
                rowWidgetId + 97, font::LEFT_JUSTIFIED, 0, 8);
            overWin->AddWidget(textWidgetDynamic[row * 70 + iCurText], -1);
            iCurText++;

            textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                373, row * 116 + 102, 56, 32, (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE],
                "smalfont.fnt", font::HEADING,
                rowWidgetId + 47, font::LEFT_JUSTIFIED, 0, 8);
            overWin->AddWidget(textWidgetDynamic[row * 70 + iCurText], -1);
            iCurText++;

            for (item = 0; item < TOWN_DWELLING_COUNT; item++) {
                if (!currTown->HasBuilding(DWELLING_0_ID + item, true))
                    continue;

                iLookup = item;
                if (currTown->HasBuilding(
                        DWELLING_0_UPG_ID + item, true))
                    iLookup = item + TOWN_DWELLING_COUNT;

                creature = gDwellingType[currTown->townType][iLookup];
                iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                    iOffsetToMon * 37 + 78, row * 116 + 102,
                    32, 32,
                    rowWidgetId + iLookup + OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID,
                    "cprsmall.def", creature + 2, 0, false, 0,
                    iconWidget::ICON_STYLE_PLAIN);
                if (!iconWidgetDynamic[row * 70 + curIcon])
                    MemError();
                overWin->AddWidget(
                    iconWidgetDynamic[row * 70 + curIcon], -1);
                curIcon++;

                sprintf(gText, "+%d",
                        currTown->get_growth_rate(iLookup));
                textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                    iOffsetToMon * 37 + 81, row * 116 + 123,
                    28, 11, gText, "tiny.fnt", font::PRIMARY,
                    rowWidgetId + iLookup + OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID,
                    font::RIGHT_JUSTIFIED, 0, 8);
                overWin->AddWidget(
                    textWidgetDynamic[row * 70 + iCurText], -1);
                iCurText++;

                iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                    iOffsetToMon * 37 + 431, row * 116 + 102,
                    32, 32,
                    rowWidgetId + iLookup + OVERVIEW_TOWN_RECRUIT_FIRST_ID,
                    "cprsmall.def", creature + 2, 0, false, 0,
                    iconWidget::ICON_STYLE_PLAIN);
                if (!iconWidgetDynamic[row * 70 + curIcon])
                    MemError();
                overWin->AddWidget(
                    iconWidgetDynamic[row * 70 + curIcon], -1);
                curIcon++;

                sprintf(gText, "%d", currTown->population[iLookup]);
                textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                    iOffsetToMon * 37 + 434, row * 116 + 123,
                    28, 11, gText, "tiny.fnt", font::PRIMARY,
                    rowWidgetId + iLookup + OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID,
                    font::RIGHT_JUSTIFIED, 0, 8);
                overWin->AddWidget(
                    textWidgetDynamic[row * 70 + iCurText], -1);
                iCurText++;
                iOffsetToMon++;
            }

            if (currTown->townType == TOWN_DUNGEON
                    && currTown->HasBuilding(EXTRA_1_ID, true)) {
                if (currTown->summoningType == eCreatureNone)
                    currTown->SetSummoningGenerator();
                if (currTown->summoningType != eCreatureNone) {
                    iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        iOffsetToMon * 37 + 78, row * 116 + 102,
                        32, 32,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_GROWTH_ICON_ID,
                        "cprsmall.def", currTown->summoningType + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!iconWidgetDynamic[row * 70 + curIcon])
                        MemError();
                    overWin->AddWidget(
                        iconWidgetDynamic[row * 70 + curIcon], -1);
                    curIcon++;

                    textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                        iOffsetToMon * 37 + 81, row * 116 + 123,
                        28, 11, "+0", "tiny.fnt", font::PRIMARY,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_GROWTH_TEXT_ID,
                        font::RIGHT_JUSTIFIED, 0, 8);
                    overWin->AddWidget(
                        textWidgetDynamic[row * 70 + iCurText], -1);
                    iCurText++;

                    iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        iOffsetToMon * 37 + 431, row * 116 + 102,
                        32, 32,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_PORTAL_ICON_ID,
                        "cprsmall.def", currTown->summoningType + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!iconWidgetDynamic[row * 70 + curIcon])
                        MemError();
                    overWin->AddWidget(
                        iconWidgetDynamic[row * 70 + curIcon], -1);

                    sprintf(gText, "%d", currTown->summoningPopulation);
                    textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                        iOffsetToMon * 37 + 434, row * 116 + 123,
                        28, 11, gText, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_PORTAL_TEXT_ID,
                        font::RIGHT_JUSTIFIED, 0, 8);
                    overWin->AddWidget(
                        textWidgetDynamic[row * 70 + iCurText], -1);
                }
            }
        } else {
            int iOffsetToMon;
            int iOffsetToSS;
            int iHero = giOverviewTop[0] + row;
            hero* currHero = GetHero(g_overviewHeroIds[iHero]);

            iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                22, row * 116 + 24, 701, 113, rowWidgetId + 2,
                "OVSlot.def",
                4 + (g_overviewHeroArtifactPage[iHero]
                        == OVERVIEW_HERO_BACKPACK_PAGE),
                0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!iconWidgetDynamic[row * 70 + curIcon])
                MemError();
            overWin->AddWidget(iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            strcpy(gText, currHero->name);
            textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                97, row * 116 + 31, 185, 20, gText, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 186,
                font::LEFT_JUSTIFIED, 0, 8);
            overWin->AddWidget(textWidgetDynamic[row * 70 + iCurText], -1);
            iCurText++;

            bitmapBorderDynamic[row * 70 + curIcon] = new bitmapBorder(
                27, row * 116 + 30, 58, 64,
                rowWidgetId + OVERVIEW_HERO_VIEW_ICON_ID,
                akHeroTraits[currHero->portrait].m_large_portrait_name,
                0x800);
            if (!bitmapBorderDynamic[row * 70 + curIcon])
                MemError();
            overWin->AddWidget(bitmapBorderDynamic[row * 70 + curIcon], -1);
            curIcon++;

            for (item = 0; item < kNumPrimarySkills; item++) {
                sprintf(gText, "%d", currHero->GetPrimarySkill(item));
                textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                    item * 36 + 102, row * 116 + 82,
                    30, 20, gText, "smalfont.fnt", font::PRIMARY,
                    rowWidgetId + item + 154,
                    font::CENTER_JUSTIFIED, 0, 8);
                overWin->AddWidget(
                    textWidgetDynamic[row * 70 + iCurText], -1);
                iCurText++;

                iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                    item * 36 + 100, row * 116 + 50,
                    32, 32,
                    rowWidgetId + item + OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID,
                    "pskil32.def", item, 0, false, 0,
                    iconWidget::ICON_STYLE_PLAIN);
                if (!iconWidgetDynamic[row * 70 + curIcon])
                    MemError();
                overWin->AddWidget(
                    iconWidgetDynamic[row * 70 + curIcon], -1);
                curIcon++;
            }

            const int luck = limit(-3, currHero->GetLuck(NULL, false, true), 3);
            iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                246, row * 116 + 52, 30, 20,
                rowWidgetId + OVERVIEW_HERO_LUCK_ID,
                "ILCK30.def", luck + 3, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!iconWidgetDynamic[row * 70 + curIcon])
                MemError();
            overWin->AddWidget(iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            int morale = limit(-3, currHero->GetMorale(NULL, false, true), 3);
            iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                246, row * 116 + 77, 30, 20,
                rowWidgetId + OVERVIEW_HERO_MORALE_ID,
                "IMRL30.def", morale + 3, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!iconWidgetDynamic[row * 70 + curIcon])
                MemError();
            overWin->AddWidget(iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            iOffsetToMon = 0;
            for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                if (currHero->heroArmy.armies[item] != eCreatureNone
                        && currHero->heroArmy.numTroops[item] > 0) {
                    iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        iOffsetToMon * 36 + 28, row * 116 + 101,
                        32, 32,
                        rowWidgetId + item + OVERVIEW_HERO_ARMY_FIRST_ID,
                        "cprsmall.def", currHero->heroArmy.armies[item] + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!iconWidgetDynamic[row * 70 + curIcon])
                        MemError();
                    overWin->AddWidget(
                        iconWidgetDynamic[row * 70 + curIcon], -1);
                    curIcon++;

                    sprintf(gText, "%d", currHero->heroArmy.numTroops[item]);
                    textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                        iOffsetToMon * 36 + 39, row * 116 + 122,
                        20, 11, gText, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + item + OVERVIEW_HERO_ARMY_COUNT_FIRST_ID,
                        font::RIGHT_JUSTIFIED, 0, 8);
                    overWin->AddWidget(
                        textWidgetDynamic[row * 70 + iCurText], -1);
                    iCurText++;
                    iOffsetToMon++;
                }
            }

            iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                398, row * 116 + 30, 32, 32,
                rowWidgetId + OVERVIEW_HERO_SPECIALTY_ID,
                "un32.def", currHero->id, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!iconWidgetDynamic[row * 70 + curIcon])
                MemError();
            overWin->AddWidget(iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                352, row * 116 + 29, 32, 32,
                rowWidgetId + OVERVIEW_HERO_LEVEL_ID,
                "pskil32.def", 4, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!iconWidgetDynamic[row * 70 + curIcon])
                MemError();
            overWin->AddWidget(iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            if (currHero->experience < 10000)
                sprintf(gText, "%d", currHero->experience);
            else
                sprintf(gText, "%dk", currHero->experience / 1000);
            textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                346, row * 116 + 49, 48, 20, gText, "tiny.fnt",
                font::PRIMARY, rowWidgetId + 190,
                font::CENTER_JUSTIFIED, 0, 8);
            overWin->AddWidget(textWidgetDynamic[row * 70 + iCurText], -1);
            iCurText++;

            iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                302, row * 116 + 29, 32, 32,
                rowWidgetId + OVERVIEW_HERO_MANA_ID,
                "pskil32.def", 5, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN);
            if (!iconWidgetDynamic[row * 70 + curIcon])
                MemError();
            overWin->AddWidget(iconWidgetDynamic[row * 70 + curIcon], -1);
            curIcon++;

            sprintf(gText, "%d/%d", currHero->mana,
                    currHero->GetMaxMana());
            textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                294, row * 116 + 49, 48, 20, gText, "tiny.fnt",
                font::PRIMARY, rowWidgetId + 192,
                font::CENTER_JUSTIFIED, 0, 8);
            overWin->AddWidget(textWidgetDynamic[row * 70 + iCurText], -1);
            iCurText++;

            for (item = 0; item < kNumSecSkillsPerHero; item++) {
                iLookup = currHero->GetNthSS(item);
                if (iLookup != -1) {
                    iOffsetToSS = item * 36 + 433;
                    iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        iOffsetToSS, row * 116 + 29,
                        32, 32,
                        rowWidgetId + item + OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID,
                        "secsk32.def",
                        iLookup * 3
                            + currHero->get_secondary_skill(TSecondarySkill(iLookup)) + 2,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!iconWidgetDynamic[row * 70 + curIcon])
                        MemError();
                    overWin->AddWidget(
                        iconWidgetDynamic[row * 70 + curIcon], -1);
                    curIcon++;
                }
            }

            textWidgetDynamic[row * 70 + iCurText] = new textWidget(
                294, row * 116 + 71, 93, 20, (*GameText)[GENERAL_TEXT_ARTIFACTS],
                "smalfont.fnt", font::PRIMARY, rowWidgetId + 139,
                font::CENTER_JUSTIFIED, 0, 8);
            overWin->AddWidget(textWidgetDynamic[row * 70 + iCurText], -1);
            iCurText++;

            type_artifact artifact;
            if (g_overviewHeroArtifactPage[iHero]
                    == OVERVIEW_HERO_BACKPACK_PAGE) {
                item = 0;
                int lastBackpackIndex =
                    currHero->get_last_backpack_index() + 1;
                while (item < 8 && item < lastBackpackIndex) {
                    artifact = currHero->get_backpack(
                        (g_overviewBackpackStart[iHero] + item)
                            % lastBackpackIndex);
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

                buttonDynamic[row * 3 + curButton] = new button(
                    291, row * 116 + 90, 22, 46,
                    rowWidgetId + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID,
                    "hsbtns3.def", 0, 1, false, 0, 2);
                if (!buttonDynamic[row * 3 + curButton])
                    MemError();
                overWin->AddWidget(buttonDynamic[row * 3 + curButton], -1);
                curButton++;

                buttonDynamic[row * 3 + curButton] = new button(
                    697, row * 116 + 90, 22, 46,
                    rowWidgetId + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID,
                    "hsbtns5.def", 0, 1, false, 0, 2);
                if (!buttonDynamic[row * 3 + curButton])
                    MemError();
                overWin->AddWidget(buttonDynamic[row * 3 + curButton], -1);
                curButton++;
            } else {
                for (item = 0; item < kNumArtifactSlots / 2; item++) {
                    iLookup = (item + (kNumArtifactSlots / 2)
                            * g_overviewHeroArtifactPage[iHero])
                            % kNumArtifactSlots;
                    artifact = currHero->get_artifact(TArtifactSlot(iLookup));
                    iconWidgetDynamic[row * 70 + curIcon] = new iconWidget(
                        item * 48 + 292, row * 116 + 90,
                        44, 44,
                        rowWidgetId + item + OVERVIEW_HERO_ARTIFACT_FIRST_ID,
                        "artifact.def", artifact.type,
                        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                    if (!iconWidgetDynamic[row * 70 + curIcon])
                        MemError();
                    overWin->AddWidget(
                        iconWidgetDynamic[row * 70 + curIcon], -1);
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

            textButtonDynamic[row * 3 + curTextButton] = new textButton(
                386, row * 116 + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_ARTIFACT_PAGE_1_ID,
                "OvButn3.def", (*GameText)[GENERAL_TEXT_EQUIPPED],
                "smalfont.fnt", 0, 1, false, 0, 2, font::HEADING);
            if (!textButtonDynamic[row * 3 + curTextButton])
                MemError();
            overWin->AddWidget(textButtonDynamic[row * 3 + curTextButton], -1);
            curTextButton++;

            textButtonDynamic[row * 3 + curTextButton] = new textButton(
                498, row * 116 + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_ARTIFACT_PAGE_2_ID,
                "OvButn3.def", (*GameText)[GENERAL_TEXT_MISCELLANEOUS],
                "smalfont.fnt", 0, 1, false, 0, 2, font::HEADING);
            if (!textButtonDynamic[row * 3 + curTextButton])
                MemError();
            overWin->AddWidget(textButtonDynamic[row * 3 + curTextButton], -1);
            curTextButton++;

            textButtonDynamic[row * 3 + curTextButton] = new textButton(
                610, row * 116 + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_ARTIFACT_PAGE_3_ID,
                "OvButn3.def", (*GameText)[GENERAL_TEXT_BACKPACK],
                "smalfont.fnt", 0, 1, false, 0, 2, font::HEADING);
            if (!textButtonDynamic[row * 3 + curTextButton])
                MemError();
            overWin->AddWidget(textButtonDynamic[row * 3 + curTextButton], -1);
            curTextButton++;

            switch (g_overviewHeroArtifactPage[giOverviewTop[0] + row]) {
            case OVERVIEW_HERO_EQUIPPED_PAGE_1:
                overWin->BroadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                    rowWidgetId + OVERVIEW_HERO_ARTIFACT_PAGE_1_ID,
                    widget::WIDGET_HIGHLIGHTED);
                break;
            case OVERVIEW_HERO_EQUIPPED_PAGE_2:
                overWin->BroadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                    rowWidgetId + OVERVIEW_HERO_ARTIFACT_PAGE_2_ID,
                    widget::WIDGET_HIGHLIGHTED);
                break;
            case OVERVIEW_HERO_BACKPACK_PAGE:
                overWin->BroadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                    rowWidgetId + OVERVIEW_HERO_ARTIFACT_PAGE_3_ID,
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
        g_overviewSlider->SetResolution(giOverviewItems[giOverviewType] - 3);
        g_overviewSlider->SetState(giOverviewTop[giOverviewType]);
    } else {
        g_overviewSlider->SetResolution(1);
    }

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
                "medfont.fnt",
                font::PRIMARY, title + 110,
                font::CENTER_JUSTIFIED, 0, 8);
            overWin->AddWidget(textWidgetTitle[title], -1);
        }
    }

    SetupDynamicStuff(0, 0);
    if (bUpdate)
        overWin->DrawWindow(bUpdate, 100, 999);
}

void TOverviewWindow::UpdateFlaggableIcon(int i)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = i + OVERVIEW_FLAGGABLE_FIRST_ID;

    if (g_overviewFlaggableTop + i >= m_flaggableItems.size()) {
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        BroadcastMessage(msg);
        m_flaggableCountWidgets[i]->hide();
    } else {
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        BroadcastMessage(msg);

        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.extra = m_flaggableItems[g_overviewFlaggableTop + i].m_itemType;
        BroadcastMessage(msg);

        m_flaggableCountWidgets[i]->SetText(
            format_string(
                "%i",
                m_flaggableItems[g_overviewFlaggableTop + i].m_count).c_str());
        m_flaggableCountWidgets[i]->show();
    }
}

// Complete refreshes seven items through this window.
void TOverviewWindow::UpdateFlaggableIcons()
{
    for (int i = 0; i < 7; ++i)
        UpdateFlaggableIcon(i);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

void TOverviewWindow::DoFlaggableButtons(int which)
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

    UpdateFlaggableIcons();
    gpWindowManager->UpdateScreen(731, 45, 66, 398);
}

// The five allocations are ten times the size the clear and teardown loops
// walk, so the source allocates for forty rows and only ever uses four.
// The four-row 70/2/3 geometry is the same one SetupDynamicStuff walks
// above.

// codeY 20..26 are the seven mine-count texts (one per resource, filled from
// the mine pool scan) and codeY 27 is the daily-income text; neither symbol
// stream names them.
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
    for (titleSlot = 0; titleSlot < static_cast<int>(sizeof(textWidgetTitle) / sizeof(textWidgetTitle[0])); ++titleSlot)
        textWidgetTitle[titleSlot] = 0;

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
        g_overviewHeroIds[giOverviewItems[0]] =
            gpGame->GetLocalPlayer()->heroes[heroSlot];
        giOverviewItems[0]++;
    }
    giOverviewItems[1] = gpGame->GetLocalPlayer()->numTowns;

    if (giOverviewItems[0] > 0) {
        memset(g_overviewBackpackStart, 0, giOverviewItems[0]);
        memset(g_overviewHeroArtifactPage, 0, giOverviewItems[0]);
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
                && minePool[mineIndex].type <= 6)
            res[minePool[mineIndex].type]++;
    }

    for (int resource = 0; resource < NUM_RESOURCES; resource++) {
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.extra = reinterpret_cast<int>(gText);
        sprintf(gText, "%d",
                res[resource]);
        msg.codeY = resource + 20;
        overWin->BroadcastMessage(msg);
    }

    g_overviewFlaggableTop = 0;
    static_cast<TOverviewWindow*>(overWin)->UpdateFlaggableIcons();

    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 27;
    msg.extra = reinterpret_cast<int>(gText);
    sprintf(gText, "%d",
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
static void UpdateArtifacts(int iSlot)
{
    int slotOff = iSlot * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID;
    int heroNumber = giOverviewTop[giOverviewType] + iSlot;
    hero* currHero = gpGame->GetHero(g_overviewHeroIds[heroNumber]);
    message msg;
    type_artifact artifact;
    msg.id = MESSAGE_WIDGET;
    for (int i = 0; i < kNumArtifactSlots / 2; ++i) {
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = slotOff + OVERVIEW_HERO_ARTIFACT_FIRST_ID + i;
        artifact = currHero->get_artifact(TArtifactSlot(
            (g_overviewHeroArtifactPage[heroNumber] * (kNumArtifactSlots / 2)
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

static void UpdateBackpack(int iSlot)
{
    int i = 0;
    int iSlotOff = iSlot * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID;
    int heroNumber = giOverviewTop[giOverviewType] + iSlot;
    hero* currHero = gpGame->GetHero(g_overviewHeroIds[heroNumber]);
    int lastBackpackIndex = currHero->get_last_backpack_index() + 1;
    type_artifact artifact;
    message msg;

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;

    for (; i < 8 && i < lastBackpackIndex; ++i) {
        msg.codeY = i + iSlotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID;
        artifact = currHero->get_backpack(
            (g_overviewBackpackStart[heroNumber] + i) % lastBackpackIndex);
        msg.extra = artifact.type;
        overWin->BroadcastMessage(msg);

        if (artifact.type == eArtifactNone)
            overWin->WidgetClearStatus(
                i + iSlotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                widget::WIDGET_DRAWN);
        else
            overWin->WidgetSetStatus(
                i + iSlotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                widget::WIDGET_DRAWN);
    }

    overWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                          heroWindow::MAX_WIDGET_ID);
    overWin->DrawWindow(false, iSlotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                          iSlotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID + 7);
    gpWindowManager->UpdateScreen(293, iSlot * 116 + 91, 428, 46);
}

static long get_last_backpack_index(long hero_number)
{
    if (hero_number >= gpGame->GetLocalPlayer()->numHeroes)
        return 0;
    hero* currHero = gpGame->GetHero(
        gpGame->GetLocalPlayer()->heroes[hero_number]);
    return currHero->get_last_backpack_index();
}

static void increment_backpack_start(long slot)
{
    long heroNumber = giOverviewTop[giOverviewType] + slot;
    long lastBackpackIndex = get_last_backpack_index(heroNumber) + 1;
    if (lastBackpackIndex > 8) {
        g_overviewBackpackStart[heroNumber] =
            (g_overviewBackpackStart[heroNumber] + 1) % lastBackpackIndex;
        UpdateBackpack(slot);
    }
}

static void decrement_backpack_start(long slot)
{
    long heroNumber = giOverviewTop[giOverviewType] + slot;
    long lastBackpackIndex = get_last_backpack_index(heroNumber);
    if (lastBackpackIndex > 8) {
        g_overviewBackpackStart[heroNumber] =
            (g_overviewBackpackStart[heroNumber] + lastBackpackIndex - 1)
            % lastBackpackIndex;
        UpdateBackpack(slot);
    }
}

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
            right_mouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                        : hero::PRIMARY_STAT_DIALOG_TYPE,
            -1, 28, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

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
            hero* currHero = GetHero(g_overviewHeroIds[selectedIndex]);

            switch (codeY) {
            case OVERVIEW_HERO_ARTIFACT_PAGE_1_ID:
                if (bRightMouse)
                    NormalDialog(cOverviewText[8],
                                 NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                                 -1, 0, -1, 0, -1, 0);
                break;
            case OVERVIEW_HERO_ARTIFACT_PAGE_2_ID:
                if (bRightMouse)
                    NormalDialog(cOverviewText[9],
                                 NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                                 -1, 0, -1, 0, -1, 0);
                break;
            case OVERVIEW_HERO_ARTIFACT_PAGE_3_ID:
                if (bRightMouse)
                    NormalDialog(cOverviewText[10],
                                 NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                                 -1, 0, -1, 0, -1, 0);
                break;

            case OVERVIEW_HERO_VIEW_ICON_ID:
            case OVERVIEW_HERO_VIEW_NAME_ID:
                HeroView(g_overviewHeroIds[selectedIndex], 1, 1, false);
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
                // fall through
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
                    akSSkillTraits[skill].m_levelNames[
                        currHero->get_secondary_skill(TSecondarySkill(skill)) - 1],
                    bRightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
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
                int lastBackpackIndex =
                    get_last_backpack_index(selectedIndex) + 1;
                if (!lastBackpackIndex)
                    break;
                show_artifact(
                    currHero,
                    currHero->get_backpack(
                        (g_overviewBackpackStart[selectedIndex]
                         + codeY - OVERVIEW_HERO_BACKPACK_FIRST_ID)
                        % lastBackpackIndex),
                    bRightMouse);
                break;
            }

            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 1:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 2:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 3:
                NormalDialog(
                    gStatDesc[codeY - OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID],
                    bRightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                : hero::PRIMARY_STAT_DIALOG_TYPE,
                    -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;

            case OVERVIEW_HERO_MORALE_ID:
                gpGame->ShowMoraleInfo(
                    currHero,
                    bRightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                : hero::PRIMARY_STAT_DIALOG_TYPE);
                break;
            case OVERVIEW_HERO_LUCK_ID:
                gpGame->ShowLuckInfo(
                    currHero,
                    bRightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                : hero::PRIMARY_STAT_DIALOG_TYPE);
                break;

            case OVERVIEW_HERO_LEVEL_ID: {
                int level = currHero->Level;
                sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_EXPERIENCE_DETAILS_FORMAT], level,
                        hero::GetExperience(level + 1),
                        currHero->experience);
                NormalDialog(
                    gText,
                    bRightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                : hero::PRIMARY_STAT_DIALOG_TYPE,
                    -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }

            case OVERVIEW_HERO_MANA_ID:
                sprintf(gText, GameText->GetText(GENERAL_TEXT_HERO_SPELL_POINTS_DETAILS_FORMAT), currHero->name,
                        currHero->mana, currHero->GetMaxMana());
                NormalDialog(
                    gText,
                    bRightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                : hero::PRIMARY_STAT_DIALOG_TYPE,
                    -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;

            case OVERVIEW_HERO_SPECIALTY_ID:
                strcpy(gText,
                       akHeroSpecificAbilities[currHero->id].m_longText);
                NormalDialog(
                    gText,
                    bRightMouse ? hero::PRIMARY_STAT_QUICK_DIALOG_TYPE
                                : hero::PRIMARY_STAT_DIALOG_TYPE,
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

            case OVERVIEW_TOWN_VISITING_HERO_LEFT_ID:
            case OVERVIEW_TOWN_VISITING_HERO_RIGHT_ID: {
                if (currTown->occupyingHero == -1)
                    break;
                giOverviewReturnActionExtra = currTown->occupyingHero;
                // Keeping PtrToLong inside the argument is load-bearing.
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
                // fall through
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 1:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 2:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 3:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 4:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 5:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 6: {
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
                // fall through
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 1:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 2:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 3:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 4:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 5:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 6: {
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
                // fall through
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

    // A bool carrier introduces a byte stack home and a different join. The
    // hero-army slot, paged artifact slot, skill frame and recruit dwelling
    // locals each settle one arm's C2 global-register choice.
    return 0;
}

// Isolated -toc_data off reproduces all 68 native bytes while preserving
// the static scalar declaration; default on emits its direct TD load. This
// is not an engine flag: off breaks font::fillLinesVector. Scalar
// storage/profile provenance remains open; no linkage workaround.
void OverviewSliderCallback(int state, heroWindow* parent_window)
{
    giOverviewTop[giOverviewType] = state;
    gpGame->SetupDynamicStuff(1, 0);
}

TOverviewWindow::TOverviewWindow()
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    ResourceManager::del_Spr_from_Cache();
    Widgets.reserve(100);

    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, 0, "OvCast.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(
        22, 4, 702, 20, 197, "OvTitle.pcx", 0x800));
    Widgets.push_back(new iconWidget(
        23, 25, 701, 113, 201, "OVSlot.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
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
        // Both appends reuse the allocation result. The second vector
        // does not read the first back.
        countWidget = new textWidget(
            739, i * 57 + 81, 50, 16, "",
            "smalfont.fnt", font::PRIMARY, -1,
            font::RIGHT_JUSTIFIED, 0, 8);
        m_flaggableCountWidgets.push_back(countWidget);
        Widgets.push_back(countWidget);
    }

    // Seven resource icons, one per resource.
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
        new border(590, 505, 126, 57, OVERVIEW_RESOURCE_TOTAL_ID, 1));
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

    g_overviewSlider = new slider(
        4, 4, 16, 482, 10, 2, OverviewSliderCallback,
        slider::BROWN, 4, false);
    Widgets.push_back(g_overviewSlider);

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
        if (gpGame->minePool[i].playerOwner != localPlayer)
            continue;

        if (gpGame->minePool[i].is_abandoned) {
            addFlaggableItem('U');
        } else if (gpGame->minePool[i].type == mine::MINE_TYPE_LIGHTHOUSE) {
            addFlaggableItem('R');
        }
    }

    for (i = 0; i < gpGame->generatorPool.size(); ++i) {
        if (gpGame->generatorPool[i].get_owner() != localPlayer)
            continue;

        // Windows keeps the original assignment (see above).
        if (gpGame->generatorPool[i].genClass = CREATURE_GENERATOR_1)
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

    for (i = 0; i < gpGame->garrisonPool.size(); ++i) {
        if (gpGame->garrisonPool[i].playerOwner == localPlayer) {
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

// The vector's widgets are deleted without clearing it, unlike
// delete_widgets().
TOverviewWindow::~TOverviewWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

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

void TOverviewWindow::ClearButtons(int slot)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                     slot + OVERVIEW_HERO_ARTIFACT_PAGE_1_ID,
                     widget::WIDGET_HIGHLIGHTED);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                     slot + OVERVIEW_HERO_ARTIFACT_PAGE_2_ID,
                     widget::WIDGET_HIGHLIGHTED);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                     slot + OVERVIEW_HERO_ARTIFACT_PAGE_3_ID,
                     widget::WIDGET_HIGHLIGHTED);
}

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

void TOverviewWindow::DoRollover(int codeY)
{
    if (codeY >= OVERVIEW_ROW_FIRST_ID && codeY <= 999) {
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
                g_overviewHeroIds[top]);

            switch (codeY) {
            case OVERVIEW_HERO_ARTIFACT_PAGE_1_ID:
                strcpy(gText, cOverviewText[13]);
                break;
            case OVERVIEW_HERO_ARTIFACT_PAGE_2_ID:
                strcpy(gText, cOverviewText[14]);
                break;
            case OVERVIEW_HERO_ARTIFACT_PAGE_3_ID:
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
            case OVERVIEW_HERO_LEVEL_ID:
                sprintf(gText, cHeroScreen[9]);
                break;
            case OVERVIEW_HERO_MANA_ID:
                sprintf(gText, cHeroScreen[22]);
                break;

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
                     + kNumArtifactSlots / 2 * g_overviewHeroArtifactPage[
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
                int lastBackpackIndex =
                    get_last_backpack_index(
                        top) + 1;
                if (!lastBackpackIndex) {
                    strcpy(gText, "");
                    break;
                }
                currHero->get_backpack(
                    (g_overviewBackpackStart[
                         top] + codeY
                     - OVERVIEW_HERO_BACKPACK_FIRST_ID)
                    % lastBackpackIndex).get_rollover_text(gText);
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
            case OVERVIEW_TOWN_VISITING_HERO_LEFT_ID:
            case OVERVIEW_TOWN_VISITING_HERO_RIGHT_ID:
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
                sprintf(gText, GameText->GetText(GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT),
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
                sprintf(gText, GameText->GetText(GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT),
                        GetArmyName(gDwellingType[currTown->townType][codeY - OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID], 1));
                break;

            case OVERVIEW_TOWN_SUMMONING_GROWTH_ICON_ID:
            case OVERVIEW_TOWN_SUMMONING_GROWTH_TEXT_ID:
                sprintf(gText, GameText->GetText(GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT),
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
            unsigned item = g_overviewFlaggableTop + codeY
                            - OVERVIEW_FLAGGABLE_FIRST_ID;
            if (item < m_flaggableItems.size()) {
                int itemType = m_flaggableItems[item].m_itemType;
                if (itemType < 80) {
                    strcpy(gText,
                           akCreatureTypeTraits[
                               gCreatureGenerator1Types[itemType]]
                               .m_plural_name);
                } else {
                    switch (itemType) {
                    case 'R':
                        strcpy(gText, gSpecialBuildingNames[0][0]);
                        break;
                    case 'P':
                        strcpy(gText, "Elementals");
                        break;
                    case 'Q':
                        strcpy(gText, "Golems");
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

        case OVERVIEW_RESOURCE_TOTAL_ID:
            strcpy(gText, GameText->GetText(GENERAL_TEXT_DAILY_INCOME));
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

void TOverviewWindow::setHeroArtifactPage(int row, int, int pageId)
{
    if (giOverviewType == 0) {
        if (pageId == OVERVIEW_HERO_ARTIFACT_PAGE_1_ID)
            g_overviewHeroArtifactPage[giOverviewTop[0] + row] =
                OVERVIEW_HERO_EQUIPPED_PAGE_1;
        else
            g_overviewHeroArtifactPage[giOverviewTop[0] + row] =
                OVERVIEW_HERO_EQUIPPED_PAGE_2;
        gpGame->SetupNewOverviewType(0, true);
    }
}

// Complete independently fixes the four 200-id hero rows, three
// artifact-page buttons and two backpack arrows per row, plus the keyboard
// paging extension.

// Complete's third page stays with the other page actions.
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
            // fall through: the source intentionally shares the
            // ordinary-select tail.
        case widget::WIDGET_SELECT:
            if (msg.qualifier & MESSAGE_MODIFIER_RIGHT)
                rightMouse = true;
            res = gpGame->ProcessIconSelect(msg.codeY, rightMouse);
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case OVERVIEW_SELECT_HEROES_ID:
                if (giOverviewType != 0)
                    gpGame->SetupNewOverviewType(0, true);
                gpWindowManager->UpdateScreen();
                break;
            case OVERVIEW_SELECT_TOWNS_ID:
                if (giOverviewType != 1)
                    gpGame->SetupNewOverviewType(1, true);
                gpWindowManager->UpdateScreen();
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
                if (giOverviewType == 0
                        && g_overviewHeroArtifactPage[
                               giOverviewTop[0]]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_overviewHeroArtifactPage[giOverviewTop[0]] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    gpGame->SetupNewOverviewType(0, true);
                }
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_ARTIFACT_PAGE_3_ID:
                if (giOverviewType == 0
                        && g_overviewHeroArtifactPage[
                               giOverviewTop[0] + 1]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_overviewHeroArtifactPage[
                        giOverviewTop[0] + 1] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    gpGame->SetupNewOverviewType(0, true);
                }
                break;
            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_ARTIFACT_PAGE_3_ID:
                if (giOverviewType == 0
                        && g_overviewHeroArtifactPage[
                               giOverviewTop[0] + 2]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_overviewHeroArtifactPage[
                        giOverviewTop[0] + 2] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    gpGame->SetupNewOverviewType(0, true);
                }
                break;
            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_ARTIFACT_PAGE_3_ID:
                if (giOverviewType == 0
                        && g_overviewHeroArtifactPage[
                               giOverviewTop[0] + 3]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_overviewHeroArtifactPage[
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
                res = 1;
                gpWindowManager->dialogReturn = msg.codeY;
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
