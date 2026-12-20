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
#include "creaturegenerator.h"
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

enum EOverviewView {
    OVERVIEW_HEROES,
    OVERVIEW_TOWNS,
    OVERVIEW_VIEW_COUNT
};

// Each row has its own widget IDs, storage for each kind of widget,
// and a vertical offset on the screen.
//
//   visible row            0     1     2     3
//   first widget ID      200   400   600   800
//   text/icon/bitmap slot  0    70   140   210
//   y offset (pixels)      0   116   232   348
const int g_visibleRows = 4;
const int g_rowHeight = 116;
const int g_rowSlots = 70;
const int g_arrowsPerRow = 2;
const int g_tabsPerRow = 3;
const int g_titleSlots = 3;  // Two headings for heroes, three for towns.
const int g_backpackSlotsShown = 8;
const int g_flaggableSlots = 7;
const int g_lastRowWidgetId = OVERVIEW_ROW_FIRST_ID
    + g_visibleRows * OVERVIEW_ROW_STRIDE - 1;

// Switching views preserves each list's count and scroll position.
//
// Evidence: Dreamcast overview.obj exports all fourteen non-static
// globals below. The five mutable file-static names are inferred and
// their spelling affects the Windows uninitialized data layout.
DATA(0x0069cbbc) int giOverviewItems[OVERVIEW_VIEW_COUNT];
DATA(0x0069cbc4) static unsigned char g_overviewBackpackStarts[playerData::HERO_SLOT_COUNT];
DATA(0x0069cbcc) TResourceDisplay* overviewBank;
DATA(0x0069cbd0) int iLastDynamicTop;
DATA(0x0069cbd4) static slider* g_kingdomScrollSlider;
DATA(0x0069cc10) static unsigned char g_kingdomOverviewHeroArtifactPages[playerData::HERO_SLOT_COUNT];
// The window copies the local player's hero IDs on opening. Town
// rows read the player's towns directly.
DATA(0x0069cbec) static THeroID g_overviewHeroesIds[playerData::HERO_SLOT_COUNT];
DATA(0x0069cc1c) textWidget* textWidgetTitle[g_titleSlots];
DATA(0x0069cc34) int iOverviewItems;
// Evidence: the explicit zero initializers keep this group together
// in declaration order on both Windows and Dreamcast.
DATA(0x0069cc3c) TOverviewWindow* overWin = NULL;
DATA(0x0069cc40) textWidget** textWidgetDynamic = NULL;
DATA(0x0069cc44) iconWidget** iconWidgetDynamic = NULL;
DATA(0x0069cc48) bitmapBorder** bitmapBorderDynamic = NULL;
DATA(0x0069cc4c) button** buttonDynamic = NULL;
DATA(0x0069cc50) textButton** textButtonDynamic = NULL;
DATA(0x0069cc54) int giOverviewType = OVERVIEW_HEROES;
DATA(0x0069cc58) int giOverviewTop[OVERVIEW_VIEW_COUNT] = {0};
DATA(0x0069cbe8) int iLastDynamicType;

DATA(0x0069cbe4) static int g_overviewItemTopIndex;

// The first help strip includes the date after the seven resources.
// The second strip uses only the seven resource entries.
DATA(0x00640300) static const int g_overviewHelpIds[8] = {
    19, 20, 21, 22, 23, 24, 18, 25
};

static long get_last_backpack_index(long hero_number);
static void UpdateBackpack(int iSlot);

// The town columns for defenders and visitors use these offsets from
// each column's origin. Each troop icon is 32 by 32 pixels.
//
//   x      0   18   36   54   72   90  108
//   y = 0  0         1         2         3
//      37       4         5         6
//
// Evidence: SoD 0x5d3b00 shares one cleanup index, then resets five
// insertion counters per row. The town portraits use iCurBitmap,
// the hero portrait uses curIcon. Dreamcast keeps the secondary skill
// column in iOffsetToSS, Windows computes it in the icon arguments.
// Mac 0x135528 initializes the backpack index before the bound query,
// and 0x135b50 reloads the top row for the tab highlight. Reusing the
// earlier hero index or introducing per-widget cleanup locals changes
// the Windows code.
VA(0x0051bd50, 0x25DC)
DC_ADDRESS(0x104458, 0x25a4)
MAC_ADDRESS(0x133448, 0x290c)
DC_LOC(220, 947)
void game::SetupDynamicStuff(int bUpdate, int bForceUpdate)
{
    int row;
    int item;
    int backpackCount;
    int monsterX[armyGroup::ARMY_GROUP_SLOT_COUNT] = { 0, 36, 72, 108, 18, 54, 90 };
    int monsterY[armyGroup::ARMY_GROUP_SLOT_COUNT] = { 0, 0, 0, 0, 37, 37, 37 };
    int curIcon;
    int iCurText;
    int curButton;
    int curTextButton;
    int iCurBitmap;

    if (!bForceUpdate && giOverviewType == iLastDynamicType
            && giOverviewTop[iLastDynamicType] == iLastDynamicTop)
        return;

    for (row = 0; row < g_visibleRows; row++) {
        for (item = 0; item < g_rowSlots; item++) {
            if ((textWidgetDynamic + row * g_rowSlots)[item]) {
                overWin->RemoveWidget((textWidgetDynamic + row * g_rowSlots)[item]);
                delete (textWidgetDynamic + row * g_rowSlots)[item];
                (textWidgetDynamic + row * g_rowSlots)[item] = NULL;
            }
            if ((iconWidgetDynamic + row * g_rowSlots)[item]) {
                overWin->RemoveWidget((iconWidgetDynamic + row * g_rowSlots)[item]);
                delete (iconWidgetDynamic + row * g_rowSlots)[item];
                (iconWidgetDynamic + row * g_rowSlots)[item] = NULL;
            }
            if ((bitmapBorderDynamic + row * g_rowSlots)[item]) {
                overWin->RemoveWidget((bitmapBorderDynamic + row * g_rowSlots)[item]);
                delete (bitmapBorderDynamic + row * g_rowSlots)[item];
                (bitmapBorderDynamic + row * g_rowSlots)[item] = NULL;
            }
        }

        // Retail bug: arrow insertion skips one slot per row. Cleanup
        // walks consecutive pairs and misses both arrows in row 3.
        //
        //   slot        0 1 2 3 4 5 6 7 8 9 10
        //   owner row   0 0 . 1 1 . 2 2 . 3  3
        //   cleaned     x x x x x x x x . .  .
        for (item = 0; item < g_arrowsPerRow; item++) {
            if ((buttonDynamic + row * g_arrowsPerRow)[item]) {
                overWin->RemoveWidget((buttonDynamic + row * g_arrowsPerRow)[item]);
                delete (buttonDynamic + row * g_arrowsPerRow)[item];
                (buttonDynamic + row * g_arrowsPerRow)[item] = NULL;
            }
        }

        for (item = 0; item < g_tabsPerRow; item++) {
            if ((textButtonDynamic + row * g_tabsPerRow)[item]) {
                overWin->RemoveWidget((textButtonDynamic + row * g_tabsPerRow)[item]);
                delete (textButtonDynamic + row * g_tabsPerRow)[item];
                (textButtonDynamic + row * g_tabsPerRow)[item] = NULL;
            }
        }
    }

    for (row = 0; row < g_visibleRows; row++) {
        curIcon = iCurText = curButton = curTextButton = iCurBitmap = 0;
        int rowWidgetId = row * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID;

        if (giOverviewTop[giOverviewType] + row
                >= giOverviewItems[giOverviewType])
            break;

        if (giOverviewType == OVERVIEW_TOWNS) {
            // Evidence: 0x51bf82 uses gpGame for the player lookup.
            // GetTown uses this.
            town* currTown = GetTown(gpGame->GetLocalPlayer()->towns[
                giOverviewTop[giOverviewType] + row]);
            int iLookup;
            hero* garrisonHero;
            int iOffsetToMon;
            hero* occupyingHero;
            int dwellingIndex;
            TCreatureType creature;

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                22, row * g_rowHeight + 24, 701, 113, rowWidgetId + 2,
                "OVSlot.def", 6, 0, false, 0,
                widget::ICON_WIDGET);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
            curIcon++;

            strcpy(gText, currTown->cName.c_str());
            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                96, row * g_rowHeight + 32, 132, 19, gText, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 3,
                font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET);
            overWin->AddWidget((textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
            iCurText++;

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                27, row * g_rowHeight + 30, 58, 64,
                rowWidgetId + OVERVIEW_TOWN_PORTRAIT_ID,
                "itpt.def", currTown->GetPortraitFrame(false),
                0, false, 0, widget::ICON_WIDGET);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
            curIcon++;

            iLookup = 0;
            if (currTown->HasBuilding(HALL_TOWN_ID, false))
                iLookup = 1;
            else if (currTown->HasBuilding(HALL_CITY_ID, false))
                iLookup = 2;
            else if (currTown->HasBuilding(HALL_CAPITOL_ID, false))
                iLookup = 3;

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                91, row * g_rowHeight + 55, 38, 38, rowWidgetId + 51,
                "itmtl.def", iLookup, 0, false, 0,
                widget::ICON_WIDGET);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
            curIcon++;

            iLookup = 3;
            if (currTown->HasBuilding(CASTLE_FORT_ID, false))
                iLookup = 0;
            else if (currTown->HasBuilding(CASTLE_CITADEL_ID, false))
                iLookup = 1;
            else if (currTown->HasBuilding(CASTLE_CASTLE_ID, false))
                iLookup = 2;

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                133, row * g_rowHeight + 55, 38, 38, rowWidgetId + 52,
                "itmcl.def", iLookup, 0, false, 0,
                widget::ICON_WIDGET);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
            curIcon++;

            sprintf(gText, "%d", currTown->get_gold_income(true));
            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                180, row * g_rowHeight + 77, 62, 20, gText, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 68,
                font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
            overWin->AddWidget((textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
            iCurText++;

            garrisonHero = NULL;
            if (currTown->garrisonHero != eHeroNone)
                garrisonHero = GetHero(currTown->garrisonHero);
            if (garrisonHero) {
                (bitmapBorderDynamic + row * g_rowSlots)[iCurBitmap] = new bitmapBorder(
                    265, row * g_rowHeight + 30, 58, 64,
                    rowWidgetId + OVERVIEW_TOWN_GARRISON_HERO_ID,
                    akHeroTraits[garrisonHero->portrait].m_large_portrait_name,
                    widget::BITMAP_BORDER);
                if (!(bitmapBorderDynamic + row * g_rowSlots)[iCurBitmap])
                    MemError();
                overWin->AddWidget((bitmapBorderDynamic + row * g_rowSlots)[iCurBitmap], -1);
                iCurBitmap++;
            }

            iOffsetToMon = 0;
            for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                if (currTown->get_army().armies[item] != eCreatureNone
                        && currTown->get_army().numTroops[item] > 0) {
                    (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                        monsterX[item] + 336,
                        monsterY[item] + 27 + row * g_rowHeight,
                        32, 32,
                        rowWidgetId + item + OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID,
                        "cprsmall.def",
                        currTown->get_army().armies[item] + 2,
                        0, false, 0, widget::ICON_WIDGET);
                    if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
                    curIcon++;

                    sprintf(gText, "%d",
                            currTown->get_army().numTroops[item]);
                    (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                        monsterX[item] + 347,
                        monsterY[item] + 48 + row * g_rowHeight,
                        20, 11, gText, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + item + OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID,
                        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET);
                    overWin->AddWidget(
                        (textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
                    iCurText++;
                    iOffsetToMon++;
                }
            }

            occupyingHero = NULL;
            if (currTown->occupyingHero != eHeroNone)
                occupyingHero = GetHero(currTown->occupyingHero);
            if (occupyingHero) {
                (bitmapBorderDynamic + row * g_rowSlots)[iCurBitmap] = new bitmapBorder(
                    497, row * g_rowHeight + 30, 58, 64,
                    rowWidgetId + OVERVIEW_TOWN_VISITING_HERO_ID,
                    akHeroTraits[occupyingHero->portrait].m_large_portrait_name,
                    widget::BITMAP_BORDER);
                if (!(bitmapBorderDynamic + row * g_rowSlots)[iCurBitmap])
                    MemError();
                overWin->AddWidget((bitmapBorderDynamic + row * g_rowSlots)[iCurBitmap], -1);
                iCurBitmap++;

                iOffsetToMon = 0;
                for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                    if (occupyingHero->heroArmy.armies[item] != eCreatureNone
                            && occupyingHero->heroArmy.numTroops[item] > 0) {
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                            monsterX[item] + 568,
                            monsterY[item] + 27 + row * g_rowHeight,
                            32, 32,
                            rowWidgetId + item + OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID,
                            "cprsmall.def",
                            occupyingHero->heroArmy.armies[item] + 2,
                            0, false, 0, widget::ICON_WIDGET);
                        if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                            MemError();
                        overWin->AddWidget(
                            (iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
                        curIcon++;

                        sprintf(gText, "%d",
                                occupyingHero->heroArmy.numTroops[item]);
                        (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                            monsterX[item] + 571,
                            monsterY[item] + 48 + row * g_rowHeight,
                            28, 11, gText, "tiny.fnt", font::PRIMARY,
                            rowWidgetId + item + OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID,
                            font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET);
                        overWin->AddWidget(
                            (textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
                        iCurText++;
                        iOffsetToMon++;
                    }
                }
            }

            iOffsetToMon = 0;
            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                iOffsetToMon * 37 + 26, row * g_rowHeight + 102, 54, 32,
                (*GameText)[GENERAL_TEXT_CREATURE_BONUSES],
                "smalfont.fnt", font::HEADING,
                rowWidgetId + 97, font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET);
            overWin->AddWidget((textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
            iCurText++;

            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                iOffsetToMon * 37 + 373, row * g_rowHeight + 102, 56, 32,
                (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE],
                "smalfont.fnt", font::HEADING,
                rowWidgetId + 47, font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET);
            overWin->AddWidget((textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
            iCurText++;

            for (item = 0; item < kNumCreatureTypesPerTown; item++) {
                if (!currTown->HasBuilding(DWELLING_0_ID + item, true))
                    continue;

                dwellingIndex = item;
                if (currTown->HasBuilding(
                        DWELLING_0_UPG_ID + item, true))
                    dwellingIndex = item + kNumCreatureTypesPerTown;

                creature = gDwellingType[currTown->townType][dwellingIndex];
                (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                    iOffsetToMon * 37 + 78, row * g_rowHeight + 102,
                    32, 32,
                    rowWidgetId + dwellingIndex + OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID,
                    "cprsmall.def", creature + 2, 0, false, 0,
                    widget::ICON_WIDGET);
                if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                    MemError();
                overWin->AddWidget(
                    (iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
                curIcon++;

                // Dead in retail (never read; SoD 3.1 /Od 0x5d5020, unconfirmed in Complete):
                // The label uses the town's adjusted growth below.
                int growth = akCreatureTypeTraits[creature].growthRate;
                sprintf(gText, "+%d",
                        currTown->get_growth_rate(dwellingIndex));
                textWidgetDynamic[row * g_rowSlots + iCurText] = new textWidget(
                    iOffsetToMon * 37 + 81, row * g_rowHeight + 123,
                    28, 11, gText, "tiny.fnt", font::PRIMARY,
                    rowWidgetId + dwellingIndex + OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID,
                    font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET);
                overWin->AddWidget(
                    textWidgetDynamic[row * g_rowSlots + iCurText], -1);
                iCurText++;

                (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                    iOffsetToMon * 37 + 431, row * g_rowHeight + 102,
                    32, 32,
                    rowWidgetId + dwellingIndex + OVERVIEW_TOWN_RECRUIT_FIRST_ID,
                    "cprsmall.def", creature + 2, 0, false, 0,
                    widget::ICON_WIDGET);
                if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                    MemError();
                overWin->AddWidget(
                    (iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
                curIcon++;

                sprintf(gText, "%d", currTown->population[dwellingIndex]);
                (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                    iOffsetToMon * 37 + 434, row * g_rowHeight + 123,
                    28, 11, gText, "tiny.fnt", font::PRIMARY,
                    rowWidgetId + dwellingIndex + OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID,
                    font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET);
                overWin->AddWidget(
                    (textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
                iCurText++;
                iOffsetToMon++;
            }

            if (currTown->townType == eTownDungeon
                    && currTown->HasBuilding(const_portal_of_summoning, true)) {
                if (currTown->summoningType == eCreatureNone)
                    currTown->SetSummoningGenerator();
                if (currTown->summoningType != eCreatureNone) {
                    (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                        iOffsetToMon * 37 + 78, row * g_rowHeight + 102,
                        32, 32,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_GROWTH_ICON_ID,
                        "cprsmall.def", currTown->summoningType + 2,
                        0, false, 0, widget::ICON_WIDGET);
                    if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
                    curIcon++;

                    textWidgetDynamic[row * g_rowSlots + iCurText] = new textWidget(
                        iOffsetToMon * 37 + 81, row * g_rowHeight + 123,
                        28, 11, "+0", "tiny.fnt", font::PRIMARY,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_GROWTH_TEXT_ID,
                        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET);
                    overWin->AddWidget(
                        textWidgetDynamic[row * g_rowSlots + iCurText], -1);
                    iCurText++;

                    (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                        iOffsetToMon * 37 + 431, row * g_rowHeight + 102,
                        32, 32,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_PORTAL_ICON_ID,
                        "cprsmall.def", currTown->summoningType + 2,
                        0, false, 0, widget::ICON_WIDGET);
                    if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
                    curIcon++;

                    sprintf(gText, "%d", currTown->summoningPopulation);
                    (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                        iOffsetToMon * 37 + 434, row * g_rowHeight + 123,
                        28, 11, gText, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_PORTAL_TEXT_ID,
                        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET);
                    overWin->AddWidget(
                        (textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
                    iCurText++;
                }
            }
        } else {
            int iHero = giOverviewTop[OVERVIEW_HEROES] + row;
            hero* currHero = GetHero(g_overviewHeroesIds[iHero]);

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                22, row * g_rowHeight + 24, 701, 113, rowWidgetId + 2,
                "OVSlot.def",
                g_kingdomOverviewHeroArtifactPages[iHero]
                        == OVERVIEW_HERO_BACKPACK_PAGE ? 5 : 4,
                0, false, 0,
                widget::ICON_WIDGET);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
            curIcon++;

            // This label gets offset 186. The click and hover cases for
            // the hero's name still test 104.
            strcpy(gText, currHero->name);
            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                97, row * g_rowHeight + 31, 185, 20, gText, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 186,
                font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET);
            overWin->AddWidget((textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
            iCurText++;

            (bitmapBorderDynamic + row * g_rowSlots)[curIcon] = new bitmapBorder(
                27, row * g_rowHeight + 30, 58, 64,
                rowWidgetId + OVERVIEW_HERO_VIEW_ICON_ID,
                akHeroTraits[currHero->portrait].m_large_portrait_name,
                widget::BITMAP_BORDER);
            if (!(bitmapBorderDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget((bitmapBorderDynamic + row * g_rowSlots)[curIcon], -1);
            curIcon++;

            for (item = 0; item < kNumPrimarySkills; item++) {
                sprintf(gText, "%d", currHero->GetPrimarySkill(item));
                (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                    item * 36 + 102, row * g_rowHeight + 82,
                    30, 20, gText, "smalfont.fnt", font::PRIMARY,
                    rowWidgetId + item + 154,
                    font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
                overWin->AddWidget(
                    (textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
                iCurText++;

                (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                    item * 36 + 100, row * g_rowHeight + 50,
                    32, 32,
                    rowWidgetId + item + OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID,
                    "pskil32.def", item, 0, false, 0,
                    widget::ICON_WIDGET);
                if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                    MemError();
                overWin->AddWidget(
                    (iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
                curIcon++;
            }

            const int luck = limit(-3, currHero->GetLuck(NULL, false, true), 3);
            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                246, row * g_rowHeight + 52, 30, 20,
                rowWidgetId + OVERVIEW_HERO_LUCK_ID,
                "ILCK30.def", luck + 3, 0, false, 0,
                widget::ICON_WIDGET);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
            curIcon++;

            int morale = limit(-3, currHero->GetMorale(NULL, false, true), 3);
            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                246, row * g_rowHeight + 77, 30, 20,
                rowWidgetId + OVERVIEW_HERO_MORALE_ID,
                "IMRL30.def", morale + 3, 0, false, 0,
                widget::ICON_WIDGET);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
            curIcon++;

            int iOffsetToMon = 0;
            for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                if (currHero->heroArmy.armies[item] != eCreatureNone
                        && currHero->heroArmy.numTroops[item] > 0) {
                    (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                        iOffsetToMon * 36 + 28, row * g_rowHeight + 101,
                        32, 32,
                        rowWidgetId + item + OVERVIEW_HERO_ARMY_FIRST_ID,
                        "cprsmall.def", currHero->heroArmy.armies[item] + 2,
                        0, false, 0, widget::ICON_WIDGET);
                    if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
                    curIcon++;

                    sprintf(gText, "%d", currHero->heroArmy.numTroops[item]);
                    (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                        iOffsetToMon * 36 + 39, row * g_rowHeight + 122,
                        20, 11, gText, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + item + OVERVIEW_HERO_ARMY_COUNT_FIRST_ID,
                        font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET);
                    overWin->AddWidget(
                        (textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
                    iCurText++;
                    iOffsetToMon++;
                }
            }

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                398, row * g_rowHeight + 30, 32, 32,
                rowWidgetId + OVERVIEW_HERO_SPECIALTY_ID,
                "un32.def", currHero->id, 0, false, 0,
                widget::ICON_WIDGET);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
            curIcon++;

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                352, row * g_rowHeight + 29, 32, 32,
                rowWidgetId + OVERVIEW_HERO_EXPERIENCE_ID,
                "pskil32.def", 4, 0, false, 0,
                widget::ICON_WIDGET);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
            curIcon++;

            if (currHero->experience < 10000)
                sprintf(gText, "%d", currHero->experience);
            else
                sprintf(gText, "%dk", currHero->experience / 1000);
            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                346, row * g_rowHeight + 49, 48, 20, gText, "tiny.fnt",
                font::PRIMARY, rowWidgetId + 190,
                font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
            overWin->AddWidget((textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
            iCurText++;

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                302, row * g_rowHeight + 29, 32, 32,
                rowWidgetId + OVERVIEW_HERO_MANA_ID,
                "pskil32.def", 5, 0, false, 0,
                widget::ICON_WIDGET);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget((iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
            curIcon++;

            sprintf(gText, "%d/%d", currHero->mana,
                    currHero->GetMaxMana());
            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                294, row * g_rowHeight + 49, 48, 20, gText, "tiny.fnt",
                font::PRIMARY, rowWidgetId + 192,
                font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
            overWin->AddWidget((textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
            iCurText++;

            for (item = 0; item < kNumSecSkillsPerHero; item++) {
                int skill = currHero->GetNthSS(item);
                if (skill != -1) {
                    iconWidgetDynamic[row * g_rowSlots + curIcon] = new iconWidget(
                        item * 36 + 433, row * g_rowHeight + 29,
                        32, 32,
                        rowWidgetId + item + OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID,
                        "secsk32.def",
                        (skill + 1) * kNumMasteries
                            + currHero->SSLevel[skill] - 1,
                        0, false, 0, widget::ICON_WIDGET);
                    if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
                    curIcon++;
                }
            }

            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                294, row * g_rowHeight + 71, 93, 20, (*GameText)[GENERAL_TEXT_ARTIFACTS],
                "smalfont.fnt", font::PRIMARY, rowWidgetId + 139,
                font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
            overWin->AddWidget((textWidgetDynamic + row * g_rowSlots)[iCurText], -1);
            iCurText++;

            type_artifact artifact;
            if (g_kingdomOverviewHeroArtifactPages[iHero]
                    == OVERVIEW_HERO_BACKPACK_PAGE) {
                item = 0;
                backpackCount = currHero->get_last_backpack_index() + 1;
                while (item < g_backpackSlotsShown && item < backpackCount) {
                    artifact = currHero->get_backpack(
                        (g_overviewBackpackStarts[iHero] + item)
                            % backpackCount);
                    iconWidgetDynamic[row * g_rowSlots + curIcon] = new iconWidget(
                        item * 48 + 316, row * g_rowHeight + 90,
                        44, 44,
                        rowWidgetId + item + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                        "artifact.def", artifact.type,
                        0, false, 0, widget::ICON_WIDGET);
                    if (!iconWidgetDynamic[row * g_rowSlots + curIcon])
                        MemError();
                    overWin->AddWidget(
                        iconWidgetDynamic[row * g_rowSlots + curIcon], -1);

                    if (artifact.type == eArtifactNone)
                        overWin->WidgetClearStatus(
                            rowWidgetId + item + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                            widget::WIDGET_DRAWN);
                    curIcon++;
                    item++;
                }

                // Insertion leaves a gap after each pair. See the cleanup loop above.
                const int arrowStride = 3;
                (buttonDynamic + row * arrowStride)[curButton] = new button(
                    291, row * g_rowHeight + 90, 22, 46,
                    rowWidgetId + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID,
                    "hsbtns3.def", 0, 1, false, 0, widget::BUTTON);
                if (!(buttonDynamic + row * arrowStride)[curButton])
                    MemError();
                overWin->AddWidget((buttonDynamic + row * arrowStride)[curButton], -1);
                curButton++;

                (buttonDynamic + row * arrowStride)[curButton] = new button(
                    697, row * g_rowHeight + 90, 22, 46,
                    rowWidgetId + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID,
                    "hsbtns5.def", 0, 1, false, 0, widget::BUTTON);
                if (!(buttonDynamic + row * arrowStride)[curButton])
                    MemError();
                overWin->AddWidget((buttonDynamic + row * arrowStride)[curButton], -1);
                curButton++;
            } else {
                for (item = 0; item < kNumRoEArtifactSlots / 2; item++) {
                    int artifactSlot = (g_kingdomOverviewHeroArtifactPages[iHero]
                                * (kNumRoEArtifactSlots / 2) + item)
                            % kNumRoEArtifactSlots;
                    artifact = currHero->get_artifact(TArtifactSlot(artifactSlot));
                    (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                        item * 48 + 292, row * g_rowHeight + 90,
                        44, 44,
                        rowWidgetId + item + OVERVIEW_HERO_ARTIFACT_FIRST_ID,
                        "artifact.def", artifact.type,
                        0, false, 0, widget::ICON_WIDGET);
                    if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon], -1);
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

            (textButtonDynamic + row * g_tabsPerRow)[curTextButton] = new textButton(
                386, row * g_rowHeight + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_EQUIPPED_PAGE_ID,
                "OvButn3.def", (*GameText)[GENERAL_TEXT_EQUIPPED],
                "smalfont.fnt", 0, 1, false, 0, widget::BUTTON, font::HEADING);
            if (!(textButtonDynamic + row * g_tabsPerRow)[curTextButton])
                MemError();
            overWin->AddWidget((textButtonDynamic + row * g_tabsPerRow)[curTextButton], -1);
            curTextButton++;

            (textButtonDynamic + row * g_tabsPerRow)[curTextButton] = new textButton(
                498, row * g_rowHeight + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID,
                "OvButn3.def", (*GameText)[GENERAL_TEXT_MISCELLANEOUS],
                "smalfont.fnt", 0, 1, false, 0, widget::BUTTON, font::HEADING);
            if (!(textButtonDynamic + row * g_tabsPerRow)[curTextButton])
                MemError();
            overWin->AddWidget((textButtonDynamic + row * g_tabsPerRow)[curTextButton], -1);
            curTextButton++;

            (textButtonDynamic + row * g_tabsPerRow)[curTextButton] = new textButton(
                610, row * g_rowHeight + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_BACKPACK_PAGE_ID,
                "OvButn3.def", (*GameText)[GENERAL_TEXT_BACKPACK],
                "smalfont.fnt", 0, 1, false, 0, widget::BUTTON, font::HEADING);
            if (!(textButtonDynamic + row * g_tabsPerRow)[curTextButton])
                MemError();
            overWin->AddWidget((textButtonDynamic + row * g_tabsPerRow)[curTextButton], -1);
            curTextButton++;

            switch (g_kingdomOverviewHeroArtifactPages[
                giOverviewTop[OVERVIEW_HEROES] + row]) {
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
        overWin->DrawWindow(false, 110, g_lastRowWidgetId);
        gpWindowManager->UpdateScreen();
    }

}

// A list of N items has N - 3 positions for its four visible rows,
// with one position even if all the items fit.
VA(0x0051e330, 0x33A)
DC_ADDRESS(0x1069fc, 0x31a)
MAC_ADDRESS(0x135d54, 0x3d4)
DC_LOC(1170, 81)
void game::SetupNewOverviewType(int iWhichType, bool bUpdate)
{
    giOverviewType = iWhichType;
    iOverviewItems = giOverviewType == OVERVIEW_HEROES
        ? gpGame->GetLocalPlayer()->numHeroes
        : gpGame->GetLocalPlayer()->numTowns;

    if (giOverviewTop[giOverviewType] > iOverviewItems - g_visibleRows)
        giOverviewTop[giOverviewType] = iOverviewItems - g_visibleRows;
    if (giOverviewTop[giOverviewType] < 0)
        giOverviewTop[giOverviewType] = 0;

    if (giOverviewItems[giOverviewType] > g_visibleRows) {
        g_kingdomScrollSlider->SetResolution(
            giOverviewItems[giOverviewType] - (g_visibleRows - 1));
        g_kingdomScrollSlider->SetState(giOverviewTop[giOverviewType]);
    } else {
        g_kingdomScrollSlider->SetResolution(1);
    }

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = giOverviewType == OVERVIEW_TOWNS
        ? OVERVIEW_SELECT_HEROES_ID : OVERVIEW_SELECT_TOWNS_ID;
    msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.extra = widget::WIDGET_DIMMED;
    overWin->BroadcastMessage(msg);

    msg.codeY = giOverviewType == OVERVIEW_HEROES
        ? OVERVIEW_SELECT_HEROES_ID : OVERVIEW_SELECT_TOWNS_ID;
    msg.codeX = widget::WIDGET_SET_STATUS;
    overWin->BroadcastMessage(msg);

    unsigned short titleXOffs[OVERVIEW_VIEW_COUNT][g_titleSlots] = {
        {28, 435, 459}, {28, 266, 499}
    };
    unsigned short titleWidths[OVERVIEW_VIEW_COUNT][g_titleSlots] = {
        {250, 287, 241}, {230, 213, 213}
    };

    int title;
    for (title = 0; title < g_titleSlots; title++) {
        if (textWidgetTitle[title]) {
            overWin->RemoveWidget(textWidgetTitle[title]);
            delete textWidgetTitle[title];
            textWidgetTitle[title] = NULL;
        }
    }

    if (giOverviewType == OVERVIEW_HEROES) {
        for (title = 0; title < 2; title++) {
            strcpy(gText, cOverviewText[title]);
            textWidgetTitle[title] = new textWidget(
                titleXOffs[giOverviewType][title], 3,
                titleWidths[giOverviewType][title], 20, gText,
                "medfont.fnt",
                font::PRIMARY, title + 110,
                font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
            overWin->AddWidget(textWidgetTitle[title], -1);
        }
    } else {
        for (title = 0; title < g_titleSlots; title++) {
            strcpy(gText, cOverviewText[title + 3]);
            textWidgetTitle[title] = new textWidget(
                titleXOffs[giOverviewType][title], 3,
                titleWidths[giOverviewType][title], 20, gText,
                DATA_COMPGEN(0x0065f2ec, overviewMedfontFnt, "medfont.fnt"),
                font::PRIMARY, title + 110,
                font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
            overWin->AddWidget(textWidgetTitle[title], -1);
        }
    }

    SetupDynamicStuff(0, 0);
    if (bUpdate)
        overWin->DrawWindow(bUpdate, 100, g_lastRowWidgetId);
}

// The column reuses each icon and count label as the list scrolls.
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

VA(0x0051e7c0, 0x2A)
DC_ADDRESS(0x106d98, 0x32)
MAC_ADDRESS(0x1362b0, 0x74)
OD_ADDRESS(0x5d8420, 0x50)
DC_LOC(1279, 6)
void TOverviewWindow::UpdateFlaggableIcons()
{
    for (int i = 0; i < g_flaggableSlots; ++i)
        UpdateFlaggableIcon(i);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

// Retail bug: size() is unsigned. With fewer than seven categories
// the limit wraps, so Next can scroll beyond the last object and
// End can set a negative top index.
//
// Evidence: the two unsigned comparisons are at 0x51e83c and 0x51e861.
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
        if (g_overviewItemTopIndex < m_flaggableItems.size() - g_flaggableSlots)
            ++g_overviewItemTopIndex;
        break;
    case OVERVIEW_FLAGGABLE_END:
        if (g_overviewItemTopIndex < m_flaggableItems.size() - g_flaggableSlots)
            g_overviewItemTopIndex = m_flaggableItems.size() - g_flaggableSlots;
        break;
    }

    UpdateFlaggableIcons();
    gpWindowManager->UpdateScreen(731, 45, 66, 398);
}

// Allocate space for forty rows, but initialize and tear down only
// the four visible rows. Mine counts use IDs 20..26 and daily income
// uses ID 27.
VA(0x0051e8d0, 0x57B)
DC_ADDRESS(0x106e90, 0x7d6)
MAC_ADDRESS(0x1363e4, 0x8cc)
DC_LOC(1314, 212)
void game::Overview()
{
    int row;
    int item;

    giOverviewReturnAction = -1;
    giOverviewReturnActionExtra = -1;

    message msg;
    msg.id = MESSAGE_WIDGET;

    gpAdvManager->TrimLoopingSounds(4);
    gpAdvManager->DemobilizeCurrHero(false, true);
    gpWindowManager->FadeScreen(1, 4, true);

    MEMSET(textWidgetTitle, 0, sizeof(textWidgetTitle), item);

    const int allocatedRows = 40;
    textWidgetDynamic = new textWidget*[allocatedRows * g_rowSlots];
    iconWidgetDynamic = new iconWidget*[allocatedRows * g_rowSlots];
    bitmapBorderDynamic = new bitmapBorder*[allocatedRows * g_rowSlots];
    buttonDynamic = new button*[allocatedRows * g_arrowsPerRow];
    textButtonDynamic = new textButton*[allocatedRows * g_tabsPerRow];

    for (row = 0; row < g_visibleRows; row++) {
        const int widgetBase = row * g_rowSlots;
        for (item = 0; item < g_rowSlots; item++) {
            (textWidgetDynamic + widgetBase)[item] = NULL;
            (iconWidgetDynamic + widgetBase)[item] = NULL;
            (bitmapBorderDynamic + widgetBase)[item] = NULL;
        }
        for (item = 0; item < g_arrowsPerRow; item++)
            (buttonDynamic + row * g_arrowsPerRow)[item] = NULL;
        for (item = 0; item < g_tabsPerRow; item++)
            (textButtonDynamic + row * g_tabsPerRow)[item] = NULL;
    }

    iLastDynamicType = -1;
    iLastDynamicTop = -1;

    giOverviewItems[OVERVIEW_HEROES] = 0;
    for (item = 0; item < gpGame->GetLocalPlayer()->numHeroes; item++) {
        g_overviewHeroesIds[giOverviewItems[OVERVIEW_HEROES]] =
            gpGame->GetLocalPlayer()->heroes[item];
        giOverviewItems[OVERVIEW_HEROES]++;
    }
    giOverviewItems[OVERVIEW_TOWNS] = gpGame->GetLocalPlayer()->numTowns;

    for (item = 0; item < giOverviewItems[OVERVIEW_HEROES]; item++) {
        g_kingdomOverviewHeroArtifactPages[item] = OVERVIEW_HERO_EQUIPPED_PAGE;
        g_overviewBackpackStarts[item] = 0;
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

    for (item = 0; item < minePool.size(); item++) {
        if (minePool[item].playerOwner == gpGame->GetLocalPlayerGamePos()
                && !minePool[item].is_abandoned
                && minePool[item].type >= 0
                && minePool[item].type <= GOLD)
            res[minePool[item].type]++;
    }

    for (item = 0; item < NUM_RESOURCES; item++) {
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.extra = reinterpret_cast<int>(gText);
        sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                res[item]);
        msg.codeY = item + 20;
        overWin->BroadcastMessage(msg);
    }

    g_overviewItemTopIndex = 0;
    overWin->UpdateFlaggableIcons();

    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 27;
    msg.extra = reinterpret_cast<int>(gText);
    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
            ComputeDailyGold(gpGame->GetLocalPlayerGamePos(), true));
    overWin->BroadcastMessage(msg);

    SetupNewOverviewType(giOverviewType, false);
    overWin->DoModal(true);
    gpWindowManager->FadeScreen(1, 4, true);

    for (row = 0; row < g_visibleRows; row++) {
        const int widgetBase = row * g_rowSlots;
        for (item = 0; item < g_rowSlots; item++) {
            if ((textWidgetDynamic + widgetBase)[item])
                delete (textWidgetDynamic + widgetBase)[item];
            if ((iconWidgetDynamic + widgetBase)[item])
                delete (iconWidgetDynamic + widgetBase)[item];
            if ((bitmapBorderDynamic + widgetBase)[item])
                delete (bitmapBorderDynamic + widgetBase)[item];
        }
        for (item = 0; item < g_arrowsPerRow; item++) {
            if ((buttonDynamic + row * g_arrowsPerRow)[item])
                delete (buttonDynamic + row * g_arrowsPerRow)[item];
        }
        for (item = 0; item < g_tabsPerRow; item++) {
            if ((textButtonDynamic + row * g_tabsPerRow)[item])
                delete (textButtonDynamic + row * g_tabsPerRow)[item];
        }
    }

    for (item = 0; item < g_titleSlots; item++) {
        if (textWidgetTitle[item]) {
            delete textWidgetTitle[item];
            textWidgetTitle[item] = NULL;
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
    message msg;

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;

    while (i < g_backpackSlotsShown && i < backpackCount) {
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
    overWin->DrawWindow(false,
        iSlotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID,
        iSlotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID + g_backpackSlotsShown - 1);
    gpWindowManager->UpdateScreen(293, iSlot * g_rowHeight + 91, 428, 46);
}

// Dead in retail (never called; SoD 3.1 /Od 0x5dd220, unconfirmed in Complete):
// Redraw the nine equipped items in one row. The current window
// rebuilds all rows when either equipment tab is pressed.
DC_ADDRESS(0x1077e8, 0x100)
DC_LOC(1562, 30)
static void UpdateArtifacts(int iSlot)
{
    int i;
    int slotOff = iSlot * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID;
    int heroNumber = giOverviewTop[giOverviewType] + iSlot;
    hero* currHero = gpGame->GetHero(g_overviewHeroesIds[heroNumber]);
    message msg;
    int artifactSlot;
    type_artifact artifact;
    msg.id = MESSAGE_WIDGET;
    for (i = 0; i < kNumRoEArtifactSlots / 2; ++i) {
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = slotOff + OVERVIEW_HERO_ARTIFACT_FIRST_ID + i;
        artifactSlot =
            (g_kingdomOverviewHeroArtifactPages[heroNumber] * (kNumRoEArtifactSlots / 2)
                + i) % kNumRoEArtifactSlots;
        artifact = currHero->get_artifact(TArtifactSlot(artifactSlot));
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
    gpWindowManager->UpdateScreen(293, iSlot * g_rowHeight + 91, 428, 46);
}

VA(0x005225d0, 0x55)
DC_ADDRESS(0x1078e8, 0x8c)
MAC_ADDRESS(0x136e7c, 0x90)
OD_ADDRESS(0x5da240, 0x57)
DC_LOC(1597, 8)
static long get_last_backpack_index(long hero_number)
{
    if (hero_number >= gpGame->GetLocalPlayer()->numHeroes)
        return 0;
    THeroID heroId = gpGame->GetLocalPlayer()->heroes[hero_number];
    hero* currHero = gpGame->GetHero(heroId);
    return currHero->get_last_backpack_index();
}

// Evidence: SoD 0x5da240 saves the hero ID before looking up the hero,
// and 0x5dd3f0 checks rightMouse in both view selectors. Together these
// details recover the Windows expansions of the two arrow handlers.
DC_ADDRESS(0x107974, 0x42)
MAC_ADDRESS(0x136f0c, 0x84)
DC_LOC(1612, 12)
static void increment_backpack_start(long slot)
{
    long heroNumber = giOverviewTop[giOverviewType] + slot;
    long backpackCount = get_last_backpack_index(heroNumber) + 1;
    if (backpackCount > g_backpackSlotsShown) {
        g_overviewBackpackStarts[heroNumber] =
            (g_overviewBackpackStarts[heroNumber] + 1) % backpackCount;
        UpdateBackpack(slot);
    }
}

// Retail bug: the left arrow uses the last index as the item count.
// With nine items it does nothing. With ten it wraps from 0 to 8,
// skipping 9 as a starting position.
//
// Evidence: SoD 0x5de1ba and Complete 0x52212d compare the index with
// eight, then use that same index as the divisor.
DC_ADDRESS(0x1079b8, 0x42)
MAC_ADDRESS(0x136f90, 0x84)
DC_LOC(1629, 12)
static void decrement_backpack_start(long slot)
{
    long heroNumber = giOverviewTop[giOverviewType] + slot;
    long lastBackpackIndex = get_last_backpack_index(heroNumber);
    if (lastBackpackIndex > g_backpackSlotsShown) {
        g_overviewBackpackStarts[heroNumber] =
            (g_overviewBackpackStarts[heroNumber] + lastBackpackIndex - 1)
            % lastBackpackIndex;
        UpdateBackpack(slot);
    }
}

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
            currHero->get_location_special_terrain());
        spell_book_window.DoModal(false);
    } else if (artifact.type != eArtifactNone) {
        NormalDialog(
            artifact.get_description().c_str(),
            right_mouse ? NORMAL_DIALOG_POPUP
                        : NORMAL_DIALOG_DEFAULT,
            -1, 28);
    }
}

// Decode the visible row first. Army and recruit quantities fall
// through to the same actions as the icons above them.
VA(0x0051ee50, 0xBD0)
DC_ADDRESS(0x107a90, 0xa10)
MAC_ADDRESS(0x1370fc, 0xd90)
DC_LOC(1663, 344)
int game::ProcessIconSelect(int codeY, bool bRightMouse)
{
    int iSlot;
    hero* currHero;
    town* currTown;
    int index;

    if (codeY >= OVERVIEW_ROW_FIRST_ID && codeY <= g_lastRowWidgetId) {
        iSlot = (codeY - OVERVIEW_ROW_FIRST_ID) / OVERVIEW_ROW_STRIDE;
        // DoRollover also accepts the first empty row. It has a
        // background but no newly created hero or town controls.
        if (giOverviewTop[giOverviewType] + iSlot > giOverviewItems[giOverviewType])
            return 0;
        codeY -= OVERVIEW_ROW_FIRST_ID;
        codeY %= OVERVIEW_ROW_STRIDE;

        if (giOverviewType == OVERVIEW_HEROES) {
            currHero = GetHero(
                g_overviewHeroesIds[giOverviewTop[giOverviewType] + iSlot]);

            switch (codeY) {
            case OVERVIEW_HERO_EQUIPPED_PAGE_ID:
                if (bRightMouse)
                    NormalDialog(cOverviewText[8], NORMAL_DIALOG_POPUP);
                break;
            case OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID:
                if (bRightMouse)
                    NormalDialog(cOverviewText[9], NORMAL_DIALOG_POPUP);
                break;
            case OVERVIEW_HERO_BACKPACK_PAGE_ID:
                if (bRightMouse)
                    NormalDialog(cOverviewText[10], NORMAL_DIALOG_POPUP);
                break;

            case OVERVIEW_HERO_VIEW_ICON_ID:
            case OVERVIEW_HERO_VIEW_NAME_ID:
                HeroView(g_overviewHeroesIds[giOverviewTop[giOverviewType] + iSlot],
                         1, 1, false);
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
                codeY -= armyGroup::ARMY_GROUP_SLOT_COUNT;
            case OVERVIEW_HERO_ARMY_FIRST_ID:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 1:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 2:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 3:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 4:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 5:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 6:
                index = codeY - OVERVIEW_HERO_ARMY_FIRST_ID;
                gpGame->ViewArmy(currHero->heroArmy, index, currHero, NULL,
                                 119, 20,
                                 currHero->heroArmy.GetNumArmies() > 1,
                                 bRightMouse);
                if (!bRightMouse)
                    SetupDynamicStuff(1, 1);
                break;

            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 1:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 2:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 3:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 4:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 5:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 6:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 7:
                index = currHero->GetNthSS(
                    codeY - OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID);
                NormalDialog(
                    akSSkillTraits[index].m_levelDescriptions[
                        currHero->SSLevel[index] - 1],
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                    -1, -1, RES_SECONDARY_SKILL,
                    (index + 1) * kNumMasteries
                        + currHero->SSLevel[index] - 1);
                break;

            case OVERVIEW_HERO_ARTIFACT_FIRST_ID:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 1:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 2:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 3:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 4:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 5:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 6:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 7:
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 8: {
                int heroNumber = giOverviewTop[giOverviewType] + iSlot;
                int artifactSlot =
                    (g_kingdomOverviewHeroArtifactPages[heroNumber]
                         * (kNumRoEArtifactSlots / 2)
                     + codeY - OVERVIEW_HERO_ARTIFACT_FIRST_ID)
                    % kNumRoEArtifactSlots;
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
                int heroNumber = giOverviewTop[giOverviewType] + iSlot;
                int backpackCount = get_last_backpack_index(heroNumber) + 1;
                if (!backpackCount)
                    break;
                int backpackSlot = (g_overviewBackpackStarts[heroNumber]
                                    + codeY - OVERVIEW_HERO_BACKPACK_FIRST_ID)
                                   % backpackCount;
                show_artifact(currHero, currHero->get_backpack(backpackSlot),
                              bRightMouse);
                break;
            }

            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 1:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 2:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 3:
                index = codeY - OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID;
                NormalDialog(
                    gStatDesc[index],
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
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
                sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_EXPERIENCE_DETAILS_FORMAT], level,
                        hero::GetExperience(level + 1),
                        currHero->experience);
                NormalDialog(
                    gText,
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                break;
            }

            case OVERVIEW_HERO_MANA_ID:
                sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_SPELL_POINTS_DETAILS_FORMAT], currHero->name,
                        currHero->mana, currHero->GetMaxMana());
                NormalDialog(
                    gText,
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                break;

            case OVERVIEW_HERO_SPECIALTY_ID:
                strcpy(gText,
                       akHeroSpecificAbilities[currHero->id].m_longText);
                NormalDialog(
                    gText,
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                break;
            }
        }

        if (giOverviewType == OVERVIEW_TOWNS) {
            currTown = GetTown(gpGame->GetLocalPlayer()->towns[
                giOverviewTop[giOverviewType] + iSlot]);

            switch (codeY) {
            case OVERVIEW_TOWN_PORTRAIT_ID:
                giOverviewReturnAction = OVERVIEW_EXIT_TOWN;
                giOverviewReturnActionExtra =
                    gpGame->GetLocalPlayer()->towns[
                        giOverviewTop[giOverviewType] + iSlot];
                return 1;

            case OVERVIEW_TOWN_VISITING_HERO_ID:
            case OVERVIEW_TOWN_VISITING_HERO_UNUSED_ID:
                if (currTown->occupyingHero != eHeroNone) {
                    giOverviewReturnActionExtra = currTown->occupyingHero;
                    // The town pointer doubles as the no-dismiss flag.
                    HeroView(
                        giOverviewReturnActionExtra,
                        PtrToLong(gpGame->GetHero(giOverviewReturnActionExtra)
                                      ->GetOccupiedTown()),
                        1, false);
                    SetupDynamicStuff(0, 1);
                    overWin->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                          heroWindow::MAX_WIDGET_ID);
                    gpWindowManager->UpdateScreen();
                }
                break;

            case OVERVIEW_TOWN_GARRISON_HERO_ID:
                if (currTown->garrisonHero != eHeroNone) {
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
                }
                break;

            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 1:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 2:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 3:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 4:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 5:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 6:
                codeY -= armyGroup::ARMY_GROUP_SLOT_COUNT;
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 1:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 2:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 3:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 4:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 5:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 6: {
                hero* garrison = NULL;
                index = codeY - OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID;
                if (currTown->garrisonHero != eHeroNone)
                    garrison = gpGame->GetHero(currTown->garrisonHero);
                gpGame->ViewArmy(
                    currTown->get_army(),
                    index, NULL, currTown, 119, 20,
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
                codeY -= armyGroup::ARMY_GROUP_SLOT_COUNT;
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 1:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 2:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 3:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 4:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 5:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 6:
                index = codeY - OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID;
                gpGame->ViewArmy(
                    gpGame->GetHero(currTown->occupyingHero)->heroArmy,
                    index, NULL, currTown, 119, 20, true, bRightMouse);
                if (!bRightMouse)
                    SetupDynamicStuff(1, 1);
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
                codeY -= TOWN_DWELLING_SLOTS;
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
                index = codeY - OVERVIEW_TOWN_RECRUIT_FIRST_ID;
                if (bRightMouse) {
                    QuickViewRecruit(currTown, index);
                } else {
                    recruitUnit* recruit =
                        new recruitUnit(currTown, index, 0);
                    if (!recruit)
                        MemError();
                    gpExec->DoDialog(recruit);
                    delete recruit;
                    overviewBank->Update(true, false);
                    SetupDynamicStuff(1, 1);
                }
                break;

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
                NormalDialog(cOverviewText[6], NORMAL_DIALOG_POPUP);
            break;
        case OVERVIEW_SELECT_TOWNS_ID:
            if (bRightMouse)
                NormalDialog(cOverviewText[7], NORMAL_DIALOG_POPUP);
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
                NormalDialog(gText, NORMAL_DIALOG_POPUP);
            else
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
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
                NormalDialog(gText, NORMAL_DIALOG_POPUP);
            else
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            break;
        }
    }

    return 0;
}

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

// The four row backgrounds stay in place as their contents change.
// The object column scrolls independently. Coordinates are in pixels.
//
//       x=23                               x=739
//        +------------------------------+  +---------+
// y=25   | row 0     widget IDs 200..399|  | 7 icons |
//   141  | row 1                400..599|  | y=47    |
//   257  | row 2                600..799|  |    +57  |
//   373  | row 3                800..999|  | per row |
//        +------------------------------+  +---------+
//        | mines and daily income       |  | view    |
//        | rollover text                |  | buttons |
//        +------------------------------+  +---------+
VA(0x0051fa40, 0x1311)
DC_ADDRESS(0x1084f0, 0xa84)
MAC_ADDRESS(0x137ed0, 0x1e48)
DC_LOC(2017, 67)
TOverviewWindow::TOverviewWindow()
    : CAdvPopup(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0)
{
    Widgets.reserve(100);

    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, 0, "OvCast.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        22, 4, 702, 20, 197, "OvTitle.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new iconWidget(
        23, 25, 701, 113, 201, "OVSlot.def", 0, 0, false, 0,
        widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        23, 141, 701, 113, 401, "OVSlot.def", 1, 0, false, 0,
        widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        23, 257, 701, 113, 601, "OVSlot.def", 2, 0, false, 0,
        widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        23, 373, 701, 113, 801, "OVSlot.def", 3, 0, false, 0,
        widget::ICON_WIDGET));
    Widgets.push_back(new bitmapBorder(
        731, 45, 66, 398, 39, "FlagBack.pcx", widget::BITMAP_BORDER));

    int i;
    textWidget* countWidget;
    for (i = 0; i < g_flaggableSlots; ++i) {
        Widgets.push_back(new iconWidget(
            739, i * 57 + 47, 50, 50, i + OVERVIEW_FLAGGABLE_FIRST_ID,
            "FlagPort.def",
            0, 0, false, 0, widget::ICON_WIDGET));
        countWidget = new textWidget(
            739, i * 57 + 81, 50, 16, "",
            "smalfont.fnt", font::PRIMARY, -1,
            font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET);
        m_flaggableCountWidgets.push_back(countWidget);
        Widgets.push_back(countWidget);
    }

    Widgets.push_back(new iconWidget(
        20, 494, 68, 54, OVERVIEW_MINE_FIRST_ID, "OvMines.def", 0,
        0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        100, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 1, "OvMines.def", 1,
        0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        180, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 2, "OvMines.def", 2,
        0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        260, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 3, "OvMines.def", 3,
        0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        340, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 4, "OvMines.def", 4,
        0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        420, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 5, "OvMines.def", 5,
        0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        500, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + 6, "OvMines.def", 6,
        0, false, 0, widget::ICON_WIDGET));

    Widgets.push_back(new textWidget(
        20, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 20,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        100, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 21,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        180, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 22,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        260, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 23,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        340, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 24,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        420, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 25,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        500, 539, 68, 20, NULL, "smalfont.fnt", font::PRIMARY, 26,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        590, 539, 126, 20, NULL, "smalfont.fnt", font::PRIMARY, 27,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(
        new border(590, 505, 126, 57, OVERVIEW_DAILY_INCOME_ID, widget::BORDER));
    Widgets.push_back(new bitmapBorder(
        9, 555, 730, 19, 36, "TStatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(
        9, 556, 730, 18, NULL, "smalfont.fnt", font::PRIMARY, 37,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new button(
        733, 4, 61, 18, OVERVIEW_FLAGGABLE_HOME_ID, "OvButn4.def",
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        733, 466, 61, 18, OVERVIEW_FLAGGABLE_END_ID, "OvButn4.def",
        2, 3, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        733, 24, 61, 18, OVERVIEW_FLAGGABLE_PREVIOUS_ID, "OvButn4.def",
        4, 5, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        733, 446, 61, 18, OVERVIEW_FLAGGABLE_NEXT_ID, "OvButn4.def",
        6, 7, false, 0, widget::BUTTON));

    g_kingdomScrollSlider = new slider(
        4, 4, 16, 482, 10, 2, OverviewSliderCallback,
        slider::BROWN, 4, false);
    Widgets.push_back(g_kingdomScrollSlider);

    Widgets.push_back(new button(
        748, 493, 48, 32, OVERVIEW_SELECT_HEROES_ID, "OvButn1.def",
        0, 1, false, KEYCODE_H, widget::BUTTON));
    Widgets.push_back(new button(
        748, 528, 48, 32, OVERVIEW_SELECT_TOWNS_ID, "OvButn6.def",
        0, 1, false, KEYCODE_T, widget::BUTTON));
    Widgets.push_back(new button(
        748, 563, 48, 32, DIALOG_RETURN_CLOSE, "OvButn1.def",
        3, 4, true, KEYCODE_ENTER, widget::BUTTON));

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
                add_generator(OVERVIEW_ABANDONED_MINE_FRAME);
            } else if (gpGame->minePool[i].type == mine::MINE_TYPE_LIGHTHOUSE) {
                add_generator(OVERVIEW_LIGHTHOUSE_FRAME);
            }
        }
    }

    for (i = 0; i < gpGame->generatorPool.size(); ++i) {
        if (gpGame->generatorPool[i].get_owner() == localPlayer) {
            // Retail bug: the assignment changes every owned dwelling
            // to a single-creature generator. The two special cases
            // below can never run on Windows.
            //
            // Evidence: Windows 0x5208e0 stores 0x11. Mac 0x139bac
            // compares instead. Removing the switch changes which
            // vector insertions VC6 inlines in the constructor.
#ifdef HOMM3_TARGET_MAC
            if (gpGame->generatorPool[i].genClass == CREATURE_GENERATOR_1)
#else
            if (gpGame->generatorPool[i].genClass = CREATURE_GENERATOR_1)
#endif
            {
                add_generator(gpGame->generatorPool[i].genType);
            } else {
                switch (gpGame->generatorPool[i].genType) {
                case CREATURE_GENERATOR_4_ELEMENTAL_CONFLUX:
                    add_generator(OVERVIEW_ELEMENTAL_CONFLUX_FRAME);
                    break;
                case CREATURE_GENERATOR_4_GOLEM_FACTORY:
                    add_generator(OVERVIEW_GOLEM_FACTORY_FRAME);
                    break;
                }
            }
        }
    }

    for (i = 0; i < gpGame->garrisonPool.size(); ++i) {
        if (gpGame->garrisonPool[i].playerOwner == localPlayer) {
            if (gpGame->worldMap.cell(gpGame->garrisonPool[i].mapX,
                                      gpGame->garrisonPool[i].mapY,
                                      gpGame->garrisonPool[i].mapZ)->objectIndex == GARRISON_NORMAL) {
                add_generator(OVERVIEW_GARRISON_FRAME);
            } else {
                add_generator(OVERVIEW_ANTI_MAGIC_GARRISON_FRAME);
            }
        }
    }

    playerData& player = gpGame->player[localPlayer];
    for (i = 0; i < player.shipyards.size(); ++i) {
        add_generator(OVERVIEW_SHIPYARD_FRAME);
    }
}

VA_COMPGEN(0x00520d60, 0x21, SCALAR_DELETING_DTOR, TOverviewWindow)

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

// Count this object under its category, preserving first-seen order.
//
// Evidence: SoD 0x5dc090 and Mac 0x139ee4 retain the helper. Its
// private int signature fits SoD jump bucket 3958 within 3957..3958.
// SoD repeats size() for the new index.
MAC_ADDRESS(0x139ee4, 0xa0)
void TOverviewWindow::add_generator(int itemType)
{
    int item = m_flaggableItems.size();
    while (item--)
        if (m_flaggableItems[item].m_itemType == itemType)
            break;
    if (item < 0) {
        item = m_flaggableItems.size();
        t_generator_info record = { itemType, 0 };
        m_flaggableItems.push_back(record);
    }
    ++m_flaggableItems[item].m_count;
}

// The older artifact tab handler clears the three highlights before
// selecting a tab.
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

// Hero and town controls use row-relative IDs. The mines, object
// column, daily income and resource help use fixed IDs.
VA(0x00520e30, 0xB2C)
DC_ADDRESS(0x10906c, 0x90e)
MAC_ADDRESS(0x13a018, 0xc18)
DC_LOC(2115, 429)
void TOverviewWindow::DoRollover(int codeY)
{
    if (codeY >= OVERVIEW_ROW_FIRST_ID && codeY <= g_lastRowWidgetId) {
        int iSlot;
        int index;
        hero* currHero;
        iSlot = (codeY - OVERVIEW_ROW_FIRST_ID) / OVERVIEW_ROW_STRIDE;
        if (giOverviewTop[giOverviewType] + iSlot
                > giOverviewItems[giOverviewType])
            return;
        codeY -= OVERVIEW_ROW_FIRST_ID;
        codeY %= OVERVIEW_ROW_STRIDE;

        if (giOverviewType == OVERVIEW_HEROES) {
            currHero = gpGame->GetHero(
                g_overviewHeroesIds[giOverviewTop[giOverviewType] + iSlot]);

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
                        currHero->name, currHero->get_class_name());
                break;

            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 1:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 2:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 3:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 4:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 5:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 6:
                index = codeY - OVERVIEW_HERO_ARMY_COUNT_FIRST_ID;
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(currHero->heroArmy.armies[index]));
                break;

            case OVERVIEW_HERO_ARMY_FIRST_ID:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 1:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 2:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 3:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 4:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 5:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 6:
                index = codeY - OVERVIEW_HERO_ARMY_FIRST_ID;
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(currHero->heroArmy.armies[index]));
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
                            gSecondarySkillLevels[currHero->SSLevel[skill] - 1],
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
            case OVERVIEW_HERO_ARTIFACT_FIRST_ID + 8: {
                int heroNumber = giOverviewTop[giOverviewType] + iSlot;
                int artifactSlot =
                    (g_kingdomOverviewHeroArtifactPages[heroNumber]
                         * (kNumRoEArtifactSlots / 2)
                     + codeY - OVERVIEW_HERO_ARTIFACT_FIRST_ID)
                    % kNumRoEArtifactSlots;
                currHero->get_artifact(TArtifactSlot(artifactSlot))
                    .get_rollover_text(gText);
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
                int heroNumber = giOverviewTop[giOverviewType] + iSlot;
                int backpackCount = get_last_backpack_index(heroNumber) + 1;
                if (!backpackCount) {
                    strcpy(gText, "");
                    break;
                }
                int backpackSlot = (g_overviewBackpackStarts[heroNumber]
                                    + codeY - OVERVIEW_HERO_BACKPACK_FIRST_ID)
                                   % backpackCount;
                currHero->get_backpack(backpackSlot).get_rollover_text(gText);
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
                if (currTown->occupyingHero >= 0) {
                    currHero = gpGame->GetHero(currTown->occupyingHero);
                    sprintf(gText,
                            (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                            currHero->name,
                            currHero->get_class_name());
                }
                break;

            case OVERVIEW_TOWN_GARRISON_HERO_ID:
                if (currTown->garrisonHero >= 0) {
                    currHero = gpGame->GetHero(currTown->garrisonHero);
                    sprintf(gText,
                            (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                            currHero->name,
                            currHero->get_class_name());
                }
                break;

            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 1:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 2:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 3:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 4:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 5:
            case OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID + 6:
                index = codeY - OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID;
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(currTown->get_army().armies[index]));
                break;

            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 1:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 2:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 3:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 4:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 5:
            case OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID + 6:
                index = codeY - OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID;
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(currTown->get_army().armies[index]));
                break;

            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 1:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 2:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 3:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 4:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 5:
            case OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID + 6:
                index = codeY - OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID;
                if (currTown->occupyingHero >= 0) {
                    currHero = gpGame->GetHero(currTown->occupyingHero);
                    sprintf(gText, cHeroScreen[1],
                            GetArmyName(currHero->heroArmy.armies[index]));
                }
                break;

            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 1:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 2:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 3:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 4:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 5:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 6:
                index = codeY - OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID;
                if (currTown->occupyingHero >= 0) {
                    currHero = gpGame->GetHero(currTown->occupyingHero);
                    sprintf(gText, cHeroScreen[1],
                            GetArmyName(currHero->heroArmy.armies[index]));
                }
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
                index = codeY - OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID;
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(gDwellingType[currTown->townType][index], 1));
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
                index = codeY - OVERVIEW_TOWN_RECRUIT_FIRST_ID;
                sprintf(gText, cHeroScreen[1],
                        GetArmyName(gDwellingType[currTown->townType][index], 1));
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
                index = codeY - OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID;
                sprintf(gText, (*GameText)[GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT],
                        GetArmyName(gDwellingType[currTown->townType][index], 1));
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
                index = codeY - OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID;
                sprintf(gText, (*GameText)[GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT],
                        GetArmyName(gDwellingType[currTown->townType][index], 1));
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
            int itemType;
            unsigned item = codeY + g_overviewItemTopIndex
                            - OVERVIEW_FLAGGABLE_FIRST_ID;
            if (item < m_flaggableItems.size()) {
                itemType = m_flaggableItems[item].m_itemType;
                if (itemType < CREATURE_GENERATOR_1_TYPE_COUNT) {
                    TCreatureType creature = gCreatureGenerator1Types[itemType];
                    strcpy(gText,
                           akCreatureTypeTraits[creature].m_plural_name);
                } else {
                    switch (itemType) {
                    case OVERVIEW_LIGHTHOUSE_FRAME:
                        strcpy(gText, gSpecialBuildingNames[eTownCastle][0]);
                        break;
                    case OVERVIEW_ELEMENTAL_CONFLUX_FRAME:
                        strcpy(gText, DATA_COMPGEN(
                            0x00681850, overviewElementalsText,
                            "\xd4\xaa\xcb\xd8"));
                        break;
                    case OVERVIEW_GOLEM_FACTORY_FRAME:
                        strcpy(gText, DATA_COMPGEN(
                            0x00681848, overviewGolemsText, "\xc8\xcb\xc5\xbc"));
                        break;
                    case OVERVIEW_GARRISON_FRAME:
                    case OVERVIEW_ANTI_MAGIC_GARRISON_FRAME:
                        strcpy(gText, gQuickViewText[GARRISON]);
                        break;
                    case OVERVIEW_ABANDONED_MINE_FRAME:
                        strcpy(gText, gMineDescriptions[ABANDONED]);
                        break;
                    case OVERVIEW_SHIPYARD_FRAME:
                        strcpy(gText, gSpecialBuildingNames[eTownCastle][3]);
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

        default:
            strcpy(gText, "");
            break;
        }
    }

    UpdateRollover(gText);
}

// The second argument is the row's first widget ID. The older handler
// needs it to redraw just one row.
//
// Evidence: Android retains artifact_mode_click(int, int, int).
// Mac 0x13ac30 receives all three arguments but uses only two.
MAC_ADDRESS(0x13ac30, 0x74)
void TOverviewWindow::artifact_mode_click(int row, int rowWidgetId, int pageId)
{
    if (giOverviewType == OVERVIEW_HEROES) {
        // Retail bug: Both buttons select the equipped page. The second
        // button highlights itself when the backpack was already closed.
        if (g_kingdomOverviewHeroArtifactPages[giOverviewTop[OVERVIEW_HEROES] + row]
                == OVERVIEW_HERO_BACKPACK_PAGE) {
            g_kingdomOverviewHeroArtifactPages[giOverviewTop[OVERVIEW_HEROES] + row] =
                OVERVIEW_HERO_EQUIPPED_PAGE;
            gpGame->SetupNewOverviewType(OVERVIEW_HEROES, true);
        } else {
            g_kingdomOverviewHeroArtifactPages[giOverviewTop[OVERVIEW_HEROES] + row] =
                OVERVIEW_HERO_EQUIPPED_PAGE;
            UpdateArtifacts(row);
            ClearButtons(rowWidgetId);
            BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                             pageId + rowWidgetId, widget::WIDGET_HIGHLIGHTED);
        }
    }
}

// Both equipment tabs share a handler for all four rows. The
// backpack tab rebuilds the view only when the hero was on another page.
VA(0x00521960, 0xB03)
DC_ADDRESS(0x10997c, 0x87c)
MAC_ADDRESS(0x13aca4, 0x690)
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
            // Fall through to the usual icon selection.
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
                if (giOverviewType != OVERVIEW_HEROES)
                    gpGame->SetupNewOverviewType(OVERVIEW_HEROES, true);
                gpWindowManager->UpdateScreen();
                break;
            case OVERVIEW_SELECT_TOWNS_ID:
                if (rightMouse)
                    break;
                if (giOverviewType != OVERVIEW_TOWNS)
                    gpGame->SetupNewOverviewType(OVERVIEW_TOWNS, true);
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
                if (giOverviewType == OVERVIEW_HEROES
                        && g_kingdomOverviewHeroArtifactPages[
                               giOverviewTop[OVERVIEW_HEROES]]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_kingdomOverviewHeroArtifactPages[giOverviewTop[OVERVIEW_HEROES]] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    gpGame->SetupNewOverviewType(OVERVIEW_HEROES, true);
                }
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_PAGE_ID:
                if (giOverviewType == OVERVIEW_HEROES
                        && g_kingdomOverviewHeroArtifactPages[
                               giOverviewTop[OVERVIEW_HEROES] + 1]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_kingdomOverviewHeroArtifactPages[
                        giOverviewTop[OVERVIEW_HEROES] + 1] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    gpGame->SetupNewOverviewType(OVERVIEW_HEROES, true);
                }
                break;
            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_PAGE_ID:
                if (giOverviewType == OVERVIEW_HEROES
                        && g_kingdomOverviewHeroArtifactPages[
                               giOverviewTop[OVERVIEW_HEROES] + 2]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_kingdomOverviewHeroArtifactPages[
                        giOverviewTop[OVERVIEW_HEROES] + 2] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    gpGame->SetupNewOverviewType(OVERVIEW_HEROES, true);
                }
                break;
            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_PAGE_ID:
                if (giOverviewType == OVERVIEW_HEROES
                        && g_kingdomOverviewHeroArtifactPages[
                               giOverviewTop[OVERVIEW_HEROES] + 3]
                           != OVERVIEW_HERO_BACKPACK_PAGE) {
                    g_kingdomOverviewHeroArtifactPages[
                        giOverviewTop[OVERVIEW_HEROES] + 3] =
                        OVERVIEW_HERO_BACKPACK_PAGE;
                    gpGame->SetupNewOverviewType(OVERVIEW_HEROES, true);
                }
                break;

            case OVERVIEW_ROW_FIRST_ID
                    + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID:
                if (giOverviewType == OVERVIEW_HEROES)
                    increment_backpack_start(0);
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID:
                if (giOverviewType == OVERVIEW_HEROES)
                    increment_backpack_start(1);
                break;
            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID:
                if (giOverviewType == OVERVIEW_HEROES)
                    increment_backpack_start(2);
                break;
            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID:
                if (giOverviewType == OVERVIEW_HEROES)
                    increment_backpack_start(3);
                break;

            case OVERVIEW_ROW_FIRST_ID
                    + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID:
                if (giOverviewType == OVERVIEW_HEROES)
                    decrement_backpack_start(0);
                break;
            case OVERVIEW_ROW_FIRST_ID + OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID:
                if (giOverviewType == OVERVIEW_HEROES)
                    decrement_backpack_start(1);
                break;
            case OVERVIEW_ROW_FIRST_ID + 2 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID:
                if (giOverviewType == OVERVIEW_HEROES)
                    decrement_backpack_start(2);
                break;
            case OVERVIEW_ROW_FIRST_ID + 3 * OVERVIEW_ROW_STRIDE
                    + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID:
                if (giOverviewType == OVERVIEW_HEROES)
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
            case OVERVIEW_END_DIALOG_ID:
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
        // Retail bug: Page Down and End can set a negative top row when
        // there are fewer than four heroes or towns. SetupDynamicStuff
        // then reads IDs before the start of the list.
        switch (msg.codeX) {
        case KEYCODE_PAGE_UP:
            giOverviewTop[giOverviewType] -= g_visibleRows;
            if (giOverviewTop[giOverviewType] < 0)
                giOverviewTop[giOverviewType] = 0;
            gpGame->SetupDynamicStuff(1, 0);
            break;
        case KEYCODE_PAGE_DOWN:
            giOverviewTop[giOverviewType] += g_visibleRows;
            if (giOverviewTop[giOverviewType]
                    > giOverviewItems[giOverviewType] - g_visibleRows)
                giOverviewTop[giOverviewType] =
                    giOverviewItems[giOverviewType] - g_visibleRows;
            gpGame->SetupDynamicStuff(1, 0);
            break;
        case KEYCODE_HOME:
            giOverviewTop[giOverviewType] = 0;
            gpGame->SetupDynamicStuff(1, 0);
            break;
        case KEYCODE_END:
            giOverviewTop[giOverviewType] =
                giOverviewItems[giOverviewType] - g_visibleRows;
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
