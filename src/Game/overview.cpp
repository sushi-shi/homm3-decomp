#include "era.h"
#include "era_dwelling_types.h"
#include "era_specialty.h"
#include "era_input.h"
#include "era_language.h"
#include "era_career.h"
#include "era_specialist.h"

#include <stdio.h>
#include <string.h>
#include "platform.h"

#include "terrain.h"
#include "overview.h"

#include "advmgr.h"
#include "army.h"
#include "artifactpicture.h"
#include "bitmap816.h"
#include "border.h"
#include "csprite.h"
#include "button.h"
#include "canvas.h"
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
#include "hdoptions.h"
#include "screengeometry.h"
#include "slider.h"
#include "spellbookwindow.h"
#include "sskilltraits.h"
#include "text.h"
#include "textresource.h"
#include "textwdgt.h"
#include "window.h"
#include "winmgr.h"
#include "language.h"
#include "text_compare.h"
#include "era_frame.h"
#include "era_repairs.h"
#include "era_town_marks.h"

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
const i32 g_visibleRows = TOverviewWindow::VisibleRows;
const i32 g_rowHeight = 116;
const i32 g_rowSlots = 70;
const i32 g_arrowsPerRow = 2;
const i32 g_tabsPerRow = 3;
const i32 g_titleSlots = 3;  // Two headings for heroes, three for towns.
const i32 g_backpackSlotsShown = 8;
const i32 g_flaggableSlots = 7;
const i32 g_lastRowWidgetId = OVERVIEW_ROW_FIRST_ID
    + g_visibleRows * OVERVIEW_ROW_STRIDE - 1;

// Switching views preserves each list's count and scroll position.
i32 giOverviewItems[OVERVIEW_VIEW_COUNT];
static u8 g_overviewBackpackStarts[playerData::HERO_SLOT_COUNT];
TResourceDisplay* overviewBank;
i32 iLastDynamicTop;
static slider* g_kingdomScrollSlider;
static u8 g_kingdomOverviewHeroArtifactPages[playerData::HERO_SLOT_COUNT];
// The window copies the local player's hero IDs on opening. Town
// rows read the player's towns directly.
static THeroID g_overviewHeroesIds[playerData::HERO_SLOT_COUNT];
textWidget* textWidgetTitle[g_titleSlots];
i32 iOverviewItems;
TOverviewWindow* overWin = NULL;

// Set while Kingdom Overview is open and a town changed hands outside the
// local player's turn; the window closes at its next message.
static bool g_closeOverview = false;
textWidget** textWidgetDynamic = NULL;
iconWidget** iconWidgetDynamic = NULL;
bitmapBorder** bitmapBorderDynamic = NULL;
button** buttonDynamic = NULL;
textButton** textButtonDynamic = NULL;
i32 giOverviewType = OVERVIEW_HEROES;
i32 giOverviewTop[OVERVIEW_VIEW_COUNT] = {0};
i32 iLastDynamicType;

static i32 g_overviewItemTopIndex;

// Both the amounts and the icons use this table. The date follows
// the seven resource amounts and has no separate icon.
static const i32 g_overviewHelpIds[NUM_RESOURCES + 1] = {
    TResourceDisplay::HELP_WOOD, TResourceDisplay::HELP_MERCURY,
    TResourceDisplay::HELP_ORE, TResourceDisplay::HELP_SULFUR,
    TResourceDisplay::HELP_CRYSTAL, TResourceDisplay::HELP_GEMS,
    TResourceDisplay::HELP_GOLD, TResourceDisplay::HELP_DAY
};

static i32 get_last_backpack_index(i32 hero_number);
static void UpdateBackpack(i32 iSlot);

// The town columns for defenders and visitors use these offsets from
// each column's origin. Each troop icon is 32 by 32 pixels.
//
//   x      0   18   36   54   72   90  108
//   y = 0  0         1         2         3
//      37       4         5         6
void game::SetupDynamicStuff(i32 bUpdate, i32 bForceUpdate)
{
    i32 row;
    i32 item;
    i32 backpackCount;
    i32 monsterX[armyGroup::ARMY_GROUP_SLOT_COUNT] = { 0, 36, 72, 108, 18, 54, 90 };
    i32 monsterY[armyGroup::ARMY_GROUP_SLOT_COUNT] = { 0, 0, 0, 0, 37, 37, 37 };
    i32 curIcon;
    i32 iCurText;
    i32 curButton;
    i32 curTextButton;
    i32 iCurBitmap;

    if (!bForceUpdate && giOverviewType == iLastDynamicType
            && giOverviewTop[iLastDynamicType] == iLastDynamicTop) {
        Era::markOverviewTowns(*overWin,
            giOverviewType == OVERVIEW_TOWNS ? giOverviewTop[OVERVIEW_TOWNS] : -1);
        return;
    }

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
        i32 rowWidgetId = row * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID;

        if (giOverviewTop[giOverviewType] + row
                >= giOverviewItems[giOverviewType])
            break;

        if (giOverviewType == OVERVIEW_TOWNS) {
            town* currTown = GetTown(gpGame->GetLocalPlayer()->towns[
                giOverviewTop[giOverviewType] + row]);
            // A town captured while a window is open over the overview
            // leaves the list shorter than the rows.
            if (!currTown)
                break;
            i32 iLookup;
            hero* garrisonHero;
            i32 iOffsetToMon;
            hero* occupyingHero;
            i32 dwellingIndex;
            TCreatureType creature;

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                22, row * g_rowHeight + 24, 701, 113, rowWidgetId + 2,
                "OVSlot.def", 6);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget(
                (iconWidgetDynamic + row * g_rowSlots)[curIcon], APPEND_PRIORITY);
            curIcon++;

            strcpy(gText, currTown->get_name());
            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                96, row * g_rowHeight + 32, 132, 19, gText, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 3, font::LEFT_JUSTIFIED);
            overWin->AddWidget(
                (textWidgetDynamic + row * g_rowSlots)[iCurText], APPEND_PRIORITY);
            iCurText++;

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                27, row * g_rowHeight + 30, TOWN_PORTRAIT_WIDTH, TOWN_PORTRAIT_HEIGHT,
                rowWidgetId + OVERVIEW_TOWN_PORTRAIT_ID,
                "itpt.def", currTown->GetPortraitFrame(false));
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget(
                (iconWidgetDynamic + row * g_rowSlots)[curIcon], APPEND_PRIORITY);
            curIcon++;

            iLookup = HALL_FRAME_VILLAGE;
            if (currTown->HasBuilding(HALL_TOWN_ID, false))
                iLookup = HALL_FRAME_TOWN;
            else if (currTown->HasBuilding(HALL_CITY_ID, false))
                iLookup = HALL_FRAME_CITY;
            else if (currTown->HasBuilding(HALL_CAPITOL_ID, false))
                iLookup = HALL_FRAME_CAPITOL;

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                91, row * g_rowHeight + 55, 38, 38, rowWidgetId + 51,
                "itmtl.def", iLookup);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget(
                (iconWidgetDynamic + row * g_rowSlots)[curIcon], APPEND_PRIORITY);
            curIcon++;

            iLookup = FORT_FRAME_NONE;
            if (currTown->HasBuilding(CASTLE_FORT_ID, false))
                iLookup = FORT_FRAME_FORT;
            else if (currTown->HasBuilding(CASTLE_CITADEL_ID, false))
                iLookup = FORT_FRAME_CITADEL;
            else if (currTown->HasBuilding(CASTLE_CASTLE_ID, false))
                iLookup = FORT_FRAME_CASTLE;

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                133, row * g_rowHeight + 55, 38, 38, rowWidgetId + 52,
                "itmcl.def", iLookup);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget(
                (iconWidgetDynamic + row * g_rowSlots)[curIcon], APPEND_PRIORITY);
            curIcon++;

            // ERA keeps all 32 bits of town income (0x51C858). The count
            // formatter starts with the garrison below, at 0x51CAED.
            sprintf(gText, "%d", currTown->get_gold_income(true));
            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                180, row * g_rowHeight + 77, 62, 20, gText, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 68, font::CENTER_JUSTIFIED);
            overWin->AddWidget(
                (textWidgetDynamic + row * g_rowSlots)[iCurText], APPEND_PRIORITY);
            iCurText++;

            garrisonHero = NULL;
            if (currTown->garrisonHero != eHeroNone)
                garrisonHero = GetHero(currTown->garrisonHero);
            if (garrisonHero) {
                (bitmapBorderDynamic + row * g_rowSlots)[iCurBitmap] = new bitmapBorder(
                    265, row * g_rowHeight + 30,
                    HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT,
                    rowWidgetId + OVERVIEW_TOWN_GARRISON_HERO_ID,
                    akHeroTraits[garrisonHero->portrait].m_large_portrait_name,
                    widget::BITMAP_BORDER);
                if (!(bitmapBorderDynamic + row * g_rowSlots)[iCurBitmap])
                    MemError();
                overWin->AddWidget(
                    (bitmapBorderDynamic + row * g_rowSlots)[iCurBitmap],
                    APPEND_PRIORITY);
                iCurBitmap++;
            }

            iOffsetToMon = 0;
            for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                if (currTown->get_army().armies[item] != eCreatureNone
                        && currTown->get_army().numTroops[item] > 0) {
                    (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                        monsterX[item] + 336,
                        monsterY[item] + 27 + row * g_rowHeight,
                        SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
                        rowWidgetId + item + OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID,
                        "cprsmall.def",
                        currTown->get_army().armies[item]
                            + CREATURE_PORTRAIT_FIRST_FRAME);
                    if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon],
                        APPEND_PRIORITY);
                    curIcon++;

                    Era::countText(gText, currTown->get_army().numTroops[item]);
                    (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                        monsterX[item] + 347,
                        monsterY[item] + 48 + row * g_rowHeight,
                        20, 11, gText, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + item + OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID,
                        font::RIGHT_JUSTIFIED);
                    overWin->AddWidget(
                        (textWidgetDynamic + row * g_rowSlots)[iCurText],
                        APPEND_PRIORITY);
                    iCurText++;
                    iOffsetToMon++;
                }
            }

            occupyingHero = NULL;
            if (currTown->occupyingHero != eHeroNone)
                occupyingHero = GetHero(currTown->occupyingHero);
            if (occupyingHero) {
                (bitmapBorderDynamic + row * g_rowSlots)[iCurBitmap] = new bitmapBorder(
                    497, row * g_rowHeight + 30,
                    HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT,
                    rowWidgetId + OVERVIEW_TOWN_VISITING_HERO_ID,
                    akHeroTraits[occupyingHero->portrait].m_large_portrait_name,
                    widget::BITMAP_BORDER);
                if (!(bitmapBorderDynamic + row * g_rowSlots)[iCurBitmap])
                    MemError();
                overWin->AddWidget(
                    (bitmapBorderDynamic + row * g_rowSlots)[iCurBitmap],
                    APPEND_PRIORITY);
                iCurBitmap++;

                iOffsetToMon = 0;
                for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                    if (occupyingHero->heroArmy.armies[item] != eCreatureNone
                            && occupyingHero->heroArmy.numTroops[item] > 0) {
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                            monsterX[item] + 568,
                            monsterY[item] + 27 + row * g_rowHeight,
                            SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
                            rowWidgetId + item + OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID,
                            "cprsmall.def",
                            occupyingHero->heroArmy.armies[item]
                                + CREATURE_PORTRAIT_FIRST_FRAME);
                        if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                            MemError();
                        overWin->AddWidget(
                            (iconWidgetDynamic + row * g_rowSlots)[curIcon],
                            APPEND_PRIORITY);
                        curIcon++;

                        Era::countText(gText, occupyingHero->heroArmy.numTroops[item]);
                        (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                            monsterX[item] + 571,
                            monsterY[item] + 48 + row * g_rowHeight,
                            28, 11, gText, "tiny.fnt", font::PRIMARY,
                            rowWidgetId + item + OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID,
                            font::RIGHT_JUSTIFIED);
                        overWin->AddWidget(
                            (textWidgetDynamic + row * g_rowSlots)[iCurText],
                            APPEND_PRIORITY);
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
                rowWidgetId + 97, font::LEFT_JUSTIFIED);
            overWin->AddWidget(
                (textWidgetDynamic + row * g_rowSlots)[iCurText], APPEND_PRIORITY);
            iCurText++;

            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                iOffsetToMon * 37 + 373, row * g_rowHeight + 102, 56, 32,
                (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE],
                "smalfont.fnt", font::HEADING,
                rowWidgetId + 47, font::LEFT_JUSTIFIED);
            overWin->AddWidget(
                (textWidgetDynamic + row * g_rowSlots)[iCurText], APPEND_PRIORITY);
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
                    SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
                    rowWidgetId + dwellingIndex + OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID,
                    "cprsmall.def", creature + CREATURE_PORTRAIT_FIRST_FRAME);
                if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                    MemError();
                overWin->AddWidget(
                    (iconWidgetDynamic + row * g_rowSlots)[curIcon],
                    APPEND_PRIORITY);
                curIcon++;

                sprintf(gText, "+%d",
                        currTown->get_growth_rate(dwellingIndex));
                textWidgetDynamic[row * g_rowSlots + iCurText] = new textWidget(
                    iOffsetToMon * 37 + 81, row * g_rowHeight + 123,
                    28, 11, gText, "tiny.fnt", font::PRIMARY,
                    rowWidgetId + dwellingIndex + OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID,
                    font::RIGHT_JUSTIFIED);
                overWin->AddWidget(
                    textWidgetDynamic[row * g_rowSlots + iCurText],
                    APPEND_PRIORITY);
                iCurText++;

                (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                    iOffsetToMon * 37 + 431, row * g_rowHeight + 102,
                    SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
                    rowWidgetId + dwellingIndex + OVERVIEW_TOWN_RECRUIT_FIRST_ID,
                    "cprsmall.def", creature + CREATURE_PORTRAIT_FIRST_FRAME);
                if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                    MemError();
                overWin->AddWidget(
                    (iconWidgetDynamic + row * g_rowSlots)[curIcon],
                    APPEND_PRIORITY);
                curIcon++;

                Era::countText(gText, currTown->population[dwellingIndex]);
                (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                    iOffsetToMon * 37 + 434, row * g_rowHeight + 123,
                    28, 11, gText, "tiny.fnt", font::PRIMARY,
                    rowWidgetId + dwellingIndex + OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID,
                    font::RIGHT_JUSTIFIED);
                overWin->AddWidget(
                    (textWidgetDynamic + row * g_rowSlots)[iCurText],
                    APPEND_PRIORITY);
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
                        SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_GROWTH_ICON_ID,
                        "cprsmall.def",
                        currTown->summoningType + CREATURE_PORTRAIT_FIRST_FRAME);
                    if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon],
                        APPEND_PRIORITY);
                    curIcon++;

                    textWidgetDynamic[row * g_rowSlots + iCurText] = new textWidget(
                        iOffsetToMon * 37 + 81, row * g_rowHeight + 123,
                        28, 11, "+0", "tiny.fnt", font::PRIMARY,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_GROWTH_TEXT_ID,
                        font::RIGHT_JUSTIFIED);
                    overWin->AddWidget(
                        textWidgetDynamic[row * g_rowSlots + iCurText],
                        APPEND_PRIORITY);
                    iCurText++;

                    (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                        iOffsetToMon * 37 + 431, row * g_rowHeight + 102,
                        SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_PORTAL_ICON_ID,
                        "cprsmall.def",
                        currTown->summoningType + CREATURE_PORTRAIT_FIRST_FRAME);
                    if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon],
                        APPEND_PRIORITY);
                    curIcon++;

                    Era::countText(gText, currTown->summoningPopulation);
                    (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                        iOffsetToMon * 37 + 434, row * g_rowHeight + 123,
                        28, 11, gText, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + OVERVIEW_TOWN_SUMMONING_PORTAL_TEXT_ID,
                        font::RIGHT_JUSTIFIED);
                    overWin->AddWidget(
                        (textWidgetDynamic + row * g_rowSlots)[iCurText],
                        APPEND_PRIORITY);
                    iCurText++;
                }
            }
        } else {
            i32 iHero = giOverviewTop[OVERVIEW_HEROES] + row;
            hero* currHero = GetHero(g_overviewHeroesIds[iHero]);

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                22, row * g_rowHeight + 24, 701, 113, rowWidgetId + 2,
                "OVSlot.def",
                g_kingdomOverviewHeroArtifactPages[iHero]
                        == OVERVIEW_HERO_BACKPACK_PAGE ? 5 : 4);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget(
                (iconWidgetDynamic + row * g_rowSlots)[curIcon], APPEND_PRIORITY);
            curIcon++;

            // This label gets offset 186. The click and hover cases for
            // the hero's name still test 104.
            strcpy(gText, currHero->get_name());
            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                97, row * g_rowHeight + 31, 185, 20, gText, "smalfont.fnt",
                font::PRIMARY, rowWidgetId + 186, font::LEFT_JUSTIFIED);
            overWin->AddWidget(
                (textWidgetDynamic + row * g_rowSlots)[iCurText], APPEND_PRIORITY);
            iCurText++;

            (bitmapBorderDynamic + row * g_rowSlots)[curIcon] = new bitmapBorder(
                27, row * g_rowHeight + 30,
                HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT,
                rowWidgetId + OVERVIEW_HERO_VIEW_ICON_ID,
                akHeroTraits[currHero->portrait].m_large_portrait_name,
                widget::BITMAP_BORDER);
            if (!(bitmapBorderDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget(
                (bitmapBorderDynamic + row * g_rowSlots)[curIcon], APPEND_PRIORITY);
            curIcon++;

            for (item = 0; item < kNumPrimarySkills; item++) {
                sprintf(gText, "%d", currHero->GetPrimarySkill(item));
                (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                    item * 36 + 102, row * g_rowHeight + 82,
                    30, 20, gText, "smalfont.fnt", font::PRIMARY,
                    rowWidgetId + item + 154, font::CENTER_JUSTIFIED);
                overWin->AddWidget(
                    (textWidgetDynamic + row * g_rowSlots)[iCurText],
                    APPEND_PRIORITY);
                iCurText++;

                (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                    item * 36 + 100, row * g_rowHeight + 50,
                    SMALL_PRIMARY_ICON_SIZE, SMALL_PRIMARY_ICON_SIZE,
                    rowWidgetId + item + OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID,
                    "pskil32.def", item);
                if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                    MemError();
                overWin->AddWidget(
                    (iconWidgetDynamic + row * g_rowSlots)[curIcon],
                    APPEND_PRIORITY);
                curIcon++;
            }

            const i32 luck = limit(
                -MORALE_LUCK_LIMIT, currHero->GetLuck(NULL, false, true),
                MORALE_LUCK_LIMIT);
            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                246, row * g_rowHeight + 52,
                SMALL_MORALE_LUCK_WIDTH, SMALL_MORALE_LUCK_HEIGHT,
                rowWidgetId + OVERVIEW_HERO_LUCK_ID,
                "ILCK30.def", luck + MORALE_LUCK_NEUTRAL_FRAME);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget(
                (iconWidgetDynamic + row * g_rowSlots)[curIcon], APPEND_PRIORITY);
            curIcon++;

            i32 morale = limit(
                -MORALE_LUCK_LIMIT, currHero->GetMorale(NULL, false, true),
                MORALE_LUCK_LIMIT);
            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                246, row * g_rowHeight + 77,
                SMALL_MORALE_LUCK_WIDTH, SMALL_MORALE_LUCK_HEIGHT,
                rowWidgetId + OVERVIEW_HERO_MORALE_ID,
                "IMRL30.def", morale + MORALE_LUCK_NEUTRAL_FRAME);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget(
                (iconWidgetDynamic + row * g_rowSlots)[curIcon], APPEND_PRIORITY);
            curIcon++;

            i32 iOffsetToMon = 0;
            for (item = 0; item < armyGroup::ARMY_GROUP_SLOT_COUNT; item++) {
                if (currHero->heroArmy.armies[item] != eCreatureNone
                        && currHero->heroArmy.numTroops[item] > 0) {
                    (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                        iOffsetToMon * 36 + 28, row * g_rowHeight + 101,
                        SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
                        rowWidgetId + item + OVERVIEW_HERO_ARMY_FIRST_ID,
                        "cprsmall.def",
                        currHero->heroArmy.armies[item]
                            + CREATURE_PORTRAIT_FIRST_FRAME);
                    if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon],
                        APPEND_PRIORITY);
                    curIcon++;

                    Era::countText(gText, currHero->heroArmy.numTroops[item]);
                    (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                        iOffsetToMon * 36 + (Era::plugins() ? 31 : 39), row * g_rowHeight + 122,
                        Era::plugins() ? 28 : 20, 11, gText, "tiny.fnt", font::PRIMARY,
                        rowWidgetId + item + OVERVIEW_HERO_ARMY_COUNT_FIRST_ID,
                        font::RIGHT_JUSTIFIED);
                    overWin->AddWidget(
                        (textWidgetDynamic + row * g_rowSlots)[iCurText],
                        APPEND_PRIORITY);
                    iCurText++;
                    iOffsetToMon++;
                }
            }

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                398, row * g_rowHeight + 30,
                SMALL_SPECIALTY_ICON_SIZE, SMALL_SPECIALTY_ICON_SIZE,
                rowWidgetId + OVERVIEW_HERO_SPECIALTY_ID,
                "un32.def", Era::specialtyPicture(currHero->id));
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget(
                (iconWidgetDynamic + row * g_rowSlots)[curIcon], APPEND_PRIORITY);
            curIcon++;

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                352, row * g_rowHeight + 29, SMALL_PRIMARY_ICON_SIZE, SMALL_PRIMARY_ICON_SIZE,
                rowWidgetId + OVERVIEW_HERO_EXPERIENCE_ID,
                "pskil32.def", PRIMARY_ICON_EXPERIENCE);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget(
                (iconWidgetDynamic + row * g_rowSlots)[curIcon], APPEND_PRIORITY);
            curIcon++;

            Era::overviewExperience(gText, currHero->experience);
            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                346, row * g_rowHeight + 49, 48, 20, gText, "tiny.fnt",
                font::PRIMARY, rowWidgetId + 190, font::CENTER_JUSTIFIED);
            overWin->AddWidget(
                (textWidgetDynamic + row * g_rowSlots)[iCurText], APPEND_PRIORITY);
            iCurText++;

            (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                302, row * g_rowHeight + 29, SMALL_PRIMARY_ICON_SIZE, SMALL_PRIMARY_ICON_SIZE,
                rowWidgetId + OVERVIEW_HERO_MANA_ID,
                "pskil32.def", PRIMARY_ICON_MANA);
            if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                MemError();
            overWin->AddWidget(
                (iconWidgetDynamic + row * g_rowSlots)[curIcon], APPEND_PRIORITY);
            curIcon++;

            sprintf(gText, "%d/%d", currHero->mana,
                    currHero->GetMaxMana());
            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                294, row * g_rowHeight + 49, 48, 20, gText, "tiny.fnt",
                font::PRIMARY, rowWidgetId + 192, font::CENTER_JUSTIFIED);
            overWin->AddWidget(
                (textWidgetDynamic + row * g_rowSlots)[iCurText], APPEND_PRIORITY);
            iCurText++;

            Era::sideSkills(currHero, overWin->m_skills[row]);
            const char* skillArt = Era::skillSheet("secsk32.def");
            for (item = 0; item < kNumSecSkillsPerHero; item++) {
                const Era::SkillCard& card = overWin->m_skills[row][item];
                if (card.skill != eSecSkillNone) {
                    iconWidgetDynamic[row * g_rowSlots + curIcon] = new iconWidget(
                        item * 36 + 433, row * g_rowHeight + 29,
                        SMALL_SECONDARY_ICON_SIZE, SMALL_SECONDARY_ICON_SIZE,
                        rowWidgetId + item + OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID,
                        skillArt, Era::offeredFrame(card.picture()));
                    if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon],
                        APPEND_PRIORITY);
                    curIcon++;
                }
            }

            (textWidgetDynamic + row * g_rowSlots)[iCurText] = new textWidget(
                294, row * g_rowHeight + 71, 93, 20, (*GameText)[GENERAL_TEXT_ARTIFACTS],
                "smalfont.fnt", font::PRIMARY, rowWidgetId + 139, font::CENTER_JUSTIFIED);
            overWin->AddWidget(
                (textWidgetDynamic + row * g_rowSlots)[iCurText], APPEND_PRIORITY);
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
                    const TArtifactPicture picture = GetArtifactPicture(artifact);
                    iconWidgetDynamic[row * g_rowSlots + curIcon] = new iconWidget(
                        item * 48 + 316, row * g_rowHeight + 90,
                        ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
                        rowWidgetId + item + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                        picture.m_sprite, picture.m_frame);
                    if (!iconWidgetDynamic[row * g_rowSlots + curIcon])
                        MemError();
                    overWin->AddWidget(
                        iconWidgetDynamic[row * g_rowSlots + curIcon],
                        APPEND_PRIORITY);

                    if (artifact.type == eArtifactNone)
                        overWin->WidgetClearStatus(
                            rowWidgetId + item + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                            widget::WIDGET_DRAWN);
                    curIcon++;
                    item++;
                }

                // Insertion leaves a gap after each pair. See the cleanup loop above.
                // The HD edition leaves none, since a hero dismissed here
                // empties the last row.
                const i32 arrowStride =
                    gHDOptions.active ? g_arrowsPerRow : g_arrowsPerRow + 1;
                (buttonDynamic + row * arrowStride)[curButton] = new button(
                    291, row * g_rowHeight + 90, BACKPACK_ARROW_WIDTH, BACKPACK_ARROW_HEIGHT,
                    rowWidgetId + OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID,
                    "hsbtns3.def");
                if (!(buttonDynamic + row * arrowStride)[curButton])
                    MemError();
                overWin->AddWidget(
                    (buttonDynamic + row * arrowStride)[curButton],
                    APPEND_PRIORITY);
                curButton++;

                (buttonDynamic + row * arrowStride)[curButton] = new button(
                    697, row * g_rowHeight + 90, BACKPACK_ARROW_WIDTH, BACKPACK_ARROW_HEIGHT,
                    rowWidgetId + OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID,
                    "hsbtns5.def");
                if (!(buttonDynamic + row * arrowStride)[curButton])
                    MemError();
                overWin->AddWidget(
                    (buttonDynamic + row * arrowStride)[curButton],
                    APPEND_PRIORITY);
                curButton++;
            } else {
                for (item = 0; item < kNumRoEArtifactSlots / 2; item++) {
                    i32 artifactSlot = (g_kingdomOverviewHeroArtifactPages[iHero]
                                * (kNumRoEArtifactSlots / 2) + item)
                            % kNumRoEArtifactSlots;
                    artifact = currHero->get_artifact(TArtifactSlot(artifactSlot));
                    const TArtifactPicture picture = GetArtifactPicture(artifact);
                    (iconWidgetDynamic + row * g_rowSlots)[curIcon] = new iconWidget(
                        item * 48 + 292, row * g_rowHeight + 90,
                        ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
                        rowWidgetId + item + OVERVIEW_HERO_ARTIFACT_FIRST_ID,
                        picture.m_sprite, picture.m_frame);
                    if (!(iconWidgetDynamic + row * g_rowSlots)[curIcon])
                        MemError();
                    overWin->AddWidget(
                        (iconWidgetDynamic + row * g_rowSlots)[curIcon],
                        APPEND_PRIORITY);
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
            overWin->AddWidget(
                (textButtonDynamic + row * g_tabsPerRow)[curTextButton],
                APPEND_PRIORITY);
            curTextButton++;

            (textButtonDynamic + row * g_tabsPerRow)[curTextButton] = new textButton(
                498, row * g_rowHeight + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID,
                "OvButn3.def", (*GameText)[GENERAL_TEXT_MISCELLANEOUS],
                "smalfont.fnt", 0, 1, false, 0, widget::BUTTON, font::HEADING);
            if (!(textButtonDynamic + row * g_tabsPerRow)[curTextButton])
                MemError();
            overWin->AddWidget(
                (textButtonDynamic + row * g_tabsPerRow)[curTextButton],
                APPEND_PRIORITY);
            curTextButton++;

            (textButtonDynamic + row * g_tabsPerRow)[curTextButton] = new textButton(
                610, row * g_rowHeight + 70, 108, 16,
                rowWidgetId + OVERVIEW_HERO_BACKPACK_PAGE_ID,
                "OvButn3.def", (*GameText)[GENERAL_TEXT_BACKPACK],
                "smalfont.fnt", 0, 1, false, 0, widget::BUTTON, font::HEADING);
            if (!(textButtonDynamic + row * g_tabsPerRow)[curTextButton])
                MemError();
            overWin->AddWidget(
                (textButtonDynamic + row * g_tabsPerRow)[curTextButton],
                APPEND_PRIORITY);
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
        // The headings and rows leave single pixels open: 22,136 between
        // two rows and 722,24 under the headings. Draw the wood behind them
        // too. Retail bug: the original keeps the previous page there.
        overWin->DrawWindow(false);
        gpWindowManager->UpdateScreen();
    }
    Era::markOverviewTowns(*overWin,
        giOverviewType == OVERVIEW_TOWNS ? giOverviewTop[OVERVIEW_TOWNS] : -1);
}

// A list of N items has N - 3 positions for its four visible rows,
// with one position even if all the items fit.
void game::SetupNewOverviewType(i32 iWhichType, bool bUpdate)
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

    u16 titleXOffs[OVERVIEW_VIEW_COUNT][g_titleSlots] = {
        {28, 435, 459}, {28, 266, 499}
    };
    u16 titleWidths[OVERVIEW_VIEW_COUNT][g_titleSlots] = {
        {250, 287, 241}, {230, 213, 213}
    };

    i32 title;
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
                font::PRIMARY, title + 110, font::CENTER_JUSTIFIED);
            overWin->AddWidget(textWidgetTitle[title], APPEND_PRIORITY);
        }
    } else {
        for (title = 0; title < g_titleSlots; title++) {
            strcpy(gText, cOverviewText[title + 3]);
            textWidgetTitle[title] = new textWidget(
                titleXOffs[giOverviewType][title], 3,
                titleWidths[giOverviewType][title], 20, gText,
                "medfont.fnt",
                font::PRIMARY, title + 110, font::CENTER_JUSTIFIED);
            overWin->AddWidget(textWidgetTitle[title], APPEND_PRIORITY);
        }
    }

    SetupDynamicStuff(0, 0);
    if (bUpdate)
        overWin->DrawWindow(bUpdate);
}

// ERA_DwellingsExtender builds one large DEF of stock and mod portraits.
// Keep the original icon as the fallback and use the selected source frame
// directly. A reused slot drops its previous picture when the list scrolls.
class FlaggableIcon : public iconWidget {
    const ModPicture* m_picture;
    CSprite* m_def;
    Bitmap816* m_bitmap;
    i32 m_frame;

    void clearPicture()
    {
        if (m_def)
            ResourceManager::Dispose(m_def);
        if (m_bitmap)
            ResourceManager::Dispose(m_bitmap);
        m_def = NULL;
        m_bitmap = NULL;
        m_picture = NULL;
    }

public:
    FlaggableIcon(i32 row, const char* portraits)
        : iconWidget(739, row * 57 + 47, 50, 50, row + OVERVIEW_FLAGGABLE_FIRST_ID, portraits),
          m_picture(NULL), m_def(NULL), m_bitmap(NULL), m_frame(0) {}
    virtual ~FlaggableIcon() { clearPicture(); }

    void select(const t_generator_info& entry)
    {
        clearPicture();
        if (!entry.m_dwellingClass)
            return;
        const Era::DwellingPortrait source = Era::dwellingPortrait(entry.m_dwellingClass, entry.m_subtype);
        // The plugin rejects a reference to the sheet it is filling
        // (DwellingPortraits::Image, 0x10008500). Keep the source frame.
        if (!source.image || !*source.image || compareIgnoringCase(source.image, "flagport.def") == 0 ||
            compareIgnoringCase(source.image, "zlagport.def") == 0)
            return;
        m_frame = source.imageFrame;
        m_picture = ResourceManager::GetModPicture(source.image, 0, m_frame);
        if (!m_picture && !m_frame)
            m_picture = ResourceManager::GetModPicture(source.image);
        if (m_picture)
            return;
        // A PAC can contain both pictures and sprites. A successful
        // lookup alone cannot tell the sprite decoder which bytes it got.
        const char* extension = strrchr(source.image, '.');
        if (!extension || strlen(source.image) > 15)
            return;
        if (compareIgnoringCase(extension, ".def") == 0 && ResourceManager::PointToSpriteResource(source.image))
            m_def = ResourceManager::GetSprite(source.image);
        else if (!m_frame && (compareIgnoringCase(extension, ".pcx") == 0 || compareIgnoringCase(extension, ".bmp") == 0) &&
                 ResourceManager::PointToBitmapResource(source.image))
            m_bitmap = ResourceManager::GetBitmap816(source.image);
    }

    virtual void Draw() const
    {
        const i32 left = parentWindow->x + x, top = parentWindow->y + y;
        Bitmap16Bit* screen = gpWindowManager->screenBitmap;
        if (m_picture)
            m_picture->Draw(screen, left, top, width, height);
        else if (m_def && m_def->HasFrame(0, m_frame))
            m_def->Draw(0, m_frame, 0, 0, min(i32(width), m_def->GetWidth()), min(i32(height), m_def->GetHeight()),
                        screen, left, top, false, true);
        else if (m_bitmap)
            m_bitmap->Draw(0, 0, min(i32(width), m_bitmap->GetWidth()), min(i32(height), m_bitmap->GetHeight()),
                           screen, left, top, false);
        else
            iconWidget::Draw();
    }
};

// The column reuses each icon and count label as the list scrolls.
void TOverviewWindow::UpdateFlaggableIcon(i32 i)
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

        const t_generator_info& entry = m_flaggableItems[g_overviewItemTopIndex + i];
        if (FlaggableIcon* icon = static_cast<FlaggableIcon*>(GetWidget(msg.codeY)))
            icon->select(entry);
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.extra = entry.m_itemType;
        BroadcastMessage(msg);

        m_flaggableCountWidgets[i]->SetText(
            format_string(
                "%i",
                m_flaggableItems[g_overviewItemTopIndex + i].m_count).c_str());
        m_flaggableCountWidgets[i]->show();
    }
}

void TOverviewWindow::UpdateFlaggableIcons()
{
    for (i32 i = 0; i < g_flaggableSlots; ++i)
        UpdateFlaggableIcon(i);
    DrawWindow(false);
}

// Retail bug: size() is unsigned. With fewer than seven categories
// the limit wraps, so Next can scroll beyond the last object and
// End can set a negative top index.
void TOverviewWindow::DoFlaggableButtons(i32 which)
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
    gpWindowManager->UpdateScreen(x + 731, y + 45, 66, 398);
}

// Allocate space for forty rows, but initialize and tear down only
// the four visible rows. Mine counts use IDs 20..26 and daily income
// uses ID 27.
void game::Overview()
{
    i32 row;
    i32 item;

    giOverviewReturnAction = -1;
    giOverviewReturnActionExtra = -1;

    message msg;
    msg.id = MESSAGE_WIDGET;

    gpAdvManager->TrimLoopingSounds(advManager::DEFAULT_SOUND_CACHE_LIMIT);
    gpAdvManager->DemobilizeCurrHero();
    gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, true);

    for (item = 0; item < static_cast<i32>(sizeof(textWidgetTitle) / sizeof(textWidgetTitle[0])); ++item)
        textWidgetTitle[item] = 0;

    const i32 allocatedRows = 40;
    textWidgetDynamic = new textWidget*[allocatedRows * g_rowSlots];
    iconWidgetDynamic = new iconWidget*[allocatedRows * g_rowSlots];
    bitmapBorderDynamic = new bitmapBorder*[allocatedRows * g_rowSlots];
    buttonDynamic = new button*[allocatedRows * g_arrowsPerRow];
    textButtonDynamic = new textButton*[allocatedRows * g_tabsPerRow];

    for (row = 0; row < g_visibleRows; row++) {
        const i32 widgetBase = row * g_rowSlots;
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

    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);

    g_closeOverview = false;
    overWin = new TOverviewWindow();
    if (!overWin)
        MemError();

    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    overWin->BroadcastMessage(msg);

    msg.codeY = OVERVIEW_TITLE_BACK_ID;
    overWin->BroadcastMessage(msg);

    SetWinText(overWin, WIN_TEXT_OVERVIEW);

    overviewBank = new TResourceDisplay(
        overWin, overWin->m_framedArt ? TResourceDisplay::BAR_FRAMED_OVERVIEW
                                      : TResourceDisplay::BAR_NARROW);
    if (Era::resourceBar() && Era::havePicture("of the kingdom", "SMALmith.def", true))
        overviewBank->AddMithril();
    overviewBank->Update(true, false);

    // Retail bug: a player with more than 127 mines of one kind sees a
    // negative number.
    i8 res[NUM_RESOURCES];
    memset(res, 0, sizeof(res));

    for (item = 0; item < minePool.size(); item++) {
        if (minePool[item].playerOwner == gpGame->GetLocalPlayerGamePos()
                && !minePool[item].is_abandoned
                && minePool[item].type >= WOOD
                && minePool[item].type <= GOLD)
            res[minePool[item].type]++;
    }

    for (item = 0; item < NUM_RESOURCES; item++) {
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.extra = reinterpret_cast<intptr_t>(gText);
        sprintf(gText, "%d",
                res[item]);
        msg.codeY = item + OVERVIEW_MINE_COUNT_FIRST_ID;
        overWin->BroadcastMessage(msg);
    }

    g_overviewItemTopIndex = 0;
    overWin->UpdateFlaggableIcons();

    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = OVERVIEW_DAILY_INCOME_TEXT_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    sprintf(gText, "%d",
            ComputeDailyGold(gpGame->GetLocalPlayerGamePos(), true));
    overWin->BroadcastMessage(msg);

    SetupNewOverviewType(giOverviewType, false);
    overWin->DoModal(true);
    gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, true);

    for (row = 0; row < g_visibleRows; row++) {
        const i32 widgetBase = row * g_rowSlots;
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

static void UpdateBackpack(i32 iSlot)
{
    i32 i = 0;
    i32 iSlotOff = iSlot * OVERVIEW_ROW_STRIDE + OVERVIEW_ROW_FIRST_ID;
    i32 heroNumber = giOverviewTop[giOverviewType] + iSlot;
    hero* currHero = gpGame->GetHero(g_overviewHeroesIds[heroNumber]);
    i32 backpackCount = currHero->get_last_backpack_index() + 1;
    type_artifact artifact;

    while (i < g_backpackSlotsShown && i < backpackCount) {
        artifact = currHero->get_backpack(
            (g_overviewBackpackStarts[heroNumber] + i) % backpackCount);
        SetArtifactIcon(*overWin,
                        iSlotOff + i + OVERVIEW_HERO_BACKPACK_FIRST_ID,
                        artifact);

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

    overWin->DrawWindow(true);
    overWin->DrawWindow(false,
        iSlotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID,
        iSlotOff + OVERVIEW_HERO_BACKPACK_FIRST_ID + g_backpackSlotsShown - 1);
    gpWindowManager->UpdateScreen(overWin->x + 293,
                                  overWin->y + iSlot * g_rowHeight + 91, 428, 46);
}

static i32 get_last_backpack_index(i32 hero_number)
{
    if (hero_number >= gpGame->GetLocalPlayer()->numHeroes)
        return 0;
    THeroID heroId = gpGame->GetLocalPlayer()->heroes[hero_number];
    hero* currHero = gpGame->GetHero(heroId);
    return currHero->get_last_backpack_index();
}

static void increment_backpack_start(i32 slot)
{
    i32 heroNumber = giOverviewTop[giOverviewType] + slot;
    i32 backpackCount = get_last_backpack_index(heroNumber) + 1;
    if (backpackCount > g_backpackSlotsShown) {
        g_overviewBackpackStarts[heroNumber] =
            (g_overviewBackpackStarts[heroNumber] + 1) % backpackCount;
        UpdateBackpack(slot);
    }
}

// Retail bug: the left arrow uses the last index as the item count.
// With nine items it does nothing. With ten it wraps from 0 to 8,
// skipping 9 as a starting position.
static void decrement_backpack_start(i32 slot)
{
    i32 heroNumber = giOverviewTop[giOverviewType] + slot;
    i32 lastBackpackIndex = get_last_backpack_index(heroNumber);
    if (lastBackpackIndex > g_backpackSlotsShown) {
        g_overviewBackpackStarts[heroNumber] =
            (g_overviewBackpackStarts[heroNumber] + lastBackpackIndex - 1)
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
            currHero->get_location_special_terrain());
        spell_book_window.DoModal(false);
    } else if (artifact.type != eArtifactNone) {
        NormalDialog(
            artifact.get_description(currHero).c_str(),
            right_mouse ? NORMAL_DIALOG_POPUP
                        : NORMAL_DIALOG_DEFAULT,
            DIALOG_CENTER, hero::ScreenDialogY());
    }
}

// The hero screen of one of the player's heroes. With HD+ any of them can
// be dismissed there and leaves the list at once with its artifact page
// and backpack position. The original offered it for a hero in a town's
// garrison alone.
static void ViewListedHero(THeroID heroId, bool noDismiss)
{
    if (!HeroView(heroId, noDismiss && !gHDOptions.hdPlus, true, false)
        || !gHDOptions.hdPlus)
        return;
    i32& count = giOverviewItems[OVERVIEW_HEROES];
    i32 at = 0;
    while (at < count && g_overviewHeroesIds[at] != heroId)
        ++at;
    if (at < count) {
        --count;
        for (; at < count; ++at) {
            g_overviewHeroesIds[at] = g_overviewHeroesIds[at + 1];
            g_overviewBackpackStarts[at] = g_overviewBackpackStarts[at + 1];
            g_kingdomOverviewHeroArtifactPages[at] =
                g_kingdomOverviewHeroArtifactPages[at + 1];
        }
    }
    gpGame->SetupNewOverviewType(giOverviewType, false);
}

// Decode the visible row first. Army and recruit quantities fall
// through to the same actions as the icons above them.
i32 game::ProcessIconSelect(i32 codeY, bool bRightMouse)
{
    i32 iSlot;
    hero* currHero;
    town* currTown;
    i32 index;

    if (codeY >= OVERVIEW_ROW_FIRST_ID && codeY <= g_lastRowWidgetId) {
        iSlot = (codeY - OVERVIEW_ROW_FIRST_ID) / OVERVIEW_ROW_STRIDE;
        // Retail bug: the first empty row passes this test. It has a
        // background but no hero or town controls. DoRollover does the same.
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
                ViewListedHero(
                    g_overviewHeroesIds[giOverviewTop[giOverviewType] + iSlot],
                    true);
                SetupDynamicStuff(0, 1);
                overWin->DrawWindow(true);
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
                // fall through
            case OVERVIEW_HERO_ARMY_FIRST_ID:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 1:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 2:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 3:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 4:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 5:
            case OVERVIEW_HERO_ARMY_FIRST_ID + 6:
                index = codeY - OVERVIEW_HERO_ARMY_FIRST_ID;
                gpGame->ViewArmy(currHero->heroArmy, index, currHero, NULL,
                                 VIEW_ARMY_X, VIEW_ARMY_Y,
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
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 7: {
                const Era::SkillCard& card = overWin->m_skills[iSlot][codeY - OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID];
                if (!card.current(currHero))
                    break;
                NormalDialog(
                    Era::skillText(currHero, card.skill),
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT,
                    DIALOG_CENTER, DIALOG_CENTER, RES_SECONDARY_SKILL,
                    card.picture());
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
                i32 heroNumber = giOverviewTop[giOverviewType] + iSlot;
                i32 artifactSlot =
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
                i32 heroNumber = giOverviewTop[giOverviewType] + iSlot;
                i32 backpackCount = get_last_backpack_index(heroNumber) + 1;
                if (!backpackCount)
                    break;
                i32 backpackSlot = (g_overviewBackpackStarts[heroNumber]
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
                i32 level = currHero->Level;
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
                sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_SPELL_POINTS_DETAILS_FORMAT], currHero->get_name(),
                        currHero->mana, currHero->GetMaxMana());
                NormalDialog(
                    gText,
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                break;

            case OVERVIEW_HERO_SPECIALTY_ID:
                NormalDialog(
                    Era::specialtyNote(currHero),
                    bRightMouse ? NORMAL_DIALOG_POPUP
                                : NORMAL_DIALOG_DEFAULT);
                break;
            }
        }

        if (giOverviewType == OVERVIEW_TOWNS) {
            currTown = GetTown(gpGame->GetLocalPlayer()->towns[
                giOverviewTop[giOverviewType] + iSlot]);
            if (!currTown)
                return 0;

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
                    const THeroID heroId = currTown->occupyingHero;
                    giOverviewReturnActionExtra = heroId;
                    ViewListedHero(
                        heroId, gpGame->GetHero(heroId)->GetOccupiedTown() != NULL);
                    SetupDynamicStuff(0, 1);
                    overWin->DrawWindow(true);
                    gpWindowManager->UpdateScreen();
                }
                break;

            case OVERVIEW_TOWN_GARRISON_HERO_ID:
                if (currTown->garrisonHero != eHeroNone) {
                    const THeroID heroId = currTown->garrisonHero;
                    giOverviewReturnActionExtra = heroId;
                    ViewListedHero(
                        heroId, gpGame->GetHero(heroId)->GetOccupiedTown() != NULL);
                    SetupDynamicStuff(0, 1);
                    overWin->DrawWindow(true);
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
                // fall through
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
                    index, NULL, currTown, VIEW_ARMY_X, VIEW_ARMY_Y,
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
                // fall through
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 1:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 2:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 3:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 4:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 5:
            case OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID + 6:
                index = codeY - OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID;
                // Retail bug: Dismiss is always offered here. You can
                // dismiss the last creatures of a hero who visits the town,
                // and the hero is left without an army. The hero list above
                // and the garrison check for this.
                gpGame->ViewArmy(
                    gpGame->GetHero(currTown->occupyingHero)->heroArmy,
                    index, NULL, currTown, VIEW_ARMY_X, VIEW_ARMY_Y,
                    true, bRightMouse);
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

        case TResourceDisplay::MITHRIL_ICON_ID:
            if (bRightMouse) {
                const char* hint = TResourceDisplay::MithrilHelp();
                i32 width, height;
                get_quickview_size(hint, &width, &height);
                NormalDialog(hint, NORMAL_DIALOG_POPUP,
                             gScreen.originX + LAYOUT_WIDTH - width - 208,
                             (gScreen.height - height) / 2 - 10);
            }
            break;

        case TResourceDisplay::WOOD_ICON_ID:
        case TResourceDisplay::MERCURY_ICON_ID:
        case TResourceDisplay::ORE_ICON_ID:
        case TResourceDisplay::SULFUR_ICON_ID:
        case TResourceDisplay::CRYSTAL_ICON_ID:
        case TResourceDisplay::GEMS_ICON_ID:
        case TResourceDisplay::GOLD_ICON_ID:
            strcpy(gText,
                   gAdventureWindowHelp[
                       g_overviewHelpIds[
                           codeY - TResourceDisplay::WOOD_ICON_ID]].RightClick);
            if (bRightMouse)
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
            strcpy(gText,
                   gAdventureWindowHelp[
                       g_overviewHelpIds[
                           codeY - TResourceDisplay::WOOD_ID]].RightClick);
            if (bRightMouse)
                NormalDialog(gText, NORMAL_DIALOG_POPUP);
            else
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            break;
        }
    }

    return 0;
}

void OverviewSliderCallback(i32 state, heroWindow* parent_window)
{
    giOverviewTop[giOverviewType] = state;
    gpGame->SetupDynamicStuff(1, 0);
}

// WoG's zlagport.def has 21 more dwellings in front of the special frames.
//
//   FlagPort.def   0 .. 79  dwellings             80 .. 87    special
//   zlagport.def   0 .. 79  dwellings, 80 .. 100  WoG's, 101 .. 108  special
static i32 addedDwellings()
{
    return Era::plugins() && Era::havePicture("of the kingdom overview", "zlagport.def", true)
        ? ERA_CREATURE_GENERATOR_1_TYPE_COUNT - CREATURE_GENERATOR_1_TYPE_COUNT : 0;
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
// On a screen with room for frames the overview is framed over the
// adventure map and keeps what was under it; on a smaller screen the
// backdrop fills the space round it.
static u32 OverviewWindowType()
{
    if (!gScreen.highResolutionLayout)
        return heroWindow::NORMAL;
    if (gScreen.HasRoomForFrames())
        return heroWindow::SAVEBACK | heroWindow::FRAMED
            | heroWindow::DROP_SHADOW | heroWindow::NO_CLOSE_UPDATE;
    return heroWindow::SCREEN_BACKDROP;
}

TOverviewWindow::TOverviewWindow()
    : CAdvPopup(gScreen.originX, gScreen.originY, LAYOUT_WIDTH, LAYOUT_HEIGHT,
                OverviewWindowType())
{
    m_framedArt = HasFramedScreenArt("HD_OvCas.pcx", "HD_kResB.pcx");

    Widgets.reserve(100);

    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, OVERVIEW_BACKGROUND_ID,
        m_framedArt ? "HD_OvCas.pcx" : "OvCast.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        22, 4, 702, 20, OVERVIEW_TITLE_BACK_ID,
        "OvTitle.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new iconWidget(
        23, 25, 701, 113, 201, "OVSlot.def"));
    Widgets.push_back(new iconWidget(
        23, 141, 701, 113, 401, "OVSlot.def", 1));
    Widgets.push_back(new iconWidget(
        23, 257, 701, 113, 601, "OVSlot.def", 2));
    Widgets.push_back(new iconWidget(
        23, 373, 701, 113, 801, "OVSlot.def", 3));
    Widgets.push_back(new bitmapBorder(
        731, 45, 66, 398, 39, "FlagBack.pcx", widget::BITMAP_BORDER));

    i32 i;
    textWidget* countWidget;
    const i32 added = addedDwellings();
    for (i = 0; i < g_flaggableSlots; ++i) {
        Widgets.push_back(new FlaggableIcon(i, added ? "zlagport.def" : "FlagPort.def"));
        countWidget = new textWidget(
            739, i * 57 + 81, 50, 16, "",
            "smalfont.fnt", font::PRIMARY, NO_WIDGET_ID, font::RIGHT_JUSTIFIED);
        m_flaggableCountWidgets.push_back(countWidget);
        Widgets.push_back(countWidget);
    }

    Widgets.push_back(new iconWidget(
        20, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + WOOD,
        "OvMines.def", WOOD));
    Widgets.push_back(new iconWidget(
        100, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + MERCURY,
        "OvMines.def", MERCURY));
    Widgets.push_back(new iconWidget(
        180, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + ORE,
        "OvMines.def", ORE));
    Widgets.push_back(new iconWidget(
        260, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + SULFUR,
        "OvMines.def", SULFUR));
    Widgets.push_back(new iconWidget(
        340, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + CRYSTAL,
        "OvMines.def", CRYSTAL));
    Widgets.push_back(new iconWidget(
        420, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + GEMS,
        "OvMines.def", GEMS));
    Widgets.push_back(new iconWidget(
        500, 494, 68, 54, OVERVIEW_MINE_FIRST_ID + GOLD,
        "OvMines.def", GOLD));

    Widgets.push_back(new textWidget(
        20, 539, 68, 20, NULL, "smalfont.fnt",
        font::PRIMARY, OVERVIEW_MINE_COUNT_FIRST_ID + WOOD, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        100, 539, 68, 20, NULL, "smalfont.fnt",
        font::PRIMARY, OVERVIEW_MINE_COUNT_FIRST_ID + MERCURY, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        180, 539, 68, 20, NULL, "smalfont.fnt",
        font::PRIMARY, OVERVIEW_MINE_COUNT_FIRST_ID + ORE, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        260, 539, 68, 20, NULL, "smalfont.fnt",
        font::PRIMARY, OVERVIEW_MINE_COUNT_FIRST_ID + SULFUR, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        340, 539, 68, 20, NULL, "smalfont.fnt",
        font::PRIMARY, OVERVIEW_MINE_COUNT_FIRST_ID + CRYSTAL, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        420, 539, 68, 20, NULL, "smalfont.fnt",
        font::PRIMARY, OVERVIEW_MINE_COUNT_FIRST_ID + GEMS, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        500, 539, 68, 20, NULL, "smalfont.fnt",
        font::PRIMARY, OVERVIEW_MINE_COUNT_FIRST_ID + GOLD, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        590, 539, 126, 20, NULL, "smalfont.fnt",
        font::PRIMARY, OVERVIEW_DAILY_INCOME_TEXT_ID, font::CENTER_JUSTIFIED));

    Widgets.push_back(
        new border(590, 505, 126, 57, OVERVIEW_DAILY_INCOME_ID, widget::BORDER));
    if (m_framedArt) {
        const i32 statusWidth = 740;
        const i32 statusHeight = 19;
        Widgets.push_back(new bitmapBorder(
            FRAMED_SCREEN_STATUS_X, FRAMED_SCREEN_STATUS_Y, statusWidth, statusHeight,
            OVERVIEW_ROLLOVER_BACK_ID, "HD_TStat.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new textWidget(
            FRAMED_SCREEN_STATUS_X, FRAMED_SCREEN_STATUS_Y, statusWidth, statusHeight,
            NULL, "smalfont.fnt", font::PRIMARY, OVERVIEW_ROLLOVER_TEXT_ID,
            font::CENTER_JUSTIFIED));
    } else {
        Widgets.push_back(new bitmapBorder(
            9, 555, 730, 19, OVERVIEW_ROLLOVER_BACK_ID,
            "TStatBar.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new textWidget(
            9, 556, 730, STATUS_BAR_HEIGHT, NULL, "smalfont.fnt",
            font::PRIMARY, OVERVIEW_ROLLOVER_TEXT_ID, font::CENTER_JUSTIFIED));
    }

    Widgets.push_back(new button(
        733, 4, 61, 18, OVERVIEW_FLAGGABLE_HOME_ID, "OvButn4.def"));
    Widgets.push_back(new button(
        733, 466, 61, 18, OVERVIEW_FLAGGABLE_END_ID, "OvButn4.def",
        2, 3));
    Widgets.push_back(new button(
        733, 24, 61, 18, OVERVIEW_FLAGGABLE_PREVIOUS_ID, "OvButn4.def",
        4, 5));
    Widgets.push_back(new button(
        733, 446, 61, 18, OVERVIEW_FLAGGABLE_NEXT_ID, "OvButn4.def",
        6, 7));

    g_kingdomScrollSlider = new slider(
        4, 4, SLIDER_FRAME_SIZE, 482, 10, 2, OverviewSliderCallback,
        slider::BROWN, 4);
    Widgets.push_back(g_kingdomScrollSlider);

    Widgets.push_back(new button(
        748, 493, 48, 32, OVERVIEW_SELECT_HEROES_ID, "OvButn1.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_H));
    Widgets.push_back(new button(
        748, 528, 48, 32, OVERVIEW_SELECT_TOWNS_ID, "OvButn6.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_T));
    const i32 closeFrame = 3;
    const i32 closePressedFrame = 4;
    button* closeButton = new button(
        748, 563, 48, 32, DIALOG_RETURN_CLOSE, "OvButn1.def",
        closeFrame, closePressedFrame, true, KEYCODE_ENTER);
    // HD+ closes the overview with Esc too.
    if (gHDOptions.active && gHDOptions.hdPlus)
        closeButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(closeButton);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    i32 localPlayer = gpGame->GetLocalPlayerGamePos();

    for (i = 0; i < gpGame->minePool.size(); ++i) {
        if (gpGame->minePool[i].playerOwner == localPlayer) {
            if (gpGame->minePool[i].is_abandoned) {
                add_generator(OVERVIEW_ABANDONED_MINE_FRAME + added);
            } else if (gpGame->minePool[i].type == mine::MINE_TYPE_LIGHTHOUSE) {
                add_generator(OVERVIEW_LIGHTHOUSE_FRAME + added);
            }
        }
    }

    for (i = 0; i < gpGame->generatorPool.size(); ++i) {
        generator& dwelling = gpGame->generatorPool[i];
        if (dwelling.get_owner() != localPlayer)
            continue;

        // Retail bug: opening the overview changes every owned dwelling
        // to a single-creature generator, so the Elemental Conflux and
        // Golem Factory show as ordinary dwellings. The HD edition and
        // WoG (0x00520DA0) keep the class.
#if !HOMM3_FIX_BUGS
        if (!gHDOptions.active && !Era::plugins())
            dwelling.genClass = CREATURE_GENERATOR_1;
#endif
        if (Era::plugins() && (dwelling.genClass == CREATURE_GENERATOR_1 || dwelling.genClass == CREATURE_GENERATOR_4)) {
            // PreparePortraits 0x10005F2A also records the original
            // portraits. Their hints use the dwelling name at 0x10006818.
            const Era::DwellingPortrait source = Era::dwellingPortrait(dwelling.genClass, dwelling.genType);
            const i32 start = dwelling.genClass == CREATURE_GENERATOR_1 ? 0 : OVERVIEW_ELEMENTAL_CONFLUX_FRAME + added;
            const i32 frame = source.frame < 0 ? 0 : start + source.frame;
            add_generator(frame, dwelling.genClass, dwelling.genType);
            continue;
        }
        // The four-creature dwellings have their own icons; every other
        // class counts under its dwelling type.
        if (dwelling.genClass == CREATURE_GENERATOR_4) {
            switch (dwelling.genType) {
            case CREATURE_GENERATOR_4_ELEMENTAL_CONFLUX:
                add_generator(OVERVIEW_ELEMENTAL_CONFLUX_FRAME + added);
                break;
            case CREATURE_GENERATOR_4_GOLEM_FACTORY:
                add_generator(OVERVIEW_GOLEM_FACTORY_FRAME + added);
                break;
            }
        } else {
            add_generator(dwelling.genType);
        }
    }

    for (i = 0; i < gpGame->garrisonPool.size(); ++i) {
        if (gpGame->garrisonPool[i].playerOwner == localPlayer) {
            if (gpGame->worldMap.cell(gpGame->garrisonPool[i].mapX,
                                      gpGame->garrisonPool[i].mapY,
                                      gpGame->garrisonPool[i].mapZ)->objectIndex == GARRISON_NORMAL) {
                add_generator(OVERVIEW_GARRISON_FRAME + added);
            } else {
                add_generator(OVERVIEW_ANTI_MAGIC_GARRISON_FRAME + added);
            }
        }
    }

    playerData& player = gpGame->player[localPlayer];
    for (i = 0; i < player.shipyards.size(); ++i) {
        add_generator(OVERVIEW_SHIPYARD_FRAME + added);
    }
}

TOverviewWindow::~TOverviewWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

// Count this object under its category, preserving first-seen order.
void TOverviewWindow::add_generator(i32 itemType, i32 dwellingClass, i32 subtype)
{
    i32 item = m_flaggableItems.size();
    while (item--)
        if (m_flaggableItems[item].m_itemType == itemType &&
            m_flaggableItems[item].m_dwellingClass == dwellingClass &&
            m_flaggableItems[item].m_subtype == subtype)
            break;
    if (item < 0) {
        item = m_flaggableItems.size();
        t_generator_info record = { itemType, 0, dwellingClass, subtype };
        m_flaggableItems.push_back(record);
    }
    ++m_flaggableItems[item].m_count;
}

// The older artifact tab handler clears the three highlights before
// selecting a tab.
void TOverviewWindow::ClearButtons(i32 slot)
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

void TOverviewWindow::UpdateRollover(char* cText)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = OVERVIEW_ROLLOVER_TEXT_ID;
    msg.extra = reinterpret_cast<intptr_t>(cText);
    overWin->BroadcastMessage(msg);

    overWin->DrawWindow(true, OVERVIEW_ROLLOVER_BACK_ID,
                        OVERVIEW_ROLLOVER_TEXT_ID);
}

// Hero and town controls use row-relative IDs. The mines, object
// column, daily income and resource help use fixed IDs.
void TOverviewWindow::DoRollover(i32 codeY)
{
    if (codeY >= OVERVIEW_ROW_FIRST_ID && codeY <= g_lastRowWidgetId) {
        i32 iSlot;
        i32 index;
        hero* currHero;
        iSlot = (codeY - OVERVIEW_ROW_FIRST_ID) / OVERVIEW_ROW_STRIDE;
        if (giOverviewTop[giOverviewType] + iSlot
                > giOverviewItems[giOverviewType])
            return;
        // The HD edition names nothing on the first empty row, whose
        // entry holds no hero or town.
        if (gHDOptions.active
            && giOverviewTop[giOverviewType] + iSlot >= giOverviewItems[giOverviewType])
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
                        currHero->get_name(), currHero->get_class_name());
                break;

            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 1:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 2:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 3:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 4:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 5:
            case OVERVIEW_HERO_ARMY_COUNT_FIRST_ID + 6:
                index = codeY - OVERVIEW_HERO_ARMY_COUNT_FIRST_ID;
                sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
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
                sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
                        GetArmyName(currHero->heroArmy.armies[index]));
                break;

            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 1:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 2:
            case OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID + 3:
                sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
                        gStatNames[
                            codeY - OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID]);
                break;

            case OVERVIEW_HERO_MORALE_ID:
                if (currHero->GetMorale(NULL, false, true) > 0)
                    sprintf(gText, "%s", cHeroScreen[HERO_TEXT_GOOD_MORALE]);
                else if (currHero->GetMorale(NULL, false, true) == 0)
                    sprintf(gText, "%s", cHeroScreen[HERO_TEXT_NEUTRAL_MORALE]);
                else
                    sprintf(gText, "%s", cHeroScreen[HERO_TEXT_BAD_MORALE]);
                break;

            case OVERVIEW_HERO_LUCK_ID:
                if (currHero->GetLuck(NULL, false, true) > 0)
                    sprintf(gText, "%s", cHeroScreen[HERO_TEXT_GOOD_LUCK]);
                else if (currHero->GetLuck(NULL, false, true) == 0)
                    sprintf(gText, "%s", cHeroScreen[HERO_TEXT_NEUTRAL_LUCK]);
                else
                    sprintf(gText, "%s", cHeroScreen[HERO_TEXT_BAD_LUCK]);
                break;

            case OVERVIEW_HERO_SPECIALTY_ID:
                sprintf(gText, "%s", cHeroScreen[HERO_TEXT_SPECIALTY]);
                break;
            case OVERVIEW_HERO_EXPERIENCE_ID:
                sprintf(gText, "%s", cHeroScreen[HERO_TEXT_EXPERIENCE]);
                break;
            case OVERVIEW_HERO_MANA_ID:
                sprintf(gText, "%s", cHeroScreen[HERO_TEXT_MANA]);
                break;

            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 1:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 2:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 3:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 4:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 5:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 6:
            case OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID + 7: {
                i32 nth = codeY - OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID;
                const Era::SkillCard& card = m_skills[iSlot][nth];
                if (card.current(currHero))
                    sprintf(gText, cHeroScreen[HERO_TEXT_SECONDARY_SKILL_FORMAT],
                            card.rankText(), card.name());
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
                i32 heroNumber = giOverviewTop[giOverviewType] + iSlot;
                i32 artifactSlot =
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
                i32 heroNumber = giOverviewTop[giOverviewType] + iSlot;
                i32 backpackCount = get_last_backpack_index(heroNumber) + 1;
                if (!backpackCount) {
                    strcpy(gText, "");
                    break;
                }
                i32 backpackSlot = (g_overviewBackpackStarts[heroNumber]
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
                            currHero->get_name(),
                            currHero->get_class_name());
                }
                break;

            case OVERVIEW_TOWN_GARRISON_HERO_ID:
                if (currTown->garrisonHero >= 0) {
                    currHero = gpGame->GetHero(currTown->garrisonHero);
                    sprintf(gText,
                            (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                            currHero->get_name(),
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
                sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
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
                sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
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
                    sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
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
                    sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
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
                sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
                        GetArmyName(gDwellingType[currTown->townType][index],
                                    CREATURE_NAME_SINGULAR));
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
                sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
                        GetArmyName(gDwellingType[currTown->townType][index],
                                    CREATURE_NAME_SINGULAR));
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
                        GetArmyName(gDwellingType[currTown->townType][index],
                                    CREATURE_NAME_SINGULAR));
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
                        GetArmyName(gDwellingType[currTown->townType][index],
                                    CREATURE_NAME_SINGULAR));
                break;

            case OVERVIEW_TOWN_SUMMONING_GROWTH_ICON_ID:
            case OVERVIEW_TOWN_SUMMONING_GROWTH_TEXT_ID:
                sprintf(gText, (*GameText)[GENERAL_TEXT_GROWTH_PER_WEEK_FORMAT],
                        GetArmyName(currTown->summoningType,
                                    CREATURE_NAME_SINGULAR));
                break;

            case OVERVIEW_TOWN_SUMMONING_PORTAL_ICON_ID:
            case OVERVIEW_TOWN_SUMMONING_PORTAL_TEXT_ID:
                sprintf(gText, cHeroScreen[HERO_TEXT_VIEW_FORMAT],
                        GetArmyName(currTown->summoningType,
                                    CREATURE_NAME_SINGULAR));
                break;

            default:
                strcpy(gText, "");
                break;
            }
        }
    } else {
        switch (codeY) {
        case TResourceDisplay::MITHRIL_ICON_ID:
            strcpy(gText, "Mithril");
            break;
        case OVERVIEW_SELECT_HEROES_ID:
            strcpy(gText, cOverviewText[11]);
            break;
        case OVERVIEW_SELECT_TOWNS_ID:
            strcpy(gText, cOverviewText[12]);
            break;

        case OVERVIEW_MINE_FIRST_ID + WOOD:
        case OVERVIEW_MINE_FIRST_ID + MERCURY:
        case OVERVIEW_MINE_FIRST_ID + ORE:
        case OVERVIEW_MINE_FIRST_ID + SULFUR:
        case OVERVIEW_MINE_FIRST_ID + CRYSTAL:
        case OVERVIEW_MINE_FIRST_ID + GEMS:
        case OVERVIEW_MINE_FIRST_ID + GOLD:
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
            i32 itemType;
            u32 item = codeY + g_overviewItemTopIndex
                            - OVERVIEW_FLAGGABLE_FIRST_ID;
            if (item < m_flaggableItems.size()) {
                const t_generator_info& record = m_flaggableItems[item];
                if (record.m_dwellingClass) {
                    const char* name = Era::dwellingName(record.m_dwellingClass, record.m_subtype);
                    strncpy(gText, name ? name : "", sizeof(gText) - 1);
                    gText[sizeof(gText) - 1] = 0;
                    break;
                }
                itemType = record.m_itemType;
                const i32 added = addedDwellings();
                if (itemType < CREATURE_GENERATOR_1_TYPE_COUNT + added) {
                    TCreatureType creature = gCreatureGenerator1Types[itemType];
                    strcpy(gText,
                           akCreatureTypeTraits[creature].m_plural_name);
                } else {
                    switch (itemType - added) {
                    case OVERVIEW_LIGHTHOUSE_FRAME:
                        strcpy(gText, gSpecialBuildingNames[eTownCastle]
                            [LIGHTHOUSE_ID - SPECIAL_BUILDING_ID]);
                        break;
                    case OVERVIEW_ELEMENTAL_CONFLUX_FRAME:
                        strcpy(gText, language::Tr("kingdom.elementals"));
                        break;
                    case OVERVIEW_GOLEM_FACTORY_FRAME:
                        strcpy(gText, language::Tr("kingdom.golems"));
                        break;
                    case OVERVIEW_GARRISON_FRAME:
                    case OVERVIEW_ANTI_MAGIC_GARRISON_FRAME:
                        strcpy(gText, gQuickViewText[GARRISON]);
                        break;
                    case OVERVIEW_ABANDONED_MINE_FRAME:
                        strcpy(gText, gMineDescriptions[ABANDONED]);
                        break;
                    case OVERVIEW_SHIPYARD_FRAME:
                        strcpy(gText, gSpecialBuildingNames[eTownCastle]
                            [DOCK_WITH_BOAT_ID - SPECIAL_BUILDING_ID]);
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

        case TResourceDisplay::WOOD_ICON_ID:
        case TResourceDisplay::MERCURY_ICON_ID:
        case TResourceDisplay::ORE_ICON_ID:
        case TResourceDisplay::SULFUR_ICON_ID:
        case TResourceDisplay::CRYSTAL_ICON_ID:
        case TResourceDisplay::GEMS_ICON_ID:
        case TResourceDisplay::GOLD_ICON_ID:
            strcpy(gText,
                   gAdventureWindowHelp[
                       g_overviewHelpIds[
                           codeY - TResourceDisplay::WOOD_ICON_ID]].Rollover);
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
                       g_overviewHelpIds[
                           codeY - TResourceDisplay::WOOD_ID]].Rollover);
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
void TOverviewWindow::artifact_mode_click(i32 row, i32, i32 pageId)
{
    if (giOverviewType == OVERVIEW_HEROES) {
        if (pageId == OVERVIEW_HERO_EQUIPPED_PAGE_ID)
            g_kingdomOverviewHeroArtifactPages[giOverviewTop[OVERVIEW_HEROES] + row] =
                OVERVIEW_HERO_EQUIPPED_PAGE;
        else
            g_kingdomOverviewHeroArtifactPages[giOverviewTop[OVERVIEW_HEROES] + row] =
                OVERVIEW_HERO_MISCELLANEOUS_PAGE;
        gpGame->SetupNewOverviewType(OVERVIEW_HEROES, true);
    }
}

// Both equipment tabs share a handler for all four rows. The
// backpack tab rebuilds the view only when the hero was on another page.
void RequestOverviewClose()
{
    g_closeOverview = overWin != NULL;
}

i32 TOverviewWindow::WindowHandler(message& msg)
{
    if (g_closeOverview) {
        g_closeOverview = false;
        gpWindowManager->dialogReturn = DIALOG_RETURN_CLOSE;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    if (Era::screenInput(Era::KingdomScreen, msg))
        return MESSAGE_DISPATCH_CONSUME;
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    i32 res = 0;
    bool rightMouse = false;

    if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            rightMouse = true;
            // fall through: to the usual icon selection.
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
        // On a larger screen the HD edition keeps the status line while the
        // pointer is outside the overview.
        if (gHDOptions.active && gScreen.highResolutionLayout
            && !Contains(msg.mouseX, msg.mouseY))
            return MESSAGE_DISPATCH_CONSUME;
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
