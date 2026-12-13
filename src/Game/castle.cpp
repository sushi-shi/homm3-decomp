#include "va.h"
#include "text.h"

#include <stdio.h>
#include <string.h>

#include "castle.h"

#include "advmgr.h"
#include "game.h"
#include "kb.h"
#include "message.h"
#include "terrain.h"
#include "textresource.h"
#include "townmgr.h"
#include "widget.h"
#include "winmgr.h"

// Retail table initializers, in the layouts used by their named consumers.
// The 64 single-bit building masks (Dreamcast bitNumber), indexed by
// building id. castle.obj's .data opens with them: they end exactly where
// g_hallBuildingIds begins.
DATA(0x0066cd98) __int64 bitNumber[64] = {
    0x0000000000000001i64, 0x0000000000000002i64, 0x0000000000000004i64, 0x0000000000000008i64, 0x0000000000000010i64, 0x0000000000000020i64, 0x0000000000000040i64, 0x0000000000000080i64,
    0x0000000000000100i64, 0x0000000000000200i64, 0x0000000000000400i64, 0x0000000000000800i64, 0x0000000000001000i64, 0x0000000000002000i64, 0x0000000000004000i64, 0x0000000000008000i64,
    0x0000000000010000i64, 0x0000000000020000i64, 0x0000000000040000i64, 0x0000000000080000i64, 0x0000000000100000i64, 0x0000000000200000i64, 0x0000000000400000i64, 0x0000000000800000i64,
    0x0000000001000000i64, 0x0000000002000000i64, 0x0000000004000000i64, 0x0000000008000000i64, 0x0000000010000000i64, 0x0000000020000000i64, 0x0000000040000000i64, 0x0000000080000000i64,
    0x0000000100000000i64, 0x0000000200000000i64, 0x0000000400000000i64, 0x0000000800000000i64, 0x0000001000000000i64, 0x0000002000000000i64, 0x0000004000000000i64, 0x0000008000000000i64,
    0x0000010000000000i64, 0x0000020000000000i64, 0x0000040000000000i64, 0x0000080000000000i64, 0x0000100000000000i64, 0x0000200000000000i64, 0x0000400000000000i64, 0x0000800000000000i64,
    0x0001000000000000i64, 0x0002000000000000i64, 0x0004000000000000i64, 0x0008000000000000i64, 0x0010000000000000i64, 0x0020000000000000i64, 0x0040000000000000i64, 0x0080000000000000i64,
    0x0100000000000000i64, 0x0200000000000000i64, 0x0400000000000000i64, 0x0800000000000000i64, 0x1000000000000000i64, 0x2000000000000000i64, 0x4000000000000000i64, 0x8000000000000000i64
};
DATA(0x0066cf98) unsigned char g_hallBuildingIds[kNumTownTypes][CASTLE_HALL_SLOT_COUNT] = {
    { 30, 31, 32, 33, 34, 35, 36, 0, 5, 6, 14, 7, 10, 16, 18, 21, 0, 0 },
    { 30, 31, 32, 33, 34, 35, 36, 0, 5, 14, 7, 10, 16, 18, 24, 22, 17, 0 },
    { 30, 31, 32, 33, 34, 35, 36, 0, 5, 22, 14, 7, 10, 16, 18, 21, 23, 17 },
    { 30, 31, 32, 33, 34, 35, 36, 0, 5, 14, 7, 10, 16, 18, 21, 22, 23, 24 },
    { 30, 31, 32, 33, 34, 35, 36, 0, 5, 6, 14, 7, 10, 16, 18, 21, 22, 17 },
    { 30, 31, 32, 33, 34, 35, 36, 0, 5, 14, 7, 10, 16, 18, 17, 21, 22, 23 },
    { 30, 31, 32, 33, 34, 35, 36, 0, 5, 14, 7, 10, 16, 18, 21, 22, 23, 17 },
    { 30, 31, 32, 33, 34, 35, 36, 0, 5, 6, 14, 7, 10, 16, 18, 21, 17, 0 },
    { 30, 31, 32, 33, 34, 35, 36, 0, 5, 6, 14, 7, 10, 16, 18, 17, 21, 0 }
};
DATA(0x0066d03c) unsigned char g_hallBuildingCounts[kNumTownTypes] = { 16, 17, 18, 18, 18, 18, 18, 17, 17 };

// File-local working state used by the hall page. All later references in
// this function are relocations to these two bases plus source-array
// addends, rather than independent globals. Names fit retail's .bss order;
// no native spelling.
DATA(0x00694e60)
static heroWindow* g_buildMenuWindow;
DATA(0x00694e70)
static unsigned char g_hallMenuSlots[CASTLE_HALL_SLOT_COUNT];

// Dreamcast public `cHallInfo`; Complete extends the same hall-page text
// roster through the Conflux-era cases while retaining ten pointer slots.
// Storage is owned by text.cpp, whose InitializeHallText fills the table.

// Both the rollover and right-click arms map the resource-display widget
// bands through this shared retail table before indexing the two columns of
// gAdventureWindowHelp.
DATA(0x0063BCC8)
static const int g_hallHelpIndices[8] = {19, 20, 21, 22, 23, 24, 18, 25};

VA(0x004610e0, 0x49)
DC_ADDRESS(0x05c1d8, 0x4e)
MAC_ADDRESS(0x06c9b0, 0x70)
OD_ADDRESS(0x4b0370, 0x5e)
DC_LOC(285, 12)
const char* GetBuildingName(int townType, int buildingId)
{
    if (buildingId < SPECIAL_BUILDING_ID) {
        if (buildingId == MARKETPLACE_SILO_ID)
            return gSpecialBuildingNames[townType][10];
        return gNeutralBuildingNames[buildingId];
    }
    if (buildingId < DWELLING_0_ID)
        return gSpecialBuildingNames[townType][buildingId - SPECIAL_BUILDING_ID];
    return gDwellingNames[townType][buildingId - DWELLING_0_ID];
}

VA(0x00461130, 0x5C)
DC_ADDRESS(0x05c228, 0x50)
MAC_ADDRESS(0x06ca20, 0x108)
OD_ADDRESS(0x4b03f0, 0x74)
DC_LOC(307, 16)
int CanBuy(const town* currTown, int buildingId)
{
    int cost[NUM_RESOURCES];
    currTown->get_build_cost((type_building_id) buildingId, cost);

    playerData* player = &gpGame->player[giCurPlayer];
    for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
        if (player->resources[resource] < cost[resource])
            return 0;
    }
    return 1;
}

// The /Od SoD 3.1 body (0x4b0490) has the Dungeon and the Stronghold arm
// written out separately, each with the same horde test; one shared arm
// left the canBuildMask test loading the mask where retail copies the bit
// (99.45%).
VA(0x00461190, 0x91C)
DC_ADDRESS(0x05c278, 0x60c)
MAC_ADDRESS(0x06cb28, 0xa14)  // source-order + sole DoHall caller
DC_LOC(328, 241)
void townManager::SetupCastle(heroWindow* inCasWin, int bIsReset)
{
    // The /Od SoD 3.1 body (0x4b0490) opens by storing three shorts 0, 1, 2
    // that nothing loads: local constants, the three states of a hall
    // button below. Their names are inferred.
    const short buildingBuilt = 0;
    const short buildingUnavailable = 1;
    const short buildingUnaffordable = 2;
    int i;
    message msg;

    g_buildMenuWindow = inCasWin;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    g_buildMenuWindow->BroadcastMessage(msg);

    for (i = 0; i < g_hallBuildingCounts[currTown->townType]; ++i) {
        g_hallMenuSlots[i] = g_hallBuildingIds[currTown->townType][i];

        if (g_hallMenuSlots[i] >= DWELLING_0_ID) {
            if (currTown->HasBuilding(g_hallMenuSlots[i], true))
                g_hallMenuSlots[i] += TOWN_DWELLING_COUNT;
        } else {
            switch (g_hallMenuSlots[i]) {
            case CASTLE_FORT_ID:
                if (currTown->HasBuilding(CASTLE_FORT_ID, false)) {
                    g_hallMenuSlots[i] = CASTLE_CITADEL_ID;
                } else if (currTown->HasBuilding(CASTLE_CITADEL_ID, true)) {
                    g_hallMenuSlots[i] = CASTLE_CASTLE_ID;
                }
                break;

            case HALL_VILLAGE_ID:
                // DC lines 370/373/376 retain all three HasBuilding calls.
                // Direct built/active masks are not an equivalent spelling:
                // they drop Complete from 98.57% to 88.70% and lose two
                // inline-site branches across the rest of this function.
                // Residual: retail holds the 64-bit built mask in edx:edi
                // across the first two tests and ANDs a copy of it, reloading
                // the town for the third; ours holds the town and ANDs into
                // the bit. TBottomViewTown's and townManager::Main's hall
                // chains differ the same way. Byte-flat in all three:
                // HasBuilding with its AND operands swapped, with an implicit
                // bool return, and the table under its original name. DC
                // 370..377 and Mac 0x6ccec..0x6cd6c
                // spell this chain exactly like the mage-guild one below
                // (unbraced arms in DC; byte-flat), which matches. The first
                // optimized-function phase gives 83.38%. See "Which AND
                // operand a HasBuilding chain overwrites" in
                // docs/vc6/regalloc.md.
                if (currTown->HasBuilding(HALL_VILLAGE_ID, false)) {
                    g_hallMenuSlots[i] = HALL_TOWN_ID;
                } else if (currTown->HasBuilding(HALL_TOWN_ID, false)) {
                    g_hallMenuSlots[i] = HALL_CITY_ID;
                } else if (currTown->HasBuilding(HALL_CITY_ID, true)) {
                    g_hallMenuSlots[i] = HALL_CAPITOL_ID;
                }
                break;

            case MAGE_GUILD_ID:
                if (currTown->HasBuilding(MAGE_GUILD_ID, false))
                    g_hallMenuSlots[i] = MAGE_GUILD2_ID;
                else if (currTown->HasBuilding(MAGE_GUILD2_ID, false))
                    g_hallMenuSlots[i] = MAGE_GUILD3_ID;
                else if (currTown->HasBuilding(MAGE_GUILD3_ID, false)) {
                    if (currTown->townType == eTownStronghold
                        || currTown->townType == eTownFortress)
                        g_hallMenuSlots[i] = MAGE_GUILD3_ID;
                    else
                        g_hallMenuSlots[i] = MAGE_GUILD4_ID;
                } else if (currTown->HasBuilding(MAGE_GUILD4_ID, true)) {
                    // DC lines 398..401 retain this as an if/else pair. VC6
                    // folds that source shape to the retail setne/add sequence;
                    // spelling the arithmetic directly narrows the add to DL.
                    if (currTown->townType == eTownCastle) {
                        g_hallMenuSlots[i] = MAGE_GUILD4_ID;
                    } else {
                        g_hallMenuSlots[i] = MAGE_GUILD5_ID;
                    }
                }
                break;

            case MARKETPLACE_ID:
                if (currTown->HasBuilding(MARKETPLACE_ID, true))
                    g_hallMenuSlots[i] = MARKETPLACE_SILO_ID;
                break;
            }
        }
    }

    switch (currTown->townType) {
    case eTownCastle:
        if (currTown->HasBuilding(DWELLING_2_UPG_ID, true))
            g_hallMenuSlots[14] = HORDE_UPG_ID;
        if (currTown->HasBuilding(TAVERN_ID, true))
            g_hallMenuSlots[8] = EXTRA_1_ID;
        if (currTown->HasBuilding(DOCK_ID, true))
            g_hallMenuSlots[9] = SPECIAL_BUILDING_ID;
        break;

    case eTownRampart:
        if (currTown->HasBuilding(DWELLING_1_UPG_ID, true))
            g_hallMenuSlots[13] = HORDE_UPG_ID;
        if (currTown->HasBuilding(DWELLING_4_UPG_ID, true))
            g_hallMenuSlots[14] = HORDE_2_UPG_ID;
        if (currTown->HasBuilding(SPECIAL_BUILDING_ID, false)
            || currTown->HasBuilding(EXTRA_0_ID, false)) {
            g_hallMenuSlots[16] = EXTRA_0_ID;
        }
        break;

    case eTownTower:
        if (currTown->HasBuilding(DWELLING_1_UPG_ID, true))
            g_hallMenuSlots[14] = HORDE_UPG_ID;
        break;

    case eTownInferno:
        if (currTown->HasBuilding(DWELLING_0_UPG_ID, true))
            g_hallMenuSlots[13] = HORDE_UPG_ID;
        if (currTown->HasBuilding(DWELLING_2_UPG_ID, true))
            g_hallMenuSlots[17] = HORDE_2_UPG_ID;
        break;

    case eTownNecropolis:
        if (currTown->HasBuilding(DWELLING_0_UPG_ID, true))
            g_hallMenuSlots[14] = HORDE_UPG_ID;
        break;

    case eTownDungeon:
        if (currTown->HasBuilding(DWELLING_0_UPG_ID, true))
            g_hallMenuSlots[13] = HORDE_UPG_ID;
        break;

    case eTownStronghold:
        if (currTown->HasBuilding(DWELLING_0_UPG_ID, true))
            g_hallMenuSlots[13] = HORDE_UPG_ID;
        break;

    case eTownFortress:
        if (currTown->HasBuilding(DWELLING_0_UPG_ID, true))
            g_hallMenuSlots[14] = HORDE_UPG_ID;
        if (currTown->HasBuilding(EXTRA_0_ID, false)
            || currTown->HasBuilding(EXTRA_1_ID, false)) {
            g_hallMenuSlots[15] = EXTRA_1_ID;
        }
        break;

    case eTownConflux:
        if (currTown->HasBuilding(DWELLING_0_UPG_ID, true))
            g_hallMenuSlots[14] = HORDE_UPG_ID;
        break;
    }

    canBuyMask = 0;
    if (currTown->builtThisTurn)
        canBuildMask = 0;
    else
        canBuildMask = currTown->get_buildable_mask();

    for (i = 0; i < g_hallBuildingCounts[currTown->townType]; ++i) {
        if (CanBuy(currTown, g_hallMenuSlots[i]))
            canBuyMask |= bitNumber[g_hallMenuSlots[i]];
    }

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    for (i = 0; i < g_hallBuildingCounts[currTown->townType]; ++i) {
        msg.codeY = CASTLE_BUILD_ICON_FIRST_ID + i;
        msg.extra = g_hallMenuSlots[i];
        g_buildMenuWindow->BroadcastMessage(msg);
    }

    msg.codeX = widget::WIDGET_SET_TEXT;
    for (i = 0; i < g_hallBuildingCounts[currTown->townType]; ++i) {
        msg.codeY = CASTLE_BUILD_NAME_FIRST_ID + i;
        msg.extra =
            reinterpret_cast<int>(GetBuildingName(currTown->townType, g_hallMenuSlots[i]));
        g_buildMenuWindow->BroadcastMessage(msg);
    }

    for (i = 0; i < g_hallBuildingCounts[currTown->townType]; ++i) {
        int state = -1;
        if (currTown->HasBuilding(g_hallMenuSlots[i], true))
            state = buildingBuilt;
        else if (!(canBuildMask & bitNumber[g_hallMenuSlots[i]]))
            state = buildingUnavailable;
        else if (!(canBuyMask & bitNumber[g_hallMenuSlots[i]]))
            state = buildingUnaffordable;

        if (state != -1) {
            msg.codeX = widget::WIDGET_SET_STATUS;
            msg.codeY = CASTLE_BUILD_BUTTON_FIRST_ID + i;
            msg.extra = widget::WIDGET_DRAWN;
            g_buildMenuWindow->BroadcastMessage(msg);
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            msg.extra = state;
            g_buildMenuWindow->BroadcastMessage(msg);
        } else {
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.extra = widget::WIDGET_DRAWN;
            msg.codeY = CASTLE_BUILD_BUTTON_FIRST_ID + i;
            // Mac retains this clear-status call at 0:0x6d498.
            g_buildMenuWindow->BroadcastMessage(msg);
        }
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = CASTLE_BUILD_FRAME_FIRST_ID + i;
        if (!state)
            msg.extra = 0;
        else if (state == -1)
            msg.extra = 1;
        else if (currTown->can_ever_build(g_hallMenuSlots[i]))
            msg.extra = 2;
        else
            msg.extra = 3;
        g_buildMenuWindow->BroadcastMessage(msg);
    }
}

// The Dreamcast body carries show_hall_side arms for its two-column hall
// page; Complete shows all eighteen slots at once and has none of them.
// Both building dispatches span -1..43 with the buildings arm first, and
// the click-side help lookup is a fifteen-case switch on the resource-bar
// ids.
VA(0x00461AB0, 0x767)
DC_ADDRESS(0x05c884, 0x77c)
MAC_ADDRESS(0x06d53c, 0x74c)  // THallWindow vtable 0x6437a0 slot 9
DC_LOC(572, 309)
int THallWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    int building = CASTLE_BUILDING_NONE;
    int closeRequested = 0;
    int hover = 0;

    if (msg.id == MESSAGE_MOUSE_MOVE || msg.id == MESSAGE_WIDGET) {
        if (msg.id == MESSAGE_MOUSE_MOVE) {
            gpWindowManager->ConvertToHover(msg);
            hover = 1;
        }

        if (msg.codeY >= CASTLE_BUILD_NAME_FIRST_ID
            && msg.codeY < CASTLE_BUILD_NAME_FIRST_ID + CASTLE_HALL_SLOT_COUNT) {
            building = msg.codeY - CASTLE_BUILD_NAME_FIRST_ID;
        } else if (msg.codeY >= CASTLE_BUILD_ICON_FIRST_ID
                   && msg.codeY < CASTLE_BUILD_ICON_FIRST_ID + CASTLE_HALL_SLOT_COUNT) {
            building = msg.codeY - CASTLE_BUILD_ICON_FIRST_ID;
        } else if (msg.codeY >= CASTLE_BUILD_BUTTON_FIRST_ID
                   && msg.codeY < CASTLE_BUILD_BUTTON_FIRST_ID + CASTLE_HALL_SLOT_COUNT) {
            building = msg.codeY - CASTLE_BUILD_BUTTON_FIRST_ID;
        }
        if (building != CASTLE_BUILDING_NONE)
            building = g_hallMenuSlots[building];

        if (hover) {
            if (gpTownManager->lastHover == msg.codeY)
                return MESSAGE_DISPATCH_CONSUME;
            gpTownManager->lastHover = msg.codeY;

            switch (building) {
            case MAGE_GUILD_ID:
            case MAGE_GUILD2_ID:
            case MAGE_GUILD3_ID:
            case MAGE_GUILD4_ID:
            case MAGE_GUILD5_ID:
            case TAVERN_ID:
            case DOCK_ID:
            case CASTLE_FORT_ID:
            case CASTLE_CITADEL_ID:
            case CASTLE_CASTLE_ID:
            case HALL_VILLAGE_ID:
            case HALL_TOWN_ID:
            case HALL_CITY_ID:
            case HALL_CAPITOL_ID:
            case MARKETPLACE_ID:
            case MARKETPLACE_SILO_ID:
            case BLACKSMITH_ID:
            case SPECIAL_BUILDING_ID:
            case HORDE_ID:
            case HORDE_UPG_ID:
            case EXTRA_0_ID:
            case EXTRA_1_ID:
            case EXTRA_2_ID:
            case HORDE_2_ID:
            case HORDE_2_UPG_ID:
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
                if (gpGame->TownAlreadyBuiltOn(gpTownManager->currTown->id)) {
                    // Dreamcast castle.cpp:654 names TTextResource::operator[].
                    strcpy(gText, (*GameText)[GENERAL_TEXT_TOWN_ALREADY_BUILT_THIS_TURN]);
                } else if (gpTownManager->currTown->HasBuilding(building, false)) {
                    sprintf(gText, cHallInfo[4],
                            GetBuildingName(gpTownManager->currTown->townType, building));
                } else if (!(gpTownManager->canBuildMask & bitNumber[building])) {
                    if (building == HALL_CAPITOL_ID) {
                        if (gpGame->player[gpTownManager->currTown->playerOwner].HasCapitol()) {
                            strcpy(gText, cHallInfo[0]);
                            break;
                        }
                    } else if (building == DOCK_ID) {
                        if (!gpTownManager->currTown->CanBuildDock()) {
                            strcpy(gText, cHallInfo[1]);
                            break;
                        }
                    }
                    if (!gpTownManager->currTown->can_ever_build(building)) {
                        strcpy(gText, cHallInfo[2]);
                    } else {
                        sprintf(gText, cHallInfo[5],
                                GetBuildingName(gpTownManager->currTown->townType, building));
                    }
                } else if (!(gpTownManager->canBuyMask & bitNumber[building])) {
                    sprintf(gText, cHallInfo[6],
                            GetBuildingName(gpTownManager->currTown->townType, building));
                } else {
                    sprintf(gText, cHallInfo[7],
                            GetBuildingName(gpTownManager->currTown->townType, building));
                }
                break;

            case CASTLE_BUILDING_NONE:
                switch (msg.codeY) {
                case TResourceDisplay::WOOD_ID:
                case TResourceDisplay::MERCURY_ID:
                case TResourceDisplay::ORE_ID:
                case TResourceDisplay::SULFUR_ID:
                case TResourceDisplay::CRYSTAL_ID:
                case TResourceDisplay::GEMS_ID:
                case TResourceDisplay::GOLD_ID:
                case TResourceDisplay::DAY_ID:
                    strcpy(gText, gAdventureWindowHelp[
                        g_hallHelpIndices[msg.codeY - TResourceDisplay::WOOD_ID]].Rollover);
                    break;
                case TResourceDisplay::WOOD_ICON_ID:
                case TResourceDisplay::MERCURY_ICON_ID:
                case TResourceDisplay::ORE_ICON_ID:
                case TResourceDisplay::SULFUR_ICON_ID:
                case TResourceDisplay::CRYSTAL_ICON_ID:
                case TResourceDisplay::GEMS_ICON_ID:
                case TResourceDisplay::GOLD_ICON_ID:
                    strcpy(gText, gAdventureWindowHelp[
                        g_hallHelpIndices[msg.codeY - TResourceDisplay::WOOD_ICON_ID]].Rollover);
                    break;
                case DIALOG_RETURN_CLOSE:
                    strcpy(gText, cHallInfo[8]);
                    break;
                default:
                    strcpy(gText, cHallInfo[9]);
                    break;
                }
                break;
            }

            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = CASTLE_ROLLOVER_TEXT_ID;
            msg.extra = reinterpret_cast<int>(gText);
            gpTownManager->dialogWindow->BroadcastMessage(msg);
            gpTownManager->dialogWindow->DrawWindow(
                false, CASTLE_ROLLOVER_DRAW_FIRST_ID, CASTLE_ROLLOVER_TEXT_ID);
            gpWindowManager->UpdateScreen(8, 556, 734, 18);
            return MESSAGE_DISPATCH_CONSUME;
        }
    }

    if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            if (msg.codeY == DIALOG_RETURN_CLOSE) {
                closeRequested = 1;
            }
            break;

        case widget::WIDGET_SELECT:
        case widget::WIDGET_RIGHT_SELECT: {
            int quickView = (msg.qualifier & MESSAGE_MODIFIER_RIGHT) != 0;
            switch (building) {
            case MAGE_GUILD_ID:
            case MAGE_GUILD2_ID:
            case MAGE_GUILD3_ID:
            case MAGE_GUILD4_ID:
            case MAGE_GUILD5_ID:
            case TAVERN_ID:
            case DOCK_ID:
            case CASTLE_FORT_ID:
            case CASTLE_CITADEL_ID:
            case CASTLE_CASTLE_ID:
            case HALL_VILLAGE_ID:
            case HALL_TOWN_ID:
            case HALL_CITY_ID:
            case HALL_CAPITOL_ID:
            case MARKETPLACE_ID:
            case MARKETPLACE_SILO_ID:
            case BLACKSMITH_ID:
            case SPECIAL_BUILDING_ID:
            case HORDE_ID:
            case HORDE_UPG_ID:
            case EXTRA_0_ID:
            case EXTRA_1_ID:
            case EXTRA_2_ID:
            case HORDE_2_ID:
            case HORDE_2_UPG_ID:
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
            case DWELLING_6_UPG_ID: {
                int i;
                for (i = 0; i < gpTownManager->numObjects; ++i) {
                    if (gpTownManager->objects[i]->objId == building)
                        break;
                }
                closeRequested = gpTownManager->BuyBuild(building,
                        gpTownManager->currTown->HasBuilding(building, true)
                            || !(gpTownManager->canBuildMask & bitNumber[building])
                            || !(gpTownManager->canBuyMask & bitNumber[building]),
                        quickView);
                break;
            }

            case CASTLE_BUILDING_NONE:
                switch (msg.codeY) {
                case TResourceDisplay::WOOD_ICON_ID:
                case TResourceDisplay::MERCURY_ICON_ID:
                case TResourceDisplay::ORE_ICON_ID:
                case TResourceDisplay::SULFUR_ICON_ID:
                case TResourceDisplay::CRYSTAL_ICON_ID:
                case TResourceDisplay::GEMS_ICON_ID:
                case TResourceDisplay::GOLD_ICON_ID:
                    strcpy(gText, gAdventureWindowHelp[
                        g_hallHelpIndices[msg.codeY - TResourceDisplay::WOOD_ICON_ID]].RightClick);
                    if (quickView) {
                        NormalDialog(gText, NORMAL_DIALOG_POPUP,
                                     -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    } else {
                        NormalDialog(gText, NORMAL_DIALOG_DEFAULT,
                                     -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    }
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
                        g_hallHelpIndices[msg.codeY - TResourceDisplay::WOOD_ID]].RightClick);
                    if (quickView) {
                        NormalDialog(gText, NORMAL_DIALOG_POPUP,
                                     -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    } else {
                        NormalDialog(gText, NORMAL_DIALOG_DEFAULT,
                                     -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    }
                    break;
                }
                break;
            }
            break;
        }
        }
    }

    if (closeRequested) {
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}
